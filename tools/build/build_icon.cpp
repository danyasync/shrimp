#include <windows.h>
#include <wincodec.h>
#include <wrl/client.h>
#include <gdiplus.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <vector>
#include <cstdlib>
#include <regex>
#include <sstream>
#include <d3d11.h>
#include <d2d1_3.h>
#include <d2d1_1helper.h>
#include <shlwapi.h>
#pragma comment(lib, "gdiplus.lib")
#pragma comment(lib, "d3d11.lib")
#pragma comment(lib, "d2d1.lib")
#pragma comment(lib, "shlwapi.lib")
using Microsoft::WRL::ComPtr;

void Check(HRESULT hr) {
    if (FAILED(hr))
        throw std::runtime_error("Icon conversion failed");
}

void RasterizeMenuIcon(const wchar_t* input, const wchar_t* output) {
    Check(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
    ComPtr<ID3D11Device> graphics;
    D3D_FEATURE_LEVEL level{};
    Check(D3D11CreateDevice(nullptr,
                            D3D_DRIVER_TYPE_WARP,
                            nullptr,
                            D3D11_CREATE_DEVICE_BGRA_SUPPORT,
                            nullptr,
                            0,
                            D3D11_SDK_VERSION,
                            &graphics,
                            &level,
                            nullptr));
    ComPtr<IDXGIDevice> dxgi;
    Check(graphics.As(&dxgi));
    ComPtr<ID2D1Device> device;
    Check(D2D1CreateDevice(dxgi.Get(), nullptr, &device));
    ComPtr<ID2D1DeviceContext> base;
    Check(device->CreateDeviceContext(D2D1_DEVICE_CONTEXT_OPTIONS_NONE, &base));
    ComPtr<ID2D1DeviceContext5> context;
    Check(base.As(&context));
    ComPtr<IStream> source;
    Check(SHCreateStreamOnFileEx(
        input, STGM_READ | STGM_SHARE_DENY_WRITE, FILE_ATTRIBUTE_NORMAL, FALSE, nullptr, &source));
    constexpr UINT side = 512;
    ComPtr<ID2D1SvgDocument> document;
    Check(context->CreateSvgDocument(
        source.Get(), D2D1::SizeF(static_cast<float>(side), static_cast<float>(side)), &document));
    const auto format = D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED);
    ComPtr<ID2D1Bitmap1> target, readable;
    Check(context->CreateBitmap(
        D2D1::SizeU(side, side), nullptr, 0, D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_TARGET, format), &target));
    Check(context->CreateBitmap(
        D2D1::SizeU(side, side),
        nullptr,
        0,
        D2D1::BitmapProperties1(D2D1_BITMAP_OPTIONS_CPU_READ | D2D1_BITMAP_OPTIONS_CANNOT_DRAW, format),
        &readable));
    context->SetTarget(target.Get());
    context->BeginDraw();
    context->Clear(D2D1::ColorF(0.f, 0.f, 0.f, 0.f));
    context->DrawSvgDocument(document.Get());
    Check(context->EndDraw());
    Check(readable->CopyFromBitmap(nullptr, target.Get(), nullptr));
    D2D1_MAPPED_RECT mapped{};
    Check(readable->Map(D2D1_MAP_OPTIONS_READ, &mapped));
    std::vector<BYTE> pixels(static_cast<size_t>(side) * side * 4);
    bool visible = false;
    for (UINT y = 0; y < side; ++y)
        for (UINT x = 0; x < side; ++x) {
            auto* pixel = pixels.data() + (static_cast<size_t>(y) * side + x) * 4;
            pixel[0] = pixel[1] = pixel[2] = 0;
            pixel[3] = mapped.bits[static_cast<size_t>(y) * mapped.pitch + x * 4 + 3];
            visible = visible || pixel[3] != 0;
        }
    Check(readable->Unmap());
    if (!visible)
        throw std::runtime_error("Empty menu SVG");
    std::filesystem::create_directories(std::filesystem::path(output).parent_path());
    ComPtr<IWICImagingFactory> factory;
    Check(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory)));
    ComPtr<IWICStream> stream;
    Check(factory->CreateStream(&stream));
    Check(stream->InitializeFromFilename(output, GENERIC_WRITE));
    ComPtr<IWICBitmapEncoder> encoder;
    Check(factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder));
    Check(encoder->Initialize(stream.Get(), WICBitmapEncoderNoCache));
    ComPtr<IWICBitmapFrameEncode> frame;
    Check(encoder->CreateNewFrame(&frame, nullptr));
    Check(frame->Initialize(nullptr));
    Check(frame->SetSize(side, side));
    WICPixelFormatGUID pixelFormat = GUID_WICPixelFormat32bppBGRA;
    Check(frame->SetPixelFormat(&pixelFormat));
    if (pixelFormat != GUID_WICPixelFormat32bppBGRA)
        throw std::runtime_error("Menu icon alpha format unavailable");
    Check(frame->WritePixels(side, side * 4, static_cast<UINT>(pixels.size()), pixels.data()));
    Check(frame->Commit());
    Check(encoder->Commit());
    std::cout << "Menu SVG: 512px transparent mask\n";
}

