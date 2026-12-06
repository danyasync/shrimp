#pragma once
#include <d3d11.h>
#include <wrl/client.h>
#include <DirectXPackedVector.h>
#include <cstdint>
#include <cstring>
#include <stdexcept>
#include <vector>
#include <map>
#include <algorithm>

namespace mesh_io {
    inline int
    IndexCountForRanges(const std::vector<std::pair<std::int64_t, std::int64_t>>& ranges, size_t bytes, int format) {
        const size_t width = format == 0 ? 2u : format == 1 ? 4u : 0u;
        if (!width || bytes % width)
            return 0;
        std::uint64_t end{};
        for (const auto& [start, count] : ranges) {
            if (start < 0 || count < 0)
                return 0;
            if (!count)
                continue;
            const auto last = static_cast<std::uint64_t>(start) + static_cast<std::uint64_t>(count);
            if (last > bytes / width || last > 6000000u)
                return 0;
            end = std::max(end, last);
        }
        return static_cast<int>(end);
    }

    class ReadbackCache {
    public:
        enum class State {
            Pending,
            Ready,
            Unavailable
        };

    private:
        struct Entry {
            Microsoft::WRL::ComPtr<ID3D11Buffer> source, staging;
            std::vector<unsigned char> bytes;
            ULONGLONG used{};
            UINT size{};
            bool failed{};
        };

        std::map<ID3D11Buffer*, Entry> entries;
        size_t allocated{};
        static constexpr size_t limit = 64u * 1024u * 1024u;

    public:
        void Clear() {
            entries.clear();
            allocated = 0;
        }

        void Trim(ULONGLONG now) {
            for (auto it = entries.begin(); it != entries.end();)
                if (now - it->second.used > 30000) {
                    allocated -= it->second.size;
                    it = entries.erase(it);
                } else
                    ++it;
        }

        State Read(ID3D11Buffer* source, std::vector<unsigned char>& output) {
            output.clear();
            if (!source)
                return State::Unavailable;
            const auto now = GetTickCount64();
            auto found = entries.find(source);
            if (found == entries.end()) {
                D3D11_BUFFER_DESC description{};
                source->GetDesc(&description);
                if (!description.ByteWidth || description.ByteWidth > limit)
                    return State::Unavailable;
                while (!entries.empty() && (allocated + description.ByteWidth > limit || entries.size() >= 128)) {
                    auto oldest = entries.end();
                    for (auto it = entries.begin(); it != entries.end(); ++it)
                        if ((it->second.failed || !it->second.bytes.empty()) &&
                            (oldest == entries.end() || it->second.used < oldest->second.used))
                            oldest = it;
                    if (oldest == entries.end())
                        return State::Pending;
                    allocated -= oldest->second.size;
                    entries.erase(oldest);
                }
                Entry entry;
                entry.source = source;
                entry.used = now;
                entry.size = description.ByteWidth;
                Microsoft::WRL::ComPtr<ID3D11Device> device;
                source->GetDevice(&device);
                Microsoft::WRL::ComPtr<ID3D11DeviceContext> context;
                device->GetImmediateContext(&context);
                description.Usage = D3D11_USAGE_STAGING;
                description.BindFlags = description.MiscFlags = description.StructureByteStride = 0;
                description.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
                if (FAILED(device->CreateBuffer(&description, nullptr, &entry.staging)))
                    return State::Unavailable;
                context->CopyResource(entry.staging.Get(), source);
                allocated += entry.size;
                entries.emplace(source, std::move(entry));
                return State::Pending;
            }
            auto& entry = found->second;
            entry.used = now;
            if (entry.failed)
                return State::Unavailable;
            if (entry.bytes.empty()) {
                Microsoft::WRL::ComPtr<ID3D11Device> device;
                source->GetDevice(&device);
                Microsoft::WRL::ComPtr<ID3D11DeviceContext> context;
                device->GetImmediateContext(&context);
                D3D11_MAPPED_SUBRESOURCE mapped{};
                const HRESULT result =
                    context->Map(entry.staging.Get(), 0, D3D11_MAP_READ, D3D11_MAP_FLAG_DO_NOT_WAIT, &mapped);
                if (result == DXGI_ERROR_WAS_STILL_DRAWING)
                    return State::Pending;
                if (FAILED(result)) {
                    entry.failed = true;
                    return State::Unavailable;
                }
                entry.bytes.resize(entry.size);
                std::memcpy(entry.bytes.data(), mapped.pData, entry.size);
                context->Unmap(entry.staging.Get(), 0);
                entry.staging.Reset();
            }
            output = entry.bytes;
            return State::Ready;
        }
    };

