#pragma once
#include <windows.h>
#include <d3d11.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <vector>

namespace brand_logo {
    using Microsoft::WRL::ComPtr;

    struct Mask {
        UINT width{}, height{};
        std::vector<BYTE> pixels;
    };

    inline const char* logoError = nullptr;

    inline bool Check(HRESULT hr) {
        if (FAILED(hr)) {
            logoError = "Unable to load the embedded brand logo";
            return false;
        }
        return true;
    }

    inline Mask Load(const BYTE* memory, UINT length, IWICImagingFactory* factory, UINT height) {
        logoError = nullptr;
        if (!memory || !length) {
            logoError = "Embedded brand logo empty";
            return {};
        }
        ComPtr<IWICStream> stream;
        if (!Check(factory->CreateStream(&stream)) ||
            !Check(stream->InitializeFromMemory(const_cast<BYTE*>(memory), length)))
            return {};
        ComPtr<IWICBitmapDecoder> decoder;
        if (!Check(factory->CreateDecoderFromStream(stream.Get(), nullptr, WICDecodeMetadataCacheOnLoad, &decoder)))
            return {};
        ComPtr<IWICBitmapFrameDecode> frame;
        if (!Check(decoder->GetFrame(0, &frame)))
            return {};
        ComPtr<IWICFormatConverter> converter;
        if (!Check(factory->CreateFormatConverter(&converter)))
            return {};
        if (!Check(converter->Initialize(frame.Get(),
                                         GUID_WICPixelFormat32bppRGBA,
                                         WICBitmapDitherTypeNone,
                                         nullptr,
                                         0,
                                         WICBitmapPaletteTypeCustom)))
            return {};
        UINT width{}, sourceHeight{};
        if (!Check(converter->GetSize(&width, &sourceHeight)))
            return {};
        if (!width || !sourceHeight || width > 4096 || sourceHeight > 4096) {
            logoError = "Invalid brand logo dimensions";
            return {};
        }
        std::vector<BYTE> pixels(static_cast<size_t>(width) * sourceHeight * 4);
        if (!Check(converter->CopyPixels(nullptr, width * 4, static_cast<UINT>(pixels.size()), pixels.data())))
            return {};
        UINT left = width, top = sourceHeight, right = 0, bottom = 0;
        for (UINT y = 0; y < sourceHeight; ++y)
            for (UINT x = 0; x < width; ++x) {
                auto* p = pixels.data() + (static_cast<size_t>(y) * width + x) * 4;
                if (p[3] >= 8) {
                    left = std::min(left, x);
                    right = std::max(right, x + 1);
                    top = std::min(top, y);
                    bottom = std::max(bottom, y + 1);
                }
            }
        if (right <= left || bottom <= top) {
            logoError = "Brand logo has no visible pixels";
            return {};
        }
        Mask result;
        result.height = std::max(1u, height);
        result.width = std::max(
            1u, static_cast<UINT>(std::lround((right - left) * static_cast<double>(result.height) / (bottom - top))));
        result.pixels.resize(static_cast<size_t>(result.width) * result.height * 4);
        ComPtr<IWICBitmap> bitmap;
        if (!Check(factory->CreateBitmapFromMemory(width,
                                                   sourceHeight,
                                                   GUID_WICPixelFormat32bppRGBA,
                                                   width * 4,
                                                   static_cast<UINT>(pixels.size()),
                                                   pixels.data(),
                                                   &bitmap)))
            return {};
        WICRect rect{static_cast<INT>(left),
                     static_cast<INT>(top),
                     static_cast<INT>(right - left),
                     static_cast<INT>(bottom - top)};
        ComPtr<IWICBitmapClipper> clipped;
        if (!Check(factory->CreateBitmapClipper(&clipped)) || !Check(clipped->Initialize(bitmap.Get(), &rect)))
            return {};
        ComPtr<IWICBitmapScaler> scaled;
        if (!Check(factory->CreateBitmapScaler(&scaled)) ||
            !Check(scaled->Initialize(clipped.Get(), result.width, result.height, WICBitmapInterpolationModeFant)))
            return {};
        ComPtr<IWICFormatConverter> rgba;
        if (!Check(factory->CreateFormatConverter(&rgba)))
            return {};
        if (!Check(rgba->Initialize(scaled.Get(),
                                    GUID_WICPixelFormat32bppRGBA,
                                    WICBitmapDitherTypeNone,
                                    nullptr,
                                    0,
                                    WICBitmapPaletteTypeCustom)))
            return {};
        if (!Check(rgba->CopyPixels(
                nullptr, result.width * 4, static_cast<UINT>(result.pixels.size()), result.pixels.data())))
            return {};
        return result;
    }

    inline Mask Load(HINSTANCE module, int resourceId, IWICImagingFactory* factory, UINT height) {
        const auto resource = FindResourceW(module, MAKEINTRESOURCEW(resourceId), RT_RCDATA);
        if (!resource) {
            logoError = "Embedded brand logo missing";
            return {};
        }
        const auto* memory = static_cast<const BYTE*>(LockResource(LoadResource(module, resource)));
        return Load(memory, SizeofResource(module, resource), factory, height);
    }

    inline ComPtr<ID3D11ShaderResourceView> Texture(ID3D11Device* device, const Mask& mask) {
        D3D11_TEXTURE2D_DESC desc{};
        desc.Width = mask.width;
        desc.Height = mask.height;
        desc.MipLevels = desc.ArraySize = 1;
        desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        desc.SampleDesc.Count = 1;
        desc.Usage = D3D11_USAGE_IMMUTABLE;
        desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        D3D11_SUBRESOURCE_DATA data{mask.pixels.data(), mask.width * 4, 0};
        ComPtr<ID3D11Texture2D> texture;
        ComPtr<ID3D11ShaderResourceView> view;
        if (!Check(device->CreateTexture2D(&desc, &data, &texture)) ||
            !Check(device->CreateShaderResourceView(texture.Get(), nullptr, &view)))
            return {};
        return view;
    }
}
