#include <windows.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string_view>

using Microsoft::WRL::ComPtr;

void Compile(std::string_view source,
             const char* entry,
             const char* target,
             const char* name,
             const std::filesystem::path& directory) {
    ComPtr<ID3DBlob> shader, errors;
    const HRESULT result = D3DCompile(source.data(),
                                      source.size(),
                                      nullptr,
                                      nullptr,
                                      nullptr,
                                      entry,
                                      target,
                                      D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_OPTIMIZATION_LEVEL3,
                                      0,
                                      &shader,
                                      &errors);
    if (FAILED(result)) {
        if (errors)
            std::cerr.write(static_cast<const char*>(errors->GetBufferPointer()),
                            static_cast<std::streamsize>(errors->GetBufferSize()));
        throw std::runtime_error("Shader compilation failed");
    }
    std::ofstream file(directory / (std::string(name) + ".h"), std::ios::binary | std::ios::trunc);
    if (!file)
        throw std::runtime_error("Cannot write compiled shader header");
    file << "#pragma once\ninline constexpr unsigned char " << name << "[]{\n" << std::hex << std::setfill('0');
    const auto* bytes = static_cast<const unsigned char*>(shader->GetBufferPointer());
    for (size_t index = 0; index < shader->GetBufferSize(); ++index) {
        file << "0x" << std::setw(2) << static_cast<unsigned>(bytes[index]) << ',';
        if (index % 24 == 23)
            file << '\n';
    }
    file << "\n};\n";
    if (!file)
        throw std::runtime_error("Cannot finish compiled shader header");
}

int wmain(int argc, wchar_t** argv) {
    try {
        if (argc != 2)
            throw std::runtime_error("Expected generated header directory");
        const std::filesystem::path directory(argv[1]);
        std::filesystem::create_directories(directory);
        constexpr std::string_view preview = R"(
cbuffer State:register(b0){float4x4 transform;float4x4 rotation;float4 tint;float4 fill;float4 material;float4 sampling;};
struct Vertex{float3 p:POSITION;float3 n:NORMAL;float2 uv:TEXCOORD;float4 color:COLOR;};
struct Pixel{float4 p:SV_POSITION;float3 n:NORMAL;float2 uv:TEXCOORD;float height:HEIGHT;float4 color:COLOR;};
Pixel VS(Vertex v){Pixel o;o.p=mul(float4(v.p,1),transform);o.n=mul(float4(v.n,0),rotation).xyz;o.uv=v.uv;o.height=v.p.y;o.color=v.color;return o;}
Texture2D albedo:register(t0);SamplerState linearSampler:register(s0);
float4 PS(Pixel p):SV_TARGET{
 float4 base=material*p.color;if(fill.w>0.5){float3 texel=albedo.Sample(linearSampler,p.uv).rgb;if(sampling.x>.5)texel=lerp(12.92*texel,1.055*pow(max(texel,0),1.0/2.4)-.055,step(.0031308,texel));base.rgb*=texel;}
 float3 n=normalize(p.n+float3(0,.0001,0));float light=.42+.48*saturate(dot(n,normalize(float3(-.5,.7,1))))+.10*saturate(dot(n,float3(1,0,0)));
 float3 color=base.rgb*light;
 if(fill.y>.5&&(fill.z<.5||p.height<=fill.x))color=lerp(color,tint.rgb*(.65+.35*light),tint.a);
 return float4(color,1);
})";
        constexpr std::string_view interfaceShader = R"(
cbuffer vertexBuffer:register(b0){float4x4 ProjectionMatrix;};
struct Vertex{float2 pos:POSITION;float4 col:COLOR0;float2 uv:TEXCOORD0;};
struct Pixel{float4 pos:SV_POSITION;float4 col:COLOR0;float2 uv:TEXCOORD0;};
Pixel VS(Vertex input){Pixel output;output.pos=mul(ProjectionMatrix,float4(input.pos.xy,0.f,1.f));output.col=input.col;output.uv=input.uv;return output;}
SamplerState sampler0:register(s0);Texture2D texture0:register(t0);
float4 PS(Pixel input):SV_Target{return input.col*texture0.Sample(sampler0,input.uv);}
)";
        Compile(preview, "VS", "vs_5_0", "shrimp_preview_vs", directory);
        Compile(preview, "PS", "ps_5_0", "shrimp_preview_ps", directory);
        Compile(interfaceShader, "VS", "vs_4_0", "shrimp_interface_vs", directory);
        Compile(interfaceShader, "PS", "ps_4_0", "shrimp_interface_ps", directory);
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
