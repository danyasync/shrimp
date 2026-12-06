#pragma once
#include <windows.h>
#include <bcrypt.h>
#include <tlhelp32.h>
#include <psapi.h>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>
#include <array>
#include <stdexcept>
#include "remote_modules.h"

namespace fs = std::filesystem;

struct Handle {
    HANDLE value{};

    explicit Handle(HANDLE handle = nullptr) : value(handle) {}

    ~Handle() {
        if (value && value != INVALID_HANDLE_VALUE)
            CloseHandle(value);
    }

    Handle(const Handle&) = delete;
    Handle& operator=(const Handle&) = delete;

    operator HANDLE() const {
        return value;
    }

    explicit operator bool() const {
        return value && value != INVALID_HANDLE_VALUE;
    }
};

inline ULONGLONG ProcessCreated(HANDLE process) {
    FILETIME created{}, exited{}, kernel{}, user{};
    if (!GetProcessTimes(process, &created, &exited, &kernel, &user))
        throw std::runtime_error("Cannot verify process creation time");
    return (static_cast<ULONGLONG>(created.dwHighDateTime) << 32) | created.dwLowDateTime;
}

inline std::wstring ErrorText(DWORD code = GetLastError()) {
    wchar_t* message{};
    FormatMessageW(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
                   nullptr,
                   code,
                   0,
                   reinterpret_cast<wchar_t*>(&message),
                   0,
                   nullptr);
    std::wstring result = L"Win32 " + std::to_wstring(code) + L": " + (message ? message : L"unknown error");
    if (message)
        LocalFree(message);
    return result;
}

inline fs::path ExecutableDir() {
    std::wstring buffer(32768, L'\0');
    auto length = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
    if (!length || length == buffer.size())
        throw std::runtime_error("GetModuleFileNameW");
    buffer.resize(length);
    return fs::path(buffer).parent_path();
}

inline std::wstring HashFile(const fs::path& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file)
        throw std::runtime_error("Cannot open file for SHA-256");
    BCRYPT_ALG_HANDLE provider{};
    BCRYPT_HASH_HANDLE hash{};
    if (BCryptOpenAlgorithmProvider(&provider, BCRYPT_SHA256_ALGORITHM, nullptr, 0) < 0)
        throw std::runtime_error("SHA-256 provider");

    struct ProviderCleanup {
        BCRYPT_ALG_HANDLE h;

        ~ProviderCleanup() {
            BCryptCloseAlgorithmProvider(h, 0);
        }
    } cleanup{provider};

    if (BCryptCreateHash(provider, &hash, nullptr, 0, nullptr, 0, 0) < 0)
        throw std::runtime_error("SHA-256 create");

    struct HashCleanup {
        BCRYPT_HASH_HANDLE h;

        ~HashCleanup() {
            BCryptDestroyHash(h);
        }
    } hashCleanup{hash};

    std::array<unsigned char, 65536> buffer{};
    while (file) {
        file.read(reinterpret_cast<char*>(buffer.data()), buffer.size());
        if (const auto count = file.gcount();
            count && BCryptHashData(hash, buffer.data(), static_cast<ULONG>(count), 0) < 0)
            throw std::runtime_error("SHA-256 data");
    }
    if (file.bad())
        throw std::runtime_error("File read error");
    unsigned char result[32]{};
    if (BCryptFinishHash(hash, result, 32, 0) < 0)
        throw std::runtime_error("SHA-256 finish");
    constexpr wchar_t hex[] = L"0123456789abcdef";
    std::wstring text;
    for (auto byte : result) {
        text += hex[byte >> 4];
        text += hex[byte & 15];
    }
    return text;
}

inline DWORD FindProcess(const wchar_t* name) {
    Handle snapshot(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0));
    PROCESSENTRY32W entry{sizeof(entry)};
    DWORD found{};
    if (snapshot && Process32FirstW(snapshot, &entry))
        do {
            if (!_wcsicmp(entry.szExeFile, name)) {
                if (found)
                    return 0;
                found = entry.th32ProcessID;
            }
        } while (Process32NextW(snapshot, &entry));
    return found;
}

