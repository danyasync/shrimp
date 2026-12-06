#pragma once
#include "brand_logo.h"
#include <array>
#include <cstring>
#include "imgui.h"

namespace shrimp {
    class AimIcons {
    public:
        struct Spec {
            int resource;
            unsigned extent;
        };

        static constexpr std::array<Spec, 31> files{{{211, 18},
                                                     {213, 17},
                                                     {214, 15},
                                                     {216, 19},
                                                     {217, 19},
                                                     {218, 18},
                                                     {219, 19},
                                                     {220, 17},
                                                     {221, 17},
                                                     {222, 17},
                                                     {223, 17},
                                                     {224, 20},
                                                     {225, 17},
                                                     {228, 17},
                                                     {300, 18},
                                                     {301, 18},
                                                     {302, 18},
                                                     {303, 18},
                                                     {304, 18},
                                                     {305, 19},
                                                     {306, 19},
                                                     {307, 19},
                                                     {308, 18},
                                                     {309, 18},
                                                     {310, 18},
                                                     {311, 18},
                                                     {312, 18},
                                                     {313, 18},
                                                     {314, 19},
                                                     {315, 18},
                                                     {316, 18}}};

        ID3D11ShaderResourceView* Get(int resource) const {
            for (size_t i = 0; i < files.size(); ++i)
                if (files[i].resource == resource)
                    return textures[i].Get();
            return nullptr;
        }

        bool Load(int resource, const BYTE* data, UINT length, ID3D11Device* device, IWICImagingFactory* wic) {
            const auto spec = std::find_if(files.begin(), files.end(), [resource](Spec item) {
                return item.resource == resource;
            });
            if (spec == files.end() || !data || !length || !device || !wic)
                return false;
            using Microsoft::WRL::ComPtr;
            ComPtr<IWICStream> stream;
            ComPtr<IWICBitmapDecoder> decoder;
            ComPtr<IWICBitmapFrameDecode> frame;
            ComPtr<IWICFormatConverter> converter;
            if (FAILED(wic->CreateStream(&stream)) ||
                FAILED(stream->InitializeFromMemory(const_cast<BYTE*>(data), length)) ||
                FAILED(wic->CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnLoad, &decoder)) ||
                FAILED(decoder->GetFrame(0, &frame)) || FAILED(wic->CreateFormatConverter(&converter)) ||
                FAILED(converter->Initialize(frame.Get(),
                                             GUID_WICPixelFormat32bppRGBA,
                                             WICBitmapDitherTypeNone,
                                             nullptr,
                                             0,
                                             WICBitmapPaletteTypeCustom)))
                return false;
            UINT width{}, height{};
            if (FAILED(converter->GetSize(&width, &height)) || !width || !height || width > 2048 || height > 2048)
                return false;
            std::vector<BYTE> pixels(static_cast<size_t>(width) * height * 4);
            if (FAILED(converter->CopyPixels(nullptr, width * 4, static_cast<UINT>(pixels.size()), pixels.data())))
                return false;
            bool hasAlpha = false;
            for (size_t i = 3; i < pixels.size(); i += 4)
                hasAlpha |= pixels[i] != 255;
            UINT left = width, right{}, top = height, bottom{};
            for (UINT y = 0; y < height; ++y)
                for (UINT x = 0; x < width; ++x) {
                    auto* pixel = pixels.data() + (static_cast<size_t>(y) * width + x) * 4;
                    if (!hasAlpha)
                        pixel[3] = static_cast<BYTE>(255 - (pixel[0] + pixel[1] + pixel[2]) / 3);
                    pixel[0] = pixel[1] = pixel[2] = 255;
                    if (pixel[3] < 8)
                        continue;
                    left = std::min(left, x);
                    right = std::max(right, x + 1);
                    top = std::min(top, y);
                    bottom = std::max(bottom, y + 1);
                }
            if (left >= right || top >= bottom)
                return false;
            constexpr UINT side = 256;
            const float ratio = static_cast<float>(spec->extent) * (static_cast<float>(side) / 20.f) /
                                static_cast<float>(std::max(right - left, bottom - top));
            const UINT w = std::max(1u, static_cast<UINT>(std::lround(static_cast<float>(right - left) * ratio)));
            const UINT h = std::max(1u, static_cast<UINT>(std::lround(static_cast<float>(bottom - top) * ratio)));
            WICRect rect{static_cast<INT>(left),
                         static_cast<INT>(top),
                         static_cast<INT>(right - left),
                         static_cast<INT>(bottom - top)};
            ComPtr<IWICBitmap> bitmap;
            ComPtr<IWICBitmapClipper> cropped;
            ComPtr<IWICBitmapScaler> filtered;
            if (FAILED(wic->CreateBitmapFromMemory(width,
                                                   height,
                                                   GUID_WICPixelFormat32bppRGBA,
                                                   width * 4,
                                                   static_cast<UINT>(pixels.size()),
                                                   pixels.data(),
                                                   &bitmap)) ||
                FAILED(wic->CreateBitmapClipper(&cropped)) || FAILED(cropped->Initialize(bitmap.Get(), &rect)) ||
                FAILED(wic->CreateBitmapScaler(&filtered)) ||
                FAILED(filtered->Initialize(cropped.Get(), w, h, WICBitmapInterpolationModeFant)))
                return false;
            std::vector<BYTE> coverage(static_cast<size_t>(w) * h * 4);
            if (FAILED(filtered->CopyPixels(nullptr, w * 4, static_cast<UINT>(coverage.size()), coverage.data())))
                return false;
            brand_logo::Mask canvas{side, side, std::vector<BYTE>(side * side * 4, 255)};
            for (size_t i = 3; i < canvas.pixels.size(); i += 4)
                canvas.pixels[i] = 0;
            const UINT x0 = (side - w) / 2, y0 = (side - h) / 2;
            for (UINT y = 0; y < h; ++y)
                for (UINT x = 0; x < w; ++x)
                    canvas.pixels[((y + y0) * side + x + x0) * 4 + 3] = coverage[(y * w + x) * 4 + 3];
            D3D11_TEXTURE2D_DESC description{};
            description.Width = description.Height = side;
            description.ArraySize = 1;
            description.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
            description.SampleDesc.Count = 1;
            description.Usage = D3D11_USAGE_DEFAULT;
            description.BindFlags = D3D11_BIND_SHADER_RESOURCE | D3D11_BIND_RENDER_TARGET;
            description.MiscFlags = D3D11_RESOURCE_MISC_GENERATE_MIPS;
            ComPtr<ID3D11Texture2D> texture;
            ComPtr<ID3D11ShaderResourceView> view;
            if (FAILED(device->CreateTexture2D(&description, nullptr, &texture)) ||
                FAILED(device->CreateShaderResourceView(texture.Get(), nullptr, &view)))
                return false;
            ComPtr<ID3D11DeviceContext> context;
            device->GetImmediateContext(&context);
            context->UpdateSubresource(texture.Get(), 0, nullptr, canvas.pixels.data(), side * 4, 0);
            context->GenerateMips(view.Get());
            textures[static_cast<size_t>(spec - files.begin())] = std::move(view);
            return true;
        }

