#include "HardwarePreview.hpp"

#include <d3d11.h>
#include <d3dcompiler.h>
#include <wrl/client.h>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>
#include <limits>
#include <unordered_map>

namespace claro {
namespace {

using Microsoft::WRL::ComPtr;

constexpr char Shader[] = R"(
struct Vertex {
    float4 screen : POSITION;
    float2 uv : TEXCOORD;
    float4 paint : COLOR;
    int2 hit : HIT;
    uint flags : FLAGS;
};
struct Fragment {
    float4 position : SV_POSITION;
    float2 uv : TEXCOORD;
    nointerpolation float4 paint : COLOR;
    nointerpolation int2 hit : HIT;
    nointerpolation uint flags : FLAGS;
};
Fragment VS(Vertex v) {
    Fragment p;
    p.position = float4(v.screen.xyz * v.screen.w, v.screen.w);
    p.uv = v.uv;
    p.paint = v.paint;
    p.hit = v.hit;
    p.flags = v.flags;
    return p;
}
Texture2D image : register(t0);
SamplerState filter : register(s0);
struct Output { float4 color : SV_Target0; int2 hit : SV_Target1; };
Output PS(Fragment p) {
    float3 rgb = p.paint.rgb;
    if (p.flags & 1) {
        float4 texel = image.Sample(filter, p.uv);
        if (p.flags & 2) clip(texel.a - 128.0/255.0);
        rgb = texel.rgb * p.paint.a;
    }
    if (p.flags & 4) rgb = lerp(rgb, float3(139,74,222)/255.0, 0.25);
    Output result;
    result.color = float4(rgb, 1.0);
    result.hit = p.hit;
    return result;
}
)";

struct Vertex {
    float x, y, z, w, u, v, r, g, b, light;
    int owner, material;
    unsigned flags;
};

struct Batch {
    const Surface* texture;
    int left, right;
    UINT start, count;
};

struct RenderTarget {
    ComPtr<ID3D11Texture2D> pixels, staging;
    ComPtr<ID3D11RenderTargetView> view;

    bool Create(ID3D11Device* device, D3D11_TEXTURE2D_DESC desc, DXGI_FORMAT format)
    {
        desc.Format = format;
        desc.BindFlags = D3D11_BIND_RENDER_TARGET;
        if (FAILED(device->CreateTexture2D(&desc, nullptr, &pixels)) ||
            FAILED(device->CreateRenderTargetView(pixels.Get(), nullptr, &view)))
            return false;
        desc.Usage = D3D11_USAGE_STAGING;
        desc.BindFlags = 0;
        desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
        return SUCCEEDED(device->CreateTexture2D(&desc, nullptr, &staging));
    }
};

bool Valid(Projected p)
{
    return std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z) &&
        std::isfinite(p.inverseW) && p.inverseW > 0.;
}

}

struct HardwarePreview::Device {
    ComPtr<ID3D11Device> gpu;
    ComPtr<ID3D11DeviceContext> context;
    ComPtr<ID3D11VertexShader> vs;
    ComPtr<ID3D11PixelShader> ps;
    ComPtr<ID3D11InputLayout> layout;
    ComPtr<ID3D11RasterizerState> raster;
    ComPtr<ID3D11DepthStencilState> depthState;
    std::array<ComPtr<ID3D11SamplerState>, 12> samplers;
    std::unordered_map<const Surface*, ComPtr<ID3D11ShaderResourceView>> textures;
    ComPtr<ID3D11Buffer> buffer;
    UINT capacity = 0;
    RenderTarget color, hit;
    ComPtr<ID3D11DepthStencilView> depth;
    int width = 0, height = 0;
    std::vector<Vertex> vertices;
    std::vector<Batch> batches;

    bool Initialize()
    {
        constexpr D3D_FEATURE_LEVEL feature = D3D_FEATURE_LEVEL_11_0;
        if (FAILED(D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT,
            &feature, 1, D3D11_SDK_VERSION, &gpu, nullptr, &context)))
            return false;

        ComPtr<ID3DBlob> vsCode, psCode;
        constexpr UINT flags = D3DCOMPILE_ENABLE_STRICTNESS | D3DCOMPILE_OPTIMIZATION_LEVEL3;
        if (FAILED(D3DCompile(Shader, sizeof(Shader)-1, nullptr, nullptr, nullptr, "VS", "vs_5_0", flags, 0, &vsCode, nullptr)) ||
            FAILED(D3DCompile(Shader, sizeof(Shader)-1, nullptr, nullptr, nullptr, "PS", "ps_5_0", flags, 0, &psCode, nullptr)) ||
            FAILED(gpu->CreateVertexShader(vsCode->GetBufferPointer(), vsCode->GetBufferSize(), nullptr, &vs)) ||
            FAILED(gpu->CreatePixelShader(psCode->GetBufferPointer(), psCode->GetBufferSize(), nullptr, &ps)))
            return false;

