#include "shared.h"
#include "build_version.h"
#include "licensing.h"
#include "service_http.h"
#include "brand_logo.h"
#include "robrun_scene.h"
#include "imgui.h"
#include "shrimp_menu.h"
#include "shrimp_settings.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"
#include <dcomp.h>
#include <dxgi1_2.h>
#include <winternl.h>
#include <psapi.h>
#include <atomic>
#include <memory>
#include <mutex>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);
static LONG ReportWorkerFailure(EXCEPTION_POINTERS* exception);

namespace {
    using Microsoft::WRL::ComPtr;
    HMODULE selfModule{};
    bool workerStarted{};
    std::atomic_flag tickActive = ATOMIC_FLAG_INIT;
    extern "C" __declspec(dllexport) void WINAPI OverlayTick(void*);

    const std::uint8_t* ResourceData(int id, DWORD& size) {
        const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(selfModule);
        const auto* nt = reinterpret_cast<const IMAGE_NT_HEADERS64*>(reinterpret_cast<const std::uint8_t*>(selfModule) +
                                                                     dos->e_lfanew);
        const auto& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_RESOURCE];
        if (!dir.Size)
            return nullptr;
        const auto* base = reinterpret_cast<const std::uint8_t*>(selfModule) + dir.VirtualAddress;
        const auto* root = reinterpret_cast<const IMAGE_RESOURCE_DIRECTORY*>(base);
        const auto* first = reinterpret_cast<const IMAGE_RESOURCE_DIRECTORY_ENTRY*>(root + 1);
        for (unsigned i = 0; i < static_cast<unsigned>(root->NumberOfNamedEntries) + root->NumberOfIdEntries; ++i) {
            if (!first[i].NameIsString && first[i].Id == 10 && (first[i].OffsetToData & 0x80000000)) {
                const auto* typeDir =
                    reinterpret_cast<const IMAGE_RESOURCE_DIRECTORY*>(base + (first[i].OffsetToData & 0x7FFFFFFF));
                const auto* entry = reinterpret_cast<const IMAGE_RESOURCE_DIRECTORY_ENTRY*>(typeDir + 1);
                for (unsigned j = 0;
                     j < static_cast<unsigned>(typeDir->NumberOfNamedEntries) + typeDir->NumberOfIdEntries;
                     ++j) {
                    if (!entry[j].NameIsString && entry[j].Id == static_cast<WORD>(id) &&
                        (entry[j].OffsetToData & 0x80000000)) {
                        const auto* langDir = reinterpret_cast<const IMAGE_RESOURCE_DIRECTORY*>(
                            base + (entry[j].OffsetToData & 0x7FFFFFFF));
                        if (!(langDir->NumberOfIdEntries + langDir->NumberOfNamedEntries))
                            continue;
                        const auto* data = reinterpret_cast<const IMAGE_RESOURCE_DIRECTORY_ENTRY*>(langDir + 1);
                        const auto* blob = reinterpret_cast<const IMAGE_RESOURCE_DATA_ENTRY*>(
                            base + (data[0].OffsetToData & 0x7FFFFFFF));
                        size = blob->Size;
                        return reinterpret_cast<const std::uint8_t*>(selfModule) + blob->OffsetToData;
                    }
                }
            }
        }
        return nullptr;
    }

    struct Bridge {
        HWND game{};
        WNDPROC original{};
        UINT message{};
        std::mutex mutex;
        robrun::Settings settings;
        std::shared_ptr<const robrun::Frame> frame = std::make_shared<robrun::Frame>();
        std::unique_ptr<robrun::Scene> scene;
        std::atomic<bool> failed{}, sceneTicked{}, restartScene{};
        std::atomic<DWORD> nativeFailure{};
        char nativeError[256]{};
        unsigned faults{};
        ULONGLONG faultWindow{};
    } bridge;

    ImGuiContext* embeddedInput{};

    void SceneDiagnostic(const char* message) {
        static std::string previous;
        if (previous == message)
            return;
        previous = message;
        wchar_t folder[MAX_PATH]{};
        const DWORD length = GetEnvironmentVariableW(L"LOCALAPPDATA", folder, MAX_PATH);
        if (!length || length >= MAX_PATH)
            return;
        const std::wstring directory = std::wstring(folder) + L"\\ROBRUN_XT";
        CreateDirectoryW(directory.c_str(), nullptr);
        HANDLE file = CreateFileW((directory + L"\\visuals.log").c_str(),
                                  FILE_APPEND_DATA,
                                  FILE_SHARE_READ | FILE_SHARE_WRITE,
                                  nullptr,
                                  OPEN_ALWAYS,
                                  FILE_ATTRIBUTE_NORMAL,
                                  nullptr);
        if (file == INVALID_HANDLE_VALUE)
            return;
        SYSTEMTIME now{};
        GetLocalTime(&now);
        char prefix[80]{};
        sprintf_s(prefix,
                  "[%04u-%02u-%02u %02u:%02u:%02u.%03u pid=%lu] ",
                  static_cast<unsigned>(now.wYear),
                  static_cast<unsigned>(now.wMonth),
                  static_cast<unsigned>(now.wDay),
                  static_cast<unsigned>(now.wHour),
                  static_cast<unsigned>(now.wMinute),
                  static_cast<unsigned>(now.wSecond),
                  static_cast<unsigned>(now.wMilliseconds),
                  GetCurrentProcessId());
        const std::string line = std::string(prefix) + previous + "\r\n";
        DWORD written{};
        WriteFile(file, line.data(), static_cast<DWORD>(line.size()), &written, nullptr);
        CloseHandle(file);
    }

    LRESULT CALLBACK GameProc(HWND window, UINT message, WPARAM wp, LPARAM lp);

    void GameTick(WPARAM action) {
        if (action == 2) {
            robrun::scenePhase = "scene cleanup";
            bridge.scene.reset();
            if (reinterpret_cast<WNDPROC>(GetWindowLongPtrW(bridge.game, GWLP_WNDPROC)) == GameProc)
                SetWindowLongPtrW(bridge.game, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(bridge.original));
            return;
        }
        if (bridge.restartScene.exchange(false))
            bridge.scene.reset();
        try {
            if (!bridge.scene)
                bridge.scene = std::make_unique<robrun::Scene>();
            robrun::Settings settings;
            {
                std::lock_guard lock(bridge.mutex);
                settings = bridge.settings;
            }
            LARGE_INTEGER start{}, finish{};
            QueryPerformanceCounter(&start);
            auto frame = bridge.scene->Tick(settings);
            QueryPerformanceCounter(&finish);
            static const double ticksPerMillisecond = []() {
                LARGE_INTEGER frequency{};
                QueryPerformanceFrequency(&frequency);
                return static_cast<double>(frequency.QuadPart) / 1000.0;
            }();
            static ULONGLONG nextReport{};
            static double total{}, maximum{}, scanMaximum{}, scanStepMaximum{};
            static const char* scanStepPhase = "none";
            static unsigned samples{};
            static double visibilityTotal{}, visibilityMaximum{}, glassTotal{}, glassMaximum{};
            const double elapsed = ticksPerMillisecond > 0.0
                                       ? static_cast<double>(finish.QuadPart - start.QuadPart) / ticksPerMillisecond
                                       : 0.0;
            total += elapsed;
            maximum = std::max(maximum, elapsed);
            scanMaximum = std::max(scanMaximum, frame.scanMilliseconds);
            ++samples;
            visibilityTotal += frame.visibilityMilliseconds;
            visibilityMaximum = std::max(visibilityMaximum, frame.visibilityMilliseconds);
            glassTotal += frame.glassMilliseconds;
            glassMaximum = std::max(glassMaximum, frame.glassMilliseconds);
            if (frame.scanStepMilliseconds > scanStepMaximum) {
                scanStepMaximum = frame.scanStepMilliseconds;
                scanStepPhase = frame.scanStepPhase;
            }
            const auto now = GetTickCount64();
            if (now >= nextReport) {
                nextReport = now + 5000;
                if (frame.characters || settings.aim.enabled || settings.autoLoot || settings.instantLoot) {
                    char timing[512]{};
                    sprintf_s(
                        timing,
                        "; aim %s targets %u cand %u id %u; CPU scene avg %.2f ms / max %.2f ms; scan max %.2f ms; step max %.2f ms (%s); visibility CPU avg %.2f ms / max %.2f ms; glass CPU avg %.2f ms / max %.2f ms",
                        frame.aimState.c_str(),
                        frame.aimSamples,
                        frame.aimCandidates,
                        frame.aimTarget,
                        total / static_cast<double>(samples),
                        maximum,
                        scanMaximum,
                        scanStepMaximum,
                        scanStepPhase,
                        visibilityTotal / static_cast<double>(samples),
                        visibilityMaximum,
                        glassTotal / static_cast<double>(samples),
                        glassMaximum);
                    SceneDiagnostic((frame.message + " | " + frame.diagnostics + timing).c_str());
                }
                total = maximum = scanMaximum = scanStepMaximum = visibilityTotal = visibilityMaximum = glassTotal =
                    glassMaximum = 0.0;
                scanStepPhase = "none";
                samples = 0;
            }
            auto snapshot = std::make_shared<const robrun::Frame>(std::move(frame));
            std::lock_guard lock(bridge.mutex);
            bridge.frame = std::move(snapshot);
            bridge.sceneTicked = true;
        } catch (const std::exception& e) {
            SceneDiagnostic(e.what());
            auto frame = std::make_shared<robrun::Frame>();
            frame->message = e.what();
            std::lock_guard lock(bridge.mutex);
            bridge.frame = std::move(frame);
            bridge.failed = !bridge.scene;
            bridge.sceneTicked = true;
        }
    }

    LONG SceneFailure(EXCEPTION_POINTERS* exception) {
        const auto* record = exception->ExceptionRecord;
        bridge.nativeFailure = record->ExceptionCode;
        MEMORY_BASIC_INFORMATION faultMemory{};
        VirtualQuery(record->ExceptionAddress, &faultMemory, sizeof(faultMemory));
        _snprintf_s(bridge.nativeError,
                    _TRUNCATE,
                    "Unity exception 0x%08lX at %p (base %p + %llX), %.32s / %.48s",
                    record->ExceptionCode,
                    record->ExceptionAddress,
                    faultMemory.AllocationBase,
                    static_cast<unsigned long long>(reinterpret_cast<std::uintptr_t>(record->ExceptionAddress) -
                                                    reinterpret_cast<std::uintptr_t>(faultMemory.AllocationBase)),
                    robrun::scenePhase,
                    robrun::sceneCall);
        char registers[256]{};
        _snprintf_s(registers,
                    _TRUNCATE,
                    "Scene fault registers: RAX=%llX RCX=%llX RDX=%llX R8=%llX R9=%llX access=%llu address=%llX",
                    exception->ContextRecord->Rax,
                    exception->ContextRecord->Rcx,
                    exception->ContextRecord->Rdx,
                    exception->ContextRecord->R8,
                    exception->ContextRecord->R9,
                    static_cast<unsigned long long>(record->ExceptionInformation[0]),
                    static_cast<unsigned long long>(record->ExceptionInformation[1]));
        SceneDiagnostic(registers);
        if (record->ExceptionCode == 0xE06D7363 && record->NumberParameters >= 3 && record->ExceptionInformation[1]) {
            __try {
                const auto* error = reinterpret_cast<const std::exception*>(record->ExceptionInformation[1]);
                const auto* table = *reinterpret_cast<const void* const*>(error);
                MEMORY_BASIC_INFORMATION memory{};
                if (VirtualQuery(table, &memory, sizeof(memory)) && memory.AllocationBase == selfModule)
                    strncpy_s(bridge.nativeError, error->what(), _TRUNCATE);
            } __except (EXCEPTION_EXECUTE_HANDLER) {}
        }
        SceneDiagnostic(bridge.nativeError);
        const auto now = GetTickCount64();
        if (now - bridge.faultWindow > 15000) {
            bridge.faultWindow = now;
            bridge.faults = 0;
        }
        if (++bridge.faults <= 4) {
            bridge.restartScene = true;
            bridge.failed = false;
            bridge.sceneTicked = true;
        } else
            bridge.failed = true;
        return EXCEPTION_EXECUTE_HANDLER;
    }

    void SafeGameTick(WPARAM action) {
        __try {
            GameTick(action);
        } __except (SceneFailure(GetExceptionInformation())) {}
    }

    LRESULT CALLBACK GameProc(HWND window, UINT message, WPARAM wp, LPARAM lp) {
        if (message == bridge.message) {
            SafeGameTick(wp);
            return 1;
        }
        if (embeddedInput &&
            (message == WM_CHAR || message == WM_KEYDOWN || message == WM_KEYUP || message == WM_SYSKEYDOWN ||
             message == WM_SYSKEYUP || message == WM_MOUSEWHEEL || message == WM_MOUSEHWHEEL)) {
            DWORD foreground{};
            GetWindowThreadProcessId(GetForegroundWindow(), &foreground);
            if (foreground == GetCurrentProcessId() && !IsIconic(window)) {
                auto* previous = ImGui::GetCurrentContext();
                ImGui::SetCurrentContext(embeddedInput);
                ImGui_ImplWin32_WndProcHandler(window, message, wp, lp);
                ImGui::SetCurrentContext(previous);
            }
        }
        return bridge.original ? CallWindowProcW(bridge.original, window, message, wp, lp)
                               : DefWindowProcW(window, message, wp, lp);
    }

    bool TickGame(WPARAM action) {
        if (GetCurrentThreadId() == GetWindowThreadProcessId(bridge.game, nullptr)) {
            SafeGameTick(action);
            return true;
        }
        return PostMessageW(bridge.game, bridge.message, action, 0) != 0;
    }

    void Check(HRESULT hr, const char* text) {
        if (FAILED(hr))
            throw std::runtime_error(text);
    }

    const char* pumpError = nullptr;

    bool CheckOk(HRESULT hr, const char* text) {
        if (FAILED(hr)) {
            pumpError = text;
            return false;
        }
        return true;
    }

    bool CheckThreadContext(SharedState& state, const char* operation) {
        ULONG_PTR cookie{};
        const BOOL active = ActivateActCtx(nullptr, &cookie);
        const DWORD error = active ? (DeactivateActCtx(0, cookie) ? ERROR_SUCCESS : GetLastError()) : GetLastError();
        if (error == ERROR_SUCCESS)
            return true;
        _snprintf_s(
            state.initError, _TRUNCATE, "Windows activation context unavailable %s (error %lu)", operation, error);
        pumpError = state.initError;
        return false;
    }

    struct NativeModule {
        std::uintptr_t first{}, last{};
        char name[48]{};
    };

    std::array<NativeModule, 513> nativeModules;
    size_t nativeModuleCount{};
    DWORD nativeRenderThread{}, nativeRefreshThread{};
    std::atomic<SharedState*> nativeFaultState{};
    std::atomic<unsigned> nativeFaultReaders{};
    std::atomic_flag nativeFaultWriting = ATOMIC_FLAG_INIT;
    std::atomic_flag nativeFaultCaptured = ATOMIC_FLAG_INIT;

    void SnapshotNativeModules() {
        nativeModuleCount = 0;
        nativeRenderThread = GetCurrentThreadId();
        HMODULE modules[512]{};
        DWORD bytes{};
        if (EnumProcessModules(GetCurrentProcess(), modules, sizeof(modules), &bytes))
            for (size_t i = 0; i < std::min(static_cast<size_t>(bytes) / sizeof(HMODULE), std::size(modules)); ++i) {
                MODULEINFO info{};
                if (!GetModuleInformation(GetCurrentProcess(), modules[i], &info, sizeof(info)))
                    continue;
                auto& item = nativeModules[nativeModuleCount++];
                item.first = reinterpret_cast<std::uintptr_t>(info.lpBaseOfDll);
                item.last = item.first + info.SizeOfImage;
                char path[MAX_PATH]{};
                GetModuleFileNameA(modules[i], path, MAX_PATH);
                const char* leaf = std::strrchr(path, '\\');
                strncpy_s(item.name, leaf ? leaf + 1 : path, _TRUNCATE);
            }
        const auto* dos = reinterpret_cast<const IMAGE_DOS_HEADER*>(selfModule);
        const auto* nt =
            reinterpret_cast<const IMAGE_NT_HEADERS64*>(reinterpret_cast<const BYTE*>(selfModule) + dos->e_lfanew);
        auto& item = nativeModules[nativeModuleCount++];
        item.first = reinterpret_cast<std::uintptr_t>(selfModule);
        item.last = item.first + nt->OptionalHeader.SizeOfImage;
        strcpy_s(item.name, "RobrunOverlay.dll");
    }

    LONG CALLBACK RecordStartupFault(EXCEPTION_POINTERS* exception) noexcept {
        if (!exception || !exception->ExceptionRecord)
            return EXCEPTION_CONTINUE_SEARCH;
        const DWORD code = exception->ExceptionRecord->ExceptionCode;
        if (code != EXCEPTION_ACCESS_VIOLATION && code != 0xC0000374u)
            return EXCEPTION_CONTINUE_SEARCH;
        nativeFaultReaders.fetch_add(1);
        auto* state = nativeFaultState.load();
        if (state && !nativeFaultWriting.test_and_set()) {
            if (!nativeFaultCaptured.test_and_set()) {
                char message[256]{};
                size_t used{};
                const auto append = [&](const char* text) {
                    while (*text && used + 1 < sizeof(message))
                        message[used++] = *text++;
                };
                const auto hex = [&](std::uintptr_t value) {
                    constexpr char digits[]{"0123456789ABCDEF"};
                    for (unsigned shift = 64; shift && used + 1 < sizeof(message); shift -= 4)
                        message[used++] = digits[(value >> (shift - 4)) & 0xFULL];
                };
                const auto* record = exception->ExceptionRecord;
                const auto address = reinterpret_cast<std::uintptr_t>(record->ExceptionAddress);
                const NativeModule* owner = nullptr;
                for (size_t i = 0; i < nativeModuleCount; ++i)
                    if (address >= nativeModules[i].first && address < nativeModules[i].last) {
                        owner = &nativeModules[i];
                        break;
                    }
                append("Native fault ");
                hex(code);
                append(" ");
                append(owner ? owner->name : "unknown");
                append("+");
                hex(owner ? address - owner->first : address);
                append(" phase=");
                append(robrun::scenePhase);
                append(" call=");
                append(robrun::sceneCall);
                append(" addr=");
                hex(record->NumberParameters >= 2 ? record->ExceptionInformation[1] : 0);
                append(" rip=");
                hex(address);
                append(" thread=");
                hex(GetCurrentThreadId());
                append(" render=");
                hex(nativeRenderThread);
                append(" refresh=");
                hex(nativeRefreshThread);
                if (const auto* context = exception->ContextRecord) {
                    append(" rcx=");
                    hex(context->Rcx);
                    append(" rdx=");
                    hex(context->Rdx);
                    append(" r8=");
                    hex(context->R8);
                    append(" r9=");
                    hex(context->R9);
                }
                for (size_t i = 0; i <= used; ++i)
                    state->initError[i] = message[i];
            }
            nativeFaultWriting.clear();
        }
        nativeFaultReaders.fetch_sub(1);
        return EXCEPTION_CONTINUE_SEARCH;
    }

    struct Interface {
        HWND window{}, game{};
        bool menu = false, backend{}, embedded{}, rendered{};
        ImGuiContext* gui{};
        int width{}, height{};
        bool inputFocused{};
        std::array<bool, 5> mouseBlocked{true, true, true, true, true};
        ComPtr<ID3D11Device> device;
        ComPtr<ID3D11DeviceContext> context, immediate;
        ComPtr<IDXGISwapChain1> swap;
        ComPtr<ID3D11RenderTargetView> target;
        ComPtr<IDCompositionDevice> composition;
        ComPtr<IDCompositionTarget> compositionTarget;
        ComPtr<IDCompositionVisual> visual;
        ComPtr<ID3D11ShaderResourceView> logo;
        float logoAspect = 1;
        shrimp::Menu panel;

        static LRESULT CALLBACK Proc(HWND window, UINT message, WPARAM wp, LPARAM lp) {
            auto* self = reinterpret_cast<Interface*>(GetWindowLongPtrW(window, GWLP_USERDATA));
            if (message == WM_NCCREATE) {
                self = static_cast<Interface*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);
                SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
            }
            if (self && self->gui) {
                ImGui::SetCurrentContext(self->gui);
                if (self->InputFocus() && ImGui_ImplWin32_WndProcHandler(window, message, wp, lp))
                    return 1;
                if (message == WM_NCHITTEST) {
                    if (!self->menu)
                        return HTTRANSPARENT;
                    if (ImGui::IsPopupOpen(nullptr, ImGuiPopupFlags_AnyPopupId | ImGuiPopupFlags_AnyPopupLevel))
                        return HTCLIENT;
                    return HTCLIENT;
                }
            }
            if (message == WM_CLOSE) {
                PostQuitMessage(0);
                return 0;
            }
            return DefWindowProcW(window, message, wp, lp);
        }

        ~Interface() {
            if (embeddedInput == gui)
                embeddedInput = nullptr;
            if (gui) {
                ImGui::SetCurrentContext(gui);
                if (backend) {
                    ImGui_ImplDX11_Shutdown();
                    ImGui_ImplWin32_Shutdown();
                }
                ImGui::DestroyContext(gui);
            }
            if (compositionTarget)
                compositionTarget->SetRoot(nullptr);
            if (window && !embedded)
                DestroyWindow(window);
            if (!embedded)
                UnregisterClassW(L"RobrunXTVisuals", GetModuleHandleW(nullptr));
        }

        void Resize(int w, int h) {
            if (w <= 0 || h <= 0 || (w == width && h == height && target))
                return;
            context->OMSetRenderTargets(0, nullptr, nullptr);
            target.Reset();
            if (!embedded &&
                !CheckOk(swap->ResizeBuffers(0, static_cast<UINT>(w), static_cast<UINT>(h), DXGI_FORMAT_UNKNOWN, 0),
                         "Cannot resize visual surface"))
                return;
            ComPtr<ID3D11Texture2D> buffer;
            if (!CheckOk(swap->GetBuffer(0, IID_PPV_ARGS(&buffer)), "Cannot get visual buffer"))
                return;
            if (!CheckOk(device->CreateRenderTargetView(buffer.Get(), nullptr, &target), "Cannot create visual target"))
                return;
            width = w;
            height = h;
        }

        void Initialize(HWND owner, SharedState& state, void* source = nullptr) {
            const auto detail = [&](const char* text) {
                strncpy_s(state.initError, text, _TRUNCATE);
            };
            embedded = source != nullptr;
            if (!embedded) {
                detail("Creating the visuals window");
                game = owner;
                WNDCLASSEXW wc{sizeof(wc)};
                wc.lpfnWndProc = DefWindowProcW;
                wc.hInstance = GetModuleHandleW(nullptr);
                wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
                wc.lpszClassName = L"RobrunXTVisuals";
                SetLastError(0);
                const auto registered = RegisterClassExW(&wc);
                const auto registerError = GetLastError();
                if (!registered && registerError != ERROR_CLASS_ALREADY_EXISTS) {
                    static char err[96]{};
                    wsprintfA(err, "Cannot register visuals window: %lu inst=%p", registerError, selfModule);
                    pumpError = err;
                    return;
                }
                WNDCLASSEXW info{sizeof(info)};
                const auto classInfo = GetClassInfoExW(GetModuleHandleW(nullptr), wc.lpszClassName, &info);
                window = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOREDIRECTIONBITMAP |
                                             WS_EX_TRANSPARENT | WS_EX_NOACTIVATE,
                                         L"RobrunXTVisuals",
                                         L"SHRIMP",
                                         WS_POPUP,
                                         0,
                                         0,
                                         640,
                                         480,
                                         nullptr,
                                         nullptr,
                                         GetModuleHandleW(nullptr),
                                         this);
                if (!window) {
                    static char err[128]{};
                    wsprintfA(err,
                              "Cannot create visuals window: %lu reg=%d/%lu info=%d class=%s",
                              GetLastError(),
                              registered,
                              registerError,
                              classInfo,
                              wc.lpszClassName);
                    pumpError = err;
                    return;
                }
                SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
            } else {
                game = owner;
                window = owner;
            }
            detail(source ? "Connecting to the game Direct3D device" : "Creating the Direct3D device");
            HRESULT hr = S_OK;
            if (source) {
                ComPtr<IDXGISwapChain> gameSwap;
                if (!CheckOk(static_cast<IUnknown*>(source)->QueryInterface(IID_PPV_ARGS(&gameSwap)),
                             "The render callback did not provide a DXGI swap chain"))
                    return;
                if (!CheckOk(gameSwap->GetDevice(IID_PPV_ARGS(&device)),
                             "The game swap chain does not use Direct3D 11"))
                    return;
                if (!CheckOk(gameSwap.As(&swap), "Cannot connect to the game render surface"))
                    return;
                device->GetImmediateContext(&immediate);
                if (!CheckOk(device->CreateDeferredContext(0, &context), "Cannot create the overlay command context"))
                    return;
            } else {
                hr = D3D11CreateDevice(nullptr,
                                       D3D_DRIVER_TYPE_HARDWARE,
                                       nullptr,
                                       D3D11_CREATE_DEVICE_BGRA_SUPPORT,
                                       nullptr,
                                       0,
                                       D3D11_SDK_VERSION,
                                       &device,
                                       nullptr,
                                       &context);
                if (FAILED(hr))
                    hr = D3D11CreateDevice(nullptr,
                                           D3D_DRIVER_TYPE_WARP,
                                           nullptr,
                                           D3D11_CREATE_DEVICE_BGRA_SUPPORT,
                                           nullptr,
                                           0,
                                           D3D11_SDK_VERSION,
                                           &device,
                                           nullptr,
                                           &context);
            }
            if (!CheckOk(hr, "Cannot initialize visual device"))
                return;
            if (!embedded) {
                ComPtr<IDXGIDevice> dxgi;
                ComPtr<IDXGIAdapter> adapter;
                ComPtr<IDXGIFactory2> factory;
                if (!CheckOk(device.As(&dxgi), "Cannot get visual DXGI device") ||
                    !CheckOk(dxgi->GetAdapter(&adapter), "Cannot get visual adapter") ||
                    !CheckOk(adapter->GetParent(IID_PPV_ARGS(&factory)), "Cannot get visual factory"))
                    return;
                DXGI_SWAP_CHAIN_DESC1 desc{};
                desc.Width = 640;
                desc.Height = 480;
                desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
                desc.SampleDesc.Count = 1;
                desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
                desc.BufferCount = 2;
                desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
                desc.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;
                detail("Creating the composition swap chain");
                if (!CheckOk(factory->CreateSwapChainForComposition(device.Get(), &desc, nullptr, &swap),
                             "Cannot create visual swap chain"))
                    return;
                if (!CheckOk(DCompositionCreateDevice(dxgi.Get(), IID_PPV_ARGS(&composition)),
                             "Cannot create visual composition"))
                    return;
                detail("Creating the composition target");
                if (!CheckOk(composition->CreateTargetForHwnd(window, TRUE, &compositionTarget),
                             "Cannot create visual composition target"))
                    return;
                if (!CheckOk(composition->CreateVisual(&visual), "Cannot create composition visual") ||
                    !CheckOk(visual->SetContent(swap.Get()), "Cannot set visual content"))
                    return;
                if (!CheckOk(compositionTarget->SetRoot(visual.Get()), "Cannot set visual root") ||
                    !CheckOk(composition->Commit(), "Cannot commit visual composition"))
                    return;
            }
            RECT client{};
            GetClientRect(game, &client);
            Resize(embedded ? client.right : 640, embedded ? client.bottom : 480);
            if (pumpError)
                return;
            detail("Creating the menu image decoder");
            ComPtr<IWICImagingFactory> images;
            if (!CheckOk(
                    CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&images)),
                    "Cannot create logo decoder"))
                return;
            detail("Loading the menu logo");
            const auto mask = [](IWICImagingFactory* factory) {
                DWORD logoSize{};
                const auto* logoData = ResourceData(104, logoSize);
                return logoData ? brand_logo::Load(logoData, logoSize, factory, 64) : brand_logo::Mask{};
            }(images.Get());
            if (mask.width && mask.height) {
                logo = brand_logo::Texture(device.Get(), mask);
                logoAspect = static_cast<float>(mask.width) / static_cast<float>(mask.height);
            }
            detail("Preparing the menu graphics");
            panel.InitializeGraphics(device.Get(), context.Get(), images.Get());
            detail("Loading the navigation icons");
            for (const auto glyph : {shrimp::icons::Glyph::Map, shrimp::icons::Glyph::Misc}) {
                DWORD iconSize{};
                const auto* iconData = ResourceData(glyph == shrimp::icons::Glyph::Map ? 115 : 116, iconSize);
                if (!panel.LoadNavigationIcon(glyph, iconData, iconSize, device.Get(), images.Get())) {
                    pumpError = "Cannot load navigation icons";
                    return;
                }
            }
            for (const auto& icon : shrimp::AimIcons::files) {
                DWORD iconSize{};
                const auto* iconData = ResourceData(icon.resource, iconSize);
                if (!panel.LoadAimIcon(icon.resource, iconData, iconSize, device.Get(), images.Get())) {
                    pumpError = "Cannot load aim menu icons";
                    return;
                }
            }
            detail("Loading the player role icons");
            constexpr int roleResources[]{111, 112, 113, 114, 117};
            for (size_t index = 0; index < panel.playerIcons.roles.size(); ++index) {
                DWORD iconSize{};
                const auto* iconData = ResourceData(roleResources[index], iconSize);
                if (!panel.playerIcons.Load(index, iconData, iconSize, device.Get(), images.Get())) {
                    pumpError = "Cannot load player role icons";
                    return;
                }
            }
            {
                DWORD iconSize{};
                const auto* iconData = ResourceData(118, iconSize);
                if (!panel.playerIcons.LoadVehicle(iconData, iconSize, device.Get(), images.Get())) {
                    pumpError = "Cannot load map vehicle icon";
                    return;
                }
            }
            detail("Creating the menu context");
            gui = ImGui::CreateContext();
            auto& io = ImGui::GetIO();
            io.IniFilename = nullptr;
            io.LogFilename = nullptr;
            ImFontConfig font;
            font.FontDataOwnedByAtlas = false;
            DWORD size{};
            const auto* memory = ResourceData(107, size);
            static const ImWchar glyphs[]{0x20, 0xFF, 0x0400, 0x052F, 0x2000, 0x206F, 0};
            if (memory && size <= 16 * 1024 * 1024)
                io.Fonts->AddFontFromMemoryTTF(
                    const_cast<std::uint8_t*>(memory), static_cast<int>(size), 18.f, &font, glyphs);
            const auto* bold = ResourceData(105, size);
            if (bold && size <= 16 * 1024 * 1024)
                panel.semibold = io.Fonts->AddFontFromMemoryTTF(
                    const_cast<std::uint8_t*>(bold), static_cast<int>(size), 17.f, &font, glyphs);
            ImGui::StyleColorsDark();
            shrimp::Menu::Style();
            detail("Initializing menu input");
            if (!ImGui_ImplWin32_Init(window)) {
                pumpError = "Cannot initialize menu input";
                return;
            }
            detail("Initializing menu rendering");
            if (!ImGui_ImplDX11_Init(device.Get(), context.Get())) {
                ImGui_ImplWin32_Shutdown();
                pumpError = "Cannot initialize menu rendering";
                return;
            }
            backend = true;
            detail("Creating the menu GPU resources");
            if (!ImGui_ImplDX11_CreateDeviceObjects()) {
                pumpError = "Cannot create menu GPU resources";
                return;
            }
            if (embedded)
                embeddedInput = gui;
            if (embedded)
                target.Reset();
            state.initError[0] = '\0';
        }

        void Toggle() {
            menu = !menu;
            ImGui::SetCurrentContext(gui);
            ImGui::GetIO().MouseDrawCursor = menu;
            if (embedded) {
                if (menu) {
                    const auto previous = SetWindowLongPtrW(game, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(GameProc));
                    if (!previous) {
                        pumpError = "Cannot connect menu keyboard input";
                        return;
                    }
                    if (reinterpret_cast<WNDPROC>(previous) != GameProc)
                        bridge.original = reinterpret_cast<WNDPROC>(previous);
                } else if (reinterpret_cast<WNDPROC>(GetWindowLongPtrW(game, GWLP_WNDPROC)) == GameProc)
                    SetWindowLongPtrW(game, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(bridge.original));
                return;
            }
            SetWindowLongPtrW(window,
                              GWL_EXSTYLE,
                              WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOREDIRECTIONBITMAP |
                                  (menu ? 0 : WS_EX_TRANSPARENT | WS_EX_NOACTIVATE));
            SetForegroundWindow(menu ? window : game);
        }

        bool InputFocus() {
            DWORD foreground{};
            GetWindowThreadProcessId(GetForegroundWindow(), &foreground);
            const bool active = foreground == GetCurrentProcessId() && !IsIconic(game);
            if (!gui)
                return active;
            ImGui::SetCurrentContext(gui);
            auto& io = ImGui::GetIO();
            if (!active || active != inputFocused) {
                io.ClearEventsQueue();
                io.ClearInputKeys();
                io.ClearInputMouse();
                ImGui::ClearActiveID();
                io.AddFocusEvent(active);
                mouseBlocked.fill(true);
            }
            inputFocused = active;
            return active;
        }

        bool Pump() {
            const bool active = InputFocus();
            if (embedded) {
                if (active) {
                    auto& io = ImGui::GetIO();
                    POINT cursor{};
                    if (GetCursorPos(&cursor) && ScreenToClient(window, &cursor))
                        io.AddMousePosEvent(static_cast<float>(cursor.x), static_cast<float>(cursor.y));
                    constexpr int keys[]{VK_LBUTTON, VK_RBUTTON, VK_MBUTTON, VK_XBUTTON1, VK_XBUTTON2};
                    for (size_t i = 0; i < mouseBlocked.size(); ++i) {
                        const bool down = (GetAsyncKeyState(keys[i]) & 0x8000) != 0;
                        if (!down)
                            mouseBlocked[i] = false;
                        io.AddMouseButtonEvent(static_cast<int>(i), down && !mouseBlocked[i]);
                    }
                }
                return IsWindow(window) != FALSE;
            }
            MSG msg{};
            while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
                if (msg.message == WM_QUIT || (msg.hwnd == window && msg.message == WM_CLOSE))
                    return false;
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
            return IsWindow(window) != FALSE;
        }

        bool Render(const robrun::Frame& frame, robrun::Settings& settings, SharedState* progress = nullptr) {
            const auto detail = [state = rendered ? nullptr : progress](const char* text) {
                if (state)
                    strncpy_s(state->initError, text, _TRUNCATE);
            };
            if (!InputFocus()) {
                detail("Waiting for an active game window before the first frame");
                if (!embedded)
                    ShowWindow(window, SW_HIDE);
                return true;
            }
            RECT rect{};
            if (!GetClientRect(game, &rect))
                return false;
            POINT origin{};
            ClientToScreen(game, &origin);
            detail("Preparing the first render target");
            Resize(rect.right, rect.bottom);
            if (pumpError)
                return false;
            if (!embedded)
                SetWindowPos(window, HWND_TOPMOST, origin.x, origin.y, width, height, SWP_NOACTIVATE | SWP_SHOWWINDOW);
            ImGui::SetCurrentContext(gui);
            detail("Creating the menu device objects");
            ImGui_ImplDX11_NewFrame();
            detail("Updating the first input frame");
            ImGui_ImplWin32_NewFrame();
            detail("Building the first menu frame");
            ImGui::NewFrame();
            detail("Drawing the first player labels");
            shrimp::World(frame, settings, {static_cast<float>(width), static_cast<float>(height)}, &panel.playerIcons);
            detail("Drawing the first menu surface");
            const int action = panel.Draw(menu, settings, frame, reinterpret_cast<ImTextureID>(logo.Get()), logoAspect);
            if (action == 1)
                Toggle();
            const bool running = action != -1;
            detail("Preparing the first draw commands");
            ImGui::Render();
            auto* back = target.Get();
            context->OMSetRenderTargets(1, &back, nullptr);
            const float clear[4]{};
            if (!embedded)
                context->ClearRenderTargetView(back, clear);
            detail("Submitting the first draw commands");
            ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
            if (immediate) {
                detail("Finishing the first command list");
                ComPtr<ID3D11CommandList> commands;
                if (!CheckOk(context->FinishCommandList(FALSE, &commands), "Cannot finish the overlay commands"))
                    return false;
                detail("Executing the first command list");
                immediate->ExecuteCommandList(commands.Get(), TRUE);
            }
            detail("Releasing the first render target");
            if (embedded)
                target.Reset();
            const DXGI_PRESENT_PARAMETERS present{};
            if (!embedded) {
                detail("Presenting the first visuals surface");
                if (!CheckOk(swap->Present1(1, 0, &present), "Cannot present visuals"))
                    return false;
            }
            detail("First overlay frame completed");
            rendered = true;
            return running;
        }
    };

    BOOL CALLBACK FindGame(HWND window, LPARAM parameter) {
        DWORD pid{};
        GetWindowThreadProcessId(window, &pid);
        if (pid != GetCurrentProcessId() || !IsWindowVisible(window) || GetWindow(window, GW_OWNER))
            return TRUE;
        wchar_t name[64]{};
        GetClassNameW(window, name, 64);
        if (std::wcscmp(name, L"UnityWndClass"))
            return TRUE;
        *reinterpret_cast<HWND*>(parameter) = window;
        return FALSE;
    }

    LONG Run(SharedState& shared) {
        const std::string token(shared.licenseToken, strnlen_s(shared.licenseToken, sizeof(shared.licenseToken)));
        SecureZeroMemory(shared.licenseToken, sizeof(shared.licenseToken));
        licensing::Guard license(token);
        InterlockedExchange(&shared.initStage, static_cast<LONG>(InitStage::Window));
        EnumWindows(FindGame, reinterpret_cast<LPARAM>(&bridge.game));
        if (!bridge.game) {
            pumpError = "ROB RUN Unity window is unavailable";
            return Failed;
        }
        bridge.message = RegisterWindowMessageW(L"ROBRUN_XT/scene/v1");
        if (!bridge.message) {
            pumpError = "Cannot register game-thread message";
            return Failed;
        }
        bridge.original = reinterpret_cast<WNDPROC>(GetWindowLongPtrW(bridge.game, GWLP_WNDPROC));
        if (!bridge.original) {
            pumpError = "Cannot read the game window procedure";
            return Failed;
        }
        SetLastError(0);
        const auto previous = SetWindowLongPtrW(bridge.game, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(GameProc));
        if (!previous) {
            pumpError = "Cannot connect to the game window";
            return Failed;
        }
        bridge.original = reinterpret_cast<WNDPROC>(previous);

        struct Restore {
            ~Restore() {
                if (bridge.original && IsWindow(bridge.game))
                    TickGame(2);
            }
        } restore;

        InterlockedExchange(&shared.initStage, static_cast<LONG>(InitStage::Glow));
        if (!TickGame(0)) {
            pumpError = "Unity main thread did not respond";
            return Failed;
        }
        if (bridge.failed) {
            std::lock_guard lock(bridge.mutex);
            pumpError = bridge.nativeFailure ? bridge.nativeError : bridge.frame->message.c_str();
            return Failed;
        }
        SetThreadDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
        Interface ui;
        InterlockedExchange(&shared.initStage, static_cast<LONG>(InitStage::Renderer));
        ui.Initialize(bridge.game, shared);
        if (pumpError)
            return Failed;
        auto contact = GetTickCount64();
        LONG heartbeat = ReadAtomic(&shared.heartbeat);
        bool insertHeld{}, f8Held{}, endHeld{}, hotkeyFocus{};
        robrun::Settings settings;
        shrimp::SettingsStore stored;
        stored.Load(settings);

        struct SaveSettings {
            shrimp::SettingsStore& store;
            robrun::Settings& value;

            ~SaveSettings() {
                store.Save(value);
            }
        } saveSettings{stored, settings};

        while (!ReadAtomic(&shared.stop) && IsWindow(bridge.game) && license.Valid() && ui.Pump()) {
            const auto next = ReadAtomic(&shared.heartbeat);
            if (next != heartbeat) {
                heartbeat = next;
                contact = GetTickCount64();
            }
            if (ControllerHeartbeatExpired(shared, GetTickCount64() - contact))
                break;
            DWORD foreground{};
            GetWindowThreadProcessId(GetForegroundWindow(), &foreground);
            const bool active = foreground == GetCurrentProcessId();
            const SHORT insertState = GetAsyncKeyState(VK_INSERT), f8State = GetAsyncKeyState(VK_F8);
            const bool insert = (insertState & 0x8000) != 0, f8 = (f8State & 0x8000) != 0;
            if (active && hotkeyFocus && insert && !insertHeld)
                ui.Toggle();
            if (active && hotkeyFocus && f8 && !f8Held)
                settings.enabled = !settings.enabled;
            insertHeld = insert;
            f8Held = f8;
            const bool control = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0,
                       end = (GetAsyncKeyState(VK_END) & 0x8000) != 0;
            const bool stop = active && hotkeyFocus && control && end && !endHeld;
            endHeld = end;
            hotkeyFocus = active;
            if (stop) {
                SceneDiagnostic("Visuals stopped: Ctrl+End pressed in game");
                break;
            }
            settings.menuOpen = ui.menu;
            {
                std::lock_guard lock(bridge.mutex);
                bridge.settings = settings;
            }
            if (!TickGame(1)) {
                pumpError = "Unity main thread stopped responding";
                return Failed;
            }
            std::shared_ptr<const robrun::Frame> snapshot;
            {
                std::lock_guard lock(bridge.mutex);
                snapshot = bridge.frame;
            }
            const auto& frame = *snapshot;
            if (bridge.failed) {
                strncpy_s(
                    shared.initError, bridge.nativeFailure ? bridge.nativeError : frame.message.c_str(), _TRUNCATE);
                return Failed;
            }
            if (!ui.Render(frame, settings, &shared))
                return pumpError ? Failed : Stopped;
            stored.Update(settings, ImGui::IsAnyItemActive());
            if (ReadAtomic(&shared.status) == Starting && bridge.sceneTicked) {
                shared.initError[0] = '\0';
                InterlockedExchange(&shared.initStage, static_cast<LONG>(InitStage::Complete));
                InterlockedExchange(&shared.status, Running);
            }
            InterlockedExchange(&shared.heroes, static_cast<LONG>(frame.characters));
            InterlockedExchange(&shared.projected, static_cast<LONG>(frame.players.size()));
            InterlockedExchange(&shared.sceneReady, 1);
            InterlockedExchange(&shared.enabled, settings.enabled ? 1 : 0);
            InterlockedIncrement(&shared.frames);
            Sleep(15);
        }
        return Stopped;
    }

    struct Pump {
        SharedState* shared{};
        HANDLE mapping{};
        std::unique_ptr<licensing::Guard> license;
        std::unique_ptr<Interface> ui;
        void* faultHandler{};
        bool insertHeld{}, f8Held{}, endHeld{}, hotkeyFocus{}, ready{}, stopped{}, comInitialized{};
        ULONGLONG contact{};
        LONG heartbeat{};
        robrun::Settings settings;
        shrimp::SettingsStore stored;
    };

    std::unique_ptr<Pump> pump;

    void FinishStartupDiagnostics(Pump& p) {
        if (!p.faultHandler)
            return;
        nativeFaultState.store(nullptr);
        RemoveVectoredExceptionHandler(p.faultHandler);
        p.faultHandler = nullptr;
        while (nativeFaultReaders.load())
            Sleep(1);
    }

    void StopPump(Pump& p, LONG status) {
        FinishStartupDiagnostics(p);
        if (p.shared && status == Failed && p.shared->initError[0])
            SceneDiagnostic(p.shared->initError);
        p.stopped = true;
        if (p.license)
            p.license->StopRefresh();
        p.stored.Save(p.settings);
        p.ui.reset();
        if (bridge.original && IsWindow(bridge.game))
            TickGame(2);
        if (p.comInitialized) {
            CoUninitialize();
            p.comInitialized = false;
        }
        if (p.shared) {
            InterlockedExchange(&p.shared->projected, 0);
            InterlockedExchange(&p.shared->heroes, 0);
            InterlockedExchange(&p.shared->sceneReady, 0);
            InterlockedExchange(&p.shared->enabled, 0);
            if (status == Stopped)
                p.shared->initError[0] = '\0';
            InterlockedExchange(&p.shared->status, status);
            UnmapViewOfFile(p.shared);
            p.shared = nullptr;
        }
        if (p.mapping) {
            CloseHandle(p.mapping);
            p.mapping = nullptr;
        }
    }

    void PumpInit(Pump& p, void* source) {
        wchar_t name[80]{};
        wsprintfW(name, L"Local\\RobrunXT_%lu", GetCurrentProcessId());
        HANDLE file = OpenFileMappingW(FILE_MAP_ALL_ACCESS, FALSE, name);
        if (!file) {
            pumpError = "Cannot open the controller mapping";
            return;
        }
        p.mapping = file;
        auto* shared = static_cast<SharedState*>(MapViewOfFile(file, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(SharedState)));
        if (!shared) {
            pumpError = "Cannot map the controller state";
            return;
        }
        p.shared = shared;
        p.stored.Load(p.settings);
        SceneDiagnostic((std::string("Visuals ") + creep_build::version + " starting").c_str());
        InterlockedExchange(&shared->initStage, static_cast<LONG>(InitStage::Layout));
        if (ReadAtomic(&shared->protocol) != kProtocol) {
            pumpError = "Controller protocol mismatch";
            return;
        }
        if (!CheckThreadContext(*shared, "before overlay initialization"))
            return;
        const HRESULT apartment = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        if (FAILED(apartment) && apartment != RPC_E_CHANGED_MODE) {
            pumpError = "Cannot initialize visuals COM apartment";
            return;
        }
        p.comInitialized = SUCCEEDED(apartment);
        const std::string token(shared->licenseToken, strnlen_s(shared->licenseToken, sizeof(shared->licenseToken)));
        SecureZeroMemory(shared->licenseToken, sizeof(shared->licenseToken));
        p.license = std::make_unique<licensing::Guard>(token);
        InterlockedExchange(&shared->initStage, static_cast<LONG>(InitStage::Window));
        EnumWindows(FindGame, reinterpret_cast<LPARAM>(&bridge.game));
        if (!bridge.game) {
            pumpError = "ROB RUN Unity window is unavailable";
            return;
        }
        if (source && GetCurrentThreadId() != GetWindowThreadProcessId(bridge.game, nullptr)) {
            pumpError = "Game rendering must run on the Unity main thread; restart through SHRIMP";
            return;
        }
        bridge.message = RegisterWindowMessageW(L"ROBRUN_XT/scene/v1");
        if (!bridge.message) {
            pumpError = "Cannot register game-thread message";
            return;
        }
        bridge.original = reinterpret_cast<WNDPROC>(GetWindowLongPtrW(bridge.game, GWLP_WNDPROC));
        if (!bridge.original) {
            pumpError = "Cannot read the game window procedure";
            return;
        }
        if (!source) {
            SetLastError(0);
            const auto previous = SetWindowLongPtrW(bridge.game, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(GameProc));
            if (!previous) {
                pumpError = "Cannot connect to the game window";
                return;
            }
            bridge.original = reinterpret_cast<WNDPROC>(previous);
        }
        InterlockedExchange(&shared->initStage, static_cast<LONG>(InitStage::Glow));
        if (!TickGame(0)) {
            pumpError = "Unity main thread did not respond";
            return;
        }
        if (bridge.failed) {
            std::lock_guard lock(bridge.mutex);
            pumpError = bridge.nativeFailure ? bridge.nativeError : bridge.frame->message.c_str();
            return;
        }
        if (!CheckThreadContext(*shared, "after the first scene update"))
            return;
        p.ui = std::make_unique<Interface>();
        InterlockedExchange(&shared->initStage, static_cast<LONG>(InitStage::Renderer));
        p.ui->Initialize(bridge.game, *shared, source);
        if (pumpError)
            return;
        if (!CheckThreadContext(*shared, "after menu initialization"))
            return;
        SnapshotNativeModules();
        nativeRefreshThread = p.license->RefreshThreadId();
        nativeFaultCaptured.clear();
        nativeFaultState.store(shared);
        p.faultHandler = AddVectoredExceptionHandler(0, RecordStartupFault);
        strcpy_s(shared->initError, "Waiting for the first scene update");
        p.contact = GetTickCount64();
        p.heartbeat = ReadAtomic(&shared->heartbeat);
        p.ready = true;
    }

    void PumpStep(void* source) {
        if (!pump || pump->stopped)
            return;
        if (!pump->ready) {
            void* callback = source ? *static_cast<void**>(source) : nullptr;
            PumpInit(*pump, source);
            if (source && callback)
                InterlockedExchangePointer(static_cast<void* volatile*>(source), callback);
            return;
        }
        auto& p = *pump;
        auto& shared = *p.shared;
        nativeFaultCaptured.clear();
        if (p.faultHandler && !CheckThreadContext(shared, "before an overlay update"))
            return;
        if (ReadAtomic(&shared.status) == Starting)
            strcpy_s(shared.initError, "Processing the first window messages");
        if (ReadAtomic(&shared.stop) || !IsWindow(bridge.game) || !p.ui->Pump()) {
            SceneDiagnostic("Visuals stopped: controller request or game window closed");
            StopPump(p, Stopped);
            return;
        }
        if (!p.license->Valid()) {
            pumpError = "Visuals stopped: the license session expired or was rejected";
            return;
        }
        const auto next = ReadAtomic(&shared.heartbeat);
        if (next != p.heartbeat) {
            p.heartbeat = next;
            p.contact = GetTickCount64();
        }
        if (ControllerHeartbeatExpired(shared, GetTickCount64() - p.contact)) {
            pumpError = "Controller heartbeat expired";
            return;
        }
        DWORD foreground{};
        GetWindowThreadProcessId(GetForegroundWindow(), &foreground);
        const bool active = foreground == GetCurrentProcessId();
        const SHORT insertState = GetAsyncKeyState(VK_INSERT), f8State = GetAsyncKeyState(VK_F8);
        const bool insert = (insertState & 0x8000) != 0, f8 = (f8State & 0x8000) != 0;
        if (active && p.hotkeyFocus && insert && !p.insertHeld)
            p.ui->Toggle();
        if (active && p.hotkeyFocus && f8 && !p.f8Held)
            p.settings.enabled = !p.settings.enabled;
        p.insertHeld = insert;
        p.f8Held = f8;
        const bool control = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0,
                   end = (GetAsyncKeyState(VK_END) & 0x8000) != 0;
        const bool stop = active && p.hotkeyFocus && control && end && !p.endHeld;
        p.endHeld = end;
        p.hotkeyFocus = active;
        if (stop) {
            SceneDiagnostic("Visuals stopped: Ctrl+End pressed in game");
            StopPump(p, Stopped);
            return;
        }
        p.settings.menuOpen = p.ui->menu;
        {
            std::lock_guard lock(bridge.mutex);
            bridge.settings = p.settings;
        }
        if (!TickGame(1)) {
            pumpError = "Unity main thread stopped responding";
            return;
        }
        if (p.faultHandler && !CheckThreadContext(shared, "after a scene update"))
            return;
        std::shared_ptr<const robrun::Frame> snapshot;
        {
            std::lock_guard lock(bridge.mutex);
            snapshot = bridge.frame;
        }
        const auto& frame = *snapshot;
        if (bridge.failed) {
            strncpy_s(shared.initError, bridge.nativeFailure ? bridge.nativeError : frame.message.c_str(), _TRUNCATE);
            StopPump(p, Failed);
            return;
        }
        if (ReadAtomic(&shared.status) == Starting)
            strcpy_s(shared.initError, "Rendering the first overlay frame");
        if (!p.ui->Render(frame, p.settings, &shared)) {
            if (!pumpError)
                StopPump(p, Stopped);
            return;
        }
        if (pumpError)
            return;
        p.stored.Update(p.settings, ImGui::IsAnyItemActive());
        InterlockedExchange(&shared.heroes, static_cast<LONG>(frame.characters));
        InterlockedExchange(&shared.projected, static_cast<LONG>(frame.players.size()));
        InterlockedExchange(&shared.sceneReady, 1);
        InterlockedExchange(&shared.enabled, p.settings.enabled ? 1 : 0);
        InterlockedIncrement(&shared.frames);
        if (ReadAtomic(&shared.status) == Starting && bridge.sceneTicked) {
            shared.initError[0] = '\0';
            InterlockedExchange(&shared.initStage, static_cast<LONG>(InitStage::Complete));
            InterlockedExchange(&shared.status, Running);
        }
        if (ReadAtomic(&shared.frames) >= 600)
            FinishStartupDiagnostics(p);
    }

    void TickOverlay(void* source) {
        if (workerStarted)
            return;
        static DWORD owner{};
        const DWORD thread = GetCurrentThreadId();
        if (owner && owner != thread)
            return;
        owner = thread;
        try {
            if (!pump)
                pump = std::make_unique<Pump>();
            PumpStep(source);
        } catch (const std::exception& error) {
            SceneDiagnostic(error.what());
            if (pump) {
                if (pump->shared)
                    strncpy_s(pump->shared->initError, error.what(), _TRUNCATE);
                StopPump(*pump, Failed);
            }
            return;
        }
        if (pumpError) {
            auto& p = *pump;
            if (p.shared && pumpError != p.shared->initError)
                strncpy_s(p.shared->initError, pumpError, _TRUNCATE);
            pumpError = nullptr;
            StopPump(p, Failed);
        }
    }

    void StopFailedPump() noexcept {
        if (!pump)
            return;
        try {
            StopPump(*pump, Failed);
        } catch (...) {
            pump->stopped = true;
        }
    }

    extern "C" __declspec(dllexport) void WINAPI OverlayTick(void* source) {
        if (tickActive.test_and_set())
            return;
        __try {
            __try {
                TickOverlay(source);
            } __except (ReportWorkerFailure(GetExceptionInformation())) {
                StopFailedPump();
            }
        } __finally {
            tickActive.clear();
        }
    }

    DWORD WINAPI Worker(void*) {
        wchar_t name[80]{};
        MappingName(GetCurrentProcessId(), name);
        HANDLE file = OpenFileMappingW(FILE_MAP_ALL_ACCESS, FALSE, name);
        if (!file)
            return 1;
        auto* shared = static_cast<SharedState*>(MapViewOfFile(file, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(SharedState)));
        if (!shared) {
            CloseHandle(file);
            return 2;
        }
        InterlockedExchange(&shared->initStage, static_cast<LONG>(InitStage::Layout));
        LONG result = Failed;
        const HRESULT apartment = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
        try {
            if (ReadAtomic(&shared->protocol) != kProtocol)
                throw std::runtime_error("Controller protocol mismatch");
            Check(apartment, "Cannot initialize visuals COM apartment");
            result = Run(*shared);
        } catch (const std::exception& error) {
            strncpy_s(shared->initError, error.what(), _TRUNCATE);
        }
        if (result == Failed && pumpError)
            strncpy_s(shared->initError, pumpError, _TRUNCATE);
        InterlockedExchange(&shared->status, result);
        InterlockedExchange(&shared->projected, 0);
        UnmapViewOfFile(shared);
        CloseHandle(file);
        if (SUCCEEDED(apartment))
            CoUninitialize();
        return result == Stopped ? 0u : 3u;
    }
}

