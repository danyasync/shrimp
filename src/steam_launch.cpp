#include "steam_launch.h"
#include <memory>
#include <algorithm>

namespace {
    std::vector<DWORD> MatchingProcesses(const wchar_t* name) {
        DWORD ownSession{};
        if (!ProcessIdToSessionId(GetCurrentProcessId(), &ownSession))
            throw std::runtime_error("Cannot identify Windows session");
        Handle snapshot(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0));
        if (!snapshot)
            throw std::runtime_error("Cannot enumerate processes");
        PROCESSENTRY32W entry{sizeof(entry)};
        std::vector<DWORD> found;
        if (!Process32FirstW(snapshot, &entry))
            throw std::runtime_error("Cannot read process snapshot");
        do {
            if (_wcsicmp(entry.szExeFile, name))
                continue;
            DWORD processSession{};
            if (!ProcessIdToSessionId(entry.th32ProcessID, &processSession) || processSession != ownSession)
                continue;
            found.push_back(entry.th32ProcessID);
        } while (Process32NextW(snapshot, &entry));
        return found;
    }

    DWORD UniqueProcess(const wchar_t* name) {
        const auto found = MatchingProcesses(name);
        if (found.size() > 1)
            throw std::runtime_error("Multiple matching processes found. Close extra Steam / ROB RUN instances.");
        return found.empty() ? 0 : found.front();
    }

    fs::path SteamExecutable() {
        if (const DWORD pid = UniqueProcess(L"steam.exe")) {
            Handle process(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid));
            wchar_t path[32768]{};
            DWORD size = 32768;
            if (process && QueryFullProcessImageNameW(process, 0, path, &size))
                return path;
        }
        wchar_t path[32768]{};
        DWORD size = sizeof(path);
        if (RegGetValueW(
                HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamExe", RRF_RT_REG_SZ, nullptr, path, &size) ==
                ERROR_SUCCESS &&
            fs::is_regular_file(path))
            return path;
        size = sizeof(path);
        if (RegGetValueW(HKEY_LOCAL_MACHINE,
                         L"Software\\Valve\\Steam",
                         L"InstallPath",
                         RRF_RT_REG_SZ | RRF_SUBKEY_WOW6432KEY,
                         nullptr,
                         path,
                         &size) == ERROR_SUCCESS) {
            auto executable = fs::path(path) / L"steam.exe";
            if (fs::is_regular_file(executable))
                return executable;
        }
        throw std::runtime_error("Steam was not found. Open Steam once, then retry.");
    }

    void StartSteam(const fs::path& executable, const wchar_t* arguments) {
        std::wstring command = L"\"" + executable.wstring() + L"\" " + arguments;
        STARTUPINFOW startup{sizeof(startup)};
        startup.dwFlags = STARTF_USESHOWWINDOW;
        startup.wShowWindow = SW_SHOWNORMAL;
        PROCESS_INFORMATION process{};
        if (!CreateProcessW(executable.c_str(),
                            command.data(),
                            nullptr,
                            nullptr,
                            FALSE,
                            0,
                            nullptr,
                            executable.parent_path().c_str(),
                            &startup,
                            &process))
            throw std::runtime_error("Cannot start Steam: Win32 " + std::to_string(GetLastError()));
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }

    launch::Readiness RuntimeReadiness(DWORD pid) {
        auto modules = Modules(pid);
        const wchar_t* required[] = {L"GameAssembly.dll", L"UnityPlayer.dll"};
        for (const auto* name : required) {
            bool found = false;
            for (const auto& module : modules)
                if (!_wcsicmp(module.szModule, name)) {
                    found = true;
                    break;
                }
            if (!found)
                return {};
        }
        std::sort(modules.begin(), modules.end(), [](const auto& a, const auto& b) {
            return reinterpret_cast<std::uintptr_t>(a.modBaseAddr) < reinterpret_cast<std::uintptr_t>(b.modBaseAddr);
        });
        std::uint64_t signature = 14695981039346656037ull;
        for (const auto& module : modules) {
            signature ^= reinterpret_cast<std::uintptr_t>(module.modBaseAddr);
            signature *= 1099511628211ull;
            signature ^= module.modBaseSize;
            signature *= 1099511628211ull;
        }

        struct Window {
            DWORD pid;
            HWND handle{};
        } candidate{pid};

        EnumWindows(
            [](HWND window, LPARAM value) -> BOOL {
                auto& candidate = *reinterpret_cast<Window*>(value);
                DWORD owner{};
                GetWindowThreadProcessId(window, &owner);
                if (owner != candidate.pid || !IsWindowVisible(window) || IsIconic(window) ||
                    GetWindow(window, GW_OWNER) || (GetWindowLongPtrW(window, GWL_EXSTYLE) & WS_EX_TOOLWINDOW))
                    return TRUE;
                RECT rect{};
                if (!GetClientRect(window, &rect) || rect.right < 640 || rect.bottom < 360)
                    return TRUE;
                candidate.handle = window;
                return FALSE;
            },
            reinterpret_cast<LPARAM>(&candidate));
        if (!candidate.handle)
            return {};
        DWORD_PTR result{};
        const bool responsive =
            SendMessageTimeoutW(candidate.handle, WM_NULL, 0, 0, SMTO_ABORTIFHUNG | SMTO_BLOCK, 100, &result) != 0;
        return {reinterpret_cast<std::uintptr_t>(candidate.handle), signature, responsive};
    }

    void CloseGame() {
        const DWORD pid = UniqueProcess(L"ROB RUN.exe");
        if (!pid)
            return;
        Handle process(OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid));
        if (!process)
            throw std::runtime_error("Cannot access ROB RUN to confirm shutdown.");
        if (WaitForSingleObject(process, 0) == WAIT_OBJECT_0)
            return;

        struct Request {
            DWORD pid;
            bool sent{};
            DWORD error{};
        } request{pid};

        EnumWindows(
            [](HWND window, LPARAM value) -> BOOL {
                auto& request = *reinterpret_cast<Request*>(value);
                DWORD owner{};
                GetWindowThreadProcessId(window, &owner);
                if (owner != request.pid || !IsWindowVisible(window) || GetWindow(window, GW_OWNER) ||
                    (GetWindowLongPtrW(window, GWL_EXSTYLE) & WS_EX_TOOLWINDOW))
                    return TRUE;
                RECT rect{};
                GetClientRect(window, &rect);
                if (rect.right < 320 || rect.bottom < 200)
                    return TRUE;
                if (PostMessageW(window, WM_CLOSE, 0, 0))
                    request.sent = true;
                else
                    request.error = GetLastError();
                return TRUE;
            },
            reinterpret_cast<LPARAM>(&request));
        if (!request.sent && WaitForSingleObject(process, 0) != WAIT_OBJECT_0)
            throw std::runtime_error("Cannot request ROB RUN shutdown. Close the game and retry. Win32 " +
                                     std::to_string(request.error));
    }
}

