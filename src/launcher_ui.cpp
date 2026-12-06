#include "launcher_ui.h"
#include "build_version.h"
#include "brand_logo.h"
#include <d3d11.h>
#include <dcomp.h>
#include <dxgi1_3.h>
#include <wincodec.h>
#include <wrl/client.h>
#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <deque>
#include <stdexcept>
#include <vector>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);
using Microsoft::WRL::ComPtr;

namespace launcher {
    namespace {
        constexpr ImVec4 accent{1.f, 91.f / 255, 31.f / 255, 1};
        constexpr ImVec4 foreground{.96f, .93f, .90f, 1}, muted{.62f, .59f, .56f, 1};
        constexpr ImVec4 green{.41f, .77f, .57f, 1}, amber{.89f, .70f, .37f, 1}, red{.91f, .43f, .44f, 1};
        constexpr ImVec4 background{.075f, .071f, .071f, 1};
        constexpr ImVec4 panel{.095f, .089f, .085f, 1}, border{.23f, .215f, .205f, 1};

        ImVec4 Mix(ImVec4 a, ImVec4 b, float t) {
            return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t};
        }

        float Ease(float t) {
            t = std::clamp(t, 0.f, 1.f);
            return t * t * (3.f - 2.f * t);
        }

        float Approach(float value, float target, float dt, float rate = 14.f) {
            return value + (target - value) * (1 - std::exp(-dt * rate));
        }

        std::string Utf8(const std::wstring& text) {
            const int size = WideCharToMultiByte(
                CP_UTF8, 0, text.data(), static_cast<int>(text.size()), nullptr, 0, nullptr, nullptr);
            std::string out(size, '\0');
            WideCharToMultiByte(
                CP_UTF8, 0, text.data(), static_cast<int>(text.size()), out.data(), size, nullptr, nullptr);
            return out;
        }

