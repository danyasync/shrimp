#pragma once
#include "robrun_scene.h"
#include "shrimp_preview_vs.h"
#include "shrimp_preview_ps.h"
#include <DirectXMath.h>

namespace shrimp {
    class ModelPreview {
        template <class T> using Ptr = Microsoft::WRL::ComPtr<T>;
        Ptr<ID3D11Device> device;
        Ptr<ID3D11DeviceContext> context;
        Ptr<ID3D11VertexShader> vertexShader;
        Ptr<ID3D11PixelShader> pixelShader;
        Ptr<ID3D11InputLayout> layout;
        Ptr<ID3D11Buffer> constants;
        Ptr<ID3D11RasterizerState> raster;
        Ptr<ID3D11DepthStencilState> depthState;
        Ptr<ID3D11SamplerState> sampler;
        Ptr<ID3D11Texture2D> target, depth;
        Ptr<ID3D11RenderTargetView> targetView;
        Ptr<ID3D11DepthStencilView> depthView;
        Ptr<ID3D11ShaderResourceView> image;

        struct Mesh {
            Ptr<ID3D11Buffer> vertices, indices;
            Ptr<ID3D11ShaderResourceView> texture;
            UINT count{};
            DirectX::XMFLOAT4 color;
            bool srgb{};
        };

        struct Constants {
            DirectX::XMFLOAT4X4 transform, rotation;
            DirectX::XMFLOAT4 color, fill, material, sampling;
        };

        std::shared_ptr<const robrun::PreviewModel> source;
        std::vector<Mesh> meshes;
        std::string error;

        static void Check(HRESULT value) {
            if (FAILED(value))
                throw std::runtime_error("3D preview renderer is unavailable");
        }

        void Load(const std::shared_ptr<const robrun::PreviewModel>& model) {
            meshes.clear();
            source = model;
            for (const auto& part : model->meshes) {
                if (part.vertices.empty() || part.indices.empty())
                    continue;
                Mesh mesh;
                D3D11_BUFFER_DESC desc{};
                desc.Usage = D3D11_USAGE_IMMUTABLE;
                desc.ByteWidth = static_cast<UINT>(part.vertices.size() * sizeof(robrun::PreviewVertex));
                desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
                D3D11_SUBRESOURCE_DATA data{part.vertices.data(), 0, 0};
                Check(device->CreateBuffer(&desc, &data, &mesh.vertices));
                desc.ByteWidth = static_cast<UINT>(part.indices.size() * sizeof(unsigned));
                desc.BindFlags = D3D11_BIND_INDEX_BUFFER;
                data.pSysMem = part.indices.data();
                Check(device->CreateBuffer(&desc, &data, &mesh.indices));
                mesh.count = static_cast<UINT>(part.indices.size());
                mesh.color = {part.color[0], part.color[1], part.color[2], part.color[3]};
                if (part.texture) {
                    Ptr<ID3D11Texture2D> texture;
                    if (SUCCEEDED(part.texture.As(&texture))) {
                        D3D11_TEXTURE2D_DESC td{};
                        texture->GetDesc(&td);
                        D3D11_SHADER_RESOURCE_VIEW_DESC view{};
                        view.Format = td.Format;
                        switch (td.Format) {
                            case DXGI_FORMAT_R8G8B8A8_TYPELESS:
                                view.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
                                break;
                            case DXGI_FORMAT_B8G8R8A8_TYPELESS:
                                view.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
                                break;
                            case DXGI_FORMAT_B8G8R8X8_TYPELESS:
                                view.Format = DXGI_FORMAT_B8G8R8X8_UNORM;
                                break;
                            case DXGI_FORMAT_BC1_TYPELESS:
                                view.Format = DXGI_FORMAT_BC1_UNORM;
                                break;
                            case DXGI_FORMAT_BC2_TYPELESS:
                                view.Format = DXGI_FORMAT_BC2_UNORM;
                                break;
                            case DXGI_FORMAT_BC3_TYPELESS:
                                view.Format = DXGI_FORMAT_BC3_UNORM;
                                break;
                            case DXGI_FORMAT_BC4_TYPELESS:
                                view.Format = DXGI_FORMAT_BC4_UNORM;
                                break;
                            case DXGI_FORMAT_BC5_TYPELESS:
                                view.Format = DXGI_FORMAT_BC5_UNORM;
                                break;
                            case DXGI_FORMAT_BC7_TYPELESS:
                                view.Format = DXGI_FORMAT_BC7_UNORM;
                                break;
                            case DXGI_FORMAT_R16G16B16A16_TYPELESS:
                                view.Format = DXGI_FORMAT_R16G16B16A16_FLOAT;
                                break;
                            default:
                                break;
                        }
                        mesh.srgb =
                            view.Format == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB ||
                            view.Format == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB ||
                            view.Format == DXGI_FORMAT_B8G8R8X8_UNORM_SRGB ||
                            view.Format == DXGI_FORMAT_BC1_UNORM_SRGB || view.Format == DXGI_FORMAT_BC2_UNORM_SRGB ||
                            view.Format == DXGI_FORMAT_BC3_UNORM_SRGB || view.Format == DXGI_FORMAT_BC7_UNORM_SRGB;
                        if (td.ArraySize == 1 && td.SampleDesc.Count == 1) {
                            view.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
                            view.Texture2D.MipLevels = td.MipLevels;
                            device->CreateShaderResourceView(texture.Get(), &view, &mesh.texture);
                        }
                    }
                }
                meshes.push_back(std::move(mesh));
            }
        }

