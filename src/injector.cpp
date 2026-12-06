#include "shared.h"
#include "platform.h"
#include "layout.generated.h"
#include "release.generated.h"
#include "build_version.h"
#include "steam_launch.h"
#include "launcher_ui.h"
#include "licensing.h"
#include "game_compatibility.h"
#include "service_http.h"
#include "manual_map.h"
#include "proxy_payload.h"
#include "eac_driver.h"
#include <winhttp.h>
#include <commctrl.h>
#include <shellapi.h>
#include <shlobj.h>
#include <thread>
#include <memory>
#include <sstream>
#include <future>
#include <fstream>

namespace {
    HWND mainWindow;
    std::unique_ptr<launcher::Interface> ui;
    std::unique_ptr<game_compat::Monitor> compatibility;
    std::wstring statusText = L"Ready.";
    constexpr UINT kResultMessage = WM_APP + 1;
    constexpr UINT kProgressMessage = WM_APP + 2;
    constexpr UINT_PTR kStatusTimer = 1;
    constexpr UINT_PTR kAutoCloseTimer = 2;
    constexpr UINT kAutoCloseDelayMs = 3000;

    enum : int {
        IdDownload = 101,
        IdStart = 102
    };

    bool busy = false;
    bool closeWhenIdle = false;
    bool autoClosePending = false;
    bool renderFailed = false;
    launcher::HwidResetReply hwidResetReply;
    launcher::LicenseReply licenseReply;
    licensing::Session licenseSession;

    struct LicenseJob {
        licensing::Session session;
        std::string error;
        bool reset{};
    };

    std::future<LicenseJob> licenseJob;
    std::unique_ptr<updates::Manager> updater;
    bool restoreStarted = false;
    ULONGLONG nextUpdateCheck{};
    std::mutex expiryMutex;
    std::unique_ptr<Handle> launchedGame;
    std::unique_ptr<licensing::Deadline> subscriptionDeadline;

    void TrackGame(HANDLE game) {
        HANDLE duplicate{};
        if (!DuplicateHandle(
                GetCurrentProcess(), game, GetCurrentProcess(), &duplicate, 0, FALSE, DUPLICATE_SAME_ACCESS))
            throw std::runtime_error("Cannot track the launched game session");
        std::lock_guard lock(expiryMutex);
        launchedGame = std::make_unique<Handle>(duplicate);
    }

    std::shared_ptr<Operation> operation;

    struct Session {
        Handle mapping;
        SharedState* state{};
        DWORD pid{};
        DWORD statusQueryError{};
        bool stopOnClose{true};

        explicit Session(DWORD process) : pid(process) {
            wchar_t name[80]{};
            MappingName(pid, name);
            mapping.value =
                CreateFileMappingW(INVALID_HANDLE_VALUE, nullptr, PAGE_READWRITE, 0, sizeof(SharedState), name);
            if (!mapping)
                throw std::runtime_error("CreateFileMapping");
            if (GetLastError() == ERROR_ALREADY_EXISTS)
                throw std::runtime_error("Another controller is attached to this process");
            state = static_cast<SharedState*>(MapViewOfFile(mapping, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(SharedState)));
            if (!state)
                throw std::runtime_error("MapViewOfFile");
            *state = {};
            state->protocol = kProtocol;
            state->enabled = 1;
        }

        void ReleaseReadyModule() {
            if (state && ReadAtomic(&state->status) == Running && !ReadAtomic(&state->stop)) {
                InterlockedExchange(&state->controllerDetached, 1);
                stopOnClose = false;
            }
        }

        ~Session() {
            if (state) {
                if (stopOnClose)
                    InterlockedExchange(&state->stop, 1);
                UnmapViewOfFile(state);
            }
        }
    };

    std::unique_ptr<Session> session;
    std::shared_ptr<const std::vector<std::uint8_t>> downloadedModule;

    struct Result {
        bool okay{}, licenseRejected{};
        std::wstring text;
        std::unique_ptr<Session> connected;
        std::shared_ptr<const std::vector<std::uint8_t>> downloaded;
    };

    void Progress(HWND window, const std::wstring& text) {
        auto message = std::make_unique<std::wstring>(text);
        if (PostMessageW(window, kProgressMessage, 0, reinterpret_cast<LPARAM>(message.get())))
            message.release();
    }

    const wchar_t* StageText(launch::Stage stage) {
        switch (stage) {
            case launch::Stage::Validate:
                return L"Checking license, release integrity and Steam installation...";
            case launch::Stage::StopGame:
                return L"Requesting ROB RUN shutdown; waiting for the previous session to exit...";
            case launch::Stage::StopSteam:
                return L"Requesting Steam shutdown; waiting for the client to exit...";
            case launch::Stage::WaitGame:
                return L"Starting Steam / App 4262460. Complete Steam sign-in if prompted.";
            case launch::Stage::WaitClient:
                return L"Game detected. Waiting for GameAssembly.dll initialization...";
            case launch::Stage::WaitReady:
                return L"Waiting for a responsive window and a stable runtime module set...";
            case launch::Stage::Attach:
                return L"Runtime ready. Verifying GameAssembly.dll compatibility...";
        }
        return L"Preparing session...";
    }

