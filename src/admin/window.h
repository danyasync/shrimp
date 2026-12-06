#pragma once
#include "brand_logo.h"
#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"
#include <dcomp.h>
#include <dxgi1_3.h>
#include <d2d1_3.h>
#include <d2d1svg.h>
#include <chrono>

namespace shrimp_tools {
    using Microsoft::WRL::ComPtr;
    inline constexpr ImVec4 ink{.965f, .942f, .922f, 1}, dim{.64f, .61f, .59f, 1}, orange{1, .357f, .122f, 1},
        surface{.078f, .074f, .074f, 1}, raised{.106f, .10f, .096f, 1}, lineColor{.22f, .207f, .196f, 1},
        danger{.97f, .40f, .39f, 1}, success{.40f, .78f, .58f, 1};

    inline ImVec4 Blend(ImVec4 a, ImVec4 b, float t) {
        return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, a.w + (b.w - a.w) * t};
    }

    inline float Approach(float a, float b, float dt, float speed = 18.f) {
        return a + (b - a) * (1 - std::exp(-dt * speed));
    }

    inline void Check(HRESULT value) {
        if (FAILED(value))
            throw std::runtime_error("Unable to initialize the SHRIMP TOOLS interface");
    }

    struct ToolsWindow {
        HWND window{};
        float scale = 1, fontScale = 1, dt{}, logicalWidth = 420, logicalHeight = 450;
        int width{}, height{};
        ImFont *regular{}, *semibold{}, *heading{}, *captionFont{}, *keyFont{};
        ComPtr<ID3D11Device> device;
        ComPtr<ID3D11DeviceContext> context;
        ComPtr<IDXGISwapChain1> swap;
        ComPtr<ID3D11RenderTargetView> target;
        ComPtr<IDCompositionDevice> composition;
        ComPtr<IDCompositionTarget> compositionTarget;
        ComPtr<IDCompositionVisual> visual;
        ComPtr<ID3D11ShaderResourceView> logo, icons, arrow;
        float logoAspect = 1, arrowAspect = 1;
        std::chrono::steady_clock::time_point last = std::chrono::steady_clock::now();
        bool initialized{};

        ~ToolsWindow() {
            if (initialized) {
                ImGui_ImplDX11_Shutdown();
                ImGui_ImplWin32_Shutdown();
                ImGui::DestroyContext();
            }
            if (compositionTarget)
                compositionTarget->SetRoot(nullptr);
        }

        ImVec2 P(float x, float y) const {
            return {x * scale, y * scale};
        }

        ImU32 C(ImVec4 color) const {
            color.w *= ImGui::GetStyle().Alpha;
            return ImGui::ColorConvertFloat4ToU32(color);
        }

        void Assets() {
            ComPtr<IWICImagingFactory> factory;
            Check(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory)));
            const auto mask = brand_logo::Load(
                GetModuleHandleW(nullptr), 104, factory.Get(), static_cast<UINT>(std::lround(42 * scale)));
            logo = brand_logo::Texture(device.Get(), mask);
            logoAspect = static_cast<float>(mask.width) / static_cast<float>(mask.height);
            auto arrowMask = brand_logo::Load(GetModuleHandleW(nullptr),
                                              202,
                                              factory.Get(),
                                              std::max(24u, static_cast<UINT>(std::lround(24 * scale))));
            for (size_t i = 0; i < arrowMask.pixels.size(); i += 4)
                arrowMask.pixels[i] = arrowMask.pixels[i + 1] = arrowMask.pixels[i + 2] = 255;
            arrow = brand_logo::Texture(device.Get(), arrowMask);
            arrowAspect = static_cast<float>(arrowMask.width) / static_cast<float>(arrowMask.height);
            const HINSTANCE module = GetModuleHandleW(nullptr);
            const HRSRC resource = FindResourceW(module, MAKEINTRESOURCEW(201), RT_RCDATA);
            if (!resource)
                throw std::runtime_error("Tool icons are missing");
            const auto bytes = SizeofResource(module, resource);
            const void* data = LockResource(LoadResource(module, resource));
            ComPtr<IStream> stream;
            Check(CreateStreamOnHGlobal(nullptr, TRUE, &stream));
            ULONG written{};
            Check(stream->Write(data, bytes, &written));
            if (written != bytes)
                throw std::runtime_error("Tool icons could not be read");
            LARGE_INTEGER zero{};
            Check(stream->Seek(zero, STREAM_SEEK_SET, nullptr));
            ComPtr<IDXGIDevice> dxgi;
            Check(device.As(&dxgi));
            ComPtr<ID2D1Factory1> d2dFactory;
            Check(D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, IID_PPV_ARGS(&d2dFactory)));
            ComPtr<ID2D1Device> d2dDevice;
            Check(d2dFactory->CreateDevice(dxgi.Get(), &d2dDevice));
            ComPtr<ID2D1DeviceContext> base;
            Check(d2dDevice->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &base));
            ComPtr<ID2D1DeviceContext5> svgContext;
            Check(base.As(&svgContext));
            const UINT cell = std::max(24u, static_cast<UINT>(std::lround(48 * scale))), w = cell * 5, h = cell * 4;
            D3D11_TEXTURE2D_DESC desc{};
            desc.Width = w;
            desc.Height = h;
            desc.MipLevels = desc.ArraySize = 1;
            desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
            desc.SampleDesc.Count = 1;
            desc.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
            ComPtr<ID3D11Texture2D> texture;
            Check(device->CreateTexture2D(&desc, nullptr, &texture));
            ComPtr<IDXGISurface> textureSurface;
            Check(texture.As(&textureSurface));
            const auto props = D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET | D2D1_BITMAP_OPTIONS_CANNOT_DRAW,
                                                       D2D1::PixelFormat(desc.Format, D2D1_ALPHA_MODE_PREMULTIPLIED));
            ComPtr<ID2D1Bitmap1> bitmap;
            Check(svgContext->CreateBitmapFromDxgiSurface(textureSurface.Get(), &props, &bitmap));
            svgContext->SetTarget(bitmap.Get());
            ComPtr<ID2D1SvgDocument> document;
            Check(svgContext->CreateSvgDocument(
                stream.Get(), D2D1::SizeF(static_cast<float>(w), static_cast<float>(h)), &document));
            ComPtr<ID2D1SvgElement> root;
            document->GetRoot(&root);
            Check(root->SetAttributeValue(L"width",
                                          D2D1_SVG_LENGTH{static_cast<float>(w), D2D1_SVG_LENGTH_UNITS_NUMBER}));
            Check(root->SetAttributeValue(L"height",
                                          D2D1_SVG_LENGTH{static_cast<float>(h), D2D1_SVG_LENGTH_UNITS_NUMBER}));
            svgContext->BeginDraw();
            svgContext->Clear(D2D1::ColorF(0, 0, 0, 0));
            svgContext->DrawSvgDocument(document.Get());
            Check(svgContext->EndDraw());
            svgContext->SetTarget(nullptr);
            desc.Usage = D3D11_USAGE_STAGING;
            desc.BindFlags = 0;
            desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
            ComPtr<ID3D11Texture2D> staging;
            Check(device->CreateTexture2D(&desc, nullptr, &staging));
            context->CopyResource(staging.Get(), texture.Get());
            D3D11_MAPPED_SUBRESOURCE mapped{};
            Check(context->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped));
            brand_logo::Mask atlas;
            atlas.width = w;
            atlas.height = h;
            atlas.pixels.resize(static_cast<size_t>(w) * h * 4);
            for (UINT y = 0; y < h; ++y)
                for (UINT x = 0; x < w; ++x) {
                    auto* pixel = atlas.pixels.data() + (static_cast<size_t>(y) * w + x) * 4;
                    pixel[0] = pixel[1] = pixel[2] = 255;
                    pixel[3] =
                        static_cast<const BYTE*>(mapped.pData)[static_cast<size_t>(y) * mapped.RowPitch + x * 4 + 3];
                }
            context->Unmap(staging.Get(), 0);
            icons = brand_logo::Texture(device.Get(), atlas);
        }

        void Resize() {
            RECT r{};
            GetClientRect(window, &r);
            if (r.right <= 0 || r.bottom <= 0 || (r.right == width && r.bottom == height))
                return;
            context->OMSetRenderTargets(0, nullptr, nullptr);
            target.Reset();
            Check(swap->ResizeBuffers(
                0, static_cast<UINT>(r.right), static_cast<UINT>(r.bottom), DXGI_FORMAT_UNKNOWN, 0));
            ComPtr<ID3D11Texture2D> back;
            Check(swap->GetBuffer(0, IID_PPV_ARGS(&back)));
            Check(device->CreateRenderTargetView(back.Get(), nullptr, &target));
            width = r.right;
            height = r.bottom;
            const float previous = scale;
            scale = std::min(static_cast<float>(width) / logicalWidth, static_cast<float>(height) / logicalHeight);
            if (initialized && std::abs(previous - scale) > .001f)
                Assets();
        }

        void Canvas(bool workspace) {
            const float w = workspace ? 1080.f : 420.f, h = workspace ? 740.f : 450.f;
            if (logicalWidth == w && logicalHeight == h)
                return;
            const float previousScale = scale;
            logicalWidth = w;
            logicalHeight = h;
            RECT r{};
            GetWindowRect(window, &r);
            MONITORINFO monitor{sizeof(monitor)};
            GetMonitorInfoW(MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST), &monitor);
            const auto& area = monitor.rcWork;
            const float fit = std::min({previousScale,
                                        static_cast<float>(area.right - area.left - 24) / w,
                                        static_cast<float>(area.bottom - area.top - 24) / h});
            const int nw = static_cast<int>(std::lround(w * fit)), nh = static_cast<int>(std::lround(h * fit));
            const int x = std::clamp(static_cast<int>((r.left + r.right - nw) / 2),
                                     static_cast<int>(area.left + 12),
                                     static_cast<int>(area.right - nw - 12));
            const int y = std::clamp(static_cast<int>((r.top + r.bottom - nh) / 2),
                                     static_cast<int>(area.top + 12),
                                     static_cast<int>(area.bottom - nh - 12));
            SetWindowPos(window, nullptr, x, y, nw, nh, SWP_NOZORDER | SWP_NOACTIVATE);
            Resize();
        }

        void Initialize(HWND hwnd) {
            window = hwnd;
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
            Check(hr);
            ComPtr<IDXGIDevice> dxgi;
            ComPtr<IDXGIAdapter> adapter;
            ComPtr<IDXGIFactory2> factory;
            Check(device.As(&dxgi));
            Check(dxgi->GetAdapter(&adapter));
            Check(adapter->GetParent(IID_PPV_ARGS(&factory)));
            DXGI_SWAP_CHAIN_DESC1 desc{};
            desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
            desc.SampleDesc.Count = 1;
            desc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
            desc.BufferCount = 2;
            desc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_SEQUENTIAL;
            desc.Scaling = DXGI_SCALING_STRETCH;
            desc.AlphaMode = DXGI_ALPHA_MODE_PREMULTIPLIED;
            RECT r{};
            GetClientRect(window, &r);
            desc.Width = static_cast<UINT>(r.right);
            desc.Height = static_cast<UINT>(r.bottom);
            Check(factory->CreateSwapChainForComposition(device.Get(), &desc, nullptr, &swap));
            Check(DCompositionCreateDevice(dxgi.Get(), IID_PPV_ARGS(&composition)));
            Check(composition->CreateTargetForHwnd(window, TRUE, &compositionTarget));
            Check(composition->CreateVisual(&visual));
            Check(visual->SetContent(swap.Get()));
            Check(compositionTarget->SetRoot(visual.Get()));
            Check(composition->Commit());
            Resize();
            fontScale = scale;
            Assets();
            ImGui::CreateContext();
            auto& io = ImGui::GetIO();
            io.IniFilename = nullptr;
            io.LogFilename = nullptr;
            io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
            const auto load = [&](int id, float size) {
                const auto res = FindResourceW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(id), RT_RCDATA);
                if (!res)
                    throw std::runtime_error("Tool font missing");
                ImFontConfig config;
                config.FontDataOwnedByAtlas = false;
                config.OversampleH = config.OversampleV = 2;
                static constexpr ImWchar glyphs[] = {
                    0x0020, 0x00FF, 0x0400, 0x052F, 0x2000, 0x206F, 0x2DE0, 0x2DFF, 0xA640, 0xA69F, 0};
                auto* f =
                    io.Fonts->AddFontFromMemoryTTF(LockResource(LoadResource(GetModuleHandleW(nullptr), res)),
                                                   static_cast<int>(SizeofResource(GetModuleHandleW(nullptr), res)),
                                                   size * fontScale,
                                                   &config,
                                                   glyphs);
                if (!f)
                    throw std::runtime_error("Tool font failed");
                return f;
            };
            regular = load(101, 16);
            semibold = load(105, 16);
            heading = load(105, 32);
            captionFont = load(101, 13);
            keyFont = load(101, 18);
            io.FontDefault = regular;
            ImGui::StyleColorsDark();
            auto& style = ImGui::GetStyle();
            style.WindowPadding = {0, 0};
            style.WindowBorderSize = 0;
            style.WindowRounding = 0;
            style.FrameRounding = 8;
            style.ScrollbarRounding = 4;
            style.Colors[ImGuiCol_Text] = ink;
            style.Colors[ImGuiCol_TextDisabled] = dim;
            style.Colors[ImGuiCol_WindowBg] = surface;
            style.Colors[ImGuiCol_ChildBg] = surface;
            style.Colors[ImGuiCol_FrameBg] = raised;
            style.Colors[ImGuiCol_FrameBgHovered] = {.14f, .13f, .12f, 1};
            style.Colors[ImGuiCol_FrameBgActive] = {.16f, .14f, .13f, 1};
            style.Colors[ImGuiCol_Border] = lineColor;
            style.Colors[ImGuiCol_CheckMark] = orange;
            style.Colors[ImGuiCol_NavCursor] = orange;
            style.Colors[ImGuiCol_Header] = {.23f, .14f, .1f, 1};
            style.Colors[ImGuiCol_HeaderHovered] = {.21f, .17f, .14f, 1};
            style.Colors[ImGuiCol_HeaderActive] = {.27f, .17f, .11f, 1};
            style.Colors[ImGuiCol_Button] = raised;
            style.Colors[ImGuiCol_ButtonHovered] = {.18f, .16f, .14f, 1};
            style.Colors[ImGuiCol_ButtonActive] = {.24f, .18f, .14f, 1};
            style.Colors[ImGuiCol_TableHeaderBg] = {.10f, .095f, .09f, 1};
            style.Colors[ImGuiCol_TableBorderLight] = lineColor;
            style.Colors[ImGuiCol_TableBorderStrong] = lineColor;
            style.Colors[ImGuiCol_TableRowBgAlt] = {1, 1, 1, .018f};
            style.Colors[ImGuiCol_ScrollbarBg] = {0, 0, 0, 0};
            style.Colors[ImGuiCol_ScrollbarGrab] = {.3f, .27f, .24f, 1};
            style.Colors[ImGuiCol_PopupBg] = raised;
            style.Colors[ImGuiCol_TextSelectedBg] = {.25f, .15f, .095f, 1};
            if (!ImGui_ImplWin32_Init(window) || !ImGui_ImplDX11_Init(device.Get(), context.Get()))
                throw std::runtime_error("Tool UI backend unavailable");
            initialized = true;
        }

        void Begin() {
            Resize();
            const auto now = std::chrono::steady_clock::now();
            dt = std::clamp(std::chrono::duration<float>(now - last).count(), 0.f, .1f);
            last = now;
            ImGui::GetIO().FontGlobalScale = scale / fontScale;
            auto& style = ImGui::GetStyle();
            style.WindowPadding = P(12, 10);
            style.FramePadding = P(12, 10);
            style.ItemSpacing = P(10, 10);
            style.CellPadding = P(10, 10);
            style.ScrollbarSize = 5 * scale;
            style.FrameRounding = 9 * scale;
            style.PopupRounding = 12 * scale;
            style.PopupBorderSize = scale;
            ImGui_ImplDX11_NewFrame();
            ImGui_ImplWin32_NewFrame();
            ImGui::NewFrame();
            ImGui::SetNextWindowPos({0, 0});
            ImGui::SetNextWindowSize({static_cast<float>(width), static_cast<float>(height)});
            ImGui::Begin("SHRIMP TOOLS",
                         nullptr,
                         ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBackground |
                             ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoScrollWithMouse);
            Rect(0, 0, logicalWidth, logicalHeight, surface, 22);
            Stroke(.5f, .5f, logicalWidth - 1, logicalHeight - 1, lineColor, 22);
        }

        void End() {
            ImGui::End();
            ImGui::Render();
            auto* view = target.Get();
            context->OMSetRenderTargets(1, &view, nullptr);
            const float clear[4]{};
            context->ClearRenderTargetView(view, clear);
            ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
            Check(swap->Present(1, 0));
        }

        void Rect(float x, float y, float w, float h, ImVec4 color, float radius = 10) {
            ImGui::GetWindowDrawList()->AddRectFilled(P(x, y), P(x + w, y + h), C(color), radius * scale);
        }

        void Stroke(float x, float y, float w, float h, ImVec4 color = lineColor, float radius = 10) {
            ImGui::GetWindowDrawList()->AddRect(P(x, y), P(x + w, y + h), C(color), radius * scale, 0, scale);
        }

        void Text(float x, float y, const std::string& text, float size = 16, ImVec4 color = ink, bool bold = false) {
            ImFont* font = size >= 26 ? heading : bold ? semibold : size <= 13 ? captionFont : regular;
            ImGui::GetWindowDrawList()->AddText(font, size * scale, P(x, y), C(color), text.c_str());
        }

        void Wrapped(float x, float y, float wrapWidth, const std::string& text, float size = 16, ImVec4 color = dim) {
            ImGui::GetWindowDrawList()->AddText(
                regular, size * scale, P(x, y), C(color), text.c_str(), nullptr, wrapWidth * scale);
        }

        void Icon(int id, float x, float y, float size = 20, ImVec4 color = ink) {
            const float col = static_cast<float>(id % 5), row = static_cast<float>(id / 5);
            ImGui::GetWindowDrawList()->AddImage(reinterpret_cast<ImTextureID>(icons.Get()),
                                                 P(x, y),
                                                 P(x + size, y + size),
                                                 {col / 5, row / 4},
                                                 {(col + 1) / 5, (row + 1) / 4},
                                                 C(color));
        }

        void Arrow(float x, float y, float size, float angle) {
            const float halfWidth = size * .5f, halfHeight = halfWidth / arrowAspect, c = std::cos(angle),
                        s = std::sin(angle);
            const ImVec2 corners[] = {
                {-halfWidth, -halfHeight}, {halfWidth, -halfHeight}, {halfWidth, halfHeight}, {-halfWidth, halfHeight}};
            ImVec2 points[4]{};
            for (int i = 0; i < 4; ++i)
                points[i] = P(x + corners[i].x * c - corners[i].y * s, y + corners[i].x * s + corners[i].y * c);
            ImGui::GetWindowDrawList()->AddImageQuad(reinterpret_cast<ImTextureID>(arrow.Get()),
                                                     points[0],
                                                     points[1],
                                                     points[2],
                                                     points[3],
                                                     {0, 0},
                                                     {1, 0},
                                                     {1, 1},
                                                     {0, 1},
                                                     C(dim));
        }

        void Brand(float x = 32, float y = 25) {
            ImGui::GetWindowDrawList()->AddImage(reinterpret_cast<ImTextureID>(logo.Get()),
                                                 P(x, y),
                                                 P(x + 36 * logoAspect, y + 36),
                                                 {0, 0},
                                                 {1, 1},
                                                 IM_COL32_WHITE);
            Text(x + 49, y + 7, "SHRIMP TOOLS", 20, ink, true);
        }
    };
}
