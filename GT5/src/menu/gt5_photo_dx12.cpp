// gt5_photo_dx12.cpp - [photo] Photo Mode's work on the finished picture (see gt5_photo_dx12.h). UTF-8.
//
// Three small passes, each only on the frames gt5_photo.cpp asks for. Adding a picture in: the back buffer is
// copied to a texture of its own (a swap chain's buffer can't be read by a shader), and one triangle draws it
// into a 32-bit float texture through blending, taking the screen's curve off first (sRGB to light): the
// texture keeps the average, new = old + (picture - old) / n, the blend factor being 1 / n. Showing it: one
// triangle draws the average back into the back buffer, the screen's curve put back on, the part outside a
// chosen crop dimmed. Reading it: one copy of the float texture into a read-back buffer; a thread of its own
// waits for the GPU and hands the rows over. The float texture is 16 bytes a pixel (33 MB at 1920 x 1080), and
// is let go a few frames after Photo Mode closes.
#include "gt5_photo_dx12.h"

#include <d3dcompiler.h>
#include <windows.h>
#include <atomic>
#include <stdio.h>
#include <string.h>
#include <thread>

namespace gt5photogpu {
namespace {

enum { OLD_SLOTS = 8, OLD_FRAMES = 6, IDLE_FRAMES = 120 };

struct Gpu {
    ID3D12Device* dev = nullptr;
    ID3D12DescriptorHeap* srv = nullptr;       // [0] the copy, [1] the average
    ID3D12DescriptorHeap* rtv = nullptr;       // the average as a target
    ID3D12RootSignature* rs = nullptr;
    ID3DBlob* vs = nullptr;
    ID3DBlob* ps_acc = nullptr;
    ID3DBlob* ps_prev = nullptr;
    ID3D12PipelineState* pso_acc = nullptr;
    ID3D12PipelineState* pso_prev = nullptr;
    DXGI_FORMAT prev_fmt = DXGI_FORMAT_UNKNOWN;
    ID3D12Resource* copy = nullptr;
    ID3D12Resource* acc = nullptr;
    D3D12_RESOURCE_STATES acc_state = D3D12_RESOURCE_STATE_RENDER_TARGET;
    UINT64 w = 0;
    UINT h = 0;
    DXGI_FORMAT bb_fmt = DXGI_FORMAT_UNKNOWN;
    ID3D12Resource* old[OLD_SLOTS] = {};
    unsigned old_age[OLD_SLOTS] = {};
    unsigned idle_frames = 0;
    bool failed = false;
    bool said_format = false;
    // the photo being read back
    std::atomic<bool> busy{false};
    ID3D12Resource* rb = nullptr;
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT fp = {};
    UINT64 total = 0;
    std::thread worker;
};
Gpu s;

const char k_vs[] =
    "float4 main(uint id : SV_VertexID) : SV_Position {\n"
    "    float2 p = float2((id << 1) & 2, id & 2);\n"
    "    return float4(p * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);\n"
    "}\n";
// The copy is read through a plain (UNORM) view, so its values are the screen's whatever the game's own view
// of the buffer is; the curve is taken off here.
const char k_ps_acc[] =
    "Texture2D<float4> Src : register(t0);\n"
    "float4 main(float4 pos : SV_Position) : SV_Target {\n"
    "    float3 c = saturate(Src.Load(int3(pos.xy, 0)).rgb);\n"
    "    float3 lin = c <= 0.04045 ? c / 12.92 : pow((c + 0.055) / 1.055, 2.4);\n"
    "    return float4(lin, 1.0);\n"
    "}\n";
// opt.x: the target is an sRGB view (it puts the curve on itself); opt.y: how much the part outside the crop
// is dimmed.
const char k_ps_prev[] =
    "Texture2D<float4> Acc : register(t1);\n"
    "cbuffer P : register(b0) { float4 crop; float4 opt; };\n"
    "float4 main(float4 pos : SV_Position) : SV_Target {\n"
    "    float3 c = saturate(Acc.Load(int3(pos.xy, 0)).rgb);\n"
    "    if (opt.x < 0.5) c = c <= 0.0031308 ? c * 12.92 : 1.055 * pow(c, 1.0 / 2.4) - 0.055;\n"
    "    if (crop.z > crop.x && (pos.x < crop.x || pos.x >= crop.z || pos.y < crop.y || pos.y >= crop.w)) c *= opt.y;\n"
    "    return float4(c, 1.0);\n"
    "}\n";

void fail(const char* why)
{
    if (!s.failed) fprintf(stderr, "[photo] Photo Mode is off in this run: %s\n", why);
    s.failed = true;
}

void trans(ID3D12GraphicsCommandList* l, ID3D12Resource* r, D3D12_RESOURCE_STATES from, D3D12_RESOURCE_STATES to)
{
    if (from == to) return;
    D3D12_RESOURCE_BARRIER b = {};
    b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    b.Transition.pResource = r;
    b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    b.Transition.StateBefore = from;
    b.Transition.StateAfter = to;
    l->ResourceBarrier(1, &b);
}

// The copy's own format and the plain view it is read through.
bool formats_of(DXGI_FORMAT f, DXGI_FORMAT* typeless, DXGI_FORMAT* plain)
{
    switch (f) {
    case DXGI_FORMAT_R8G8B8A8_UNORM: case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB: case DXGI_FORMAT_R8G8B8A8_TYPELESS:
        *typeless = DXGI_FORMAT_R8G8B8A8_TYPELESS; *plain = DXGI_FORMAT_R8G8B8A8_UNORM; return true;
    case DXGI_FORMAT_B8G8R8A8_UNORM: case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB: case DXGI_FORMAT_B8G8R8A8_TYPELESS:
        *typeless = DXGI_FORMAT_B8G8R8A8_TYPELESS; *plain = DXGI_FORMAT_B8G8R8A8_UNORM; return true;
    case DXGI_FORMAT_B8G8R8X8_UNORM: case DXGI_FORMAT_B8G8R8X8_UNORM_SRGB: case DXGI_FORMAT_B8G8R8X8_TYPELESS:
        *typeless = DXGI_FORMAT_B8G8R8X8_TYPELESS; *plain = DXGI_FORMAT_B8G8R8X8_UNORM; return true;
    default:
        return false;
    }
}

bool is_srgb_view(DXGI_FORMAT f)
{
    return f == DXGI_FORMAT_R8G8B8A8_UNORM_SRGB || f == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB || f == DXGI_FORMAT_B8G8R8X8_UNORM_SRGB;
}

void old_tick()
{
    for (int i = 0; i < OLD_SLOTS; i++)
        if (s.old[i] && ++s.old_age[i] > OLD_FRAMES) { s.old[i]->Release(); s.old[i] = nullptr; }
}

// A texture lists in flight may still read waits a few frames before it goes. false: no place free now.
bool retire(ID3D12Resource** r)
{
    if (!*r) return true;
    for (int i = 0; i < OLD_SLOTS; i++)
        if (!s.old[i]) { s.old[i] = *r; s.old_age[i] = 0; *r = nullptr; return true; }
    return false;
}

D3D12_GRAPHICS_PIPELINE_STATE_DESC pso_desc(ID3DBlob* ps, DXGI_FORMAT target)
{
    D3D12_GRAPHICS_PIPELINE_STATE_DESC pd = {};
    pd.pRootSignature = s.rs;
    pd.VS = { s.vs->GetBufferPointer(), s.vs->GetBufferSize() };
    pd.PS = { ps->GetBufferPointer(), ps->GetBufferSize() };
    pd.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
    pd.SampleMask = UINT_MAX;
    pd.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
    pd.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
    pd.RasterizerState.DepthClipEnable = TRUE;
    pd.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    pd.NumRenderTargets = 1;
    pd.RTVFormats[0] = target;
    pd.SampleDesc.Count = 1;
    return pd;
}

bool prev_pso_for(DXGI_FORMAT fmt)
{
    if (s.pso_prev && s.prev_fmt == fmt) return true;
    // Another target format in the same run does not happen today; the old pipeline may still be on a list
    // in flight, so it is kept (one object, once) rather than released.
    s.pso_prev = nullptr;
    const D3D12_GRAPHICS_PIPELINE_STATE_DESC pd = pso_desc(s.ps_prev, fmt);
    if (FAILED(s.dev->CreateGraphicsPipelineState(&pd, IID_PPV_ARGS(&s.pso_prev)))) { s.pso_prev = nullptr; return false; }
    s.prev_fmt = fmt;
    return true;
}

// The copy and the average at the back buffer's size. false: not now (try next frame) or never (after fail()).
bool targets_for(const D3D12_RESOURCE_DESC& bb)
{
    if (s.copy && s.acc && s.w == bb.Width && s.h == bb.Height && s.bb_fmt == bb.Format) return true;
    DXGI_FORMAT tl, plain;
    if (!formats_of(bb.Format, &tl, &plain)) return false;   // format_ok() said so already
    if (bb.Dimension != D3D12_RESOURCE_DIMENSION_TEXTURE2D || bb.SampleDesc.Count != 1 || !bb.Width || !bb.Height) return false;
    if (!retire(&s.copy) || !retire(&s.acc)) return false;
    D3D12_HEAP_PROPERTIES hp = {};
    hp.Type = D3D12_HEAP_TYPE_DEFAULT;
    D3D12_RESOURCE_DESC rd = {};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    rd.Width = bb.Width; rd.Height = bb.Height; rd.DepthOrArraySize = 1; rd.MipLevels = 1;
    // Of the picture's own format where that can be, and a target like every other picture here: a typeless copy that is no target
    // comes out empty on some PCs (#231, gt5_look_dx12.h).
    rd.Format = bb.Format == plain ? plain : tl; rd.SampleDesc.Count = 1;
    rd.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
    if (FAILED(s.dev->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
                                              nullptr, IID_PPV_ARGS(&s.copy)))) {
        s.copy = nullptr;
        fprintf(stderr, "[photo] no video memory for a copy of the picture: no photo now\n");
        return false;
    }
    s.copy->SetName(L"gt5-photo-copy");
    rd.Format = DXGI_FORMAT_R32G32B32A32_FLOAT;
    D3D12_CLEAR_VALUE cv = {};
    cv.Format = rd.Format;
    if (FAILED(s.dev->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_RENDER_TARGET, &cv,
                                              IID_PPV_ARGS(&s.acc)))) {
        s.acc = nullptr;
        retire(&s.copy);
        fprintf(stderr, "[photo] no video memory for the photo (%llu MB): no photo now\n",
                (unsigned long long)(bb.Width * bb.Height * 16 >> 20));
        return false;
    }
    s.acc->SetName(L"gt5-photo-average");
    s.acc_state = D3D12_RESOURCE_STATE_RENDER_TARGET;
    const UINT step = s.dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    D3D12_CPU_DESCRIPTOR_HANDLE h = s.srv->GetCPUDescriptorHandleForHeapStart();
    D3D12_SHADER_RESOURCE_VIEW_DESC sd = {};
    sd.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    sd.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    sd.Texture2D.MipLevels = 1;
    sd.Format = plain;
    s.dev->CreateShaderResourceView(s.copy, &sd, h);
    h.ptr += step;
    sd.Format = DXGI_FORMAT_R32G32B32A32_FLOAT;
    s.dev->CreateShaderResourceView(s.acc, &sd, h);
    s.dev->CreateRenderTargetView(s.acc, nullptr, s.rtv->GetCPUDescriptorHandleForHeapStart());
    s.w = bb.Width; s.h = bb.Height; s.bb_fmt = bb.Format;
    return true;
}