    inline bool WhiteColors(
        std::vector<unsigned char>& bytes, size_t count, size_t stride, size_t offset, int format, int dimension) {
        if (!count || !stride || dimension < 1 || dimension > 4 || format < 0 || format > 3)
            throw std::runtime_error("Unsupported chams color layout");
        const size_t width = format == 0 ? 4u : format == 1 ? 2u : 1u, length = width * static_cast<size_t>(dimension);
        if (offset > stride || length > stride - offset || bytes.size() < stride || count > bytes.size() / stride)
            throw std::runtime_error("Invalid chams color buffer");
        const std::uint32_t white = format == 0 ? 0x3f800000u : format == 1 ? 0x3c00u : format == 2 ? 0xffu : 0x7fu;
        bool changed = false;
        for (size_t i = 0; i < count; ++i)
            for (int c = 0; c < dimension; ++c) {
                auto* target = bytes.data() + i * stride + offset + static_cast<size_t>(c) * width;
                if (std::memcmp(target, &white, width)) {
                    std::memcpy(target, &white, width);
                    changed = true;
                }
            }
        return changed;
    }

    inline void WritePrivate(ID3D11Buffer* target, ID3D11Buffer* original, const std::vector<unsigned char>& bytes) {
        if (!target || target == original)
            throw std::runtime_error("Chams mesh does not own its vertex buffer");
        D3D11_BUFFER_DESC description{};
        target->GetDesc(&description);
        if (bytes.size() != description.ByteWidth)
            throw std::runtime_error("Chams vertex buffer size changed");
        Microsoft::WRL::ComPtr<ID3D11Device> device;
        target->GetDevice(&device);
        Microsoft::WRL::ComPtr<ID3D11DeviceContext> context;
        device->GetImmediateContext(&context);
        if (description.Usage == D3D11_USAGE_DEFAULT) {
            context->UpdateSubresource(target, 0, nullptr, bytes.data(), 0, 0);
            return;
        }
        if (description.Usage != D3D11_USAGE_DYNAMIC || !(description.CPUAccessFlags & D3D11_CPU_ACCESS_WRITE))
            throw std::runtime_error("Chams vertex buffer is immutable");
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (FAILED(context->Map(target, 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
            throw std::runtime_error("Cannot update chams vertex colors");
        std::memcpy(mapped.pData, bytes.data(), bytes.size());
        context->Unmap(target, 0);
    }

    inline std::vector<unsigned char> Read(ID3D11Buffer* source) {
        if (!source)
            return {};
        D3D11_BUFFER_DESC description{};
        source->GetDesc(&description);
        if (!description.ByteWidth || description.ByteWidth > 64u * 1024u * 1024u)
            throw std::runtime_error("Preview mesh exceeds the buffer limit");
        Microsoft::WRL::ComPtr<ID3D11Device> device;
        source->GetDevice(&device);
        Microsoft::WRL::ComPtr<ID3D11DeviceContext> context;
        device->GetImmediateContext(&context);
        description.Usage = D3D11_USAGE_STAGING;
        description.BindFlags = 0;
        description.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        description.MiscFlags = 0;
        description.StructureByteStride = 0;
        Microsoft::WRL::ComPtr<ID3D11Buffer> staging;
        if (FAILED(device->CreateBuffer(&description, nullptr, &staging)))
            throw std::runtime_error("Cannot read the preview mesh");
        context->CopyResource(staging.Get(), source);
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (FAILED(context->Map(staging.Get(), 0, D3D11_MAP_READ, 0, &mapped)))
            throw std::runtime_error("Preview mesh is not ready");
        std::vector<unsigned char> bytes(description.ByteWidth);
        std::memcpy(bytes.data(), mapped.pData, bytes.size());
        context->Unmap(staging.Get(), 0);
        return bytes;
    }

    inline float Component(const std::vector<unsigned char>& bytes, size_t offset, int format) {
        if (format == 0) {
            if (offset + 4 > bytes.size())
                throw std::runtime_error("Invalid mesh attribute");
            float value{};
            std::memcpy(&value, bytes.data() + offset, 4);
            return value;
        }
        if (format == 1) {
            if (offset + 2 > bytes.size())
                throw std::runtime_error("Invalid mesh attribute");
            std::uint16_t value{};
            std::memcpy(&value, bytes.data() + offset, 2);
            return DirectX::PackedVector::XMConvertHalfToFloat(value);
        }
        if (offset >= bytes.size())
            throw std::runtime_error("Invalid mesh attribute");
        if (format == 2)
            return static_cast<float>(bytes[offset]) / 255.f;
        if (format == 3)
            return std::max(-1.f, static_cast<float>(static_cast<signed char>(bytes[offset])) / 127.f);
        throw std::runtime_error("Unsupported preview mesh attribute");
    }
}