void RasterizeLogo(const wchar_t* input, const wchar_t* output) {
    std::ifstream file{std::filesystem::path(input)};
    std::ostringstream contents;
    contents << file.rdbuf();
    if (!file || contents.str().size() > 1024 * 1024)
        throw std::runtime_error("Cannot read logo SVG");
    const std::string svg = contents.str();
    std::smatch view;
    if (!std::regex_search(svg, view, std::regex("viewBox=\"0 0 ([0-9.]+) ([0-9.]+)\"")))
        throw std::runtime_error("Unsupported SVG viewBox");
    const float width = std::stof(view[1].str()), height = std::stof(view[2].str());
    if (width <= 0 || height <= 0 || width > 4096 || height > 4096)
        throw std::runtime_error("Invalid SVG dimensions");
    ULONG_PTR token{};
    Gdiplus::GdiplusStartupInput startup;
    if (Gdiplus::GdiplusStartup(&token, &startup, nullptr) != Gdiplus::Ok)
        throw std::runtime_error("SVG renderer unavailable");

    struct Lifetime {
        ULONG_PTR token;

        ~Lifetime() {
            Gdiplus::GdiplusShutdown(token);
        }
    } lifetime{token};

    Gdiplus::Bitmap bitmap(1024, 1024, PixelFormat32bppARGB);
    Gdiplus::Graphics graphics(&bitmap);
    graphics.Clear(Gdiplus::Color(0, 0, 0, 0));
    graphics.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    graphics.ScaleTransform(1024.f / width, 1024.f / height);
    const std::regex paths("<path\\s+d=\"([^\"]+)\"\\s+fill=\"#([0-9a-fA-F]{6})\"\\s*/>");
    size_t count{};
    for (auto item = std::sregex_iterator(svg.begin(), svg.end(), paths); item != std::sregex_iterator(); ++item) {
        const std::string commands = (*item)[1].str();
        const char* cursor = commands.c_str();
        const auto number = [&]() {
            while (*cursor == ' ' || *cursor == ',')
                ++cursor;
            char* end{};
            const double value = std::strtod(cursor, &end);
            if (end == cursor || !std::isfinite(value))
                throw std::runtime_error("Invalid SVG coordinate");
            cursor = end;
            return static_cast<float>(value);
        };
        Gdiplus::GraphicsPath path;
        Gdiplus::PointF point{};
        while (*cursor) {
            while (*cursor == ' ' || *cursor == '\r' || *cursor == '\n')
                ++cursor;
            if (!*cursor)
                break;
            const char command = *cursor++;
            if (command == 'M') {
                point.X = number();
                point.Y = number();
                path.StartFigure();
            } else if (command == 'L') {
                const float x = number(), y = number();
                path.AddLine(point.X, point.Y, x, y);
                point = {x, y};
            } else if (command == 'C') {
                const float x1 = number(), y1 = number(), x2 = number(), y2 = number(), x3 = number(), y3 = number();
                path.AddBezier(point.X, point.Y, x1, y1, x2, y2, x3, y3);
                point = {x3, y3};
            } else if (command == 'Z')
                path.CloseFigure();
            else
                throw std::runtime_error("Unsupported SVG path command");
        }
        const auto rgb = static_cast<ULONG>(std::stoul((*item)[2].str(), nullptr, 16));
        Gdiplus::SolidBrush brush{Gdiplus::Color(0xff000000UL | rgb)};
        if (graphics.FillPath(&brush, &path) != Gdiplus::Ok)
            throw std::runtime_error("SVG path rendering failed");
        ++count;
    }
    if (!count)
        throw std::runtime_error("SVG has no supported paths");
    const CLSID png{0x557cf406, 0x1a04, 0x11d3, {0x9a, 0x73, 0x00, 0x00, 0xf8, 0x1e, 0xf3, 0x2e}};
    if (bitmap.Save(output, &png, nullptr) != Gdiplus::Ok)
        throw std::runtime_error("Cannot save rasterized logo");
}