void LaunchWithSteam(Operation& operation,
                     const std::function<void()>& validate,
                     const std::function<void()>& prepare,
                     const std::function<void(launch::Stage)>& progress,
                     const std::function<void(DWORD)>& detected,
                     const std::function<void(DWORD, HANDLE)>& attach,
                     const std::function<void(HANDLE)>& trackGame) {
    Handle launchMutex(CreateMutexW(nullptr, FALSE, L"Local\\RobrunXTLaunch"));
    if (!launchMutex)
        throw std::runtime_error("Cannot create launch lock");
    const DWORD lockResult = WaitForSingleObject(launchMutex, 0);
    if (lockResult != WAIT_OBJECT_0 && lockResult != WAIT_ABANDONED)
        throw std::runtime_error("Another launcher is preparing a session. Wait for it to finish.");

    struct Unlock {
        HANDLE mutex;

        ~Unlock() {
            ReleaseMutex(mutex);
        }
    } unlock{launchMutex};

    fs::path steam;
    std::unique_ptr<Handle> game;
    DWORD gamePid{};
    ULONGLONG launchAfter{};
    fs::path contentLog;
    std::uintmax_t logOffset{};
    launch::Actions actions;
    actions.validate = [&] {
        validate();
        operation.Check();
        steam = SteamExecutable();
    };
    actions.prepareGame = prepare;
    actions.gameRunning = [] {
        return UniqueProcess(L"ROB RUN.exe") != 0;
    };
    actions.shutdownGame = [&] {
        operation.Check();
        CloseGame();
    };
    actions.steamRunning = [] {
        return !MatchingProcesses(L"steam.exe").empty();
    };
    actions.shutdownSteam = [&] {
        operation.Check();
        StartSteam(steam, L"-shutdown");
    };
    actions.startSteamAndGame = [&] {
        operation.Check();
        if (UniqueProcess(L"ROB RUN.exe") || !MatchingProcesses(L"steam.exe").empty())
            throw std::runtime_error("Previous session is still open. New launch cancelled.");
        contentLog = steam.parent_path() / L"logs" / L"content_log.txt";
        std::error_code error;
        logOffset = fs::file_size(contentLog, error);
        if (error)
            logOffset = 0;
        DEVMODEW display{};
        display.dmSize = sizeof(display);
        if (!EnumDisplaySettingsW(nullptr, ENUM_CURRENT_SETTINGS, &display) || display.dmPelsWidth < 640 ||
            display.dmPelsHeight < 480)
            throw std::runtime_error("Cannot determine the primary display resolution.");
        const auto arguments =
            L"-applaunch 4262460 -force-d3d11 -force-gfx-direct -screen-fullscreen 0 -screen-width " +
            std::to_wstring(display.dmPelsWidth) + L" -screen-height " + std::to_wstring(display.dmPelsHeight);
        FILETIME now{};
        GetSystemTimeAsFileTime(&now);
        launchAfter = (static_cast<ULONGLONG>(now.dwHighDateTime) << 32) | now.dwLowDateTime;
        StartSteam(steam, arguments.c_str());
    };
    actions.findGame = [&] {
        std::error_code error;
        const auto size = fs::file_size(contentLog, error);
        if (!error && size != logOffset) {
            std::ifstream log(contentLog);
            if (log) {
                if (size < logOffset)
                    logOffset = 0;
                log.seekg(static_cast<std::streamoff>(logOffset));
                std::string line;
                while (std::getline(log, line))
                    if (line.find("Failed running app 4262460 (missing config section)") != std::string::npos)
                        throw std::runtime_error(
                            "Steam: ROB RUN launch metadata is unavailable (missing config section). Module not loaded. Check the game in your Steam library and refresh its metadata.");
                logOffset = size;
            }
        }
        const DWORD pid = UniqueProcess(L"ROB RUN.exe");
        if (!pid)
            return DWORD{};
        auto handle = std::make_unique<Handle>(OpenProcess(
            SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION | (trackGame ? PROCESS_TERMINATE : 0), FALSE, pid));
        if (!*handle)
            throw std::runtime_error("ROB RUN detected, but process access was denied.");
        if (WaitForSingleObject(*handle, 0) == WAIT_OBJECT_0)
            return DWORD{};
        if (!launchAfter || ProcessCreated(*handle) <= launchAfter)
            throw std::runtime_error("ROB RUN belongs to the previous session. Attachment rejected.");
        gamePid = pid;
        game = std::move(handle);
        if (trackGame)
            trackGame(*game);
        return pid;
    };
    const auto ensureAlive = [&] {
        if (!game || WaitForSingleObject(*game, 0) != WAIT_TIMEOUT)
            throw std::runtime_error("ROB RUN exited before module attachment. Check Steam / game messages.");
        if (UniqueProcess(L"ROB RUN.exe") != gamePid)
            throw std::runtime_error("ROB RUN process changed while waiting. Restart the launch sequence.");
    };
    actions.clientDetected = detected;
    actions.clientReady = [&](std::uint32_t pid) {
        ensureAlive();
        for (const auto& module : Modules(pid))
            if (!_wcsicmp(module.szModule, L"GameAssembly.dll"))
                return true;
        return false;
    };
    actions.attach = [&](std::uint32_t pid) {
        ensureAlive();
        operation.Check();
        attach(pid, *game);
    };
    actions.runtimeReady = [&](std::uint32_t pid) {
        ensureAlive();
        return RuntimeReadiness(pid);
    };
    actions.progress = progress;
    actions.cancelled = [&] {
        return operation.Cancelled();
    };
    actions.now = [] {
        return GetTickCount64();
    };
    actions.pause = [&](unsigned ms) {
        operation.Pause(ms);
    };
    launch::Run(actions);
}
