// gt5_rec_small.h - [highlights] the window's picture made smaller on the graphics card before it is read back (Direct3D 12): a race's
// clips are 1080 lines at most, and a 4K picture is four times the bytes over the bus. Part of gt5_rec_dx12.cpp.
//
// The window's buffer can't be read by a shader: it is copied within the card first, then drawn into a picture of the wanted size,
// four samples a pixel (exact at half the size), and that one is what the recorder copies out.
#pragma once
#include <d3d12.h>
#include <d3dcompiler.h>
#include <cstdio>
#include <cstring>
#pragma comment(lib, "d3dcompiler.lib")
#pragma comment(lib, "d3d12.lib")

namespace gt5rec {

class Small {
public:
    // Draws the top left w x h of pic (in `state`, and left in it) into a picture of out_w x out_h, which comes back in the COPY_SOURCE
    // state, in pic's plain 8-bit format. Null: it can't, or not now. busy: the last ones may still be in the card's hands (no new sizes then).
    ID3D12Resource* draw(ID3D12Device* dev, ID3D12GraphicsCommandList* l, ID3D12Resource* pic, D3D12_RESOURCE_STATES state, unsigned w,
                         unsigned h, unsigned out_w, unsigned out_h, bool busy)
    {
        if (failed_) return nullptr;
        const D3D12_RESOURCE_DESC d = pic->GetDesc();
        const DXGI_FORMAT f = plain(d.Format);
        if (f == DXGI_FORMAT_UNKNOWN) return nullptr;
        if (!copy_ || cw_ != w || ch_ != h || ow_ != out_w || oh_ != out_h || fmt_ != d.Format) {
            if (busy) return nullptr;
            release_pictures();
            if (!make(dev, d.Format, f, w, h, out_w, out_h)) { release(); failed_ = true; fprintf(stderr, "[rec] the clips' pictures can't be made smaller on the card\n"); return nullptr; }
        }
        D3D12_RESOURCE_BARRIER b[3];
        int n = 0;
        if (state != D3D12_RESOURCE_STATE_COPY_SOURCE) trans(b[n++], pic, state, D3D12_RESOURCE_STATE_COPY_SOURCE);
        trans(b[n++], copy_, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COPY_DEST);
        l->ResourceBarrier((UINT)n, b);
        D3D12_TEXTURE_COPY_LOCATION to = {}, from = {};
        to.pResource = copy_; to.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        from.pResource = pic; from.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        const D3D12_BOX box = {0, 0, 0, w, h, 1};
        l->CopyTextureRegion(&to, 0, 0, 0, &from, &box);
        n = 0;
        if (state != D3D12_RESOURCE_STATE_COPY_SOURCE) trans(b[n++], pic, D3D12_RESOURCE_STATE_COPY_SOURCE, state);
        trans(b[n++], copy_, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        trans(b[n++], out_, D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET);
        l->ResourceBarrier((UINT)n, b);
        const D3D12_VIEWPORT vp = {0.0f, 0.0f, (float)out_w, (float)out_h, 0.0f, 1.0f};
        const D3D12_RECT sc = {0, 0, (LONG)out_w, (LONG)out_h};
        const D3D12_CPU_DESCRIPTOR_HANDLE rtv = rtvs_->GetCPUDescriptorHandleForHeapStart();
        // half the distance between two samples, in the large picture: a quarter of a small pixel each way
        const float step[4] = {0.25f / (float)out_w, 0.25f / (float)out_h, 0.0f, 0.0f};
        l->SetDescriptorHeaps(1, &srvs_);
        l->SetGraphicsRootSignature(rs_);
        l->SetPipelineState(pso_);
        l->RSSetViewports(1, &vp);
        l->RSSetScissorRects(1, &sc);
        l->OMSetRenderTargets(1, &rtv, FALSE, nullptr);
        l->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        l->SetGraphicsRootDescriptorTable(0, srvs_->GetGPUDescriptorHandleForHeapStart());
        l->SetGraphicsRoot32BitConstants(1, 4, step, 0);
        l->DrawInstanced(3, 1, 0, 0);
        trans(b[0], out_, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_COPY_SOURCE);
        l->ResourceBarrier(1, b);
        return out_;
    }

    void release()
    {
        release_pictures();
        drop(pso_); drop(rs_); drop(srvs_); drop(rtvs_);
    }
    bool failed() const { return failed_; }

private:
    ID3D12Resource *copy_ = nullptr, *out_ = nullptr;
    ID3D12RootSignature* rs_ = nullptr;
    ID3D12PipelineState* pso_ = nullptr;
    ID3D12DescriptorHeap *srvs_ = nullptr, *rtvs_ = nullptr;
    DXGI_FORMAT fmt_ = DXGI_FORMAT_UNKNOWN, pso_fmt_ = DXGI_FORMAT_UNKNOWN;
    unsigned cw_ = 0, ch_ = 0, ow_ = 0, oh_ = 0;
    bool failed_ = false;

    template <class T> static void drop(T*& p) { if (p) p->Release(); p = nullptr; }
    void release_pictures() { drop(copy_); drop(out_); }
    static void trans(D3D12_RESOURCE_BARRIER& b, ID3D12Resource* r, D3D12_RESOURCE_STATES from, D3D12_RESOURCE_STATES to)
    {
        b = {};
        b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
        b.Transition = {r, D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES, from, to};
    }
    // The numbers as they are: no sRGB on the way in or out.
    static DXGI_FORMAT plain(DXGI_FORMAT f)
    {
        switch (f) {
        case DXGI_FORMAT_R8G8B8A8_TYPELESS: case DXGI_FORMAT_R8G8B8A8_UNORM: case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB: return DXGI_FORMAT_R8G8B8A8_UNORM;
        case DXGI_FORMAT_B8G8R8A8_UNORM: case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB: case DXGI_FORMAT_B8G8R8A8_TYPELESS: return DXGI_FORMAT_B8G8R8A8_UNORM;
        case DXGI_FORMAT_B8G8R8X8_UNORM: case DXGI_FORMAT_B8G8R8X8_UNORM_SRGB: case DXGI_FORMAT_B8G8R8X8_TYPELESS: return DXGI_FORMAT_B8G8R8X8_UNORM;
        default: return DXGI_FORMAT_UNKNOWN;
        }
    }
    static DXGI_FORMAT family(DXGI_FORMAT f)
    {
        return f == DXGI_FORMAT_R8G8B8A8_UNORM ? DXGI_FORMAT_R8G8B8A8_TYPELESS : f == DXGI_FORMAT_B8G8R8A8_UNORM ? DXGI_FORMAT_B8G8R8A8_TYPELESS : DXGI_FORMAT_B8G8R8X8_TYPELESS;
    }

    bool program(ID3D12Device* dev, DXGI_FORMAT f)
    {
        static const char vs[] = "float4 main(uint i : SV_VertexID, out float2 t : T) : SV_Position { t = float2((i << 1) & 2, i & 2); return float4(t * float2(2, -2) + float2(-1, 1), 0, 1); }";
        static const char ps[] = "Texture2D p : register(t0); SamplerState s : register(s0); cbuffer c : register(b0) { float2 d; };"
                                 "float4 main(float4 at : SV_Position, float2 t : T) : SV_Target {"
                                 " return float4((p.Sample(s, t + float2(-d.x, -d.y)).rgb + p.Sample(s, t + float2(d.x, -d.y)).rgb + p.Sample(s, t + float2(-d.x, d.y)).rgb + p.Sample(s, t + d).rgb) * 0.25, 1); }";
        ID3DBlob *v = nullptr, *p = nullptr, *sig = nullptr, *err = nullptr;
        bool ok = SUCCEEDED(D3DCompile(vs, sizeof vs - 1, "gt5_small_vs", nullptr, nullptr, "main", "vs_5_0", 0, 0, &v, &err)) &&
                  SUCCEEDED(D3DCompile(ps, sizeof ps - 1, "gt5_small_ps", nullptr, nullptr, "main", "ps_5_0", 0, 0, &p, &err));
        if (ok && !rs_) {
            D3D12_DESCRIPTOR_RANGE range = {D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1, 0, 0, 0};
            D3D12_ROOT_PARAMETER param[2] = {};
            param[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
            param[0].DescriptorTable = {1, &range};
            param[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
            param[1].Constants = {0, 0, 4};
            param[0].ShaderVisibility = param[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
            D3D12_STATIC_SAMPLER_DESC smp = {};
            smp.Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;
            smp.AddressU = smp.AddressV = smp.AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
            smp.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
            const D3D12_ROOT_SIGNATURE_DESC rd = {2, param, 1, &smp, D3D12_ROOT_SIGNATURE_FLAG_NONE};
            ok = SUCCEEDED(D3D12SerializeRootSignature(&rd, D3D_ROOT_SIGNATURE_VERSION_1, &sig, &err)) &&
                 SUCCEEDED(dev->CreateRootSignature(0, sig->GetBufferPointer(), sig->GetBufferSize(), IID_PPV_ARGS(&rs_)));
        }
        if (ok) {
            D3D12_GRAPHICS_PIPELINE_STATE_DESC pd = {};
            pd.pRootSignature = rs_;
            pd.VS = {v->GetBufferPointer(), v->GetBufferSize()};
            pd.PS = {p->GetBufferPointer(), p->GetBufferSize()};
            pd.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
            pd.SampleMask = ~0u;
            pd.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
            pd.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
            pd.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
            pd.NumRenderTargets = 1;
            pd.RTVFormats[0] = f;
            pd.SampleDesc.Count = 1;
            ok = SUCCEEDED(dev->CreateGraphicsPipelineState(&pd, IID_PPV_ARGS(&pso_)));
        }
        if (v) v->Release();
        if (p) p->Release();
        if (sig) sig->Release();
        if (err) err->Release();
        pso_fmt_ = f;
        return ok;
    }

    bool make(ID3D12Device* dev, DXGI_FORMAT src, DXGI_FORMAT f, unsigned w, unsigned h, unsigned out_w, unsigned out_h)
    {
        if (!pso_ || pso_fmt_ != f) { drop(pso_); if (!program(dev, f)) return false; }
        if (!srvs_) {
            D3D12_DESCRIPTOR_HEAP_DESC hd = {D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV, 1, D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE, 0};
            if (FAILED(dev->CreateDescriptorHeap(&hd, IID_PPV_ARGS(&srvs_)))) return false;
            hd = {D3D12_DESCRIPTOR_HEAP_TYPE_RTV, 1, D3D12_DESCRIPTOR_HEAP_FLAG_NONE, 0};
            if (FAILED(dev->CreateDescriptorHeap(&hd, IID_PPV_ARGS(&rtvs_)))) return false;
        }
        D3D12_HEAP_PROPERTIES hp = {};
        hp.Type = D3D12_HEAP_TYPE_DEFAULT;
        D3D12_RESOURCE_DESC d = {};
        d.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
        d.Width = w; d.Height = h; d.DepthOrArraySize = 1; d.MipLevels = 1;
        d.Format = family(f);
        d.SampleDesc.Count = 1;
        if (FAILED(dev->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &d, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, nullptr, IID_PPV_ARGS(&copy_)))) return false;
        d.Width = out_w; d.Height = out_h;
        d.Format = f;
        d.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
        if (FAILED(dev->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &d, D3D12_RESOURCE_STATE_COPY_SOURCE, nullptr, IID_PPV_ARGS(&out_)))) return false;
        D3D12_SHADER_RESOURCE_VIEW_DESC sv = {};
        sv.Format = f;
        sv.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
        sv.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
        sv.Texture2D.MipLevels = 1;
        dev->CreateShaderResourceView(copy_, &sv, srvs_->GetCPUDescriptorHandleForHeapStart());
        dev->CreateRenderTargetView(out_, nullptr, rtvs_->GetCPUDescriptorHandleForHeapStart());
        fmt_ = src; cw_ = w; ch_ = h; ow_ = out_w; oh_ = out_h;
        return true;
    }
};

}  // namespace gt5rec