    private:
        std::array<Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>, files.size()> textures;
    };

    inline void DrawGearIcon(ImDrawList* draw,
                             ID3D11ShaderResourceView* texture,
                             ImVec2 center,
                             float side,
                             ImVec4 muted,
                             ImVec4 accent,
                             ImGuiID id,
                             bool open,
                             bool hovered,
                             float opacity) {
        auto* state = ImGui::GetStateStorage();
        const float dt = std::min(ImGui::GetIO().DeltaTime, .05f);
        float spin = state->GetFloat(id ^ 0xa7031u, 0.f), light = state->GetFloat(id ^ 0xa7032u, 0.f);
        spin += ((open ? 1.f : 0.f) - spin) * (1.f - std::exp(-11.f * dt));
        light += ((open || hovered ? 1.f : 0.f) - light) * (1.f - std::exp(-18.f * dt));
        state->SetFloat(id ^ 0xa7031u, spin);
        state->SetFloat(id ^ 0xa7032u, light);
        if (!texture)
            return;
        const float angle = spin * IM_PI * 1.25f, c = std::cos(angle), s = std::sin(angle), half = side * .5f;
        ImVec2 points[]{{-half, -half}, {half, -half}, {half, half}, {-half, half}};
        for (auto& p : points) {
            const float x = p.x, y = p.y;
            p = {center.x + x * c - y * s, center.y + x * s + y * c};
        }
        const ImVec4 tint{muted.x + (accent.x - muted.x) * light,
                          muted.y + (accent.y - muted.y) * light,
                          muted.z + (accent.z - muted.z) * light,
                          (muted.w + (accent.w - muted.w) * light) * opacity};
        draw->AddImageQuad(reinterpret_cast<ImTextureID>(texture),
                           points[0],
                           points[1],
                           points[2],
                           points[3],
                           {0, 0},
                           {1, 0},
                           {1, 1},
                           {0, 1},
                           ImGui::ColorConvertFloat4ToU32(tint));
    }
}