        constexpr D3D11_INPUT_ELEMENT_DESC elements[]{
            {"POSITION",0,DXGI_FORMAT_R32G32B32A32_FLOAT,0,offsetof(Vertex,x),D3D11_INPUT_PER_VERTEX_DATA,0},
            {"TEXCOORD",0,DXGI_FORMAT_R32G32_FLOAT,0,offsetof(Vertex,u),D3D11_INPUT_PER_VERTEX_DATA,0},
            {"COLOR",0,DXGI_FORMAT_R32G32B32A32_FLOAT,0,offsetof(Vertex,r),D3D11_INPUT_PER_VERTEX_DATA,0},
            {"HIT",0,DXGI_FORMAT_R32G32_SINT,0,offsetof(Vertex,owner),D3D11_INPUT_PER_VERTEX_DATA,0},
            {"FLAGS",0,DXGI_FORMAT_R32_UINT,0,offsetof(Vertex,flags),D3D11_INPUT_PER_VERTEX_DATA,0}
        };
        if (FAILED(gpu->CreateInputLayout(elements, static_cast<UINT>(std::size(elements)),
            vsCode->GetBufferPointer(), vsCode->GetBufferSize(), &layout)))
            return false;

        D3D11_RASTERIZER_DESC rasterDesc{};
        rasterDesc.FillMode = D3D11_FILL_SOLID;
        rasterDesc.CullMode = D3D11_CULL_NONE;
        rasterDesc.DepthClipEnable = TRUE;
        rasterDesc.ScissorEnable = TRUE;
        D3D11_DEPTH_STENCIL_DESC depthDesc{};
        depthDesc.DepthEnable = TRUE;
        depthDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
        depthDesc.DepthFunc = D3D11_COMPARISON_GREATER;
        if (FAILED(gpu->CreateRasterizerState(&rasterDesc, &raster)) ||
            FAILED(gpu->CreateDepthStencilState(&depthDesc, &depthState)))
            return false;