void U16(std::ofstream& out, unsigned n) {
    const char b[] = {char(n), char(n >> 8)};
    out.write(b, 2);
}

void U32(std::ofstream& out, unsigned n) {
    U16(out, n);
    U16(out, n >> 16);
}

int wmain(int argc, wchar_t** argv) {
    try {
        if (argc == 4 && std::wstring_view(argv[1]) == L"--menu") {
            RasterizeMenuIcon(argv[2], argv[3]);
            return 0;
        }
        if (argc != 3 && argc != 4)
            throw std::runtime_error(
                "Usage: StellarIconBuilder source.png output.ico OR source.svg output.ico output.png");
        if (argc == 4)
            RasterizeLogo(argv[1], argv[3]);
        Check(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
        ComPtr<IWICImagingFactory> factory;
        Check(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory)));
        ComPtr<IWICBitmapDecoder> decoder;
        Check(factory->CreateDecoderFromFilename(
            argc == 4 ? argv[3] : argv[1], nullptr, GENERIC_READ, WICDecodeMetadataCacheOnLoad, &decoder));
        ComPtr<IWICBitmapFrameDecode> frame;
        Check(decoder->GetFrame(0, &frame));
        ComPtr<IWICFormatConverter> converter;
        Check(factory->CreateFormatConverter(&converter));
        Check(converter->Initialize(frame.Get(),
                                    GUID_WICPixelFormat32bppBGRA,
                                    WICBitmapDitherTypeNone,
                                    nullptr,
                                    0,
                                    WICBitmapPaletteTypeCustom));
        UINT w{}, h{};
        Check(converter->GetSize(&w, &h));
        if (!w || !h || w > 4096 || h > 4096)
            throw std::runtime_error("Invalid logo size");
        std::vector<BYTE> source(size_t(w) * h * 4);
        Check(converter->CopyPixels(nullptr, w * 4, UINT(source.size()), source.data()));
        UINT left = w, top = h, right = 0, bottom = 0;
        for (UINT y = 0; y < h; ++y)
            for (UINT x = 0; x < w; ++x) {
                const auto i = (size_t(y) * w + x) * 4;
                if (source[i + 3] >= 8) {
                    left = std::min(left, x);
                    top = std::min(top, y);
                    right = std::max(right, x + 1);
                    bottom = std::max(bottom, y + 1);
                }
            }
        if (right <= left || bottom <= top)
            throw std::runtime_error("Empty logo");
        ComPtr<IWICBitmap> bitmap;
        Check(factory->CreateBitmapFromMemory(
            w, h, GUID_WICPixelFormat32bppBGRA, w * 4, UINT(source.size()), source.data(), &bitmap));
        ComPtr<IWICBitmapClipper> clipped;
        Check(factory->CreateBitmapClipper(&clipped));
        WICRect crop{INT(left), INT(top), INT(right - left), INT(bottom - top)};
        Check(clipped->Initialize(bitmap.Get(), &crop));
        constexpr std::array<unsigned, 9> sizes = {16, 20, 24, 32, 40, 48, 64, 128, 256};
        std::vector<std::vector<BYTE>> frames;
        for (const UINT n : sizes) {
            const double fit = (n - 2.) / std::max(crop.Width, crop.Height);
            const UINT sw = UINT(std::lround(crop.Width * fit)), sh = UINT(std::lround(crop.Height * fit));
            ComPtr<IWICBitmapScaler> scaled;
            Check(factory->CreateBitmapScaler(&scaled));
            Check(scaled->Initialize(clipped.Get(), sw, sh, WICBitmapInterpolationModeFant));
            std::vector<BYTE> scaledPixels(size_t(sw) * sh * 4), pixels(size_t(n) * n * 4);
            Check(scaled->CopyPixels(nullptr, sw * 4, UINT(scaledPixels.size()), scaledPixels.data()));
            for (UINT y = 0; y < sh; ++y)
                for (UINT x = 0; x < sw; ++x) {
                    auto* p = pixels.data() + ((size_t(y + (n - sh) / 2) * n) + x + (n - sw) / 2) * 4;
                    const auto* sourcePixel = scaledPixels.data() + (static_cast<size_t>(y) * sw + x) * 4;
                    std::copy_n(sourcePixel, 4, p);
                }
            ComPtr<IStream> stream;
            Check(CreateStreamOnHGlobal(nullptr, TRUE, &stream));
            ComPtr<IWICBitmapEncoder> encoder;
            Check(factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder));
            Check(encoder->Initialize(stream.Get(), WICBitmapEncoderNoCache));
            ComPtr<IWICBitmapFrameEncode> encoded;
            Check(encoder->CreateNewFrame(&encoded, nullptr));
            Check(encoded->Initialize(nullptr));
            Check(encoded->SetSize(n, n));
            WICPixelFormatGUID format = GUID_WICPixelFormat32bppBGRA;
            Check(encoded->SetPixelFormat(&format));
            if (format != GUID_WICPixelFormat32bppBGRA)
                throw std::runtime_error("PNG alpha format unavailable");
            Check(encoded->WritePixels(n, n * 4, UINT(pixels.size()), pixels.data()));
            Check(encoded->Commit());
            Check(encoder->Commit());
            STATSTG stat{};
            Check(stream->Stat(&stat, STATFLAG_NONAME));
            LARGE_INTEGER zero{};
            Check(stream->Seek(zero, STREAM_SEEK_SET, nullptr));
            std::vector<BYTE> png(stat.cbSize.LowPart);
            ULONG count{};
            Check(stream->Read(png.data(), ULONG(png.size()), &count));
            if (count != png.size())
                throw std::runtime_error("Truncated icon frame");
            frames.push_back(std::move(png));
        }
        std::ofstream out(std::filesystem::path(argv[2]), std::ios::binary | std::ios::trunc);
        U16(out, 0);
        U16(out, 1);
        U16(out, unsigned(sizes.size()));
        unsigned offset = 6 + 16 * unsigned(sizes.size());
        for (size_t i = 0; i < sizes.size(); ++i) {
            out.put(char(sizes[i] % 256));
            out.put(char(sizes[i] % 256));
            U16(out, 0);
            U16(out, 1);
            U16(out, 32);
            U32(out, unsigned(frames[i].size()));
            U32(out, offset);
            offset += unsigned(frames[i].size());
        }
        for (const auto& png : frames)
            out.write(reinterpret_cast<const char*>(png.data()), png.size());
        if (!out)
            throw std::runtime_error("Cannot write icon");
        std::cout << "STELLAR icon: 9 RGBA sizes, 16..256 px\n";
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