    const char* EnglishStage(InitStage stage) {
        switch (stage) {
            case InitStage::Layout:
                return "Validating game layout";
            case InitStage::Window:
                return "Locating game window";
            case InitStage::Settings:
                return "Loading saved settings";
            case InitStage::Materials:
                return "Waiting for material interfaces";
            case InitStage::Glow:
                return "Initializing visual rendering";
            case InitStage::Aim:
                return "Initializing input processing";
            case InitStage::Renderer:
                return "Creating overlay and menu surfaces";
            case InitStage::Complete:
                return "Module initialization complete";
            default:
                return "Starting module initialization";
        }
    }

    void CheckCancelled(const Operation* current) {
        if (current)
            current->Check();
    }

    std::wstring Wide(const std::string& text) {
        const int count = MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0);
        std::wstring value(count, L'\0');
        MultiByteToWideChar(CP_UTF8, 0, text.data(), static_cast<int>(text.size()), value.data(), count);
        return value;
    }

    std::wstring TracePath() noexcept {
        try {
            PWSTR localAppData{};
            const HRESULT status = SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_CREATE, nullptr, &localAppData);
            const std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> storage(localAppData, &CoTaskMemFree);
            if (FAILED(status) || !localAppData)
                return {};

            const auto directory = fs::path(localAppData) / L"ROBRUN_XT" / L"logs";
            std::error_code error;
            fs::create_directories(directory, error);
            if (error)
                return {};

            return (directory / L"attach.log").wstring();
        } catch (...) {
            return {};
        }
    }

    void Log(const std::wstring& message, bool error = false) {
        if (ui)
            ui->Log(message, error);
        wchar_t base[32768]{};
        const DWORD length = GetEnvironmentVariableW(L"LOCALAPPDATA", base, 32767);
        if (!length || length >= 32767)
            return;
        std::wofstream file(std::wstring(base) + L"\\ROBRUN_XT\\launcher.log", std::ios::app);
        if (file)
            file << (error ? L"[error] " : L"[info] ") << message << L'\n';
    }

    void CheckModule(const std::vector<std::uint8_t>& module) {
        if (module.size() != release::size ||
            Wide(service::Hash(std::string_view(reinterpret_cast<const char*>(module.data()), module.size()))) !=
                release::sha256)
            throw std::runtime_error("Module size or SHA-256 does not match this launcher release");
    }

    std::shared_ptr<const std::vector<std::uint8_t>> LocalRelease() {
        const auto path = ExecutableDir() / L"RobrunOverlay.dll";
        if (!fs::is_regular_file(path))
            return {};
        std::ifstream file(path, std::ios::binary);
        if (!file)
            throw std::runtime_error("Cannot read the local overlay module");
        std::vector<std::uint8_t> bytes(static_cast<size_t>(fs::file_size(path)));
        file.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        if (!file)
            throw std::runtime_error("Cannot read the local overlay module");
        CheckModule(bytes);
        return std::make_shared<const std::vector<std::uint8_t>>(std::move(bytes));
    }

    std::unique_ptr<Session> Inject(DWORD pid,
                                    HANDLE freshGame,
                                    const std::vector<std::uint8_t>& bytes,
                                    const licensing::Session& license,
                                    const Operation* current = nullptr) {
        {
            std::ofstream trace(TracePath(), std::ios::app);
            trace << "inject start\n";
        }
        CheckCancelled(current);
        Progress(mainWindow, L"Inject: verifying module bytes...");
        CheckModule(bytes);
        Progress(mainWindow, L"Inject: enumerating modules...");
        auto modules = Modules(pid);
        if (modules.empty())
            throw std::runtime_error("Cannot enumerate target modules");
        Progress(mainWindow, L"Modules enumerated. Verifying compatibility...");
        bool compatible = false;
        for (const auto& module : modules) {
            if (!_wcsicmp(module.szModule, L"RobrunOverlay.dll"))
                throw std::runtime_error("DLL is already loaded; wait for unload or use its existing controller");
            if (!_wcsicmp(module.szModule, L"GameAssembly.dll"))
                compatible = true;
        }
        if (!compatible)
            throw std::runtime_error("Unsupported GameAssembly.dll. This release supports ROB RUN " +
                                     std::to_string(layout::steam_build) +
                                     ". A game update requires a matching launcher release.");
        Progress(mainWindow,
                 L"GameAssembly.dll SHA-256 matches supported build " + std::to_wstring(layout::steam_build) + L".");
        CheckCancelled(current);
        Handle process(OpenProcess(PROCESS_QUERY_INFORMATION | SYNCHRONIZE, FALSE, pid));
        if (!process)
            throw std::runtime_error("OpenProcess failed: " + std::to_string(GetLastError()));
        if (!freshGame || WaitForSingleObject(freshGame, 0) != WAIT_TIMEOUT || GetProcessId(freshGame) != pid ||
            ProcessCreated(process) != ProcessCreated(freshGame))
            throw std::runtime_error("Game process changed. Attachment cancelled; restart the launch sequence.");
        USHORT processMachine{}, nativeMachine{};
        if (!IsWow64Process2(process, &processMachine, &nativeMachine) ||
            processMachine != IMAGE_FILE_MACHINE_UNKNOWN || nativeMachine != IMAGE_FILE_MACHINE_AMD64)
            throw std::runtime_error("Target must be native x64");
        Progress(mainWindow, L"Opening the memory driver...");
        std::string driverError;
        if (!eac_driver::Ensure(driverError))
            throw std::runtime_error("EAC memory driver: " + driverError);
        auto connection = std::make_unique<Session>(pid);
        strcpy_s(connection->state->licenseToken, license.token.c_str());
        Progress(mainWindow, L"Memory driver ready. Injecting the module...");
        CheckCancelled(current);
        if (!eac_driver::InjectOverlay(
                pid, (proxy_payload::PayloadDirectory() / L"RobrunOverlay.dll").wstring(), driverError))
            throw std::runtime_error("Module injection failed: " + driverError);
        Progress(mainWindow, L"Module injected. Waiting for initialization handshake...");
        CheckCancelled(current);
        auto reportedStage = InitStage::None;
        const auto initializationDeadline = GetTickCount64() + kInitializationTimeoutMs + 10000;
        while (GetTickCount64() < initializationDeadline) {
            CheckCancelled(current);
            InterlockedIncrement(&connection->state->heartbeat);
            const LONG status = ReadAtomic(&connection->state->status);
            if (status == Running)
                return connection;
            const auto stage = static_cast<InitStage>(ReadAtomic(&connection->state->initStage));
            if (stage != reportedStage) {
                reportedStage = stage;
                Progress(mainWindow, Wide(EnglishStage(stage)));
            }
            if (status == Unsupported)
                throw std::runtime_error("GameAssembly.dll code does not match the supported game build.");
            if (status == Failed) {
                const auto detail = connection->state->initError;
                throw std::runtime_error(
                    std::string("Module initialization failed. Stage: ") + EnglishStage(stage) + "." +
                    (detail[0] ? std::string(" ") +
                                     std::string(detail, strnlen_s(detail, sizeof(connection->state->initError)))
                               : ""));
            }
            if (status == Stopped)
                throw std::runtime_error(std::string("Module initialization stopped. Stage: ") + EnglishStage(stage) +
                                         ".");
            if (WaitForSingleObject(process, 50) == WAIT_OBJECT_0) {
                DWORD code{};
                char detail[64]{};
                if (GetExitCodeProcess(process, &code))
                    sprintf_s(detail, " Exit code: 0x%08lX.", code);
                const auto* step = connection->state->initError;
                throw std::runtime_error(
                    std::string("Target exited during initialization. Stage: ") + EnglishStage(stage) + "." + detail +
                    (step[0] ? std::string(" Last operation: ") +
                                   std::string(step, strnlen_s(step, sizeof(connection->state->initError))) + "."
                             : ""));
            }
        }
        throw std::runtime_error(std::string("Module initialization timed out. Stage: ") +
                                 EnglishStage(static_cast<InitStage>(ReadAtomic(&connection->state->initStage))) + ".");
    }

    std::vector<std::uint8_t> DownloadRelease(const licensing::Session& license, const Operation* current = nullptr) {
        CheckCancelled(current);
        const std::wstring path = L"/v1/releases/" + service::Wide(creep_build::version);
        const auto fields =
            service::Fields(service::Request(L"GET", path + L"/manifest", license.token, licensing::Device()));
        if (fields.at("code") != "release" || fields.at("version") != creep_build::version ||
            Wide(fields.at("sha256")) != release::sha256 || service::Number(fields, "size") != release::size ||
            service::Number(fields, "game_build") != layout::steam_build)
            throw std::runtime_error(
                "Release manifest does not match this launcher. Download the current SHRIMP launcher.");
        CheckCancelled(current);
        auto response = service::Request(L"GET",
                                         path + L"/module",
                                         license.token,
                                         licensing::Device(),
                                         {},
                                         static_cast<size_t>(release::size),
                                         {},
                                         [&](size_t) {
                                             CheckCancelled(current);
                                         });
        if (response.status != 200) {
            service::Fields(response);
            throw std::runtime_error("Release download failed");
        }
        if (response.bytes.size() != release::size)
            throw std::runtime_error("Incomplete release download");
        std::vector<std::uint8_t> bytes(response.bytes.size());
        std::memcpy(bytes.data(), response.bytes.data(), bytes.size());
        CheckModule(bytes);
        CheckCancelled(current);
        return bytes;
    }

    void CancelAutoClose() {
        KillTimer(mainWindow, kAutoCloseTimer);
        autoClosePending = false;
    }

    void ScheduleAutoClose() {
        if (autoClosePending)
            return;
        if (SetTimer(mainWindow, kAutoCloseTimer, kAutoCloseDelayMs, nullptr)) {
            autoClosePending = true;
            statusText = L"Ready. Launcher closes in 3 seconds.";
            Log(L"Session initialized. Launcher closing...");
        } else
            Log(L"Session ready. Close this launcher to detach the controller.");
    }

    void UpdateStatus() {
        if (!session)
            return;
        InterlockedIncrement(&session->state->heartbeat);
        const LONG state = ReadAtomic(&session->state->status);
        Handle target(OpenProcess(SYNCHRONIZE, FALSE, session->pid));
        const DWORD queryError = target ? ERROR_SUCCESS : GetLastError();
        const bool exited =
            target ? WaitForSingleObject(target, 0) == WAIT_OBJECT_0 : queryError == ERROR_INVALID_PARAMETER;
        if (exited) {
            DWORD exitCode{};
            bool known = false;
            {
                std::lock_guard lock(expiryMutex);
                if (launchedGame)
                    known = GetExitCodeProcess(*launchedGame, &exitCode) != FALSE;
            }
            if (!known) {
                Handle query(OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, session->pid));
                if (query)
                    known = GetExitCodeProcess(query, &exitCode) != FALSE;
            }
            wchar_t code[24]{};
            if (known)
                swprintf_s(code, L"0x%08lX", exitCode);
            const auto last = Wide(std::string(
                session->state->initError, strnlen_s(session->state->initError, sizeof(session->state->initError))));
            CancelAutoClose();
            Log(L"Game process exited. Exit code: " + std::wstring(known ? code : L"unavailable") +
                    L"; overlay updates: " + std::to_wstring(ReadAtomic(&session->state->frames)) +
                    (last.empty() ? L"" : L"; last operation: " + last),
                !known || exitCode != 0);
            session.reset();
            statusText = L"Game process exited. Ready to start again.";
        } else if (state == Stopped) {
            CancelAutoClose();
            Log(L"Module stopped; game process has not exited.");
            session.reset();
            statusText = L"Session ended. Ready to start again.";
        } else if (state == Failed || state == Unsupported) {
            CancelAutoClose();
            Log(L"Module stopped with an error. Automatic close cancelled.", true);
            session.reset();
            statusText = L"Session failed. Review the log above.";
        } else {
            if (!target && queryError != session->statusQueryError)
                Log(L"Process status query unavailable (Win32 " + std::to_wstring(queryError) +
                    L"); retaining the active session.");
            session->statusQueryError = queryError;
            if (!autoClosePending)
                statusText = L"Connected to PID " + std::to_wstring(session->pid) + L". Session active.";
        }
    }

    void StartOperation(HWND window, int id) {
        if (busy || session || autoClosePending || licenseJob.valid() ||
            licenseReply.state != launcher::LicenseState::Valid || !updater ||
            updater->Read().state != updates::State::Current)
            return;
        operation = std::make_shared<Operation>();
        busy = true;
        statusText = id == IdDownload ? L"Downloading and verifying release..." : L"Preparing Steam session...";
        Log(statusText);
        std::thread([window,
                     id,
                     license = licenseSession,
                     current = operation,
                     module = std::move(downloadedModule)]() mutable {
            auto result = std::make_unique<Result>();
            try {
                license = licensing::Refresh(license);
                if (id == IdDownload) {
                    result->downloaded =
                        std::make_shared<const std::vector<std::uint8_t>>(DownloadRelease(license, current.get()));
                    result->text = L"Release downloaded and verified. Ready for this launcher session.";
                } else {
                    const auto validate = [&] {
                        const auto report =
                            game_compat::Inspector{}.Inspect(game_compat::SteamRoot(), game_compat::SupportedProfile());
                        current->Check();
                        if (report.state != game_compat::State::Active)
                            throw std::runtime_error(report.detail);
                        Progress(window, Wide(report.detail));
                        current->Check();
                        if (!module)
                            module = LocalRelease();
                        if (!module) {
                            Progress(window, L"Downloading the matching release...");
                            module = std::make_shared<const std::vector<std::uint8_t>>(
                                DownloadRelease(license, current.get()));
                        }
                        CheckModule(*module);
                        current->Check();
                        Progress(window, L"Release size and SHA-256 verified.");
                    };
                    const auto prepare = [&] {
                        proxy_payload::Prepare(*module);
                        current->Check();
                        Progress(window, L"Injection proxy prepared; the original game file is restored for EAC.");
                    };
                    const std::function<void(DWORD)> detected;
                    const auto attach = [&](DWORD target, HANDLE freshGame) {
                        {
                            std::ofstream trace(TracePath(), std::ios::app);
                            trace << "attach begin\n";
                        }
                        license = licensing::Refresh(license);
                        {
                            std::ofstream trace(TracePath(), std::ios::app);
                            trace << "refresh done\n";
                        }
                        result->connected = Inject(target, freshGame, *module, license, current.get());
                        module.reset();
                        {
                            std::ofstream trace(TracePath(), std::ios::app);
                            trace << "inject done\n";
                        }
                    };
                    LaunchWithSteam(
                        *current,
                        validate,
                        prepare,
                        [&](launch::Stage stage) {
                            {
                                std::ofstream trace(TracePath(), std::ios::app);
                                trace << "stage " << static_cast<int>(stage) << "\n";
                            }
                            Progress(window, StageText(stage));
                        },
                        detected,
                        attach,
                        TrackGame);
                    current->Check();
                    result->text = L"Module ready. Initialization handshake accepted.";
                }
                result->okay = true;
            } catch (const launch::Cancelled&) {
                result->connected.reset();
                result->text = L"Operation cancelled.";
            } catch (const service::Error& e) {
                result->connected.reset();
                result->licenseRejected = licensing::Rejected(e.code);
                result->text = Wide(licensing::Message(e.code));
            } catch (const std::exception& e) {
                result->connected.reset();
                result->text = L"Error: " + Wide(e.what());
            }
            if (PostMessageW(window, kResultMessage, 0, reinterpret_cast<LPARAM>(result.get())))
                result.release();
        }).detach();
    }

    void BeginLicense(std::string key = {}, bool reset = false, bool restore = false) {
        if (licenseJob.valid() || busy || session)
            return;
        if (!reset) {
            licenseReply.state = launcher::LicenseState::Checking;
            licenseReply.message.clear();
            ++licenseReply.revision;
        }
        licenseJob =
            std::async(std::launch::async, [key = std::move(key), reset, restore, s = licenseSession]() mutable {
                struct Wipe {
                    std::string& s;
                    ~Wipe() {
                        SecureZeroMemory(s.data(), s.size());
                    }
                } wipe{key};
                LicenseJob result;
                result.reset = reset;
                try {
                    if (reset)
                        licensing::Reset(s);
                    else if (restore)
                        result.session = licensing::Restore();
                    else {
                        result.session = licensing::Verify(key);
                        licensing::SaveKey(key);
                    }
                } catch (const service::Error& e) {
                    result.error = e.code;
                } catch (...) {
                    result.error = "service_unavailable";
                }
                return result;
            });
    }

    void PollLicense() {
        if (!licenseJob.valid() || licenseJob.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
            return;
        const auto result = licenseJob.get();
        if (result.reset) {
            ++hwidResetReply.revision;
            hwidResetReply.success = result.error.empty();
            hwidResetReply.error = result.error.empty() ? "" : licensing::Message(result.error);
            if (!result.error.empty())
                return;
        }
        ++licenseReply.revision;
        licenseSession = result.session;
        licenseReply.state = !result.error.empty()
                                 ? (licensing::Rejected(result.error) ? launcher::LicenseState::Invalid
                                                                      : launcher::LicenseState::Unavailable)
                             : licenseSession.token.empty() ? launcher::LicenseState::NotActivated
                                                            : launcher::LicenseState::Valid;
        licenseReply.message = result.error.empty() ? "" : licensing::Message(result.error);
        if (licenseReply.state == launcher::LicenseState::Valid) {
            if (!subscriptionDeadline)
                subscriptionDeadline = std::make_unique<licensing::Deadline>([] {
                    {
                        std::lock_guard lock(expiryMutex);
                        if (launchedGame && WaitForSingleObject(*launchedGame, 0) == WAIT_TIMEOUT)
                            TerminateProcess(*launchedGame, ERROR_ACCOUNT_EXPIRED);
                    }
                    TerminateProcess(GetCurrentProcess(), ERROR_ACCOUNT_EXPIRED);
                });
            subscriptionDeadline->Set(licenseSession.subscriptionUntilTicks);
        } else if (result.reset && result.error.empty())
            subscriptionDeadline.reset();
        if (licensing::Rejected(result.error)) {
            try {
                licensing::ForgetKey();
            } catch (...) {}
        }
    }

    void Act(HWND window, launcher::Action action) {
        switch (action) {
            case launcher::Action::Start:
                StartOperation(window, IdStart);
                break;
            case launcher::Action::Download:
                StartOperation(window, IdDownload);
                break;
            case launcher::Action::Cancel:
                if (busy && operation) {
                    operation->Cancel();
                    statusText = L"Cancelling after the current system operation...";
                    Log(L"Cancellation requested. Completed process restarts cannot be undone.");
                }
                break;
            case launcher::Action::Unload:
                if (session) {
                    CancelAutoClose();
                    InterlockedExchange(&session->state->stop, 1);
                    Log(L"Module unload requested.");
                    statusText = L"Waiting for module shutdown...";
                }
                break;
            case launcher::Action::ToggleVisuals:
                if (session && !autoClosePending)
                    InterlockedExchange(&session->state->enabled, !ReadAtomic(&session->state->enabled));
                break;
            case launcher::Action::Reports: {
                const auto reports = ExecutableDir().parent_path().parent_path() / L"analysis";
                std::error_code error;
                if (fs::is_directory(reports, error))
                    ShellExecuteW(window, L"open", reports.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
                else
                    Log(L"Reports are available in the full project's analysis directory.");
                break;
            }
            case launcher::Action::Close:
                PostMessageW(window, WM_CLOSE, 0, 0);
                break;
            case launcher::Action::Minimize:
                ShowWindow(window, SW_MINIMIZE);
                break;
            case launcher::Action::ResetHwid:
                BeginLicense({}, true);
                break;
            case launcher::Action::CheckLicense:
                BeginLicense(ui->TakeLicenseKey());
                break;
            case launcher::Action::RetryUpdate:
                if (updater)
                    updater->Start();
                break;
            default:
                break;
        }
    }

    bool PollUpdates(HWND window) {
        if (!updater || busy || session || licenseJob.valid())
            return false;
        if (updater->Poll()) {
            PostMessageW(window, WM_CLOSE, 0, 0);
            return true;
        }
        const auto state = updater->Read().state;
        if (state != updates::State::Current && state != updates::State::Failed) {
            nextUpdateCheck = 0;
            return false;
        }
        const bool waiting = compatibility && compatibility->Read().state == game_compat::State::Updating;
        if (!waiting && state != updates::State::Failed) {
            nextUpdateCheck = 0;
            return false;
        }
        const auto now = GetTickCount64();
        if (!nextUpdateCheck)
            nextUpdateCheck = now + 60000;
        if (now >= nextUpdateCheck) {
            nextUpdateCheck = now + 60000;
            updater->Start();
        }
        return false;
    }

    void RenderFrame(HWND window) {
        if (!ui || renderFailed)
            return;
        if (PollUpdates(window))
            return;
        if (updater && !restoreStarted && updater->Read().state == updates::State::Current) {
            restoreStarted = true;
            BeginLicense({}, false, true);
        }
        PollLicense();
        launcher::View view;
        view.busy = busy;
        view.connected = !!session;
        view.enabled = session && ReadAtomic(&session->state->enabled);
        view.cancelling = operation && operation->Cancelled();
        view.autoClose = autoClosePending;
        view.status = statusText;
        view.hwidReset = hwidResetReply;
        view.license = licenseReply;
        if (updater)
            view.update = updater->Read();
        if (licenseReply.state == launcher::LicenseState::Valid) {
            const auto remaining = licenseSession.validUntilTicks > GetTickCount64()
                                       ? licenseSession.validUntilTicks - GetTickCount64()
                                       : 0;
            const ULONGLONG value = (licenseSession.expires + 11644473600ULL) * 10000000ULL;
            FILETIME utc{DWORD(value), DWORD(value >> 32)}, local{};
            SYSTEMTIME date{};
            if (FileTimeToLocalFileTime(&utc, &local) && FileTimeToSystemTime(&local, &date)) {
                wchar_t text[64]{};
                swprintf_s(text, L"Expire date: %02u.%02u.%04u", date.wDay, date.wMonth, date.wYear);
                view.subscriptionRemaining = text;
            }
            if (!remaining && !busy && !session && !licenseJob.valid())
                BeginLicense({}, false, true);
        }
        if (compatibility)
            view.compatibility = compatibility->Read();
        try {
            Act(window, ui->Render(view));
        } catch (const std::exception& e) {
            renderFailed = true;
            Log(L"Display error: " + Wide(e.what()), true);
            MessageBoxW(window, Wide(e.what()).c_str(), L"SHRIMP display error", MB_OK | MB_ICONERROR);
            PostMessageW(window, WM_CLOSE, 0, 0);
        }
    }

    LRESULT CALLBACK WindowProc(HWND window, UINT message, WPARAM wp, LPARAM lp) {
        if (ui) {
            if (message == WM_KEYDOWN && ui->Key(wp, (lp & (1LL << 30)) != 0))
                return 0;
            if (ui->Message(window, message, wp, lp))
                return 1;
        }
        switch (message) {
            case WM_CREATE: {
                mainWindow = window;
                compatibility = std::make_unique<game_compat::Monitor>();
                ui = std::make_unique<launcher::Interface>();
                std::string error;
                updates::StartupDiagnostic(creep_build::version, "initializing_interface");
                if (!ui->Initialize(window, GetModuleHandleW(nullptr), error)) {
                    renderFailed = true;
                    updates::StartupDiagnostic(creep_build::version, "interface_failed", error.c_str());
                    MessageBoxW(
                        window, Wide(error).c_str(), L"SHRIMP launcher initialization failed", MB_OK | MB_ICONERROR);
                    ui.reset();
                    return -1;
                }
                SetTimer(window, kStatusTimer, 500, nullptr);
                return 0;
            }
            case WM_ERASEBKGND:
                return 1;
            case WM_NCHITTEST: {
                if (ui && ui->IsModalOpen())
                    return HTCLIENT;
                POINT point{static_cast<short>(LOWORD(lp)), static_cast<short>(HIWORD(lp))};
                ScreenToClient(window, &point);
                return ui ? ui->HitTest(point) : HTCLIENT;
            }
            case WM_PAINT: {
                PAINTSTRUCT paint{};
                BeginPaint(window, &paint);
                EndPaint(window, &paint);
                return 0;
            }
            case WM_TIMER:
                if (wp == kStatusTimer) {
                    UpdateStatus();
                    PollUpdates(window);
                } else if (wp == kAutoCloseTimer && autoClosePending) {
                    KillTimer(window, kAutoCloseTimer);
                    if (session && ReadAtomic(&session->state->status) == Running && !ReadAtomic(&session->state->stop))
                        PostMessageW(window, WM_CLOSE, 0, 0);
                    else {
                        CancelAutoClose();
                        UpdateStatus();
                    }
                }
                return 0;
            case WM_DPICHANGED: {
                const auto* rect = reinterpret_cast<RECT*>(lp);
                SetWindowPos(window,
                             nullptr,
                             rect->left,
                             rect->top,
                             rect->right - rect->left,
                             rect->bottom - rect->top,
                             SWP_NOZORDER | SWP_NOACTIVATE);
                const auto instance = GetModuleHandleW(nullptr);
                const UINT dpi = LOWORD(wp);
                for (const auto icon : {ICON_BIG, ICON_SMALL}) {
                    const int metric = icon == ICON_BIG ? SM_CXICON : SM_CXSMICON;
                    const int size = GetSystemMetricsForDpi(metric, dpi);
                    SendMessageW(window,
                                 WM_SETICON,
                                 icon,
                                 reinterpret_cast<LPARAM>(
                                     LoadImageW(instance, MAKEINTRESOURCEW(1), IMAGE_ICON, size, size, LR_SHARED)));
                }
                return 0;
            }
            case kProgressMessage: {
                std::unique_ptr<std::wstring> text(reinterpret_cast<std::wstring*>(lp));
                if (busy && operation && !operation->Cancelled()) {
                    statusText = *text;
                    Log(*text);
                }
                return 0;
            }
            case kResultMessage: {
                std::unique_ptr<Result> result(reinterpret_cast<Result*>(lp));
                busy = false;
                if (operation && operation->Cancelled()) {
                    result->connected.reset();
                    result->text = L"Operation cancelled.";
                    result->okay = false;
                }
                operation.reset();
                statusText = result->text;
                Log(result->text, !result->okay && result->text != L"Operation cancelled.");
                if (result->okay && result->downloaded)
                    downloadedModule = std::move(result->downloaded);
                if (result->licenseRejected) {
                    licenseSession = {};
                    licenseReply.state = launcher::LicenseState::Invalid;
                    licenseReply.message = "Verify your license to continue.";
                    ++licenseReply.revision;
                }
                if (result->connected) {
                    session = std::move(result->connected);
                    if (!closeWhenIdle && result->okay && ReadAtomic(&session->state->status) == Running &&
                        !ReadAtomic(&session->state->stop))
                        ScheduleAutoClose();
                }
                UpdateStatus();
                if (closeWhenIdle)
                    PostMessageW(window, WM_CLOSE, 0, 0);
                return 0;
            }
            case WM_CLOSE:
                if (busy) {
                    closeWhenIdle = true;
                    if (operation)
                        operation->Cancel();
                    statusText = L"Cancelling operation before closing...";
                    Log(L"Waiting for the current system operation to finish.");
                    return 0;
                }
                if (session && !closeWhenIdle)
                    session->ReleaseReadyModule();
                DestroyWindow(window);
                return 0;
            case WM_DESTROY:
                KillTimer(window, kStatusTimer);
                KillTimer(window, kAutoCloseTimer);
                autoClosePending = false;
                session.reset();
                ui.reset();
                compatibility.reset();
                PostQuitMessage(0);
                return 0;
        }
        return DefWindowProcW(window, message, wp, lp);
    }
}

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int show) {
    updates::StartupDiagnostic(creep_build::version, "starting");
    {
        std::ofstream trace(TracePath(), std::ios::app);
        trace << "boot\n";
    }
    std::unique_ptr<updates::Handoff> handoff;
    try {
        handoff = std::make_unique<updates::Handoff>();
    } catch (const std::exception& error) {
        updates::StartupDiagnostic(creep_build::version, "handoff_arguments_failed", error.what());
        MessageBoxW(
            nullptr, L"Unable to start the launcher. Open SHRIMP.exe directly.", L"SHRIMP", MB_OK | MB_ICONERROR);
        return 1;
    }
    Handle singleton;
    const auto acquire = [&] {
        singleton.value = CreateMutexW(nullptr, FALSE, L"Local\\RobrunXTController");
        return singleton && GetLastError() != ERROR_ALREADY_EXISTS;
    };
    if (!handoff->Child() && !acquire()) {
        updates::StartupDiagnostic(creep_build::version, "already_open");
        MessageBoxW(nullptr, L"The launcher is already open.", L"SHRIMP", MB_OK);
        return 1;
    }
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    WNDCLASSEXW wc{sizeof(wc)};
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = instance;
    wc.lpszClassName = L"RobrunXTControllerWindow";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    const auto icon = [&](int metric) {
        const int size = GetSystemMetricsForDpi(metric, GetDpiForSystem());
        return static_cast<HICON>(LoadImageW(instance, MAKEINTRESOURCEW(1), IMAGE_ICON, size, size, LR_SHARED));
    };
    wc.hIcon = icon(SM_CXICON);
    wc.hIconSm = icon(SM_CXSMICON);
    if (!RegisterClassExW(&wc)) {
        updates::StartupDiagnostic(creep_build::version, "window_class_failed", "RegisterClassExW", GetLastError());
        return 2;
    }
    const float dpi = GetDpiForSystem() / 96.f;
    MONITORINFO monitor{sizeof(monitor)};
    GetMonitorInfoW(MonitorFromPoint({0, 0}, MONITOR_DEFAULTTOPRIMARY), &monitor);
    const auto& work = monitor.rcWork;
    const float fit = std::min({dpi * .56f,
                                (work.right - work.left - 40) / launcher::windowWidth,
                                (work.bottom - work.top - 40) / launcher::windowHeight});
    const int width = static_cast<int>(launcher::windowWidth * fit),
              height = static_cast<int>(launcher::windowHeight * fit);
    updates::StartupDiagnostic(creep_build::version, "creating_window");
    HWND window = CreateWindowExW(WS_EX_APPWINDOW | WS_EX_NOREDIRECTIONBITMAP,
                                  wc.lpszClassName,
                                  L"SHRIMP",
                                  WS_POPUP | WS_SYSMENU | WS_MINIMIZEBOX,
                                  work.left + (work.right - work.left - width) / 2,
                                  work.top + (work.bottom - work.top - height) / 2,
                                  width,
                                  height,
                                  nullptr,
                                  nullptr,
                                  instance,
                                  nullptr);
    if (!window) {
        if (!renderFailed)
            updates::StartupDiagnostic(creep_build::version, "window_failed", "CreateWindowExW", GetLastError());
        return 3;
    }
    updates::StartupDiagnostic(creep_build::version, "waiting_for_previous_launcher");
    try {
        handoff->WindowReady();
        if (handoff->Child() && !acquire())
            throw std::runtime_error("Another launcher is open");
    } catch (const std::exception& error) {
        updates::StartupDiagnostic(creep_build::version, "handoff_failed", error.what());
        DestroyWindow(window);
        return 4;
    }
    updates::StartupDiagnostic(creep_build::version, "administrator_permission");
    if (!updates::RequireAdministrator(window)) {
        DestroyWindow(window);
        return 0;
    }
    updater = std::make_unique<updates::Manager>(creep_build::version);
    updater->Start();
    ShowWindow(window, show);
    UpdateWindow(window);
    updates::StartupDiagnostic(creep_build::version, "ready");
    MSG message{};
    for (;;) {
        while (PeekMessageW(&message, nullptr, 0, 0, PM_REMOVE)) {
            if (message.message == WM_QUIT)
                return 0;
            TranslateMessage(&message);
            DispatchMessageW(&message);
        }
        if (!ui || renderFailed || IsIconic(window) || !IsWindowVisible(window)) {
            WaitMessage();
            continue;
        }
        const HANDLE frame = ui->FrameEvent();
        const DWORD count = frame ? 1 : 0;
        const DWORD result = MsgWaitForMultipleObjectsEx(
            count, frame ? &frame : nullptr, ui->FrameWaitTimeout(), QS_ALLINPUT, MWMO_INPUTAVAILABLE);
        if (result == WAIT_FAILED) {
            renderFailed = true;
            Log(L"Display scheduling failed: " + ErrorText(), true);
            PostMessageW(window, WM_CLOSE, 0, 0);
            continue;
        }
        if (result == WAIT_OBJECT_0 + count)
            continue;
        RenderFrame(window);
    }
}