        for (unsigned i = 0; i < samplers.size(); ++i) {
            D3D11_SAMPLER_DESC sampler{};
            sampler.Filter = i<4 ? D3D11_FILTER_MIN_MAG_MIP_LINEAR : D3D11_FILTER_ANISOTROPIC;
            sampler.AddressU = i & 1 ? D3D11_TEXTURE_ADDRESS_MIRROR : D3D11_TEXTURE_ADDRESS_WRAP;
            sampler.AddressV = i & 2 ? D3D11_TEXTURE_ADDRESS_MIRROR : D3D11_TEXTURE_ADDRESS_WRAP;
            sampler.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
            sampler.ComparisonFunc = D3D11_COMPARISON_NEVER;
            sampler.MaxAnisotropy = i<4 ? 1 : i<8 ? 4 : 8;
            sampler.MaxLOD = D3D11_FLOAT32_MAX;
            if (FAILED(gpu->CreateSamplerState(&sampler, &samplers[i]))) {
                if (i<4) return false;
                samplers[i]=samplers[i%4];
            }
        }
        return true;
    }

    bool Resize(int newWidth, int newHeight)
    {
        if (newWidth == width && newHeight == height)
            return true;
        D3D11_TEXTURE2D_DESC desc{};
        desc.Width = newWidth;
        desc.Height = newHeight;
        desc.MipLevels = desc.ArraySize = desc.SampleDesc.Count = 1;
        RenderTarget newColor, newHit;
        if (!newColor.Create(gpu.Get(), desc, DXGI_FORMAT_B8G8R8A8_UNORM) ||
            !newHit.Create(gpu.Get(), desc, DXGI_FORMAT_R32G32_SINT))
            return false;
        desc.Format = DXGI_FORMAT_D32_FLOAT;
        desc.BindFlags = D3D11_BIND_DEPTH_STENCIL;
        ComPtr<ID3D11Texture2D> depthTexture;
        ComPtr<ID3D11DepthStencilView> newDepth;
        if (FAILED(gpu->CreateTexture2D(&desc, nullptr, &depthTexture)) ||
            FAILED(gpu->CreateDepthStencilView(depthTexture.Get(), nullptr, &newDepth)))
            return false;
        color = std::move(newColor);
        hit = std::move(newHit);
        depth = std::move(newDepth);
        width = newWidth;
        height = newHeight;
        return true;
    }

    ID3D11ShaderResourceView* Texture(const Surface& surface)
    {
        const auto found = textures.find(&surface);
        if (found != textures.end())
            return found->second.Get();

        D3D11_TEXTURE2D_DESC desc{};
        desc.Width = surface.previewWidth;
        desc.Height = surface.previewHeight;
        desc.MipLevels = static_cast<UINT>(1 + surface.mipmaps.size());
        desc.ArraySize = desc.SampleDesc.Count = 1;
        desc.Format = DXGI_FORMAT_B8G8R8A8_UNORM;
        desc.Usage = D3D11_USAGE_IMMUTABLE;
        desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
        std::vector<D3D11_SUBRESOURCE_DATA> data{{surface.preview.data(), desc.Width * 4, 0}};
        UINT stride = desc.Width;
        for (const auto& level : surface.mipmaps) {
            stride = std::max(1u, stride/2);
            data.push_back({level.data(), stride * 4, 0});
        }
        ComPtr<ID3D11Texture2D> texture;
        ComPtr<ID3D11ShaderResourceView> view;
        if (FAILED(gpu->CreateTexture2D(&desc, data.data(), &texture)) ||
            FAILED(gpu->CreateShaderResourceView(texture.Get(), nullptr, &view)))
            return nullptr;
        return textures.emplace(&surface, std::move(view)).first->second.Get();
    }

    bool Upload()
    {
        const auto bytes = static_cast<UINT>(vertices.size() * sizeof(Vertex));
        if (!bytes)
            return true;
        if (bytes > capacity) {
            D3D11_BUFFER_DESC desc{};
            desc.ByteWidth = capacity = static_cast<UINT>(
                std::min<std::uint64_t>(UINT_MAX, std::uint64_t(bytes) * 5/4));
            desc.Usage = D3D11_USAGE_DYNAMIC;
            desc.BindFlags = D3D11_BIND_VERTEX_BUFFER;
            desc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
            if (FAILED(gpu->CreateBuffer(&desc, nullptr, buffer.ReleaseAndGetAddressOf())))
                return false;
        }
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (FAILED(context->Map(buffer.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
            return false;
        std::memcpy(mapped.pData, vertices.data(), bytes);
        context->Unmap(buffer.Get(), 0);
        return true;
    }

    void Prepare(const std::vector<PreviewTriangle>& triangles)
    {
        double low = std::numeric_limits<double>::infinity(), high = -low;
        for (const auto& triangle : triangles)
            for (auto p : triangle.points)
                if (Valid(p)) {
                    low = std::min(low, p.z);
                    high = std::max(high, p.z);
                }
        const double span = std::max(1e-20, high-low);
        vertices.clear();
        vertices.reserve(triangles.size() * 3);
        batches.clear();
        for (const auto& triangle : triangles) {
            if (!std::all_of(triangle.points.begin(), triangle.points.end(), Valid))
                continue;
            if (batches.empty() || batches.back().texture != triangle.texture ||
                batches.back().left != triangle.left || batches.back().right != triangle.right)
                batches.push_back({triangle.texture, triangle.left, triangle.right, static_cast<UINT>(vertices.size()), 0});
            batches.back().count += 3;
            const unsigned flags = (triangle.texture ? 1u : 0u) |
                (triangle.texture && (triangle.texture->textureMask & 1) ? 2u : 0u) |
                (triangle.highlighted ? 4u : 0u);
            const auto channel = [&](int shift) { return ((triangle.color >> shift) & 255) / 255.f; };
            for (std::size_t i = 0; i < triangle.points.size(); ++i) {
                const auto p = triangle.points[i];
                vertices.push_back({float(2. * p.x/width-1.), float(1.-2.*p.y/height),
                    float(.05 + (p.z-low)/span*.9), float(1./p.inverseW),
                    float(triangle.uv[i].x), float(-triangle.uv[i].y), channel(16), channel(8), channel(0),
                    float(triangle.light), triangle.owner+1, triangle.material, flags});
            }
        }
    }

    bool Readback(Canvas& canvas)
    {
        // Keep color and hit data from the same frame, including during mouse interaction.
        context->CopyResource(color.staging.Get(), color.pixels.Get());
        context->CopyResource(hit.staging.Get(), hit.pixels.Get());
        D3D11_MAPPED_SUBRESOURCE rgb{}, ids{};
        if (FAILED(context->Map(color.staging.Get(), 0, D3D11_MAP_READ, 0, &rgb)))
            return false;
        if (FAILED(context->Map(hit.staging.Get(), 0, D3D11_MAP_READ, 0, &ids))) {
            context->Unmap(color.staging.Get(), 0);
            return false;
        }
        const bool valid = SUCCEEDED(gpu->GetDeviceRemovedReason());
        if (valid)
            for (int y = 0; y < height; ++y) {
                const auto row = std::size_t(y) * width;
                const auto* pixels = reinterpret_cast<const std::uint32_t*>(
                    static_cast<const char*>(rgb.pData) + std::size_t(y) * rgb.RowPitch);
                const auto* picks = reinterpret_cast<const int*>(
                    static_cast<const char*>(ids.pData) + std::size_t(y) * ids.RowPitch);
                std::memcpy(canvas.pixels.data()+row, pixels, std::size_t(width)*sizeof(*pixels));
                for (int x = 0; x < width; ++x) {
                    canvas.owners[row+x] = picks[2*x] - 1;
                    if (!canvas.materials.empty())
                        canvas.materials[row+x] = picks[2*x+1];
                }
            }
        context->Unmap(hit.staging.Get(), 0);
        context->Unmap(color.staging.Get(), 0);
        return valid;
    }

    bool Draw(Canvas& canvas, const std::vector<PreviewTriangle>& triangles, unsigned anisotropy)
    {
        if (triangles.size() > UINT_MAX / sizeof(Vertex) / 3 || !Resize(canvas.width, canvas.height))
            return false;
        Prepare(triangles);
        if (!Upload())
            return false;
        // Upload all required textures before changing render state.
        for (const auto& batch : batches)
            if (batch.texture && !Texture(*batch.texture))
                return false;

        ID3D11RenderTargetView* targets[]{color.view.Get(), hit.view.Get()};
        context->OMSetRenderTargets(2, targets, depth.Get());
        constexpr float background[]{247/255.f, 249/255.f, 252/255.f, 1};
        constexpr float empty[]{0, 0, 0, 0};
        context->ClearRenderTargetView(targets[0], background);
        context->ClearRenderTargetView(targets[1], empty);
        context->ClearDepthStencilView(depth.Get(), D3D11_CLEAR_DEPTH, 0.f, 0);
        context->OMSetDepthStencilState(depthState.Get(), 0);
        context->RSSetState(raster.Get());
        const D3D11_VIEWPORT viewport{0, 0, float(width), float(height), 0, 1};
        context->RSSetViewports(1, &viewport);
        const UINT stride = sizeof(Vertex), offset = 0;
        context->IASetVertexBuffers(0, 1, buffer.GetAddressOf(), &stride, &offset);
        context->IASetInputLayout(layout.Get());
        context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        context->VSSetShader(vs.Get(), nullptr, 0);
        context->PSSetShader(ps.Get(), nullptr, 0);
        const unsigned filterOffset=anisotropy>=8 ? 8 : anisotropy>=4 ? 4 : 0;
        for (const auto& batch : batches) {
            const D3D11_RECT clip{batch.left, 0, batch.right, height};
            context->RSSetScissorRects(1, &clip);
            auto* texture = batch.texture ? textures.at(batch.texture).Get() : nullptr;
            const unsigned sampler=batch.texture ? filterOffset+((batch.texture->textureMask>>7)&3) : 0;
            context->PSSetShaderResources(0, 1, &texture);
            context->PSSetSamplers(0, 1, samplers[sampler].GetAddressOf());
            context->Draw(batch.count, batch.start);
        }
        ID3D11ShaderResourceView* unbound = nullptr;
        context->PSSetShaderResources(0, 1, &unbound);
        context->OMSetRenderTargets(0, nullptr, nullptr);
        return Readback(canvas);
    }
};

void PreviewTriangle::Draw(Canvas& canvas) const
{
    canvas.Draw(points[0], points[1], points[2], owner, color, texture, uv, light, left, right, material, highlighted);
}

HardwarePreview::HardwarePreview() = default;
HardwarePreview::~HardwarePreview() = default;

bool HardwarePreview::Ready()
{
    if (!device && !failed) {
        auto candidate = std::make_unique<Device>();
        if (candidate->Initialize())
            device = std::move(candidate);
        else
            failed = true;
    }
    return device != nullptr;
}

bool HardwarePreview::Draw(Canvas& canvas, const std::vector<PreviewTriangle>& triangles, unsigned anisotropy)
{
    if (device && device->Draw(canvas, triangles, anisotropy))
        return true;
    device.reset();
    failed = true;
    return false;
}

void HardwarePreview::ClearTextures()
{
    if (device)
        device->textures.clear();
}

void HardwarePreview::Reset()
{
    device.reset();
    failed = false;
}

}