        void Check(HRESULT hr, const char* operation) {
            if (FAILED(hr))
                throw std::runtime_error(std::string(operation) + " (" + std::to_string(static_cast<unsigned>(hr)) +
                                         ")");
        }
    }

    struct Interface::Impl {
        enum class State {
            Checking,
            Active,
            Updating,
            Unavailable,
            Starting,
            Cancelling,
            Connected,
            Failed
        };
        enum class ResetStage {
            Closed,
            Confirm,
            Pending,
            Unavailable,
            Complete
        };
        enum class Screen {
            Splash,
            License,
            Launch
        };

        struct Entry {
            std::string text;
            double at{};
            bool error{};
        };

        HWND window{};
        ImGuiContext* gui{};
        bool backend{}, ready{}, followTail = true;
        bool wasBusy{}, failed{}, escapeQueued{}, startDispatched{}, haveReport{}, returnHint{};
        bool console{}, wantConsole{}, occluded{};
        float pageFade = 1, stateFade = 1;
        Screen screen = Screen::Splash, wantedScreen = Screen::Splash;
        float screenFade = 0, canvasWidth = windowWidth, canvasHeight = windowHeight;
        double screenSince{}, verifiedAt{};
        bool licensePending{};
        bool focusLicense{};
        std::uint64_t licenseRevision{};
        LicenseState licenseState = LicenseState::NotActivated;
        std::string licenseMessage;
        char licenseKey[257]{};
        float verifyHover{}, licenseLinkHover{};
        double origin{}, last{};
        float scale = 1, fontScale = 1, alpha = 1, dt{}, elapsed{};
        int width{}, height{};
        UINT swapFlags{};
        HANDLE frameEvent{};
        State shownState = State::Checking;
        View lastView;
        game_compat::Report previousReport;
        float closeHover{}, buttonHover{}, buttonPress{};
        ResetStage resetStage = ResetStage::Closed;
        bool resetNeedsOpen{}, resetClosing{};
        float resetFade{}, resetLinkHover{}, resetConfirmHover{}, resetCancelHover{};
        double resetReadyAt{};
        std::uint64_t resetRevision{};
        std::string resetError;
        std::deque<Entry> entries;
        ImFont *normalFont{}, *smallFont{}, *titleFont{}, *buttonFont{};
        ComPtr<ID3D11Device> device;
        ComPtr<ID3D11DeviceContext> context;
        ComPtr<IDXGISwapChain1> swap;
        ComPtr<ID3D11RenderTargetView> back;
        ComPtr<IDCompositionDevice> composition;
        ComPtr<IDCompositionTarget> compositionTarget;
        ComPtr<IDCompositionVisual> compositionVisual;
        HINSTANCE resources{};
        ComPtr<ID3D11ShaderResourceView> closeIcon, arrowIcon;
        ComPtr<ID3D11ShaderResourceView> logoHeader, logoLicense, logoSplash;
        float logoAspect = 1;
        Action requested = Action::None;

        static double Now() {
            LARGE_INTEGER value{}, frequency{};
            QueryPerformanceCounter(&value);
            QueryPerformanceFrequency(&frequency);
            return static_cast<double>(value.QuadPart) / frequency.QuadPart;
        }

        ~Impl() {
            SecureZeroMemory(licenseKey, sizeof(licenseKey));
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
            if (frameEvent)
                CloseHandle(frameEvent);
        }

        void LoadIcons() {
            const HRESULT apartment = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
            if (FAILED(apartment) && apartment != RPC_E_CHANGED_MODE)
                Check(apartment, "Initialize icon decoder");

            struct Apartment {
                bool owned;

                ~Apartment() {
                    if (owned)
                        CoUninitialize();
                }
            } lifetime{SUCCEEDED(apartment)};

            ComPtr<IWICImagingFactory> factory;
            Check(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory)),
                  "Create icon decoder");
            const auto load = [&](int id, ComPtr<ID3D11ShaderResourceView>& output) {
                const auto resource = FindResourceW(resources, MAKEINTRESOURCEW(id), RT_RCDATA);
                if (!resource)
                    throw std::runtime_error("Embedded launcher icon missing");
                auto* bytes = static_cast<BYTE*>(LockResource(LoadResource(resources, resource)));
                const DWORD length = SizeofResource(resources, resource);
                if (!bytes || !length)
                    throw std::runtime_error("Embedded launcher icon empty");
                ComPtr<IWICStream> stream;
                Check(factory->CreateStream(&stream), "Create icon stream");
                Check(stream->InitializeFromMemory(bytes, length), "Read icon resource");
                ComPtr<IWICBitmapDecoder> decoder;
                Check(factory->CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnLoad, &decoder),
                      "Decode icon PNG");
                ComPtr<IWICBitmapFrameDecode> frame;
                Check(decoder->GetFrame(0, &frame), "Read icon pixels");
                const UINT side = std::max(1u, static_cast<UINT>(std::lround((id == 103 ? 24.f : 14.f) * scale)));
                ComPtr<IWICBitmapScaler> scaler;
                Check(factory->CreateBitmapScaler(&scaler), "Create icon scaler");
                Check(scaler->Initialize(frame.Get(), side, side, WICBitmapInterpolationModeFant),
                      "Scale launcher icon");
                ComPtr<IWICFormatConverter> converter;
                Check(factory->CreateFormatConverter(&converter), "Create icon converter");
                Check(converter->Initialize(scaler.Get(),
                                            GUID_WICPixelFormat32bppRGBA,
                                            WICBitmapDitherTypeNone,
                                            nullptr,
                                            0,
                                            WICBitmapPaletteTypeCustom),
                      "Convert icon pixels");
                std::vector<BYTE> pixels(static_cast<size_t>(side) * side * 4);
                Check(converter->CopyPixels(nullptr, side * 4, static_cast<UINT>(pixels.size()), pixels.data()),
                      "Copy icon pixels");
                for (size_t i = 0; i < pixels.size(); i += 4)
                    pixels[i] = pixels[i + 1] = pixels[i + 2] = 255;
                D3D11_TEXTURE2D_DESC desc{};
                desc.Width = desc.Height = side;
                desc.MipLevels = desc.ArraySize = 1;
                desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
                desc.SampleDesc.Count = 1;
                desc.Usage = D3D11_USAGE_IMMUTABLE;
                desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
                D3D11_SUBRESOURCE_DATA data{pixels.data(), side * 4, 0};
                ComPtr<ID3D11Texture2D> texture;
                Check(device->CreateTexture2D(&desc, &data, &texture), "Upload launcher icon");
                ComPtr<ID3D11ShaderResourceView> result;
                Check(device->CreateShaderResourceView(texture.Get(), nullptr, &result), "Create launcher icon view");
                output = std::move(result);
            };
            load(102, closeIcon);
            load(103, arrowIcon);
            const auto logo = [&](float height, ComPtr<ID3D11ShaderResourceView>& output) {
                const auto mask =
                    brand_logo::Load(resources, 104, factory.Get(), static_cast<UINT>(std::lround(height * scale)));
                output = brand_logo::Texture(device.Get(), mask);
                logoAspect = static_cast<float>(mask.width) / mask.height;
            };
            logo(48, logoHeader);
            logo(48, logoLicense);
            logo(180, logoSplash);
        }

        void Resize() {
            RECT r{};
            GetClientRect(window, &r);
            const int w = r.right, h = r.bottom;
            if (w <= 0 || h <= 0 || (w == width && h == height))
                return;
            context->OMSetRenderTargets(0, nullptr, nullptr);
            back.Reset();
            Check(swap->ResizeBuffers(0, w, h, DXGI_FORMAT_UNKNOWN, swapFlags), "Resize launcher");
            ComPtr<ID3D11Texture2D> buffer;
            Check(swap->GetBuffer(0, IID_PPV_ARGS(&buffer)), "Get display buffer");
            Check(device->CreateRenderTargetView(buffer.Get(), nullptr, &back), "Create display target");
            const float previousScale = scale;
            width = w;
            height = h;
            scale = std::min(w / canvasWidth, h / canvasHeight);
            if (ready && std::abs(previousScale - scale) > .001f)
                LoadIcons();
        }

        void Initialize(HWND hwnd, HINSTANCE instance) {
            window = hwnd;
            resources = instance;
            auto hr = D3D11CreateDevice(nullptr,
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
            Check(hr, "Initialize Direct3D 11");
            ComPtr<IDXGIDevice> dxgi;
            ComPtr<IDXGIAdapter> adapter;
            ComPtr<IDXGIFactory2> factory;
            Check(device.As(&dxgi), "Get composition device");
            Check(dxgi->GetAdapter(&adapter), "Get display adapter");
            Check(adapter->GetParent(IID_PPV_ARGS(&factory)), "Get presentation factory");
            RECT client{};
            GetClientRect(window, &client);
            DXGI_SWAP_CHAIN_DESC1 d{};
            d.Width = std::max(1L, client.right);
            d.Height = std::max(1L, client.bottom);
            d.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
            d.SampleDesc.Count = 1;
            d.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
            d.BufferCount = 2;
            d.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
            d.Scaling = DXGI_SCALING_STRETCH;
            d.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;
            d.Flags = DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;
            hr = factory->CreateSwapChainForComposition(device.Get(), &d, nullptr, &swap);
            if (FAILED(hr)) {
                d.Flags = 0;
                hr = factory->CreateSwapChainForComposition(device.Get(), &d, nullptr, &swap);
            }
            Check(hr, "Create transparent launcher surface");
            swapFlags = d.Flags;
            Check(DCompositionCreateDevice(dxgi.Get(), IID_PPV_ARGS(&composition)),
                  "Initialize transparent composition");
            Check(composition->CreateTargetForHwnd(window, TRUE, &compositionTarget),
                  "Create launcher composition target");
            Check(composition->CreateVisual(&compositionVisual), "Create launcher visual");
            Check(compositionVisual->SetContent(swap.Get()), "Set launcher content");
            Check(compositionTarget->SetRoot(compositionVisual.Get()), "Set launcher visual");
            Check(composition->Commit(), "Commit launcher composition");
            if (swapFlags & DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT) {
                ComPtr<IDXGISwapChain2> pacing;
                if (SUCCEEDED(swap.As(&pacing)) && SUCCEEDED(pacing->SetMaximumFrameLatency(1)))
                    frameEvent = pacing->GetFrameLatencyWaitableObject();
            }
            Resize();
            fontScale = scale;
            LoadIcons();
            gui = ImGui::CreateContext();
            auto& io = ImGui::GetIO();
            io.IniFilename = nullptr;
            io.LogFilename = nullptr;
            io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
            const auto resource = FindResourceW(instance, MAKEINTRESOURCEW(101), RT_RCDATA);
            if (!resource)
                throw std::runtime_error("Embedded Inter font missing");
            const auto font = LockResource(LoadResource(instance, resource));
            const auto size = SizeofResource(instance, resource);
            ImFontConfig fc;
            fc.FontDataOwnedByAtlas = false;
            fc.OversampleH = fc.OversampleV = 2;
            const auto loadFont = [&](float pixels, bool bold = false) {
                const auto weight = bold ? FindResourceW(instance, MAKEINTRESOURCEW(105), RT_RCDATA) : resource;
                if (!weight)
                    throw std::runtime_error("Embedded Inter weight missing");
                const auto data = bold ? LockResource(LoadResource(instance, weight)) : font;
                const auto bytes = bold ? SizeofResource(instance, weight) : size;
                auto* result = io.Fonts->AddFontFromMemoryTTF(
                    data, static_cast<int>(bytes), pixels * fontScale, &fc, io.Fonts->GetGlyphRangesCyrillic());
                if (!result)
                    throw std::runtime_error("Inter font could not be loaded");
                return result;
            };
            normalFont = loadFont(26);
            smallFont = loadFont(20);
            titleFont = loadFont(44, true);
            buttonFont = loadFont(26, true);
            io.FontDefault = normalFont;
            ImGui::StyleColorsDark();
            auto& style = ImGui::GetStyle();
            style.WindowPadding = {0, 0};
            style.WindowBorderSize = 0;
            style.WindowRounding = 5;
            style.FrameRounding = 5;
            style.ChildRounding = 5;
            style.PopupRounding = 5;
            style.AntiAliasedFill = style.AntiAliasedLines = true;
            style.CircleTessellationMaxError = .1f;
            style.Colors[ImGuiCol_WindowBg] = background;
            style.Colors[ImGuiCol_ChildBg] = panel;
            style.Colors[ImGuiCol_Text] = foreground;
            style.Colors[ImGuiCol_TextDisabled] = muted;
            style.Colors[ImGuiCol_Border] = border;
            style.Colors[ImGuiCol_NavCursor] = accent;
            style.Colors[ImGuiCol_ScrollbarBg] = {0, 0, 0, 0};
            style.ScrollbarSize = 3;
            style.ScrollbarRounding = 5;
            style.Colors[ImGuiCol_ScrollbarGrab] = {accent.x, accent.y, accent.z, .6f};
            style.Colors[ImGuiCol_ScrollbarGrabHovered] = {accent.x, accent.y, accent.z, .85f};
            style.Colors[ImGuiCol_ScrollbarGrabActive] = accent;
            style.Colors[ImGuiCol_PopupBg] = {.064f, .066f, .073f, 1};
            if (!ImGui_ImplWin32_Init(window))
                throw std::runtime_error("Window input backend unavailable");
            if (!ImGui_ImplDX11_Init(device.Get(), context.Get())) {
                ImGui_ImplWin32_Shutdown();
                throw std::runtime_error("Direct3D UI backend unavailable");
            }
            backend = true;
            if (!ImGui_ImplDX11_CreateDeviceObjects())
                throw std::runtime_error("Font texture upload failed");
            origin = last = screenSince = Now();
            ready = true;
            entries.push_back({"Local compatibility check started.", 0, false});
        }

        ImVec2 P(float x, float y) const {
            return {x * scale, y * scale};
        }

        ImU32 Color(ImVec4 c, float opacity = 1) const {
            c.w *= alpha * opacity;
            return ImGui::ColorConvertFloat4ToU32(c);
        }

        ImDrawList* DrawList() const {
            return ImGui::GetWindowDrawList();
        }

        ImFont* Font(float size) const {
            return size <= 20 ? smallFont : size >= 32 ? titleFont : normalFont;
        }

        void Text(float x,
                  float y,
                  const char* text,
                  float size = 14,
                  ImVec4 color = foreground,
                  bool centered = false,
                  float opacity = 1,
                  bool strong = false) {
            auto* font = strong ? buttonFont : Font(size);
            const float pixels = size * scale;
            auto pos = P(x, y);
            if (centered)
                pos.x -= font->CalcTextSizeA(pixels, FLT_MAX, 0, text).x * .5f;
            DrawList()->AddText(font, pixels, pos, Color(color, opacity), text);
        }

        void RightText(float right, float y, const std::string& text, float size = 14, ImVec4 color = foreground) {
            const float w = Font(size)->CalcTextSizeA(size * scale, FLT_MAX, 0, text.c_str()).x / scale;
            Text(right - w, y, text.c_str(), size, color);
        }

        void Wrapped(float x, float y, float wrap, const char* text, float size = 14, ImVec4 color = muted) {
            DrawList()->AddText(Font(size), size * scale, P(x, y), Color(color), text, nullptr, wrap * scale);
        }

        void Rect(float x, float y, float w, float h, ImVec4 color, float rounding = 5) {
            DrawList()->AddRectFilled(P(x, y), P(x + w, y + h), Color(color), rounding * scale);
        }

        void Stroke(float x, float y, float w, float h, ImVec4 color = border, float rounding = 5) {
            DrawList()->AddRect(P(x, y), P(x + w, y + h), Color(color), rounding * scale, 0, scale);
        }

        void Icon(ID3D11ShaderResourceView* icon, float x, float y, ImVec4 tint) {
            DrawList()->AddImage(
                reinterpret_cast<ImTextureID>(icon), P(x, y), P(x + 14, y + 14), {0, 0}, {1, 1}, Color(tint));
        }

        void Logo(ID3D11ShaderResourceView* texture, float x, float y, float logoHeight) {
            DrawList()->AddImage(reinterpret_cast<ImTextureID>(texture),
                                 P(x, y),
                                 P(x + logoHeight * logoAspect, y + logoHeight),
                                 {0, 0},
                                 {1, 1},
                                 Color({1, 1, 1, 1}));
        }

        void SwitchScreen(Screen next) {
            const float displayScale = scale;
            screen = next;
            screenSince = Now();
            screenFade = 0;
            canvasWidth = screen == Screen::License ? licenseWidth : windowWidth;
            canvasHeight = screen == Screen::License ? licenseHeight : windowHeight;
            RECT r{};
            GetWindowRect(window, &r);
            MONITORINFO monitor{sizeof(monitor)};
            GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &monitor);
            const auto& work = monitor.rcWork;
            const float fit = std::min({displayScale,
                                        (work.right - work.left - 16) / canvasWidth,
                                        (work.bottom - work.top - 16) / canvasHeight});
            const int w = static_cast<int>(std::lround(canvasWidth * fit)),
                      h = static_cast<int>(std::lround(canvasHeight * fit));
            const int x = std::clamp(static_cast<int>((r.left + r.right - w) / 2),
                                     static_cast<int>(work.left + 8),
                                     std::max(static_cast<int>(work.left + 8), static_cast<int>(work.right - w - 8)));
            const int y = std::clamp(static_cast<int>((r.top + r.bottom - h) / 2),
                                     static_cast<int>(work.top + 8),
                                     std::max(static_cast<int>(work.top + 8), static_cast<int>(work.bottom - h - 8)));
            SetWindowPos(window, nullptr, x, y, w, h, SWP_NOZORDER | SWP_NOACTIVATE);
            Resize();
            focusLicense = screen == Screen::License;
            if (screen != Screen::License)
                SecureZeroMemory(licenseKey, sizeof(licenseKey));
        }

        void AdvanceScreen(const View& view, double now) {
            if (screen == Screen::Splash) {
                if (now - origin >= 3.) {
                    wantedScreen =
                        view.update.state != updates::State::Current || view.license.state == LicenseState::Valid
                            ? Screen::Launch
                            : Screen::License;
                    SwitchScreen(wantedScreen);
                }
                return;
            }
            if (view.update.state != updates::State::Current) {
                wantedScreen = Screen::Launch;
                if (screen != Screen::Launch)
                    SwitchScreen(Screen::Launch);
                screenFade = std::min(1.f, screenFade + dt / .20f);
                return;
            }
            if (view.license.revision != licenseRevision) {
                licenseState = view.license.state;
                licenseMessage = view.license.message;
                licensePending = licenseState == LicenseState::Checking;
                licenseRevision = view.license.revision;
                if (licenseState == LicenseState::Valid) {
                    verifiedAt = now;
                    SecureZeroMemory(licenseKey, sizeof(licenseKey));
                }
            }
            if (screen == Screen::License && licenseState == LicenseState::Valid && now - verifiedAt >= .7)
                wantedScreen = Screen::Launch;
            if (screen == Screen::Launch && view.license.state != LicenseState::Valid && !view.busy && !wantConsole &&
                resetStage == ResetStage::Closed)
                wantedScreen = Screen::License;
            if (screen != wantedScreen) {
                screenFade = std::max(0.f, screenFade - dt / .16f);
                if (screenFade == 0)
                    SwitchScreen(wantedScreen);
            } else
                screenFade = std::min(1.f, screenFade + dt / .25f);
        }

        void Splash() {
            const float saved = alpha;
            alpha = Ease(elapsed / .65f) * Ease((3.f - elapsed) / .65f);
            const float h = 180, w = h * logoAspect, left = (windowWidth - w) * .5f, top = (windowHeight - h) * .5f;
            const float amplitude = 9.f * std::sin(std::clamp(elapsed / 3.f, 0.f, 1.f) * 3.14159265f);
            constexpr int strips = 80;
            for (int i = 0; i < strips; ++i) {
                const float v0 = static_cast<float>(i) / strips, v1 = static_cast<float>(i + 1) / strips;
                const float a = std::sin(v0 * 8.f - elapsed * 4.f) * amplitude,
                            b = std::sin(v1 * 8.f - elapsed * 4.f) * amplitude;
                DrawList()->AddImageQuad(reinterpret_cast<ImTextureID>(logoSplash.Get()),
                                         P(left + a, top + h * v0),
                                         P(left + w + a, top + h * v0),
                                         P(left + w + b, top + h * v1),
                                         P(left + b, top + h * v1),
                                         {0, v0},
                                         {1, v0},
                                         {1, v1},
                                         {0, v1},
                                         Color({1, 1, 1, 1}));
            }
            alpha = saved;
        }

        void Brand() {
            Logo(logoHeader.Get(), 48, 36, 48);
            Text(114, 43, "SHRIMP", 30, foreground, false, 1, true);
        }

        void SubmitLicense(const View& view) {
            if (licensePending || licenseState == LicenseState::Valid || screen != wantedScreen)
                return;
            const std::string key = licenseKey;
            if (key.find_first_not_of(" \t\r\n") == std::string::npos) {
                licenseState = LicenseState::Invalid;
                licenseMessage = "Enter your license key.";
                return;
            }
            licensePending = true;
            licenseRevision = view.license.revision;
            licenseState = LicenseState::Checking;
            licenseMessage.clear();
            requested = Action::CheckLicense;
        }

        void License(const View& view) {
            Brand();
            Text(54, 154, "A key to your next session.", 40);
            Text(54, 216, "Enter your license key to get started.", 26, muted);
            Text(54, 264, "License key", 24, muted);
            const bool editable = !licensePending && licenseState != LicenseState::Valid && screen == wantedScreen;
            ImGui::PushStyleVar(ImGuiStyleVar_Alpha, alpha);
            ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, P(18, 17));
            ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 12 * scale);
            ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, scale);
            ImGui::PushStyleColor(ImGuiCol_FrameBg, panel);
            ImGui::PushStyleColor(ImGuiCol_Border,
                                  licenseState == LicenseState::Invalid ? red
                                  : ImGui::GetIO().WantTextInput        ? accent
                                                                        : border);
            ImGui::PushStyleColor(ImGuiCol_TextSelectedBg, {1, .35f, .12f, .3f});
            ImGui::SetCursorScreenPos(P(54, 300));
            ImGui::SetNextItemWidth(548 * scale);
            ImGui::BeginDisabled(!editable);
            if (focusLicense && screenFade > .5f) {
                ImGui::SetKeyboardFocusHere();
                focusLicense = false;
            }
            const bool enter =
                ImGui::InputTextWithHint("##License key",
                                         "Paste your license key",
                                         licenseKey,
                                         sizeof(licenseKey),
                                         ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_Password);
            const bool edited = ImGui::IsItemEdited();
            ImGui::EndDisabled();
            ImGui::PopStyleColor(3);
            ImGui::PopStyleVar(4);
            if (edited && (licenseState == LicenseState::Invalid || licenseState == LicenseState::Unavailable)) {
                licenseState = LicenseState::NotActivated;
                licenseMessage.clear();
            }
            const bool clicked = Hit("Verify license", 622, 300, 224, 60, editable);
            verifyHover = Approach(verifyHover, editable && ImGui::IsItemHovered() ? 1.f : 0.f, dt);
            Rect(622, 300, 224, 60, editable ? Mix(accent, {1, .43f, .2f, 1}, verifyHover) : panel, 30);
            Text(734,
                 317,
                 licensePending                        ? "Checking..."
                 : licenseState == LicenseState::Valid ? "Verified"
                                                       : "Activate",
                 26,
                 editable ? foreground : muted,
                 true,
                 1,
                 true);
            if (clicked || enter)
                SubmitLicense(view);
            const char* message = licenseState == LicenseState::Checking  ? "Checking your license..."
                                  : licenseState == LicenseState::Valid   ? "License verified. Opening your session..."
                                  : !licenseMessage.empty()               ? licenseMessage.c_str()
                                  : licenseState == LicenseState::Invalid ? "This key is invalid. Please try again."
                                  : licenseState == LicenseState::Unavailable
                                      ? "Verification is unavailable. Please try again."
                                      : "";
            if (*message)
                Wrapped(54, 384, 792, message, 26, licenseState == LicenseState::Invalid ? red : muted);
            Text(54, 480, "Your session starts here.", 24, muted);
            RightText(846, 480, std::string("v") + creep_build::version, 24, muted);
        }

        void Spinner(float x, float y, float radius, ImVec4 tint) {
            auto* draw = DrawList();
            const float turn = elapsed * 4.f;
            draw->PathArcTo(P(x, y), radius * scale, turn, turn + 4.6f, 32);
            draw->PathStroke(Color(tint), 0, 1.6f * scale);
        }

        bool Hit(const char* id, float x, float y, float w, float h, bool enabled = true) {
            ImGui::SetCursorScreenPos(P(x, y));
            ImGui::BeginDisabled(!enabled);
            const bool clicked = ImGui::InvisibleButton(id, P(w, h), ImGuiButtonFlags_EnableNav);
            if (enabled && ImGui::IsItemHovered())
                ImGui::SetMouseCursor(ImGuiMouseCursor_Hand);
            if (enabled && ImGui::IsItemFocused() && ImGui::GetIO().NavVisible)
                Stroke(x - 2, y - 2, w + 4, h + 4, accent, 6);
            ImGui::EndDisabled();
            return clicked;
        }

        State CurrentState(const View& view) const {
            if (view.connected)
                return State::Connected;
            if (view.busy || startDispatched)
                return view.cancelling ? State::Cancelling : State::Starting;
            switch (view.compatibility.state) {
                case game_compat::State::Checking:
                    return State::Checking;
                case game_compat::State::Updating:
                    return State::Updating;
                case game_compat::State::Unavailable:
                    return State::Unavailable;
                default:
                    return failed ? State::Failed : State::Active;
            }
        }

        bool CanStart(const View& view) const {
            return view.update.state == updates::State::Current && view.license.state == LicenseState::Valid &&
                   !view.busy && !view.connected && !view.cancelling &&
                   view.compatibility.state == game_compat::State::Active;
        }

        static ImVec4 StateColor(State state) {
            if (state == State::Active || state == State::Connected)
                return accent;
            if (state == State::Updating || state == State::Unavailable)
                return amber;
            if (state == State::Failed)
                return red;
            return accent;
        }

        static const char* StateName(State state) {
            switch (state) {
                case State::Active:
                    return "Active";
                case State::Updating:
                    return "Waiting";
                case State::Unavailable:
                    return "Unavailable";
                case State::Starting:
                    return "starting";
                case State::Cancelling:
                    return "cancelling";
                case State::Connected:
                    return "connected";
                case State::Failed:
                    return "attention";
                default:
                    return "Checking";
            }
        }

        static const char* Title(State state) {
            switch (state) {
                case State::Active:
                    return "Ready to launch";
                case State::Updating:
                    return "Waiting for an update";
                case State::Unavailable:
                    return "Unable to verify game";
                case State::Starting:
                    return "Starting your session";
                case State::Cancelling:
                    return "Cancelling launch";
                case State::Connected:
                    return "You're all set";
                case State::Failed:
                    return "Launch interrupted";
                default:
                    return "Checking compatibility";
            }
        }

        static const char* Description(State state) {
            switch (state) {
                case State::Active:
                    return "Your session is ready.";
                case State::Updating:
                    return "Waiting for a release compatible with your game.";
                case State::Unavailable:
                    return "Check your Steam installation. Verification will retry automatically.";
                case State::Starting:
                    return "Preparing your session...";
                case State::Cancelling:
                    return "Waiting for the current operation to finish.";
                case State::Connected:
                    return "Your session is ready.";
                case State::Failed:
                    return "Check the reported error, then try again.";
                default:
                    return "Verifying the installed game version and local files.";
            }
        }

        void Add(const std::wstring& text, bool error) {
            if (entries.size() >= 512)
                entries.pop_front();
            entries.push_back({Utf8(text), Now() - origin, error});
            if (error)
                failed = true;
        }

        void Sync(const View& view) {
            if (!haveReport || previousReport.state != view.compatibility.state ||
                previousReport.detail != view.compatibility.detail) {
                if (entries.size() >= 512)
                    entries.pop_front();
                entries.push_back({view.compatibility.detail,
                                   Now() - origin,
                                   view.compatibility.state == game_compat::State::Unavailable});
                previousReport = view.compatibility;
                haveReport = true;
            }
            if (view.busy && !wasBusy) {
                wantConsole = true;
                failed = false;
                returnHint = false;
                followTail = true;
            }
            if (view.busy || view.connected || view.status != lastView.status || failed)
                startDispatched = false;
            wasBusy = view.busy;
            lastView = view;
        }

        void CloseButton() {
            const float x = canvasWidth - 82;
            if (Hit("Close", x, 34, 42, 42, resetStage == ResetStage::Closed))
                requested = Action::Close;
            closeHover = Approach(closeHover, ImGui::IsItemHovered() ? 1.f : 0.f, dt);
            Rect(x, 34, 42, 42, {.24f, .22f, .20f, closeHover * .65f}, 21);
            const auto tint = Color(Mix(muted, foreground, closeHover));
            DrawList()->AddLine(P(x + 13, 47), P(x + 29, 63), tint, 2 * scale);
            DrawList()->AddLine(P(x + 29, 47), P(x + 13, 63), tint, 2 * scale);
        }

        void Start(const View& view) {
            if (!CanStart(view) || startDispatched || wantConsole || resetStage != ResetStage::Closed ||
                requested == Action::Close)
                return;
            entries.clear();
            entries.push_back({view.compatibility.detail, Now() - origin, false});
            requested = Action::Start;
            startDispatched = true;
            failed = false;
            wantConsole = true;
            returnHint = false;
            followTail = true;
        }

        void PrimaryButton(const View& view) {
            const auto state = CurrentState(view);
            const bool enabled = CanStart(view) && !startDispatched && !wantConsole;
            const char* text = state == State::Updating      ? "Waiting"
                               : state == State::Unavailable ? "Unavailable"
                               : state == State::Checking    ? "Checking..."
                               : failed                      ? "Try again"
                                                             : "Launch";
            const bool clicked = Hit("Launch", 54, 316, 290, 66, enabled && resetStage == ResetStage::Closed);
            buttonHover = Approach(buttonHover, enabled && ImGui::IsItemHovered() ? 1.f : 0.f, dt);
            buttonPress = Approach(buttonPress, enabled && ImGui::IsItemActive() ? 1.f : 0.f, dt, 22);
            auto fill = enabled ? Mix(accent, {1, .43f, .20f, 1}, buttonHover) : panel;
            fill = Mix(fill, {.77f, .24f, .06f, 1}, buttonPress * .45f);
            const float inset = buttonPress * 1.4f;
            Rect(54 + inset, 316 + inset, 290 - 2 * inset, 66 - 2 * inset, fill, 33);
            if (!enabled)
                Stroke(54, 316, 290, 66, border, 33);
            Text(enabled ? 188.f : 199.f, 336 + buttonPress, text, 26, enabled ? foreground : muted, true, 1, true);
            if (enabled) {
                const float side = static_cast<float>(std::max(1u, static_cast<UINT>(std::lround(24 * scale))));
                const auto center = P(294, 349);
                const ImVec2 top{std::round(center.x - side * .5f) + buttonHover * 4 * scale,
                                 std::round(center.y - side * .5f) + buttonPress * scale};
                DrawList()->AddImage(reinterpret_cast<ImTextureID>(arrowIcon.Get()),
                                     top,
                                     {top.x + side, top.y + side},
                                     {0, 0},
                                     {1, 1},
                                     Color(foreground));
            }
            if (clicked)
                Start(view);
        }

        void Landing(const View& view) {
            Brand();
            const float saved = alpha;
            alpha *= stateFade;
            const bool explain = shownState == State::Updating || shownState == State::Unavailable;
            const auto* description = explain && !view.compatibility.detail.empty() ? view.compatibility.detail.c_str()
                                                                                    : Description(shownState);
            Text(54, 155, Title(shownState), 44);
            Wrapped(54, 218, 792, description, 26);
            alpha = saved;
            const auto state = view.compatibility.state == game_compat::State::Active        ? State::Active
                               : view.compatibility.state == game_compat::State::Updating    ? State::Updating
                               : view.compatibility.state == game_compat::State::Unavailable ? State::Unavailable
                                                                                             : State::Checking;
            const auto* name = StateName(state);
            const float valueWidth = Font(24)->CalcTextSizeA(24 * scale, FLT_MAX, 0, name).x / scale;
            DrawList()->AddCircleFilled(P(790 - valueWidth - 20, 57), 6 * scale, Color(StateColor(state)));
            RightText(790, 45, name, 24, foreground);
            PrimaryButton(view);
            const bool resetClicked = Hit("Reset your HWID",
                                          54,
                                          433,
                                          200,
                                          36,
                                          !view.busy && !view.connected && !startDispatched && !wantConsole &&
                                              resetStage == ResetStage::Closed);
            resetLinkHover = Approach(resetLinkHover, ImGui::IsItemHovered() ? 1.f : 0.f, dt);
            Text(54, 440, "Reset HWID", 24, Mix(muted, accent, resetLinkHover));
            if (resetClicked) {
                resetStage = ResetStage::Confirm;
                resetReadyAt = Now() + 5.;
                resetFade = 0;
                resetClosing = false;
                resetNeedsOpen = true;
                resetError.clear();
                resetConfirmHover = resetCancelHover = 0;
            }
            const auto footer = Utf8(view.subscriptionRemaining);
            Wrapped(54, 480, 650, footer.c_str(), 24, muted);
            RightText(846, 480, std::string("v") + creep_build::version, 24, muted);
        }

        void Console() {
            Text(54, 40, "Session activity", 30, foreground, false, 1, true);
            ImGui::SetCursorPos(P(54, 104));
            ImGui::PushStyleVar(ImGuiStyleVar_Alpha, alpha);
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, P(0, 0));
            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, P(0, 14));
            ImGui::PushStyleColor(ImGuiCol_ChildBg, {0, 0, 0, 0});
            ImGui::BeginChild("Log output", P(748, 382), ImGuiChildFlags_None);
            const float before = ImGui::GetScrollY(), maximum = ImGui::GetScrollMaxY();
            const auto& input = ImGui::GetIO();
            if (ImGui::IsWindowHovered() && input.MouseWheel > 0)
                followTail = false;
            if (ImGui::IsWindowHovered() && input.MouseWheel < 0 && before >= maximum - 2 * scale)
                followTail = true;
            if (ImGui::IsWindowHovered() && ImGui::IsMouseDown(ImGuiMouseButton_Left))
                followTail = before >= maximum - 2 * scale;
            const double now = Now();
            float stampWidth = 0;
            ImGui::PushFont(smallFont);
            for (const auto& entry : entries) {
                char stamp[24]{};
                sprintf_s(
                    stamp, "%02u:%02u", static_cast<unsigned>(entry.at) / 60, static_cast<unsigned>(entry.at) % 60);
                stampWidth = std::max(stampWidth, ImGui::CalcTextSize(stamp).x);
            }
            ImGui::PopFont();
            const float messageRise =
                (normalFont->FindGlyph('A')->Y0 - smallFont->FindGlyph('0')->Y0) * scale / fontScale;
            for (const auto& entry : entries) {
                const float appear = Ease(static_cast<float>(now - origin - entry.at) / .18f);
                char stamp[24]{};
                sprintf_s(
                    stamp, "%02u:%02u", static_cast<unsigned>(entry.at) / 60, static_cast<unsigned>(entry.at) % 60);
                ImGui::PushFont(smallFont);
                ImGui::PushStyleColor(ImGuiCol_Text, {muted.x, muted.y, muted.z, appear * .75f});
                ImGui::TextUnformatted(stamp);
                ImGui::PopStyleColor();
                ImGui::PopFont();
                ImGui::SameLine(stampWidth + 24 * scale);
                ImGui::SetCursorPosY(ImGui::GetCursorPosY() - messageRise);
                auto tint = entry.error ? red : foreground;
                tint.w = appear;
                ImGui::PushStyleColor(ImGuiCol_Text, tint);
                ImGui::PushTextWrapPos(730 * scale);
                ImGui::TextUnformatted(entry.text.c_str());
                ImGui::PopTextWrapPos();
                ImGui::PopStyleColor();
            }
            if (followTail && input.MouseWheel == 0) {
                const float wanted = std::max(0.f, ImGui::GetCursorPosY() - 382 * scale);
                ImGui::SetScrollY(Approach(before, wanted, dt));
            }
            ImGui::EndChild();
            ImGui::PopStyleColor();
            ImGui::PopStyleVar(3);
        }

        void ResetDialog(const View& view) {
            if (resetStage == ResetStage::Closed)
                return;
            if (resetNeedsOpen) {
                ImGui::OpenPopup("Reset HWID");
                resetNeedsOpen = false;
            }
            if (resetStage == ResetStage::Pending && view.hwidReset.revision != resetRevision) {
                resetStage = view.hwidReset.success ? ResetStage::Complete : ResetStage::Unavailable;
                resetError = view.hwidReset.error.empty()
                                 ? "Account services are unavailable. Your device binding is unchanged."
                                 : view.hwidReset.error;
            }
            resetFade = std::clamp(resetFade + dt / (resetClosing ? -.14f : .18f), 0.f, 1.f);
            Rect(0, 0, canvasWidth, canvasHeight, {0, 0, 0, .72f * Ease(resetFade)}, 22);
            ImGui::SetNextWindowPos(P(100, 80));
            ImGui::SetNextWindowSize(P(700, 380));
            ImGui::PushStyleColor(ImGuiCol_ModalWindowDimBg, {0, 0, 0, 0});
            ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, P(0, 0));
            constexpr auto flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                                   ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBackground;
            if (ImGui::BeginPopupModal("Reset HWID", nullptr, flags)) {
                if (resetClosing && resetFade == 0) {
                    ImGui::CloseCurrentPopup();
                    resetStage = ResetStage::Closed;
                } else {
                    const float saved = alpha;
                    alpha *= Ease(resetFade);
                    DrawList()->PushClipRect(P(100, 80), P(800, 460), false);
                    Rect(100, 80, 700, 380, background, 22);
                    Stroke(101, 81, 698, 378, border, 21);
                    const bool unavailable = resetStage == ResetStage::Unavailable,
                               complete = resetStage == ResetStage::Complete;
                    Text(132,
                         116,
                         complete      ? "Device unlinked"
                         : unavailable ? "Reset unavailable"
                                       : "Reset your HWID?",
                         34);
                    if (complete) {
                        Wrapped(132,
                                174,
                                636,
                                "Your license is ready to activate on another PC. All previous sessions have ended.",
                                26);
                        Text(132, 260, "Your subscription expiry is unchanged.", 24, muted);
                    } else if (unavailable) {
                        Wrapped(132, 174, 636, resetError.c_str(), 26);
                    } else {
                        Wrapped(
                            132, 174, 636, "Unlink your license from this PC. Keep your key to activate it again.", 26);
                        Text(132, 248, "Your subscription expiry stays the same.", 24, muted);
                        Wrapped(132, 286, 636, "Once every 30 days. All active sessions will end.", 24, muted);
                    }
                    const auto seconds = static_cast<int>(std::ceil(std::max(0., resetReadyAt - Now())));
                    const bool canReset = resetStage == ResetStage::Confirm && !resetClosing && Now() >= resetReadyAt;
                    char label[32]{};
                    if (resetStage == ResetStage::Pending)
                        sprintf_s(label, "Resetting...");
                    else if (seconds > 0)
                        sprintf_s(label, "Reset HWID (%d)", seconds);
                    else
                        sprintf_s(label, "Reset HWID");
                    if (!complete && !unavailable) {
                        const bool confirmed = Hit("Confirm reset", 132, 368, 294, 60, canReset);
                        resetConfirmHover =
                            Approach(resetConfirmHover, canReset && ImGui::IsItemHovered() ? 1.f : 0.f, dt);
                        Rect(132,
                             368,
                             294,
                             60,
                             canReset ? Mix(accent, {1, .43f, .2f, 1}, resetConfirmHover) : panel,
                             30);
                        Text(279, 385, label, 26, canReset ? foreground : muted, true, 1, true);
                        if (confirmed) {
                            resetStage = ResetStage::Pending;
                            resetRevision = view.hwidReset.revision;
                            requested = Action::ResetHwid;
                        }
                    }
                    const bool cancelled =
                        Hit("Cancel reset", 530, 368, 238, 60, !resetClosing && resetStage != ResetStage::Pending);
                    if (ImGui::IsWindowAppearing())
                        ImGui::SetItemDefaultFocus();
                    resetCancelHover = Approach(resetCancelHover, ImGui::IsItemHovered() ? 1.f : 0.f, dt);
                    Rect(530, 368, 238, 60, Mix(background, panel, resetCancelHover), 30);
                    Stroke(530, 368, 238, 60, border, 30);
                    Text(649, 385, complete || unavailable ? "Done" : "Cancel", 26, foreground, true, 1, true);
                    if (cancelled)
                        resetClosing = true;
                    DrawList()->PopClipRect();
                    alpha = saved;
                }
                ImGui::EndPopup();
            }
            ImGui::PopStyleVar();
            ImGui::PopStyleColor();
        }

        float updateProgress{};

        void UpdatePage(const View& view) {
            Brand();
            const bool error = view.update.state == updates::State::Failed;
            Text(54,
                 155,
                 error                                           ? "Update interrupted"
                 : view.update.state == updates::State::Checking ? "Getting things ready"
                                                                 : "Updating SHRIMP",
                 40);
            Wrapped(54, 218, 792, view.update.message.c_str(), 26, error ? amber : muted);
            if (error) {
                if (Hit("Retry update", 54, 316, 290, 66))
                    requested = Action::RetryUpdate;
                const bool hovered = ImGui::IsItemHovered();
                Rect(54, 316, 290, 66, hovered ? ImVec4{1, .43f, .2f, 1} : accent, 33);
                Text(199, 336, "Try again", 26, foreground, true, 1, true);
            } else {
                updateProgress = Approach(updateProgress, view.update.progress, dt, 7);
                Rect(54, 335, 792, 4, panel, 2);
                if (view.update.state == updates::State::Checking) {
                    const float x = 54 + (1 + std::sin(elapsed * 2.2f)) * .5f * 632;
                    Rect(x, 335, 160, 4, accent, 2);
                } else
                    Rect(54, 335, std::max(4.f, 792 * updateProgress), 4, accent, 2);
            }
            RightText(846, 480, std::string("v") + creep_build::version, 24, muted);
        }

        void Draw(const View& view) {
            alpha = screen == Screen::Splash ? 1.f : Ease(screenFade);
            ImGui::SetNextWindowPos({0, 0});
            ImGui::SetNextWindowSize({static_cast<float>(width), static_cast<float>(height)});
            ImGui::Begin("Launcher",
                         nullptr,
                         ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                             ImGuiWindowFlags_NoScrollWithMouse | ImGuiWindowFlags_NoBringToFrontOnFocus |
                             ImGuiWindowFlags_NoBackground);
            if (screen == Screen::Splash) {
                Splash();
                ImGui::End();
                return;
            }
            Rect(0, 0, canvasWidth, canvasHeight, background, 22);
            if (view.update.state != updates::State::Current) {
                UpdatePage(view);
                CloseButton();
                Stroke(.5f, .5f, canvasWidth - 1, canvasHeight - 1, border, 22);
                ImGui::End();
                return;
            }
            if (screen == Screen::License) {
                License(view);
                CloseButton();
                Stroke(.5f, .5f, canvasWidth - 1, canvasHeight - 1, border, 22);
                ImGui::End();
                return;
            }
            const auto state = CurrentState(view);
            if (shownState != state) {
                stateFade = std::max(0.f, stateFade - dt * 10);
                if (stateFade == 0)
                    shownState = state;
            } else
                stateFade = std::min(1.f, stateFade + dt * 8);
            if (console != wantConsole) {
                pageFade = std::max(0.f, pageFade - dt / 0.14f);
                if (pageFade == 0)
                    console = wantConsole;
            } else
                pageFade = std::min(1.f, pageFade + dt / 0.20f);
            const float saved = alpha;
            alpha *= Ease(pageFade);
            if (console)
                Console();
            else
                Landing(view);
            alpha = saved;
            CloseButton();
            Stroke(.5f, .5f, windowWidth - 1, windowHeight - 1, border, 22);
            ResetDialog(view);
            ImGui::End();
        }

        Action Render(const View& view) {
            if (!ready || IsIconic(window))
                return Action::None;
            if (occluded) {
                const auto result = swap->Present(0, DXGI_PRESENT_TEST);
                if (result == DXGI_STATUS_OCCLUDED)
                    return Action::None;
                Check(result, "Resume launcher");
                occluded = false;
                return Action::None;
            }
            Resize();
            const double now = Now();
            dt = static_cast<float>(std::clamp(now - last, 0., .10));
            last = now;
            elapsed = static_cast<float>(now - origin);
            requested = Action::None;
            Sync(view);
            AdvanceScreen(view, now);
            if (escapeQueued) {
                if (resetStage != ResetStage::Closed)
                    resetClosing = true;
                else if (wantConsole && !view.busy && !view.connected && !startDispatched)
                    wantConsole = false;
                else
                    requested = Action::Close;
                escapeQueued = false;
            }
            ImGui::SetCurrentContext(gui);
            ImGui::GetIO().FontGlobalScale = scale / fontScale;
            ImGui::GetStyle().ScrollbarSize = 3 * scale;
            ImGui_ImplDX11_NewFrame();
            ImGui_ImplWin32_NewFrame();
            ImGui::NewFrame();
            Draw(view);
            ImGui::Render();
            auto* target = back.Get();
            context->OMSetRenderTargets(1, &target, nullptr);
            const float clear[4]{};
            context->ClearRenderTargetView(target, clear);
            ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
            const auto result = swap->Present(1, 0);
            occluded = result == DXGI_STATUS_OCCLUDED;
            Check(result, "Present launcher");
            return requested;
        }
    };

    Interface::Interface() : impl(std::make_unique<Impl>()) {}

    Interface::~Interface() = default;

    bool Interface::Initialize(HWND window, HINSTANCE instance, std::string& error) {
        try {
            impl->Initialize(window, instance);
            return true;
        } catch (const std::exception& e) {
            error = e.what();
            return false;
        }
    }

    LRESULT Interface::Message(HWND window, UINT message, WPARAM wp, LPARAM lp) {
        if (!impl->ready)
            return 0;
        ImGui::SetCurrentContext(impl->gui);
        return ImGui_ImplWin32_WndProcHandler(window, message, wp, lp);
    }

    bool Interface::Key(WPARAM key, bool repeat) {
        if (!impl->ready || repeat)
            return false;
        if (key == VK_ESCAPE) {
            impl->escapeQueued = true;
            return true;
        }
        return false;
    }

    Action Interface::Render(const View& view) {
        return impl->Render(view);
    }

    HANDLE Interface::FrameEvent() const {
        return impl->occluded ? nullptr : impl->frameEvent;
    }

    DWORD Interface::FrameWaitTimeout() const {
        return impl->occluded ? 100 : impl->frameEvent ? INFINITE : 0;
    }

    bool Interface::IsModalOpen() const {
        return impl->resetStage != Impl::ResetStage::Closed;
    }

    LRESULT Interface::HitTest(POINT point) const {
        if (IsModalOpen() || impl->screen == Impl::Screen::Splash)
            return HTCLIENT;
        return point.y >= 0 && point.y < 96 * impl->scale && point.x < (impl->canvasWidth - 90) * impl->scale
                   ? HTCAPTION
                   : HTCLIENT;
    }

    SIZE Interface::LogicalSize() const {
        return {static_cast<LONG>(impl->canvasWidth), static_cast<LONG>(impl->canvasHeight)};
    }

    void Interface::Log(const std::wstring& text, bool error) {
        impl->Add(text, error);
    }

    std::string Interface::TakeLicenseKey() {
        std::string key = impl->licenseKey;
        SecureZeroMemory(impl->licenseKey, sizeof(impl->licenseKey));
        return key;
    }
}