inline std::wstring DosPath(const std::wstring& device) {
    constexpr std::wstring_view prefix = L"\\Device\\";
    if (device.compare(0, prefix.size(), prefix))
        return device;
    const auto end = device.find(L'\\', prefix.size());
    if (end == std::wstring::npos)
        return device;
    const auto volume = device.substr(prefix.size(), end - prefix.size());
    wchar_t target[32768]{};
    if (!QueryDosDeviceW(volume.c_str(), target, 32767))
        return device;
    return std::wstring(target) + device.substr(end);
}

inline std::vector<MODULEENTRY32W> ModulesFromVad(DWORD pid) {
    Handle process(OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pid));
    if (!process)
        throw std::runtime_error("OpenProcess for module lookup failed: Win32 " + std::to_string(GetLastError()));
    std::vector<MODULEENTRY32W> result;
    std::uintptr_t address = 0, last = 0;
    while (address < 0x7FFFFFFF0000ull) {
        MEMORY_BASIC_INFORMATION region{};
        if (!VirtualQueryEx(process, reinterpret_cast<const void*>(address), &region, sizeof(region)))
            break;
        const auto base = reinterpret_cast<std::uintptr_t>(region.AllocationBase);
        if (region.State == MEM_COMMIT && region.Type == MEM_IMAGE && region.BaseAddress == region.AllocationBase &&
            base != last) {
            wchar_t path[32768]{};
            if (GetMappedFileNameW(process, region.AllocationBase, path, 32767)) {
                const std::wstring full = DosPath(path);
                const auto slash = full.find_last_of(L'\\');
                MODULEENTRY32W entry{sizeof(entry)};
                entry.modBaseAddr = reinterpret_cast<BYTE*>(base);
                entry.modBaseSize = static_cast<DWORD>(region.RegionSize);
                wcsncpy_s(entry.szModule, full.c_str() + (slash == std::wstring::npos ? 0 : slash + 1), _TRUNCATE);
                wcsncpy_s(entry.szExePath, full.c_str(), _TRUNCATE);
                result.push_back(entry);
                if (result.size() >= 4096)
                    break;
            }
            last = base;
        }
        const auto next = address + region.RegionSize;
        if (next <= address)
            break;
        address = next;
    }
    if (result.empty())
        throw std::runtime_error("the target virtual memory has no readable images");
    return result;
}

inline std::vector<MODULEENTRY32W> ModulesFromPeb(DWORD pid) {
    Handle process(OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, pid));
    if (!process)
        throw std::runtime_error("OpenProcess for module enumeration failed: Win32 " + std::to_string(GetLastError()));
    std::vector<MODULEENTRY32W> result;
    for (const auto& module : remote_modules::Enumerate(process)) {
        MODULEENTRY32W entry{sizeof(entry)};
        entry.modBaseAddr = reinterpret_cast<BYTE*>(static_cast<std::uintptr_t>(module.base));
        entry.modBaseSize = module.size;
        wcsncpy_s(entry.szModule, module.name.c_str(), _TRUNCATE);
        wcsncpy_s(entry.szExePath, module.path.c_str(), _TRUNCATE);
        result.push_back(entry);
    }
    return result;
}

inline std::vector<MODULEENTRY32W> Modules(DWORD pid) {
    std::vector<MODULEENTRY32W> result;
    Handle snapshot(CreateToolhelp32Snapshot(TH32CS_SNAPMODULE | TH32CS_SNAPMODULE32, pid));
    DWORD snapshotError = GetLastError();
    if (snapshot) {
        MODULEENTRY32W entry{sizeof(entry)};
        if (Module32FirstW(snapshot, &entry)) {
            do {
                result.push_back(entry);
            } while (Module32NextW(snapshot, &entry));
            snapshotError = GetLastError();
            if (snapshotError == ERROR_NO_MORE_FILES)
                return result;
        } else
            snapshotError = GetLastError();
    }
    try {
        return ModulesFromVad(pid);
    } catch (const std::exception& vadError) {
        try {
            return ModulesFromPeb(pid);
        } catch (const std::exception& pebError) {
            if (snapshotError == ERROR_ACCESS_DENIED)
                throw std::runtime_error("ROB RUN denied module enumeration (Win32 5); VAD fallback failed: " +
                                         std::string(vadError.what()) + "; PEB fallback failed: " + pebError.what());
            if (snapshot)
                return result;
            throw std::runtime_error("Module enumeration failed: Win32 " + std::to_string(snapshotError) +
                                     "; VAD fallback failed: " + vadError.what() +
                                     "; PEB fallback failed: " + pebError.what());
        }
    }
}
