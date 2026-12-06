#include "launcher_update.h"
#include "update_crypto.h"
#include "update_trust.h"
#include <shellapi.h>
#include <shlobj.h>
#include <filesystem>
#include <fstream>
#include <future>
#include <mutex>
#include <atomic>

namespace updates {
    namespace {
        namespace fs = std::filesystem;

        struct UpdateError : service::Error {
            DWORD native{};

            UpdateError(const char* code, DWORD value) : service::Error(code), native(value) {}
        };

        struct Handle {
            HANDLE h{};

            explicit Handle(HANDLE value = nullptr) : h(value) {}

            ~Handle() {
                if (h && h != INVALID_HANDLE_VALUE)
                    CloseHandle(h);
            }

            Handle(const Handle&) = delete;
            Handle& operator=(const Handle&) = delete;
        };

        fs::path ExecutablePath() {
            std::wstring path(32768, L'\0');
            const DWORD length = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
            if (!length || length >= path.size())
                throw service::Error("update_start");
            path.resize(length);
            return fs::path(path);
        }

        fs::path Root() {
            PWSTR p{};
            const HRESULT result = SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_CREATE, nullptr, &p);
            if (FAILED(result))
                throw UpdateError("update_storage", static_cast<DWORD>(result));
            fs::path root(p);
            CoTaskMemFree(p);
            return root / L"SHRIMP" / L"launcher-v1";
        }

        void Directory(const fs::path& p) {
            std::error_code error;
            fs::create_directories(p, error);
            if (error)
                throw UpdateError("update_storage", static_cast<DWORD>(error.value()));
            for (auto at = p; at.has_relative_path(); at = at.parent_path()) {
                const DWORD a = GetFileAttributesW(at.c_str());
                if (a == INVALID_FILE_ATTRIBUTES)
                    throw UpdateError("update_storage", GetLastError());
                if (a & FILE_ATTRIBUTE_REPARSE_POINT)
                    throw service::Error("update_storage");
            }
        }

        std::string ReadFileBytes(const fs::path& file, size_t limit) {
            Handle h(CreateFileW(file.c_str(),
                                 GENERIC_READ,
                                 FILE_SHARE_READ,
                                 nullptr,
                                 OPEN_EXISTING,
                                 FILE_FLAG_OPEN_REPARSE_POINT,
                                 nullptr));
            if (h.h == INVALID_HANDLE_VALUE)
                throw UpdateError("update_storage", GetLastError());
            BY_HANDLE_FILE_INFORMATION info{};
            LARGE_INTEGER n{};
            if (!GetFileInformationByHandle(h.h, &info) || !GetFileSizeEx(h.h, &n))
                throw UpdateError("update_storage", GetLastError());
            if ((info.dwFileAttributes & (FILE_ATTRIBUTE_REPARSE_POINT | FILE_ATTRIBUTE_DIRECTORY)) || n.QuadPart < 0 ||
                static_cast<ULONGLONG>(n.QuadPart) > limit)
                throw service::Error("invalid_update");
            std::string bytes(static_cast<size_t>(n.QuadPart), '\0');
            DWORD count{};
            if (!::ReadFile(h.h, bytes.data(), DWORD(bytes.size()), &count, nullptr))
                throw UpdateError("update_storage", GetLastError());
            if (count != bytes.size())
                throw UpdateError("update_storage", ERROR_HANDLE_EOF);
            return bytes;
        }

