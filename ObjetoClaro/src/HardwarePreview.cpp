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
    nointerpolation uint edges : EDGES;
};
Fragment VS(Vertex v) {
    Fragment p;
    p.position = float4(v.screen.xyz * v.screen.w, v.screen.w);
    p.uv = v.uv;
    p.paint = v.paint;
    p.hit = v.hit;
    p.flags = v.flags;
    p.edges = 0;
    return p;
}
struct SceneVertex {
    float3 position : POSITION;
    float3 normal : NORMAL;
    float4 uv : TEXCOORD;
    float4 paint : COLOR0;
    float4 editedPaint : COLOR1;
    int2 hit : HIT;
    uint flags : FLAGS;
};
cbuffer SceneCamera : register(b0) {
    float4 sceneRight;
    float4 sceneUp;
    float4 sceneToward;
    float4 sceneScreen;
    float4 sceneLight;
    float4 sceneMapping;
    float4 styleColor;
    float4 styleOptions;
    float4 viewport;
};
Fragment VSScene(SceneVertex v) {
    Fragment p;
    float depth = dot(v.position, sceneToward.xyz);
    float w = sceneToward.w > .5 ? max(.2, 1. - depth / 2.8) : 1.;
    p.position = float4(sceneScreen.xy * w + float2(
        dot(v.position, sceneRight.xyz) * sceneRight.w,
        dot(v.position, sceneUp.xyz) * sceneUp.w), .5 * w + .45 * depth, w);
    float light = .55 + .45 * abs(dot(v.normal, sceneLight.xyz));
    bool edited = sceneScreen.z > .5;
    p.uv = v.uv.xy;
    if (edited && (v.flags & 64)) {
        float2 q = v.uv.zw - .5;
        p.uv = float2(q.x * sceneMapping.x - q.y * sceneMapping.y + sceneMapping.z,
                     -(q.x * sceneMapping.y + q.y * sceneMapping.x + sceneMapping.w));
    }
    float3 paint = edited ? v.editedPaint.rgb : v.paint.rgb;
    p.paint = float4(floor(saturate(paint * light) * 255. + 1.e-4) / 255., light);
    p.hit = v.hit;
    p.flags = (v.flags >> (edited ? 3 : 0)) & 7;
    p.edges = ((v.flags >> 7) & 7) | ((p.flags & 4) << 1);
    if (styleOptions.x == 1) {
        float3 n = dot(v.normal, sceneToward.xyz)<0 ? -v.normal : v.normal;
        float facing = saturate(dot(n, sceneToward.xyz));
        float diffuse = .37+.63*saturate(dot(n,sceneLight.xyz));
        float spot = pow(saturate(dot(n,normalize(sceneLight.xyz+sceneToward.xyz))),4+72*styleOptions.y);
        float rim = (1-facing)*(1-facing);
        float env = clamp(.45+.65*dot(n,sceneLight.xyz)+.55*rim,.08,1.);
        float3 base = styleColor.rgb;
        float3 lit = base*lerp(diffuse,env,styleOptions.z);
        float3 reflected = spot*styleOptions.y*lerp(float3(.78,.78,.78),.42+.46*base,styleOptions.z);
        float3 hue = float3(1-facing,facing,1-abs(2*facing-1));
        float3 pearl = styleOptions.w*.48*(hue-.4)*(.35+.65*rim);
        p.paint.rgb = floor(saturate(lit+reflected+rim*float3(.04,.06,.10)+pearl)*255.+1.e-4)/255.;
        p.flags &= 4;
    } else if (styleOptions.x >= 2) {
        float3 base = p.paint.rgb;
        if (p.flags & 4) base = lerp(base,float3(139,74,222)/255.,.25);
        p.paint.rgb = (base+styleColor.rgb)*.5;
        p.flags = 0;
    }
    return p;
}
struct EdgePixel {
    float4 position : SV_POSITION;
    nointerpolation float2 origin : ORIGIN;
    nointerpolation float2 direction : DIRECTION;
    nointerpolation float3 color : COLOR;
};
[maxvertexcount(6)]
void GSSceneEdges(triangle Fragment input[3], inout LineStream<EdgePixel> output) {
    [unroll] for (uint i=0;i<3;i++) {
        if (!(input[0].edges & (1u<<i))) continue;
        uint j=(i+1)%3;
        float2 a=(input[i].position.xy/input[i].position.w*float2(.5,-.5)+.5)*viewport.xy;
        float2 b=(input[j].position.xy/input[j].position.w*float2(.5,-.5)+.5)*viewport.xy;
        EdgePixel p;
        p.origin=a;
        p.direction=(b-a)/max(length(b-a),.00001);
        p.color=viewport.z>.5 ? (styleColor.a>.5 ? float3(117,140,167) : float3(122,145,169))/255. :
            (input[0].edges & 8) ? float3(101,168,232)/255. :
            (styleColor.a>.5 ? float3(170,189,206) : float3(82,103,125))/255.;
        p.position=input[i].position;
        p.position.z+=viewport.w*p.position.w;
        output.Append(p);
        p.position=input[j].position;
        p.position.z+=viewport.w*p.position.w;
        output.Append(p);
        output.RestartStrip();
    }
}
float4 PSSceneEdges(EdgePixel p) : SV_Target {
    if (viewport.z>.5 && fmod(max(0.,dot(p.position.xy-p.origin,p.direction)),10.)>=5.) discard;
    return float4(p.color,1);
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
    ComPtr<ID3D11VertexShader> sceneShader;
    ComPtr<ID3D11InputLayout> sceneLayout;
    ComPtr<ID3D11Buffer> sceneBuffer,sceneCamera;
    ComPtr<ID3D11GeometryShader> sceneEdges;
    ComPtr<ID3D11PixelShader> edgePixels;
    ComPtr<ID3D11DepthStencilState> visibleEdges,hiddenEdges;
    std::vector<PreviewSceneBatch> sceneBatches;
    bool sceneUnavailable=false;
    UINT capacity = 0;
    RenderTarget color, hit;
    ComPtr<ID3D11DepthStencilView> depth;
    int width = 0, height = 0;
    double depthLow=0., depthHigh=0.;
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

    bool UploadScene(const std::vector<PreviewSceneVertex>& mesh,std::vector<PreviewSceneBatch> batches)
    {
        if (sceneUnavailable || mesh.empty() || mesh.size()>UINT_MAX/sizeof(PreviewSceneVertex))
            return false;
        if (!sceneShader) {
            constexpr D3D11_INPUT_ELEMENT_DESC elements[]{
                {"POSITION",0,DXGI_FORMAT_R32G32B32_FLOAT,0,offsetof(PreviewSceneVertex,x),D3D11_INPUT_PER_VERTEX_DATA,0},
                {"NORMAL",0,DXGI_FORMAT_R32G32B32_FLOAT,0,offsetof(PreviewSceneVertex,nx),D3D11_INPUT_PER_VERTEX_DATA,0},
                {"TEXCOORD",0,DXGI_FORMAT_R32G32B32A32_FLOAT,0,offsetof(PreviewSceneVertex,u),D3D11_INPUT_PER_VERTEX_DATA,0},
                {"COLOR",0,DXGI_FORMAT_R8G8B8A8_UNORM,0,offsetof(PreviewSceneVertex,color),D3D11_INPUT_PER_VERTEX_DATA,0},
                {"COLOR",1,DXGI_FORMAT_R8G8B8A8_UNORM,0,offsetof(PreviewSceneVertex,editedColor),D3D11_INPUT_PER_VERTEX_DATA,0},
                {"HIT",0,DXGI_FORMAT_R32G32_SINT,0,offsetof(PreviewSceneVertex,owner),D3D11_INPUT_PER_VERTEX_DATA,0},
                {"FLAGS",0,DXGI_FORMAT_R32_UINT,0,offsetof(PreviewSceneVertex,flags),D3D11_INPUT_PER_VERTEX_DATA,0}
            };
            ComPtr<ID3DBlob> code;
            D3D11_BUFFER_DESC constants{};
            constants.ByteWidth=sizeof(float)*36;
            constants.Usage=D3D11_USAGE_DEFAULT;
            constants.BindFlags=D3D11_BIND_CONSTANT_BUFFER;
            if (FAILED(D3DCompile(Shader,sizeof(Shader)-1,nullptr,nullptr,nullptr,"VSScene","vs_5_0",
                    D3DCOMPILE_ENABLE_STRICTNESS|D3DCOMPILE_OPTIMIZATION_LEVEL3,0,&code,nullptr)) ||
                FAILED(gpu->CreateVertexShader(code->GetBufferPointer(),code->GetBufferSize(),nullptr,&sceneShader)) ||
                FAILED(gpu->CreateInputLayout(elements,static_cast<UINT>(std::size(elements)),
                    code->GetBufferPointer(),code->GetBufferSize(),&sceneLayout)) ||
                FAILED(gpu->CreateBuffer(&constants,nullptr,&sceneCamera))) {
                sceneUnavailable=true;
                return false;
            }
        }
        for (const auto& batch:batches)
            if ((batch.original && !Texture(*batch.original)) || (batch.edited && !Texture(*batch.edited)))
                return false;
        D3D11_BUFFER_DESC desc{};
        desc.ByteWidth=static_cast<UINT>(mesh.size()*sizeof(PreviewSceneVertex));
        desc.Usage=D3D11_USAGE_IMMUTABLE;
        desc.BindFlags=D3D11_BIND_VERTEX_BUFFER;
        const D3D11_SUBRESOURCE_DATA data{mesh.data(),0,0};
        if (FAILED(gpu->CreateBuffer(&desc,&data,sceneBuffer.ReleaseAndGetAddressOf())))
            return false;
        sceneBatches=std::move(batches);
        return true;
    }

    void Prepare(const std::vector<PreviewTriangle>& triangles,bool reuseDepthRange)
    {
        if (!reuseDepthRange) {
            depthLow=std::numeric_limits<double>::infinity();
            depthHigh=-depthLow;
            for (const auto& triangle : triangles)
                for (auto p : triangle.points)
                    if (Valid(p)) {
                        depthLow=std::min(depthLow,p.z);
                        depthHigh=std::max(depthHigh,p.z);
                    }
        }
        const double span=std::max(1e-20,depthHigh-depthLow);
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
                    float(.05 + (p.z-depthLow)/span*.9), float(1./p.inverseW),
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

    void BeginDraw()
    {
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
        context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        context->PSSetShader(ps.Get(),nullptr,0);
    }

    void DrawBatch(const Surface* surface,int left,int right,UINT first,UINT count,unsigned anisotropy)
    {
        const D3D11_RECT clip{left,0,right,height};
        context->RSSetScissorRects(1,&clip);
        auto* texture=surface ? textures.at(surface).Get() : nullptr;
        const unsigned filterOffset=anisotropy>=8 ? 8 : anisotropy>=4 ? 4 : 0;
        const unsigned sampler=surface ? filterOffset+((surface->textureMask>>7)&3) : 0;
        context->PSSetShaderResources(0,1,&texture);
        context->PSSetSamplers(0,1,samplers[sampler].GetAddressOf());
        context->Draw(count,first);
    }

    bool EndDraw(Canvas& canvas)
    {
        ID3D11ShaderResourceView* unbound=nullptr;
        context->PSSetShaderResources(0,1,&unbound);
        context->OMSetRenderTargets(0,nullptr,nullptr);
        return Readback(canvas);
    }

    bool PrepareEdges()
    {
        if (sceneEdges && edgePixels && visibleEdges && hiddenEdges) return true;
        constexpr UINT flags=D3DCOMPILE_ENABLE_STRICTNESS|D3DCOMPILE_OPTIMIZATION_LEVEL3;
        ComPtr<ID3DBlob> geometry,pixels;
        D3D11_DEPTH_STENCIL_DESC desc{};
        desc.DepthEnable=TRUE;
        desc.DepthWriteMask=D3D11_DEPTH_WRITE_MASK_ZERO;
        desc.DepthFunc=D3D11_COMPARISON_GREATER_EQUAL;
        if (FAILED(D3DCompile(Shader,sizeof(Shader)-1,nullptr,nullptr,nullptr,"GSSceneEdges","gs_5_0",flags,0,&geometry,nullptr)) ||
            FAILED(D3DCompile(Shader,sizeof(Shader)-1,nullptr,nullptr,nullptr,"PSSceneEdges","ps_5_0",flags,0,&pixels,nullptr)) ||
            FAILED(gpu->CreateGeometryShader(geometry->GetBufferPointer(),geometry->GetBufferSize(),nullptr,sceneEdges.ReleaseAndGetAddressOf())) ||
            FAILED(gpu->CreatePixelShader(pixels->GetBufferPointer(),pixels->GetBufferSize(),nullptr,edgePixels.ReleaseAndGetAddressOf())) ||
            FAILED(gpu->CreateDepthStencilState(&desc,visibleEdges.ReleaseAndGetAddressOf()))) return false;
        desc.DepthFunc=D3D11_COMPARISON_LESS;
        return SUCCEEDED(gpu->CreateDepthStencilState(&desc,hiddenEdges.ReleaseAndGetAddressOf()));
    }

    bool Draw(Canvas& canvas, const std::vector<PreviewTriangle>& triangles, unsigned anisotropy,bool reuseDepthRange)
    {
        if (triangles.size() > UINT_MAX / sizeof(Vertex) / 3 || !Resize(canvas.width, canvas.height))
            return false;
        Prepare(triangles,reuseDepthRange);
        if (!Upload())
            return false;
        for (const auto& batch : batches)
            if (batch.texture && !Texture(*batch.texture))
                return false;
        BeginDraw();
        const UINT stride = sizeof(Vertex), offset = 0;
        context->IASetVertexBuffers(0, 1, buffer.GetAddressOf(), &stride, &offset);
        context->IASetInputLayout(layout.Get());
        context->VSSetShader(vs.Get(), nullptr, 0);
        for (const auto& batch : batches)
            DrawBatch(batch.texture,batch.left,batch.right,batch.start,batch.count,anisotropy);
        return EndDraw(canvas);
    }

    bool DrawScene(Canvas& canvas,const PreviewSceneCamera* cameras,std::size_t count,unsigned anisotropy,
                   PreviewSceneStyle style,const PreviewSceneStyle* paneStyles)
    {
        static_assert(offsetof(PreviewSceneCamera,left)==sizeof(float)*24);
        using Mode=PreviewSceneStyle::Mode;
        const bool xray=style.mode==Mode::XRay || style.mode==Mode::XRayHidden;
        if (!sceneBuffer || (xray && !PrepareEdges()) || !Resize(canvas.width,canvas.height)) return false;
        BeginDraw();
        const UINT stride=sizeof(PreviewSceneVertex),offset=0;
        context->IASetVertexBuffers(0,1,sceneBuffer.GetAddressOf(),&stride,&offset);
        context->IASetInputLayout(sceneLayout.Get());
        context->VSSetShader(sceneShader.Get(),nullptr,0);
        context->VSSetConstantBuffers(0,1,sceneCamera.GetAddressOf());
        struct Constants {
            float camera[24];
            std::array<float,4> color,options,viewport;
        };
        Constants constants{{},{},{},{float(width),float(height),0,0}};
        const auto update=[&](const PreviewSceneCamera& camera) {
            const auto current=paneStyles && camera.pane>=1 && camera.pane<=2 ? paneStyles[camera.pane-1] : style;
            const auto paint=xray ? (current.dark ? 0x2e5886u : 0xd9eeffu) : current.color;
            const auto channel=[&](int shift){return float((paint>>shift)&255)/255.f;};
            constants.color={channel(16),channel(8),channel(0),float(current.dark)};
            constants.options={float(current.mode),current.gloss,current.metal,float(current.iridescent)};
            std::memcpy(constants.camera,&camera,sizeof(constants.camera));
            context->UpdateSubresource(sceneCamera.Get(),0,nullptr,&constants,0,0);
        };
        for (std::size_t i=0;i<count;++i) {
            const auto& camera=cameras[i];
            update(camera);
            for (const auto& batch:sceneBatches) {
                if (batch.pane!=camera.pane) continue;
                DrawBatch(camera.screen[2]>.5f ? batch.edited : batch.original,
                    camera.left,camera.edge,batch.first,batch.count,anisotropy);
            }
        }
        if (xray) {
            context->OMSetRenderTargets(1,color.view.GetAddressOf(),depth.Get());
            context->GSSetShader(sceneEdges.Get(),nullptr,0);
            context->PSSetShader(edgePixels.Get(),nullptr,0);
            context->GSSetConstantBuffers(0,1,sceneCamera.GetAddressOf());
            context->PSSetConstantBuffers(0,1,sceneCamera.GetAddressOf());
            const auto drawEdges=[&](bool hidden) {
                constants.viewport[2]=float(hidden);
                constants.viewport[3]=.0006f;
                context->OMSetDepthStencilState(hidden ? hiddenEdges.Get() : visibleEdges.Get(),0);
                for (std::size_t i=0;i<count;++i) {
                    const auto& camera=cameras[i];
                    update(camera);
                    const D3D11_RECT clip{camera.left,0,camera.edge,height};
                    context->RSSetScissorRects(1,&clip);
                    for (const auto& batch:sceneBatches)
                        if (batch.pane==camera.pane) context->Draw(batch.count,batch.first);
                }
            };
            if (style.mode==Mode::XRayHidden) drawEdges(true);
            drawEdges(false);
            context->GSSetShader(nullptr,nullptr,0);
        }
        return EndDraw(canvas);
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

bool HardwarePreview::Draw(Canvas& canvas, const std::vector<PreviewTriangle>& triangles, unsigned anisotropy,
                           bool reuseDepthRange)
{
    if (device && device->Draw(canvas, triangles, anisotropy,reuseDepthRange))
        return true;
    device.reset();
    failed = true;
    return false;
}

bool HardwarePreview::UploadScene(const std::vector<PreviewSceneVertex>& mesh,std::vector<PreviewSceneBatch> batches)
{
    return device && device->UploadScene(mesh,std::move(batches));
}

bool HardwarePreview::DrawScene(Canvas& canvas,const PreviewSceneCamera* cameras,std::size_t count,unsigned anisotropy,
                                PreviewSceneStyle style,const PreviewSceneStyle* paneStyles)
{
    return device && device->DrawScene(canvas,cameras,count,anisotropy,style,paneStyles);
}

void HardwarePreview::ClearScene()
{
    if (device) {
        device->sceneBuffer.Reset();
        device->sceneBatches.clear();
    }
}

void HardwarePreview::ClearTextures()
{
    ClearScene();
    if (device)
        device->textures.clear();
}

void HardwarePreview::Reset()
{
    device.reset();
    failed = false;
}

}