void draw_setup(ID3D12GraphicsCommandList* l, ID3D12PipelineState* pso, D3D12_CPU_DESCRIPTOR_HANDLE target, const float c[8])
{
    const D3D12_VIEWPORT vp = { 0.0f, 0.0f, (float)s.w, (float)s.h, 0.0f, 1.0f };
    const D3D12_RECT sc = { 0, 0, (LONG)s.w, (LONG)s.h };
    l->SetDescriptorHeaps(1, &s.srv);
    l->SetGraphicsRootSignature(s.rs);
    l->SetPipelineState(pso);
    l->RSSetViewports(1, &vp);
    l->RSSetScissorRects(1, &sc);
    l->OMSetRenderTargets(1, &target, FALSE, nullptr);
    l->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    l->SetGraphicsRootDescriptorTable(0, s.srv->GetGPUDescriptorHandleForHeapStart());
    l->SetGraphicsRoot32BitConstants(1, 8, c, 0);
}

void run(ID3D12Resource* rb, D3D12_PLACED_SUBRESOURCE_FOOTPRINT fp, UINT64 total, ID3D12Fence* fence, UINT64 value, Done done)
{
    bool ok = false;
    HANDLE ev = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (ev && fence && SUCCEEDED(fence->SetEventOnCompletion(value, ev)) && WaitForSingleObject(ev, 10000) == WAIT_OBJECT_0) {
        void* p = nullptr;
        const D3D12_RANGE all = { 0, (SIZE_T)total };
        if (SUCCEEDED(rb->Map(0, &all, &p)) && p) {
            if (done) done((const float*)((const uint8_t*)p + fp.Offset), fp.Footprint.Width, fp.Footprint.Height,
                           fp.Footprint.RowPitch / sizeof(float));
            ok = true;
            const D3D12_RANGE none = { 0, 0 };
            rb->Unmap(0, &none);
        }
    }
    if (ev) CloseHandle(ev);
    rb->Release();
    if (fence) fence->Release();
    if (!ok && done) done(nullptr, 0, 0, 0);
    s.busy.store(false);
}

}  // namespace