        void WriteAtomic(const fs::path& file, std::string_view bytes) {
            unsigned char random[16]{};
            if (BCryptGenRandom(nullptr, random, 16, BCRYPT_USE_SYSTEM_PREFERRED_RNG) < 0)
                throw service::Error("crypto_unavailable");
            const fs::path part = file.wstring() + L"." + service::Wide(service::Hex(random, 16)) + L".part";

            struct Remove {
                fs::path p;

                ~Remove() {
                    DeleteFileW(p.c_str());
                }
            } remove{part};

            {
                Handle h(
                    CreateFileW(part.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr));
                DWORD n{};
                if (h.h == INVALID_HANDLE_VALUE || !WriteFile(h.h, bytes.data(), DWORD(bytes.size()), &n, nullptr))
                    throw UpdateError("update_storage", GetLastError());
                if (n != bytes.size())
                    throw UpdateError("update_storage", ERROR_WRITE_FAULT);
                if (!FlushFileBuffers(h.h))
                    throw UpdateError("update_storage", GetLastError());
            }
            if (!MoveFileExW(part.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
                throw UpdateError("update_storage", GetLastError());
        }

        void Diagnostic(const wchar_t* filename,
                        const char* version,
                        const char* phase,
                        const char* detail,
                        DWORD native) noexcept {
            try {
                const auto root = Root();
                Directory(root);
                SYSTEMTIME now{};
                GetSystemTime(&now);
                std::string text = "version=" + std::string(version) + "\nphase=" + phase +
                                   "\nprocess_id=" + std::to_string(GetCurrentProcessId()) +
                                   "\nwindows_code=" + std::to_string(native) + "\n";
                text += "utc=" + std::to_string(now.wYear) + "-" + std::to_string(now.wMonth) + "-" +
                        std::to_string(now.wDay) + " " + std::to_string(now.wHour) + ":" + std::to_string(now.wMinute) +
                        ":" + std::to_string(now.wSecond) + "\n";
                std::string safe(detail);
                safe.resize(std::min(safe.size(), static_cast<size_t>(512)));
                for (char& c : safe)
                    if (c == '\r' || c == '\n')
                        c = ' ';
                text += "detail=" + safe + "\n";
                WriteAtomic(root / filename, text);
            } catch (...) {}
        }

        std::string FailureMessage(const std::exception& failure) {
            const auto* error = dynamic_cast<const service::Error*>(&failure);
            const std::string code = error ? error->code : "unexpected_update_error";
            std::string message;
            if (code == "update_storage")
                message = "Cannot save or read the update. Check disk space and folder access.";
            else if (code == "update_start")
                message = "Cannot start the updated launcher. Check Windows protection history.";
            else if (code == "update_exit")
                message = "The updated launcher closed before it was ready.";
            else if (code == "update_timeout")
                message = "The updated launcher did not become ready within 30 seconds.";
            else if (code == "network_unavailable")
                message = "Cannot reach the update server. Check your connection and proxy.";
            else if (code == "invalid_update" || code == "invalid_response")
                message = "Update verification failed. The file was not accepted.";
            else if (code == "service_unavailable" || code == "release_unavailable")
                message = "The update service is unavailable. Please try again later.";
            else if (code == "rate_limited")
                message = "Too many update attempts. Wait a minute and try again.";
            else if (code == "crypto_unavailable")
                message = "Windows could not verify the update signature.";
            else
                message = "The update failed. See update.log for details.";
            if (const auto* native = dynamic_cast<const UpdateError*>(&failure))
                message += " (" + std::string(code == "update_exit" ? "Exit " : "Windows ") +
                           std::to_string(native->native) + ")";
            else if (error && error->windowsCode)
                message += " (Windows " + std::to_string(error->windowsCode) + ")";
            return message;
        }

        void Validate(const fs::path& path, const Manifest& m) {
            const auto bytes = ReadFileBytes(path, 67108864);
            if (bytes.size() != m.size || service::Hash(bytes) != m.sha256)
                throw service::Error("invalid_update");
        }

        void RuntimeFiles(const fs::path& root) {
            const struct {
                WORD id;
                const wchar_t* name;
            } files[] = {{108, L"KKYUM.sys"}, {109, L"licenses/ImGui.txt"}, {110, L"licenses/Inter.txt"}};

            const auto instance = GetModuleHandleW(nullptr);
            for (const auto& file : files) {
                const auto resource = FindResourceW(instance, MAKEINTRESOURCEW(file.id), RT_RCDATA);
                const auto loaded = resource ? LoadResource(instance, resource) : nullptr;
                const DWORD size = resource ? SizeofResource(instance, resource) : 0;
                const auto* data = loaded ? static_cast<const char*>(LockResource(loaded)) : nullptr;
                if (!data || !size)
                    throw service::Error("invalid_update");
                const std::string_view bytes(data, static_cast<size_t>(size));
                const auto path = root / file.name;
                Directory(path.parent_path());
                bool valid = false;
                try {
                    valid = ReadFileBytes(path, 67108864) == bytes;
                } catch (const service::Error&) {}
                if (!valid)
                    WriteAtomic(path, bytes);
            }
        }

        Manifest Saved(const fs::path& file) {
            const auto bytes = ReadFileBytes(file, 16384);
            return Decode({200, {bytes.begin(), bytes.end()}}, publicKey);
        }

        struct Candidate {
            Manifest manifest;
            fs::path file;
            bool available{};
        };
    }

    struct Manager::Impl {
        std::string current;
        mutable std::mutex mutex;
        Status status;
        std::future<Candidate> job;
        std::atomic<bool> stop{};
        Candidate candidate;
        HANDLE child{}, ready{}, lockedFile{};
        ULONGLONG started{};

        explicit Impl(std::string version) : current(std::move(version)) {}

        ~Impl() {
            stop = true;
            if (job.valid())
                job.wait();
            if (child)
                CloseHandle(child);
            if (ready)
                CloseHandle(ready);
            if (lockedFile)
                CloseHandle(lockedFile);
        }

        void Set(State state, float progress, const char* message) {
            std::lock_guard lock(mutex);
            status = {state, progress, message};
        }

        Candidate Check() {
            const auto response = service::Request(L"GET", L"/v1/launcher/latest");
            const auto fields = service::Fields(response);
            Manifest m;
            bool available = fields.at("code") == "launcher";
            if (available)
                m = Decode(response, publicKey);
            else if (fields.at("code") != "current")
                throw service::Error("invalid_update");
            const auto root = Root();
            Directory(root);
            if (fs::exists(root / L"current.txt")) {
                try {
                    const auto saved = Saved(root / L"current.txt");
                    if (!available || Version(saved.version) > Version(m.version)) {
                        m = saved;
                        available = true;
                    }
                } catch (...) {}
            }
            if (!available || Version(m.version) < Version(current))
                return {};
            const auto dir = root / service::Wide(m.version) / service::Wide(m.sha256);
            const auto exe = dir / L"SHRIMP.exe";
            if (Version(m.version) == Version(current)) {
                std::wstring executable(32768, L'\0');
                const auto length =
                    GetModuleFileNameW(nullptr, executable.data(), static_cast<DWORD>(executable.size()));
                if (!length || length >= executable.size())
                    throw service::Error("update_storage");
                executable.resize(length);
                bool verified = false;
                try {
                    Validate(executable, m);
                    verified = true;
                } catch (const service::Error& error) {
                    if (error.code != "invalid_update")
                        throw;
                }
                if (verified) {
                    Directory(dir);
                    std::error_code error;
                    if (fs::equivalent(fs::path(executable), exe, error) && !error) {
                        RuntimeFiles(dir);
                        return {};
                    }
                    WriteAtomic(exe, ReadFileBytes(executable, 67108864));
                    Validate(exe, m);
                    return {m, exe, true};
                }
            }
            if (stop)
                throw service::Error("cancelled");
            Directory(dir);
            bool cached = false;
            try {
                Validate(exe, m);
                cached = true;
            } catch (...) {}
            if (!cached) {
                Set(State::Downloading, 0, "Downloading the latest version...");
                const auto data = service::Request(
                    L"GET",
                    L"/v1/launcher/" + service::Wide(m.version) + L"/exe",
                    {},
                    {},
                    {},
                    static_cast<size_t>(m.size),
                    {},
                    [&](size_t n) {
                        if (stop)
                            throw service::Error("cancelled");
                        Set(State::Downloading, float(n) / float(m.size), "Downloading the latest version...");
                    });
                if (data.status != 200 || data.bytes.size() != m.size ||
                    service::Hash({data.bytes.data(), data.bytes.size()}) != m.sha256)
                    throw service::Error("invalid_update");
                WriteAtomic(exe, {data.bytes.data(), data.bytes.size()});
            }
            Validate(exe, m);
            return {m, exe, true};
        }

        void Open() {
            lockedFile = CreateFileW(candidate.file.c_str(),
                                     GENERIC_READ,
                                     FILE_SHARE_READ,
                                     nullptr,
                                     OPEN_EXISTING,
                                     FILE_ATTRIBUTE_NORMAL,
                                     nullptr);
            if (lockedFile == INVALID_HANDLE_VALUE) {
                const DWORD error = GetLastError();
                lockedFile = nullptr;
                throw UpdateError("update_storage", error);
            }
            Validate(candidate.file, candidate.manifest);
            SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
            ready = CreateEventW(&sa, TRUE, FALSE, nullptr);
            Handle parent;
            if (!ready || !DuplicateHandle(GetCurrentProcess(),
                                           GetCurrentProcess(),
                                           GetCurrentProcess(),
                                           &parent.h,
                                           SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION,
                                           TRUE,
                                           0))
                throw UpdateError("update_start", GetLastError());
            HANDLE handles[] = {ready, parent.h};
            SIZE_T size{};
            InitializeProcThreadAttributeList(nullptr, 1, 0, &size);
            std::vector<unsigned char> storage(size);
            auto* attributes = reinterpret_cast<PPROC_THREAD_ATTRIBUTE_LIST>(storage.data());
            if (!InitializeProcThreadAttributeList(attributes, 1, 0, &size))
                throw UpdateError("update_start", GetLastError());

            struct Free {
                PPROC_THREAD_ATTRIBUTE_LIST p;

                ~Free() {
                    DeleteProcThreadAttributeList(p);
                }
            } free{attributes};

            if (!UpdateProcThreadAttribute(
                    attributes, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, handles, sizeof(handles), nullptr, nullptr))
                throw UpdateError("update_start", GetLastError());
            STARTUPINFOEXW si{};
            si.StartupInfo.cb = sizeof(si);
            si.lpAttributeList = attributes;
            PROCESS_INFORMATION pi{};
            auto command = L"\"" + candidate.file.wstring() + L"\" --update-handoff " +
                           std::to_wstring(reinterpret_cast<UINT_PTR>(ready)) + L" " +
                           std::to_wstring(reinterpret_cast<UINT_PTR>(parent.h));
            if (!CreateProcessW(candidate.file.c_str(),
                                command.data(),
                                nullptr,
                                nullptr,
                                TRUE,
                                EXTENDED_STARTUPINFO_PRESENT,
                                nullptr,
                                candidate.file.parent_path().c_str(),
                                &si.StartupInfo,
                                &pi))
                throw UpdateError("update_start", GetLastError());
            child = pi.hProcess;
            CloseHandle(pi.hThread);
            started = GetTickCount64();
            Set(State::Starting, 1, "Opening the updated launcher...");
        }
    };

    Manager::Manager(std::string version) : impl(std::make_unique<Impl>(std::move(version))) {}

    Manager::~Manager() = default;

    void Manager::Start() {
        if (impl->job.valid() || impl->child)
            return;
        impl->Set(State::Checking, 0, "Checking for updates...");
        impl->job = std::async(std::launch::async, [p = impl.get()] {
            return p->Check();
        });
    }

    Status Manager::Read() const {
        std::lock_guard lock(impl->mutex);
        return impl->status;
    }

    bool Manager::Poll() {
        try {
            if (impl->job.valid() && impl->job.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
                impl->candidate = impl->job.get();
                if (impl->candidate.available)
                    impl->Open();
                else
                    impl->Set(State::Current, 1, "You're up to date.");
            }
            if (impl->child) {
                const DWORD childState = WaitForSingleObject(impl->child, 0);
                if (childState == WAIT_FAILED)
                    throw UpdateError("update_start", GetLastError());
                if (childState == WAIT_OBJECT_0) {
                    DWORD code{};
                    if (!GetExitCodeProcess(impl->child, &code))
                        throw UpdateError("update_start", GetLastError());
                    throw UpdateError("update_exit", code);
                }
                const DWORD readyState = WaitForSingleObject(impl->ready, 0);
                if (readyState == WAIT_FAILED)
                    throw UpdateError("update_start", GetLastError());
                if (readyState == WAIT_OBJECT_0) {
                    WriteAtomic(Root() / L"current.txt", Encode(impl->candidate.manifest));
                    return true;
                }
                if (GetTickCount64() - impl->started > 30000)
                    throw service::Error("update_timeout");
            }
        } catch (const std::exception& error) {
            const auto message = FailureMessage(error);
            const auto* native = dynamic_cast<const UpdateError*>(&error);
            const auto state = Read().state;
            const auto* failure = dynamic_cast<const service::Error*>(&error);
            const bool starting = state == State::Starting ||
                                  (failure && (failure->code == "update_start" || failure->code == "update_exit" ||
                                               failure->code == "update_timeout"));
            const char* phase = starting ? "starting" : state == State::Downloading ? "downloading" : "checking";
            std::string detail = error.what();
            if (failure && failure->operation && *failure->operation)
                detail += " at " + std::string(failure->operation);
            Diagnostic(L"update.log",
                       impl->current.c_str(),
                       phase,
                       detail.c_str(),
                       native    ? native->native
                       : failure ? failure->windowsCode
                                 : 0);
            if (impl->child) {
                TerminateProcess(impl->child, ERROR_CANCELLED);
                WaitForSingleObject(impl->child, 2000);
                CloseHandle(impl->child);
                impl->child = nullptr;
            }
            if (impl->ready) {
                CloseHandle(impl->ready);
                impl->ready = nullptr;
            }
            if (impl->lockedFile) {
                CloseHandle(impl->lockedFile);
                impl->lockedFile = nullptr;
            }
            impl->Set(State::Failed, 0, message.c_str());
        }
        return false;
    }

    Handoff::Handoff() {
        int argc{};
        auto** argv = CommandLineToArgvW(GetCommandLineW(), &argc);
        if (!argv)
            throw service::Error("update_start");

        struct Free {
            wchar_t** p;

            ~Free() {
                LocalFree(p);
            }
        } free{argv};

        if (argc == 1)
            return;
        if (argc == 3 && std::wstring_view(argv[1]) == L"--elevation-parent") {
            const std::wstring text(argv[2]);
            if (text.empty() || text.size() > 10 || text.find_first_not_of(L"0123456789") != text.npos)
                throw service::Error("invalid_arguments");
            const auto id = std::stoull(text);
            if (!id || id > MAXDWORD || id == GetCurrentProcessId())
                throw service::Error("invalid_arguments");
            Handle previous(
                OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, static_cast<DWORD>(id)));
            if (!previous.h) {
                if (GetLastError() == ERROR_INVALID_PARAMETER)
                    return;
                throw service::Error("update_start");
            }
            if (WaitForSingleObject(previous.h, 0) == WAIT_OBJECT_0)
                return;
            std::wstring image(32768, L'\0');
            DWORD length = static_cast<DWORD>(image.size());
            if (!QueryFullProcessImageNameW(previous.h, 0, image.data(), &length)) {
                if (WaitForSingleObject(previous.h, 0) == WAIT_OBJECT_0)
                    return;
                throw service::Error("update_start");
            }
            image.resize(length);
            const auto executable = ExecutablePath().wstring();
            if (CompareStringOrdinal(image.c_str(), -1, executable.c_str(), -1, TRUE) != CSTR_EQUAL)
                throw service::Error("invalid_arguments");
            if (WaitForSingleObject(previous.h, 30000) != WAIT_OBJECT_0)
                throw service::Error("update_start");
            return;
        }
        if (argc != 4 || std::wstring_view(argv[1]) != L"--update-handoff")
            throw service::Error("invalid_arguments");
        const auto handle = [](const wchar_t* text) {
            const std::wstring s(text);
            if (s.empty() || s.size() > 20 || s.find_first_not_of(L"0123456789") != s.npos)
                throw service::Error("invalid_arguments");
            HANDLE h = reinterpret_cast<HANDLE>(std::stoull(s));
            DWORD flags{};
            if (!h || !GetHandleInformation(h, &flags) || !(flags & HANDLE_FLAG_INHERIT))
                throw service::Error("invalid_arguments");
            return h;
        };
        ready = handle(argv[2]);
        parent = handle(argv[3]);
        if (!GetProcessId(parent) || GetProcessId(parent) == GetCurrentProcessId())
            throw service::Error("invalid_arguments");
        SetHandleInformation(ready, HANDLE_FLAG_INHERIT, 0);
        SetHandleInformation(parent, HANDLE_FLAG_INHERIT, 0);
    }