    public:
        robrun::Point minimum{}, maximum{1.f, 1.f, 1.f};
        std::vector<std::pair<robrun::Point, robrun::Point>> bones;

        const std::string& Status() const {
            return error;
        }

        bool Initialize(ID3D11Device* dev, ID3D11DeviceContext* ctx) {
            device = dev;
            context = ctx;
            try {
                Check(device->CreateVertexShader(shrimp_preview_vs, sizeof(shrimp_preview_vs), nullptr, &vertexShader));
                Check(device->CreatePixelShader(shrimp_preview_ps, sizeof(shrimp_preview_ps), nullptr, &pixelShader));
                const D3D11_INPUT_ELEMENT_DESC elements[]{
                    {"POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D11_INPUT_PER_VERTEX_DATA, 0},
                    {"NORMAL", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12, D3D11_INPUT_PER_VERTEX_DATA, 0},
                    {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 24, D3D11_INPUT_PER_VERTEX_DATA, 0},
                    {"COLOR", 0, DXGI_FORMAT_R8G8B8A8_UNORM, 0, 32, D3D11_INPUT_PER_VERTEX_DATA, 0}};
                Check(device->CreateInputLayout(elements, 4, shrimp_preview_vs, sizeof(shrimp_preview_vs), &layout));
                D3D11_BUFFER_DESC buffer{};
                buffer.ByteWidth = sizeof(Constants);
                buffer.Usage = D3D11_USAGE_DYNAMIC;
                buffer.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
                buffer.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
                Check(device->CreateBuffer(&buffer, nullptr, &constants));
                D3D11_RASTERIZER_DESC rs{};
                rs.FillMode = D3D11_FILL_SOLID;
                rs.CullMode = D3D11_CULL_NONE;
                rs.DepthClipEnable = TRUE;
                Check(device->CreateRasterizerState(&rs, &raster));
                D3D11_DEPTH_STENCIL_DESC ds{};
                ds.DepthEnable = TRUE;
                ds.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
                ds.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
                Check(device->CreateDepthStencilState(&ds, &depthState));
                D3D11_SAMPLER_DESC ss{};
                ss.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
                ss.AddressU = ss.AddressV = ss.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
                ss.MaxLOD = D3D11_FLOAT32_MAX;
                Check(device->CreateSamplerState(&ss, &sampler));
                D3D11_TEXTURE2D_DESC td{};
                td.Width = 512;
                td.Height = 512;
                td.MipLevels = td.ArraySize = 1;
                td.SampleDesc.Count = 1;
                td.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
                td.BindFlags = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
                Check(device->CreateTexture2D(&td, nullptr, &target));
                Check(device->CreateRenderTargetView(target.Get(), nullptr, &targetView));
                Check(device->CreateShaderResourceView(target.Get(), nullptr, &image));
                td.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
                td.BindFlags = D3D11_BIND_DEPTH_STENCIL;
                Check(device->CreateTexture2D(&td, nullptr, &depth));
                Check(device->CreateDepthStencilView(depth.Get(), nullptr, &depthView));
                error.clear();
                return true;
            } catch (const std::exception& failure) {
                error = failure.what();
                return false;
            }
        }

        ID3D11ShaderResourceView* Render(const std::shared_ptr<const robrun::PreviewModel>& model,
                                         const float* color,
                                         bool chams,
                                         bool healthFill,
                                         float health,
                                         float yaw,
                                         float pitch,
                                         float zoom = 1.f) {
            if (!device || !image || !model)
                return nullptr;
            try {
                if (source != model)
                    Load(model);
                if (meshes.empty())
                    return nullptr;
                using namespace DirectX;
                const auto a = model->minimum, b = model->maximum;
                const float extent = std::max({b.y - a.y, (b.x - a.x) * 1.1f, (b.z - a.z) * 1.1f, .01f});
                const auto turn = XMMatrixRotationY(yaw) * XMMatrixRotationX(pitch);
                const float size = 2.2f * zoom / extent;
                const auto world = XMMatrixTranslation(-(a.x + b.x) * .5f, -(a.y + b.y) * .5f, -(a.z + b.z) * .5f) *
                                   XMMatrixScaling(size, size, size) * turn;
                const auto matrix =
                    world * XMMatrixLookAtLH(XMVectorSet(0, .03f, 3.5f, 1), XMVectorZero(), XMVectorSet(0, 1, 0, 0)) *
                    XMMatrixPerspectiveFovLH(.78f, 1.f, .1f, 20.f);
                bones.clear();
                const auto project = [&](robrun::Point value) {
                    XMFLOAT3 p;
                    XMStoreFloat3(&p, XMVector3TransformCoord(XMVectorSet(value.x, value.y, value.z, 1), matrix));
                    return robrun::Point{p.x * .5f + .5f, .5f - p.y * .5f, p.z};
                };
                for (const auto& [first, second] : model->bones)
                    bones.emplace_back(project(first), project(second));
                minimum = {1.f, 1.f, 0.f};
                maximum = {0.f, 0.f, 0.f};
                for (int corner = 0; corner < 8; ++corner) {
                    XMFLOAT3 p;
                    XMStoreFloat3(&p,
                                  XMVector3TransformCoord(XMVectorSet((corner & 1) ? b.x : a.x,
                                                                      (corner & 2) ? b.y : a.y,
                                                                      (corner & 4) ? b.z : a.z,
                                                                      1),
                                                          matrix));
                    const float x = p.x * .5f + .5f, y = .5f - p.y * .5f;
                    minimum.x = std::min(minimum.x, x);
                    minimum.y = std::min(minimum.y, y);
                    maximum.x = std::max(maximum.x, x);
                    maximum.y = std::max(maximum.y, y);
                }
                ID3D11ShaderResourceView* empty = nullptr;
                context->PSSetShaderResources(0, 1, &empty);
                auto* render = targetView.Get();
                context->OMSetRenderTargets(1, &render, depthView.Get());
                const float clear[4]{};
                context->ClearRenderTargetView(render, clear);
                context->ClearDepthStencilView(depthView.Get(), D3D11_CLEAR_DEPTH, 1, 0);
                context->OMSetDepthStencilState(depthState.Get(), 0);
                context->OMSetBlendState(nullptr, nullptr, 0xffffffff);
                context->RSSetState(raster.Get());
                D3D11_VIEWPORT vp{0, 0, 512, 512, 0, 1};
                context->RSSetViewports(1, &vp);
                context->IASetInputLayout(layout.Get());
                context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
                context->VSSetShader(vertexShader.Get(), nullptr, 0);
                context->PSSetShader(pixelShader.Get(), nullptr, 0);
                context->GSSetShader(nullptr, nullptr, 0);
                auto* sample = sampler.Get();
                context->PSSetSamplers(0, 1, &sample);
                auto* constant = constants.Get();
                context->VSSetConstantBuffers(0, 1, &constant);
                context->PSSetConstantBuffers(0, 1, &constant);
                Constants state{};
                XMStoreFloat4x4(&state.transform, XMMatrixTranspose(matrix));
                XMStoreFloat4x4(&state.rotation, XMMatrixTranspose(turn));
                state.color = {color[0], color[1], color[2], color[3]};
                for (auto& mesh : meshes) {
                    state.fill = {a.y + (b.y - a.y) * std::clamp(health, 0.f, 1.f),
                                  chams ? 1.f : 0.f,
                                  healthFill ? 1.f : 0.f,
                                  mesh.texture ? 1.f : 0.f};
                    state.material = mesh.color;
                    state.sampling = {mesh.srgb ? 1.f : 0.f, 0.f, 0.f, 0.f};
                    D3D11_MAPPED_SUBRESOURCE mapped{};
                    Check(context->Map(constants.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped));
                    std::memcpy(mapped.pData, &state, sizeof(state));
                    context->Unmap(constants.Get(), 0);
                    UINT stride = sizeof(robrun::PreviewVertex), offset = 0;
                    auto* vertices = mesh.vertices.Get();
                    context->IASetVertexBuffers(0, 1, &vertices, &stride, &offset);
                    context->IASetIndexBuffer(mesh.indices.Get(), DXGI_FORMAT_R32_UINT, 0);
                    auto* texture = mesh.texture.Get();
                    context->PSSetShaderResources(0, 1, &texture);
                    context->DrawIndexed(mesh.count, 0, 0);
                }
                context->PSSetShaderResources(0, 1, &empty);
                context->OMSetRenderTargets(0, nullptr, nullptr);
                error.clear();
                return image.Get();
            } catch (const std::exception& failure) {
                error = failure.what();
                return nullptr;
            }
        }
    };
}