extern "C" BOOL WINAPI _DllMainCRTStartup(HINSTANCE, DWORD, LPVOID);

extern "C" BOOL WINAPI OverlayEntry(HMODULE module, DWORD reason, LPVOID reserved) {
    return _DllMainCRTStartup(module, reason, reserved);
}

static LONG ReportWorkerFailure(EXCEPTION_POINTERS* exception) {
    wchar_t name[80]{};
    wsprintfW(name, L"Local\\RobrunXT_%lu", GetCurrentProcessId());
    HANDLE file = OpenFileMappingW(FILE_MAP_ALL_ACCESS, FALSE, name);
    if (file) {
        auto* shared = static_cast<SharedState*>(MapViewOfFile(file, FILE_MAP_ALL_ACCESS, 0, 0, sizeof(SharedState)));
        if (shared) {
            MEMORY_BASIC_INFORMATION memory{};
            const auto* record = exception->ExceptionRecord;
            VirtualQuery(record->ExceptionAddress, &memory, sizeof(memory));
            char operation[96]{};
            strncpy_s(operation, shared->initError, _TRUNCATE);
            _snprintf_s(shared->initError,
                        _TRUNCATE,
                        "Native initialization exception 0x%08lX at %p (allocation %p); after: %.95s",
                        record->ExceptionCode,
                        record->ExceptionAddress,
                        memory.AllocationBase,
                        operation);
            SceneDiagnostic(shared->initError);
            InterlockedExchange(&shared->status, Failed);
            UnmapViewOfFile(shared);
        }
        CloseHandle(file);
    }
    return EXCEPTION_EXECUTE_HANDLER;
}

extern "C" __declspec(dllexport) DWORD WINAPI OverlayStart(void*) {
    __try {
        return Worker(nullptr);
    } __except (ReportWorkerFailure(GetExceptionInformation())) {
        return 3;
    }
}

BOOL APIENTRY DllMain(HMODULE module, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        selfModule = module;
        HMODULE loaded{};
        if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                               reinterpret_cast<LPCWSTR>(module),
                               &loaded)) {
            workerStarted = true;
            HANDLE worker = CreateThread(nullptr, 0, OverlayStart, nullptr, 0, nullptr);
            if (!worker)
                return FALSE;
            CloseHandle(worker);
        }
    }
    return TRUE;
}