    Handoff::~Handoff() {
        if (parent)
            CloseHandle(parent);
        if (ready)
            CloseHandle(ready);
    }

    void Handoff::WindowReady() {
        if (parent && (!SetEvent(ready) || WaitForSingleObject(parent, 60000) != WAIT_OBJECT_0))
            throw service::Error("update_start");
    }

    bool RequireAdministrator(HWND owner) {
        try {
            Handle token;
            TOKEN_ELEVATION elevation{};
            DWORD size{};
            if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &token.h) ||
                !GetTokenInformation(token.h, TokenElevation, &elevation, sizeof(elevation), &size))
                throw service::Error("permission_check");
            if (elevation.TokenIsElevated)
                return true;
            const auto executable = ExecutablePath();
            const auto directory = executable.parent_path();
            Handle locked(CreateFileW(executable.c_str(),
                                      GENERIC_READ,
                                      FILE_SHARE_READ,
                                      nullptr,
                                      OPEN_EXISTING,
                                      FILE_ATTRIBUTE_NORMAL,
                                      nullptr));
            if (locked.h == INVALID_HANDLE_VALUE)
                throw service::Error("permission_start");
            const auto parameters = L"--elevation-parent " + std::to_wstring(GetCurrentProcessId());
            SHELLEXECUTEINFOW launch{};
            launch.cbSize = sizeof(launch);
            launch.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC | SEE_MASK_FLAG_NO_UI;
            launch.hwnd = owner;
            launch.lpVerb = L"runas";
            launch.lpFile = executable.c_str();
            launch.lpParameters = parameters.c_str();
            launch.lpDirectory = directory.c_str();
            launch.nShow = SW_SHOWNORMAL;
            if (!ShellExecuteExW(&launch)) {
                const DWORD error = GetLastError();
                if (error == ERROR_CANCELLED)
                    return false;
                const auto message =
                    L"Windows could not start SHRIMP with administrator permission. Open SHRIMP.exe with Run as administrator.\nWindows error: " +
                    std::to_wstring(error);
                MessageBoxW(owner, message.c_str(), L"SHRIMP", MB_OK | MB_ICONERROR);
                return false;
            }
            if (launch.hProcess)
                CloseHandle(launch.hProcess);
            return false;
        } catch (const std::exception&) {
            MessageBoxW(owner,
                        L"Unable to check Windows administrator permission. Open SHRIMP.exe with Run as administrator.",
                        L"SHRIMP",
                        MB_OK | MB_ICONERROR);
            return false;
        }
    }

    void StartupDiagnostic(const char* version, const char* phase, const char* detail, DWORD windowsError) noexcept {
        Diagnostic(L"startup.log", version, phase, detail, windowsError);
    }
}
