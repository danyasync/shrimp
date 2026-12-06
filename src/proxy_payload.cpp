#include "proxy_payload.h"
#include "operation.h"
#include "platform.h"
#include "game_compatibility.h"
#include <fstream>

namespace proxy_payload {
    namespace {
        std::filesystem::path Environment(const wchar_t* name) {
            wchar_t value[32768]{};
            const DWORD length = GetEnvironmentVariableW(name, value, 32767);
            if (!length || length >= 32767)
                throw std::runtime_error("Cannot resolve the local application data folder");
            return value;
        }

        fs::path ClientSentry() {
            return game_compat::ClientDirectory() / L"sentry.dll";
        }

        fs::path PayloadSentry() {
            return PayloadDirectory() / L"sentry.dll";
        }

        fs::path PayloadOverlay() {
            return PayloadDirectory() / L"RobrunOverlay.dll";
        }

        fs::path PayloadProxy() {
            return PayloadDirectory() / L"SentryProxy.dll";
        }

        void Copy(const fs::path& from, const fs::path& to) {
            std::error_code error;
            fs::copy_file(from, to, fs::copy_options::overwrite_existing, error);
            if (error)
                throw std::runtime_error("Cannot copy " + from.string() + ": " + error.message());
        }

        void WriteBytes(const fs::path& path, const std::vector<std::uint8_t>& bytes) {
            const auto temporary = path.wstring() + L".new";
            {
                std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
                if (!file)
                    throw std::runtime_error("Cannot create the payload file");
                file.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
                if (!file)
                    throw std::runtime_error("Cannot write the payload file");
            }
            std::error_code error;
            fs::rename(temporary, path, error);
            if (error) {
                fs::remove(path, error);
                error.clear();
                fs::rename(temporary, path, error);
                if (error)
                    throw std::runtime_error("Cannot publish the payload file: " + error.message());
            }
        }
    }

    std::filesystem::path PayloadDirectory() {
        return Environment(L"LOCALAPPDATA") / L"ROBRUN_XT" / L"payload";
    }

    void Prepare(const std::vector<std::uint8_t>& overlay) {
        const auto directory = PayloadDirectory();
        std::error_code error;
        fs::create_directories(directory, error);
        if (error)
            throw std::runtime_error("Cannot create the payload folder: " + error.message());
        const auto sentry = ClientSentry();
        std::wofstream log(PayloadDirectory().parent_path() / L"proxy.log", std::ios::app);
        log << L"client=" << sentry.wstring() << L" payload=" << PayloadSentry().wstring() << L" exists="
            << fs::is_regular_file(PayloadSentry()) << L"\n";
        if (!fs::is_regular_file(sentry))
            throw std::runtime_error("Installed sentry.dll is unavailable");
        if (fs::is_regular_file(PayloadSentry()))
            Copy(PayloadSentry(), sentry);
        else
            Copy(sentry, PayloadSentry());
        WriteBytes(PayloadOverlay(), overlay);
        const auto instance = GetModuleHandleW(nullptr);
        const auto resource = FindResourceW(instance, MAKEINTRESOURCEW(106), RT_RCDATA);
        if (!resource)
            throw std::runtime_error("The launcher dependency is missing. Download the current SHRIMP release.");
        const DWORD size = SizeofResource(instance, resource);
        const auto* bytes = static_cast<const std::uint8_t*>(LockResource(LoadResource(instance, resource)));
        if (!bytes || !size)
            throw std::runtime_error("The embedded launcher dependency is invalid.");
        WriteBytes(PayloadProxy(), std::vector<std::uint8_t>(bytes, bytes + size));
    }

    void Install(std::uint32_t pid, ::Operation* operation) {
        Handle process(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | SYNCHRONIZE, FALSE, pid));
        if (!process)
            throw std::runtime_error("ROB RUN detected, but process access was denied.");
        wchar_t path[32768]{};
        DWORD length = 32767;
        if (!QueryFullProcessImageNameW(process, 0, path, &length))
            throw std::runtime_error("Cannot resolve the game installation path");
        const fs::path directory = fs::path(path).parent_path();
        if (WaitForSingleObject(process, 0) != WAIT_TIMEOUT)
            throw std::runtime_error("ROB RUN exited before the proxy could be installed");
        if (operation)
            operation->Pause(1500);
        if (WaitForSingleObject(process, 0) != WAIT_TIMEOUT)
            throw std::runtime_error("ROB RUN exited before the proxy could be installed");
        const auto target = directory / L"sentry.dll";
        DWORD lastError = ERROR_SHARING_VIOLATION;
        for (unsigned attempt = 0; attempt < 160; ++attempt) {
            if (CopyFileW(PayloadProxy().c_str(), target.c_str(), FALSE))
                return;
            lastError = GetLastError();
            if (WaitForSingleObject(process, 0) != WAIT_TIMEOUT)
                break;
            if (operation)
                operation->Pause(25);
            else
                Sleep(25);
        }
        const auto temporary = directory / L"sentry.rbx";
        Copy(PayloadProxy(), temporary);
        if (!MoveFileExW(temporary.c_str(), target.c_str(), MOVEFILE_REPLACE_EXISTING))
            throw std::runtime_error("Cannot replace sentry.dll: Win32 " + std::to_string(lastError));
    }
}