bool init(ID3D12Device* dev)
{
    if (s.dev) return !s.failed;
    if (!dev) return false;
    s.dev = dev;
    ID3DBlob *err = nullptr, *sig = nullptr;
    bool ok = SUCCEEDED(D3DCompile(k_vs, sizeof k_vs - 1, "gt5_photo_vs", nullptr, nullptr, "main", "vs_5_0", 0, 0, &s.vs, &err)) &&
              SUCCEEDED(D3DCompile(k_ps_acc, sizeof k_ps_acc - 1, "gt5_photo_acc", nullptr, nullptr, "main", "ps_5_0", 0, 0, &s.ps_acc, &err)) &&
              SUCCEEDED(D3DCompile(k_ps_prev, sizeof k_ps_prev - 1, "gt5_photo_prev", nullptr, nullptr, "main", "ps_5_0", 0, 0, &s.ps_prev, &err));
    if (ok) {
        D3D12_DESCRIPTOR_RANGE range = {};
        range.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
        range.NumDescriptors = 2;
        D3D12_ROOT_PARAMETER param[2] = {};
        param[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
        param[0].DescriptorTable.NumDescriptorRanges = 1;
        param[0].DescriptorTable.pDescriptorRanges = &range;
        param[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
        param[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
        param[1].Constants.ShaderRegister = 0;
        param[1].Constants.Num32BitValues = 8;
        param[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
        D3D12_ROOT_SIGNATURE_DESC rsd = {};
        rsd.NumParameters = 2;
        rsd.pParameters = param;
        ok = SUCCEEDED(D3D12SerializeRootSignature(&rsd, D3D_ROOT_SIGNATURE_VERSION_1, &sig, &err)) &&
             SUCCEEDED(s.dev->CreateRootSignature(0, sig->GetBufferPointer(), sig->GetBufferSize(), IID_PPV_ARGS(&s.rs)));
    }
    if (ok) {
        D3D12_DESCRIPTOR_HEAP_DESC hd = {};
        hd.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
        hd.NumDescriptors = 2;
        hd.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
        ok = SUCCEEDED(s.dev->CreateDescriptorHeap(&hd, IID_PPV_ARGS(&s.srv)));
        hd.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
        hd.NumDescriptors = 1;
        hd.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
        ok = ok && SUCCEEDED(s.dev->CreateDescriptorHeap(&hd, IID_PPV_ARGS(&s.rtv)));
    }
    if (ok) {
        // The average: new = picture * (1/n) + old * (1 - 1/n), the factor set per draw.
        D3D12_GRAPHICS_PIPELINE_STATE_DESC pd = pso_desc(s.ps_acc, DXGI_FORMAT_R32G32B32A32_FLOAT);
        D3D12_RENDER_TARGET_BLEND_DESC& b = pd.BlendState.RenderTarget[0];
        b.BlendEnable = TRUE;
        b.SrcBlend = D3D12_BLEND_BLEND_FACTOR;
        b.DestBlend = D3D12_BLEND_INV_BLEND_FACTOR;
        b.BlendOp = D3D12_BLEND_OP_ADD;
        b.SrcBlendAlpha = D3D12_BLEND_BLEND_FACTOR;
        b.DestBlendAlpha = D3D12_BLEND_INV_BLEND_FACTOR;
        b.BlendOpAlpha = D3D12_BLEND_OP_ADD;
        ok = SUCCEEDED(s.dev->CreateGraphicsPipelineState(&pd, IID_PPV_ARGS(&s.pso_acc)));
    }
    if (!ok) {
        char why[400];
        snprintf(why, sizeof why, "its shaders could not be made%s%.300s", err ? ": " : "", err ? (const char*)err->GetBufferPointer() : "");
        fail(why);
    }
    if (sig) sig->Release();
    if (err) err->Release();
    return ok;
}

void shutdown()
{
    if (s.worker.joinable()) s.worker.join();
    cancel();
    for (int i = 0; i < OLD_SLOTS; i++) if (s.old[i]) s.old[i]->Release();
    if (s.copy) s.copy->Release();
    if (s.acc) s.acc->Release();
    if (s.pso_acc) s.pso_acc->Release();
    if (s.pso_prev) s.pso_prev->Release();
    if (s.rs) s.rs->Release();
    if (s.srv) s.srv->Release();
    if (s.rtv) s.rtv->Release();
    if (s.vs) s.vs->Release();
    if (s.ps_acc) s.ps_acc->Release();
    if (s.ps_prev) s.ps_prev->Release();
    s.dev = nullptr; s.srv = nullptr; s.rtv = nullptr; s.rs = nullptr; s.vs = s.ps_acc = s.ps_prev = nullptr;
    s.pso_acc = s.pso_prev = nullptr; s.copy = s.acc = nullptr;
    for (int i = 0; i < OLD_SLOTS; i++) s.old[i] = nullptr;
    s.w = 0; s.h = 0; s.failed = false;
}

bool format_ok(DXGI_FORMAT f, const char** why)
{
    DXGI_FORMAT a, b;
    if (formats_of(f, &a, &b)) return true;
    if (why) *why = "the window's picture isn't 8 bits a colour (an HDR picture)";
    return false;
}

bool busy() { return s.busy.load(); }
bool save_pending() { return s.rb != nullptr; }

void idle()
{
    old_tick();
    if (!s.copy && !s.acc) return;
    if (++s.idle_frames < IDLE_FRAMES) return;
    retire(&s.copy);
    retire(&s.acc);
    s.w = 0; s.h = 0;
}

bool record(ID3D12Device* dev, ID3D12GraphicsCommandList* l, ID3D12Resource* back_buffer, D3D12_CPU_DESCRIPTOR_HANDLE rtv,
            DXGI_FORMAT view_format, D3D12_RESOURCE_STATES* state, const Frame& f)
{
    if (!s.dev || s.failed || !l || !back_buffer || !state || dev != s.dev) return false;
    old_tick();
    s.idle_frames = 0;
    const D3D12_RESOURCE_DESC bb = back_buffer->GetDesc();
    const char* why = nullptr;
    if (!format_ok(bb.Format, &why)) {
        if (!s.said_format) fprintf(stderr, "[photo] no photos with this display: %s\n", why);
        s.said_format = true;
        return false;
    }
    if (!targets_for(bb)) return false;
    if (f.preview && !prev_pso_for(view_format)) { fail("its pipeline could not be made"); return false; }
    float c[8] = { f.crop[0], f.crop[1], f.crop[2], f.crop[3], is_srgb_view(view_format) ? 1.0f : 0.0f, 0.35f, 0.0f, 0.0f };
    if (f.accumulate) {
        // The picture as the game drew it (with the colour look, if one is chosen): copied, then added in.
        trans(l, back_buffer, *state, D3D12_RESOURCE_STATE_COPY_SOURCE);
        trans(l, s.copy, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COPY_DEST);
        l->CopyResource(s.copy, back_buffer);
        trans(l, s.copy, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        trans(l, back_buffer, D3D12_RESOURCE_STATE_COPY_SOURCE, *state);
        trans(l, s.acc, s.acc_state, D3D12_RESOURCE_STATE_RENDER_TARGET);
        s.acc_state = D3D12_RESOURCE_STATE_RENDER_TARGET;
        const D3D12_CPU_DESCRIPTOR_HANDLE art = s.rtv->GetCPUDescriptorHandleForHeapStart();
        float w = f.weight;
        if (!(w > 0.0f)) w = 1.0f;
        if (w >= 0.999f) {   // the first picture: whatever the texture held before (even a NaN) is gone
            const float zero[4] = { 0, 0, 0, 0 };
            l->ClearRenderTargetView(art, zero, 0, nullptr);
            w = 1.0f;
        }
        draw_setup(l, s.pso_acc, art, c);
        const float bf[4] = { w, w, w, w };
        l->OMSetBlendFactor(bf);
        l->DrawInstanced(3, 1, 0, 0);
    }
    if (f.preview) {
        trans(l, s.acc, s.acc_state, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        s.acc_state = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        trans(l, back_buffer, *state, D3D12_RESOURCE_STATE_RENDER_TARGET);
        *state = D3D12_RESOURCE_STATE_RENDER_TARGET;
        draw_setup(l, s.pso_prev, rtv, c);
        l->DrawInstanced(3, 1, 0, 0);
    }
    if (f.save && !s.busy.load()) {
        if (s.worker.joinable()) s.worker.join();   // the last photo's thread has finished (busy was false)
        const D3D12_RESOURCE_DESC ad = s.acc->GetDesc();
        D3D12_PLACED_SUBRESOURCE_FOOTPRINT fp = {};
        UINT64 total = 0;
        s.dev->GetCopyableFootprints(&ad, 0, 1, 0, &fp, nullptr, nullptr, &total);
        D3D12_HEAP_PROPERTIES hp = {};
        hp.Type = D3D12_HEAP_TYPE_READBACK;
        D3D12_RESOURCE_DESC bd = {};
        bd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
        bd.Width = total; bd.Height = 1; bd.DepthOrArraySize = 1; bd.MipLevels = 1;
        bd.SampleDesc.Count = 1;
        bd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        ID3D12Resource* rb = nullptr;
        if (!total || total > ((UINT64)1 << 32) ||
            FAILED(s.dev->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &bd, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(&rb))) || !rb) {
            fprintf(stderr, "[photo] no memory to read the photo back (%llu MB)\n", (unsigned long long)(total >> 20));
            return true;
        }
        rb->SetName(L"gt5-photo-readback");
        trans(l, s.acc, s.acc_state, D3D12_RESOURCE_STATE_COPY_SOURCE);
        D3D12_TEXTURE_COPY_LOCATION dst = {};
        dst.pResource = rb;
        dst.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        dst.PlacedFootprint = fp;
        D3D12_TEXTURE_COPY_LOCATION src = {};
        src.pResource = s.acc;
        src.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        l->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
        trans(l, s.acc, D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        s.acc_state = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
        s.busy.store(true);
        s.rb = rb;
        s.fp = fp;
        s.total = total;
    }
    return true;
}

void submitted(ID3D12Fence* fence, UINT64 value, Done done)
{
    if (!s.rb) return;
    ID3D12Resource* rb = s.rb;
    s.rb = nullptr;
    if (fence) fence->AddRef();
    try {
        s.worker = std::thread(run, rb, s.fp, s.total, fence, value, done);
    } catch (...) {
        rb->Release();
        if (fence) fence->Release();
        s.busy.store(false);
        if (done) done(nullptr, 0, 0, 0);
    }
}

void cancel()
{
    if (!s.rb) return;
    s.rb->Release();
    s.rb = nullptr;
    s.busy.store(false);
}

}  // namespace gt5photogpu
