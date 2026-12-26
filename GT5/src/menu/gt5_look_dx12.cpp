// gt5_look_dx12.cpp - [look] the colour look (gt5_look_dx12.h): the back buffer is copied to a texture of
// its own size and drawn back through a small pixel shader. One copy and one triangle a frame, and only
// while a look is chosen. [looks2] (job wlook, 17 Dec): film grain, a vignette, sharpening and the player's own
// .cube colour table in the same pass (the table a small 3D texture, sent to the card when it changes). UTF-8.
#include "gt5_look_dx12.h"

#include <d3dcompiler.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <mutex>
#include <vector>

namespace gt5look {
namespace {

// A copy of an earlier size is let go six frames later: the caller's lists are at most four deep. One new
// size a frame (a window being dragged) then never runs out of places. [looks2] Colour tables replaced and
// their upload buffers wait in the same places.
enum { OLD_SLOTS = 8, OLD_FRAMES = 6 };

// The descriptor heap: two tables of two views each, {copy, colour table}. A new colour table goes into the table
// not used by the last frame, so a list still on its way never has its view changed under it.
// [own] Behind them a pair for each of the last OWN_VIEWS sizes of our own two pictures: a new size takes the next one, so none is
// written that a list still on its way uses.
enum { OWN_VIEWS = 8, HEAP_VIEWS = 4 + 2 * OWN_VIEWS };

struct Look {
    ID3D12Device* dev = nullptr;
    ID3D12DescriptorHeap* heap = nullptr;     // HEAP_VIEWS views: {copy, table} twice
    UINT view_step = 0;
    unsigned table = 0;                       // 0 or 1: the pair the shader reads
    ID3D12RootSignature* rs = nullptr;
    ID3DBlob* vs = nullptr;
    ID3DBlob* ps = nullptr;
    ID3D12PipelineState* pso = nullptr;
    DXGI_FORMAT pso_fmt = DXGI_FORMAT_UNKNOWN;
    ID3D12Resource* copy = nullptr;
    UINT64 copy_w = 0;
    UINT copy_h = 0;
    DXGI_FORMAT copy_fmt = DXGI_FORMAT_UNKNOWN;    // the back buffer's own format
    DXGI_FORMAT copy_view = DXGI_FORMAT_UNKNOWN;   // the format the copy is read in: the target view's
    ID3D12Resource* old[OLD_SLOTS] = {};           // copies of an earlier size: a list in flight may still read one
    unsigned old_age[OLD_SLOTS] = {};
    bool failed = false;
    // [looks2]
    ID3D12Resource* lut = nullptr;            // the colour table on the card (R16G16B16A16_UNORM, n x n x n)
    ID3D12Resource* lut_none = nullptr;       // one texel, in its place while there is none: never read
    unsigned lut_n = 0;                       // its size, 0 = none
    unsigned lut_gen = 0;                     // the lut_set() it holds
    uint32_t frame = 0;                       // frames drawn: the grain's seed
    // [own]
    bool ticked = false;                      // own_picture() has counted this frame for the old ones
    ID3DBlob* own_ps = nullptr;
    ID3D12DescriptorHeap* own_rtvs = nullptr; // 2 * OWN_VIEWS target views
    UINT own_rtv_step = 0;
    ID3D12PipelineState* own_pso = nullptr;
    ID3D12Resource* own[2] = {};              // the frame, and the frame with the look
    unsigned own_w = 0, own_h = 0, own_k = 0; // its size and its views' place
    DXGI_FORMAT own_fmt = DXGI_FORMAT_UNKNOWN;
    bool own_failed = false;
};
Look s;

// The picture is read and written in the same format, so whatever curve that format has cancels out and
// the arithmetic below is on the values the screen gets.
const char k_vs[] =
    "float4 main(uint id : SV_VertexID) : SV_Position {\n"
    "    float2 p = float2((id << 1) & 2, id & 2);\n"
    "    return float4(p * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);\n"
    "}\n";
// g.w is the old-console picture's block size in pixels (0 = off): the block's middle pixel gives the colour,
// which is then cut to 32 steps a channel with a 4x4 ordered dither that follows the blocks.
// (With an sRGB view the steps would be even in linear light, not to the eye; the game's window is plain.)
// [looks2] e = grain, vignette, sharpen, table mix; f.x = the frame (the grain's seed), f.y = the table's size.
// The order: sharpen (not with blocks), the colour, the table, the vignette, the grain, the 32 steps.
const char k_ps[] =
    "Texture2D<float4> Src : register(t0);\n"
    "Texture3D<float4> Lut : register(t1);\n"
    "SamplerState LutS : register(s0);\n"
    "cbuffer P : register(b0) { float4 a; float4 g; float4 e; float4 f; };\n"
    "static const float k_bayer[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };\n"
    "uint wang(uint h) { h = (h ^ 61u) ^ (h >> 16); h *= 9u; h = h ^ (h >> 4); h *= 0x27d4eb2du; return h ^ (h >> 15); }\n"
    "float4 main(float4 pos : SV_Position) : SV_Target {\n"
    "    uint w, h;\n"
    "    Src.GetDimensions(w, h);\n"
    "    uint2 px0 = uint2(pos.xy);\n"
    "    uint2 px = px0;\n"
    "    uint block = (uint)g.w;\n"
    "    uint2 cell = uint2(0, 0);\n"
    "    if (block > 0) {\n"
    "        cell = px / block;\n"
    "        px = min(cell * block + block / 2, uint2(w - 1, h - 1));\n"
    "    }\n"
    "    float3 c = Src.Load(int3(px, 0)).rgb;\n"
    "    if (e.z > 0.0 && block == 0) {\n"
    "        int2 hi = int2(w - 1, h - 1), q = int2(px);\n"
    "        float3 n0 = Src.Load(int3(clamp(q + int2(0, -1), int2(0, 0), hi), 0)).rgb;\n"
    "        float3 n1 = Src.Load(int3(clamp(q + int2(0, 1), int2(0, 0), hi), 0)).rgb;\n"
    "        float3 n2 = Src.Load(int3(clamp(q + int2(-1, 0), int2(0, 0), hi), 0)).rgb;\n"
    "        float3 n3 = Src.Load(int3(clamp(q + int2(1, 0), int2(0, 0), hi), 0)).rgb;\n"
    "        float3 mn = min(c, min(min(n0, n1), min(n2, n3)));\n"
    "        float3 mx = max(c, max(max(n0, n1), max(n2, n3)));\n"
    "        c = clamp(c + e.z * (c - (n0 + n1 + n2 + n3) * 0.25), mn, mx);\n"
    "    }\n"
    "    c *= g.rgb;\n"
    "    float l = dot(c, float3(0.2126, 0.7152, 0.0722));\n"
    "    c = lerp(float3(l, l, l), c, a.z);\n"
    "    c = (c - 0.5) * a.y + 0.5 + a.x;\n"
    "    c = pow(saturate(c), a.w);\n"
    "    if (f.y > 1.0 && e.w > 0.0) {\n"
    "        float3 t = Lut.SampleLevel(LutS, c * ((f.y - 1.0) / f.y) + 0.5 / f.y, 0).rgb;\n"
    "        c = lerp(c, t, e.w);\n"
    "    }\n"
    "    if (e.y > 0.0) {\n"
    "        float2 d = ((float2(px0) + 0.5) / float2(w, h) - 0.5) * 2.0;\n"
    "        float r2 = dot(d, d) * 0.5;\n"
    "        c *= 1.0 - e.y * r2 * r2;\n"
    "    }\n"
    "    if (e.x > 0.0) {\n"
    "        uint s = wang(px0.x * 1973u + px0.y * 9277u + (uint)f.x * 26699u);\n"
    "        c += e.x * ((float)(s >> 8) * (1.0 / 16777215.0) - 0.5);\n"
    "    }\n"
    "    c = saturate(c);\n"
    "    if (block > 0) {\n"
    "        float d = (k_bayer[(cell.y & 3) * 4 + (cell.x & 3)] + 0.5) / 16.0 - 0.5;\n"
    "        c = saturate(floor(c * 31.0 + 0.5 + d) / 31.0);\n"
    "    }\n"
    "    return float4(c, 1.0);\n"
    "}\n";

// [own] The own picture into the window, pixel for pixel.
const char k_own_ps[] =
    "Texture2D<float4> Src : register(t0);\n"
    "float4 main(float4 pos : SV_Position) : SV_Target { return float4(Src.Load(int3(pos.xy, 0)).rgb, 1.0); }\n";

// What the shader gets: Params' twelve floats, then the frame and the table's size (record() fills those).
struct Consts {
    Params p;
    float frame, lut_n, pad[2];
};
static_assert(sizeof(Consts) == 16 * 4, "sixteen root constants");

DXGI_FORMAT typeless_of(DXGI_FORMAT f)
{
    switch (f) {
    case DXGI_FORMAT_R8G8B8A8_UNORM: case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB: case DXGI_FORMAT_R8G8B8A8_TYPELESS:
        return DXGI_FORMAT_R8G8B8A8_TYPELESS;
    case DXGI_FORMAT_B8G8R8A8_UNORM: case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB: case DXGI_FORMAT_B8G8R8A8_TYPELESS:
        return DXGI_FORMAT_B8G8R8A8_TYPELESS;
    case DXGI_FORMAT_R10G10B10A2_UNORM: case DXGI_FORMAT_R10G10B10A2_TYPELESS:
        return DXGI_FORMAT_R10G10B10A2_TYPELESS;
    default:
        return DXGI_FORMAT_UNKNOWN;
    }
}

void fail(const char* why)
{
    if (!s.failed) fprintf(stderr, "[look] the colour look is off in this run: %s\n", why);
    s.failed = true;
}

void trans(D3D12_RESOURCE_BARRIER* b, ID3D12Resource* r, D3D12_RESOURCE_STATES from, D3D12_RESOURCE_STATES to)
{
    memset(b, 0, sizeof *b);
    b->Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    b->Transition.pResource = r;
    b->Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    b->Transition.StateBefore = from;
    b->Transition.StateAfter = to;
}

D3D12_CPU_DESCRIPTOR_HANDLE view_cpu(unsigned i)
{
    D3D12_CPU_DESCRIPTOR_HANDLE h = s.heap->GetCPUDescriptorHandleForHeapStart();
    h.ptr += (SIZE_T)i * s.view_step;
    return h;
}

// The colour table's view in table pair t: the table, or the one texel in its place (the shader doesn't read it then).
void lut_view(unsigned t)
{
    D3D12_SHADER_RESOURCE_VIEW_DESC sd = {};
    sd.Format = DXGI_FORMAT_R16G16B16A16_UNORM;
    sd.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE3D;
    sd.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    sd.Texture3D.MipLevels = 1;
    s.dev->CreateShaderResourceView(s.lut ? s.lut : s.lut_none, &sd, view_cpu(2 * t + 1));
}

ID3D12PipelineState* make_pso(ID3DBlob* ps, DXGI_FORMAT fmt)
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
    pd.RTVFormats[0] = fmt;
    pd.SampleDesc.Count = 1;
    ID3D12PipelineState* p = nullptr;
    return SUCCEEDED(s.dev->CreateGraphicsPipelineState(&pd, IID_PPV_ARGS(&p))) ? p : nullptr;
}

bool pso_for(DXGI_FORMAT fmt)
{
    if (s.pso && s.pso_fmt == fmt) return true;
    // A new target format in the same run does not happen today; if it ever does, the old pipeline may
    // still be on a list in flight, so it is kept (one object, once) and not released here.
    s.pso = make_pso(s.ps, fmt);
    if (s.pso) s.pso_fmt = fmt;
    return s.pso != nullptr;
}

void old_tick()
{
    for (int i = 0; i < OLD_SLOTS; i++)
        if (s.old[i] && ++s.old_age[i] > OLD_FRAMES) { s.old[i]->Release(); s.old[i] = nullptr; }
}

int old_free(int from)   // a free place at or after from, -1 = none
{
    for (int i = from; i < OLD_SLOTS; i++) if (!s.old[i]) return i;
    return -1;
}

void old_put(int k, ID3D12Resource* r)
{
    s.old[k] = r;
    s.old_age[k] = 0;
}

// False with nothing said: try again next frame. False after fail(): never in this run.
bool copy_for(const D3D12_RESOURCE_DESC& bb, DXGI_FORMAT view)
{
    if (s.copy && s.copy_w == bb.Width && s.copy_h == bb.Height && s.copy_fmt == bb.Format && s.copy_view == view)
        return true;
    const DXGI_FORMAT tl = typeless_of(bb.Format);
    if (tl == DXGI_FORMAT_UNKNOWN || tl != typeless_of(view) || view == tl ||
        bb.Dimension != D3D12_RESOURCE_DIMENSION_TEXTURE2D || bb.SampleDesc.Count != 1 || bb.DepthOrArraySize != 1 ||
        bb.MipLevels != 1) { fail("not with this display format (HDR)"); return false; }
    if (s.copy) {                              // the window has a new size: the old copy waits a few frames
        const int k = old_free(0);
        if (k < 0) return false;               // no place free: try again next frame
        old_put(k, s.copy);
        s.copy = nullptr;
    }
    D3D12_HEAP_PROPERTIES hp = {};
    hp.Type = D3D12_HEAP_TYPE_DEFAULT;
    D3D12_RESOURCE_DESC rd = {};
    rd.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
    rd.Width = bb.Width; rd.Height = bb.Height; rd.DepthOrArraySize = 1; rd.MipLevels = 1;
    // Of the picture's own format where that can be, and a target like every other picture here: a typeless copy that is no target
    // comes out empty on some PCs (#231).
    rd.Format = bb.Format == view ? view : tl; rd.SampleDesc.Count = 1;
    rd.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
    if (FAILED(s.dev->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
                                              nullptr, IID_PPV_ARGS(&s.copy)))) {
        s.copy = nullptr;
        fail("no memory for a copy of the picture");
        return false;
    }
    s.copy->SetName(L"gt5-look-copy");
    D3D12_SHADER_RESOURCE_VIEW_DESC sd = {};
    sd.Format = view;
    sd.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    sd.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    sd.Texture2D.MipLevels = 1;
    for (unsigned t = 0; t < 2; t++) s.dev->CreateShaderResourceView(s.copy, &sd, view_cpu(2 * t));
    s.copy_w = bb.Width; s.copy_h = bb.Height; s.copy_fmt = bb.Format; s.copy_view = view;
    return true;
}

// [looks2] A colour table set since the last frame goes to the card on this list: a new 3D texture filled from an
// upload buffer, both kept until no list in flight can read the old one. False: try again next frame.
void lut_update(ID3D12GraphicsCommandList* l)
{
    std::vector<float> rgb;
    unsigned n, gen;
    if (!lut_take(s.lut_gen, &rgb, &n, &gen)) return;
    // Places for the old table and the upload buffer: both, or wait.
    const int k1 = old_free(0), k2 = k1 < 0 ? -1 : old_free(k1 + 1);
    if (k2 < 0) return;
    const unsigned t = s.table ^ 1u;           // the pair the last frame did not read
    ID3D12Resource* was = s.lut;
    if (!n) {
        s.lut = nullptr;
        s.lut_n = 0;
        lut_view(t);
    } else {
        D3D12_HEAP_PROPERTIES hp = {};
        hp.Type = D3D12_HEAP_TYPE_DEFAULT;
        D3D12_RESOURCE_DESC rd = {};
        rd.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE3D;
        rd.Width = n; rd.Height = n; rd.DepthOrArraySize = (UINT16)n; rd.MipLevels = 1;
        rd.Format = DXGI_FORMAT_R16G16B16A16_UNORM; rd.SampleDesc.Count = 1;
        ID3D12Resource* tex = nullptr;
        if (FAILED(s.dev->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_COPY_DEST, nullptr,
                                                  IID_PPV_ARGS(&tex)))) {
            fprintf(stderr, "[look] the colour table (%ux%ux%u) has no room on the card: not used\n", n, n, n);
            s.lut_gen = gen;
            return;
        }
        tex->SetName(L"gt5-look-table");
        D3D12_PLACED_SUBRESOURCE_FOOTPRINT fp = {};
        UINT rows = 0;
        UINT64 row_bytes = 0, total = 0;
        s.dev->GetCopyableFootprints(&rd, 0, 1, 0, &fp, &rows, &row_bytes, &total);
        D3D12_HEAP_PROPERTIES up = {};
        up.Type = D3D12_HEAP_TYPE_UPLOAD;
        D3D12_RESOURCE_DESC bd = {};
        bd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
        bd.Width = total; bd.Height = 1; bd.DepthOrArraySize = 1; bd.MipLevels = 1;
        bd.Format = DXGI_FORMAT_UNKNOWN; bd.SampleDesc.Count = 1; bd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        ID3D12Resource* buf = nullptr;
        unsigned char* map = nullptr;
        if (FAILED(s.dev->CreateCommittedResource(&up, D3D12_HEAP_FLAG_NONE, &bd, D3D12_RESOURCE_STATE_GENERIC_READ, nullptr,
                                                  IID_PPV_ARGS(&buf))) ||
            FAILED(buf->Map(0, nullptr, reinterpret_cast<void**>(&map)))) {
            if (buf) buf->Release();
            tex->Release();
            fprintf(stderr, "[look] the colour table couldn't be sent to the card: not used\n");
            s.lut_gen = gen;
            return;
        }
        const UINT pitch = fp.Footprint.RowPitch, slice = pitch * n;
        for (unsigned b = 0; b < n; b++)
            for (unsigned g = 0; g < n; g++) {
                uint16_t* row = reinterpret_cast<uint16_t*>(map + fp.Offset + (UINT64)b * slice + (UINT64)g * pitch);
                for (unsigned r = 0; r < n; r++) {
                    const float* c = &rgb[3 * ((size_t)b * n * n + (size_t)g * n + r)];
                    for (int i = 0; i < 3; i++) {
                        const float v = c[i] < 0.0f ? 0.0f : c[i] > 1.0f ? 1.0f : c[i];
                        row[4 * r + i] = (uint16_t)(v * 65535.0f + 0.5f);
                    }
                    row[4 * r + 3] = 65535;
                }
            }
        buf->Unmap(0, nullptr);
        D3D12_TEXTURE_COPY_LOCATION dst = {}, src = {};
        dst.pResource = tex;
        dst.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        src.pResource = buf;
        src.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        src.PlacedFootprint = fp;
        l->CopyTextureRegion(&dst, 0, 0, 0, &src, nullptr);
        D3D12_RESOURCE_BARRIER b;
        trans(&b, tex, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        l->ResourceBarrier(1, &b);
        old_put(k2, buf);
        s.lut = tex;
        s.lut_n = n;
        lut_view(t);
        fprintf(stderr, "[look] colour table on the card: %ux%ux%u\n", n, n, n);
    }
    if (was) old_put(k1, was);
    s.table = t;
    s.lut_gen = gen;
}

D3D12_GPU_DESCRIPTOR_HANDLE view_gpu(unsigned i)
{
    D3D12_GPU_DESCRIPTOR_HANDLE h = s.heap->GetGPUDescriptorHandleForHeapStart();
    h.ptr += (UINT64)i * s.view_step;
    return h;
}

// Everything for a triangle over the whole of rtv, w x h, which reads the picture in view `from`.
void pass(ID3D12GraphicsCommandList* l, ID3D12PipelineState* pso, unsigned from, D3D12_CPU_DESCRIPTOR_HANDLE rtv, unsigned w, unsigned h)
{
    const D3D12_VIEWPORT vp = { 0.0f, 0.0f, (float)w, (float)h, 0.0f, 1.0f };
    const D3D12_RECT sc = { 0, 0, (LONG)w, (LONG)h };
    l->SetDescriptorHeaps(1, &s.heap);
    l->SetGraphicsRootSignature(s.rs);
    l->SetPipelineState(pso);
    l->RSSetViewports(1, &vp);
    l->RSSetScissorRects(1, &sc);
    l->OMSetRenderTargets(1, &rtv, FALSE, nullptr);
    l->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    l->SetGraphicsRootDescriptorTable(0, view_gpu(from));
    l->SetGraphicsRootDescriptorTable(2, view_gpu(2 * s.table + 1));
}

void look_constants(ID3D12GraphicsCommandList* l, const Params& p, unsigned h)
{
    Consts q = {};
    q.p = p;
    q.p.rows = p.rows > 0.0f ? (float)block_size(p, h) : 0.0f;   // the shader gets the block size
    if (!s.lut_n) q.p.lut_mix = 0.0f;
    q.frame = (float)(s.frame++ & 0xFFFFu);
    q.lut_n = (float)s.lut_n;
    l->SetGraphicsRoot32BitConstants(1, 16, &q, 0);
}

}  // namespace

bool init(ID3D12Device* dev)
{
    if (s.dev) return !s.failed;
    if (!dev) return false;
    s.dev = dev;
    ID3DBlob *err = nullptr, *sig = nullptr;
    bool ok = SUCCEEDED(D3DCompile(k_vs, sizeof k_vs - 1, "gt5_look_vs", nullptr, nullptr, "main", "vs_5_0", 0, 0, &s.vs, &err)) &&
              SUCCEEDED(D3DCompile(k_ps, sizeof k_ps - 1, "gt5_look_ps", nullptr, nullptr, "main", "ps_5_0", 0, 0, &s.ps, &err));
    if (ok) {
        D3D12_DESCRIPTOR_RANGE range[2] = {};      // t0 the picture, t1 the colour table
        D3D12_ROOT_PARAMETER param[3] = {};
        for (int i = 0; i < 2; i++) {
            range[i].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
            range[i].NumDescriptors = 1;
            range[i].BaseShaderRegister = (UINT)i;
            D3D12_ROOT_PARAMETER& q = param[i ? 2 : 0];
            q.ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
            q.DescriptorTable.NumDescriptorRanges = 1;
            q.DescriptorTable.pDescriptorRanges = &range[i];
            q.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
        }
        param[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
        param[1].Constants.ShaderRegister = 0;
        param[1].Constants.Num32BitValues = 16;
        param[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
        D3D12_STATIC_SAMPLER_DESC smp = {};
        smp.Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;
        smp.AddressU = smp.AddressV = smp.AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
        smp.MaxLOD = D3D12_FLOAT32_MAX;
        smp.ShaderRegister = 0;
        smp.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
        D3D12_ROOT_SIGNATURE_DESC rsd = {};
        rsd.NumParameters = 3;
        rsd.pParameters = param;
        rsd.NumStaticSamplers = 1;
        rsd.pStaticSamplers = &smp;
        ok = SUCCEEDED(D3D12SerializeRootSignature(&rsd, D3D_ROOT_SIGNATURE_VERSION_1, &sig, &err)) &&
             SUCCEEDED(s.dev->CreateRootSignature(0, sig->GetBufferPointer(), sig->GetBufferSize(), IID_PPV_ARGS(&s.rs)));
    }
    if (ok) {
        D3D12_DESCRIPTOR_HEAP_DESC hd = {};
        hd.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
        hd.NumDescriptors = HEAP_VIEWS;
        hd.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
        ok = SUCCEEDED(s.dev->CreateDescriptorHeap(&hd, IID_PPV_ARGS(&s.heap)));
    }
    if (ok) {
        s.view_step = s.dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
        D3D12_HEAP_PROPERTIES hp = {};
        hp.Type = D3D12_HEAP_TYPE_DEFAULT;
        D3D12_RESOURCE_DESC rd = {};
        rd.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE3D;
        rd.Width = 1; rd.Height = 1; rd.DepthOrArraySize = 1; rd.MipLevels = 1;
        rd.Format = DXGI_FORMAT_R16G16B16A16_UNORM; rd.SampleDesc.Count = 1;
        if (FAILED(s.dev->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
                                                  nullptr, IID_PPV_ARGS(&s.lut_none)))) s.lut_none = nullptr;   // (an empty view then)
        lut_view(0);                               // no table yet
        lut_view(1);
    }
    if (!ok) {
        char why[400];
        snprintf(why, sizeof why, "its shaders could not be made%s%.300s", err ? ": " : "",
                 err ? (const char*)err->GetBufferPointer() : "");
        fail(why);
    }
    if (sig) sig->Release();
    if (err) err->Release();
    return ok;
}

void shutdown()
{
    for (int i = 0; i < OLD_SLOTS; i++) if (s.old[i]) s.old[i]->Release();
    if (s.copy) s.copy->Release();
    if (s.lut) s.lut->Release();
    if (s.pso) s.pso->Release();
    if (s.rs) s.rs->Release();
    if (s.heap) s.heap->Release();
    for (ID3D12Resource* r : s.own) if (r) r->Release();
    if (s.lut_none) s.lut_none->Release();
    if (s.own_pso) s.own_pso->Release();
    if (s.own_rtvs) s.own_rtvs->Release();
    if (s.own_ps) s.own_ps->Release();
    if (s.vs) s.vs->Release();
    if (s.ps) s.ps->Release();
    s = Look();
}

bool record(ID3D12GraphicsCommandList* l, ID3D12Resource* back_buffer, D3D12_CPU_DESCRIPTOR_HANDLE rtv,
            DXGI_FORMAT view_format, const Params& p)
{
    if (!s.dev || s.failed || !l || !back_buffer) return false;
    if (!s.ticked) old_tick();
    s.ticked = false;
    const D3D12_RESOURCE_DESC bb = back_buffer->GetDesc();
    if (!pso_for(view_format)) { fail("its pipeline could not be made"); return false; }
    if (!copy_for(bb, view_format)) return false;
    lut_update(l);                             // [looks2] a new colour table, before it is read
    D3D12_RESOURCE_BARRIER b[2];
    trans(&b[0], back_buffer, D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_COPY_SOURCE);
    trans(&b[1], s.copy, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COPY_DEST);
    l->ResourceBarrier(2, b);
    l->CopyResource(s.copy, back_buffer);
    trans(&b[0], back_buffer, D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET);
    trans(&b[1], s.copy, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    l->ResourceBarrier(2, b);
    pass(l, s.pso, 2 * s.table, rtv, (unsigned)bb.Width, bb.Height);
    look_constants(l, p, bb.Height);
    l->DrawInstanced(3, 1, 0, 0);
    return true;
}

// ---- [own] ------------------------------------------------------------------------------------------------------------

static D3D12_CPU_DESCRIPTOR_HANDLE own_rtv(int which)
{
    D3D12_CPU_DESCRIPTOR_HANDLE h = s.own_rtvs->GetCPUDescriptorHandleForHeapStart();
    h.ptr += (SIZE_T)(2 * s.own_k + which) * s.own_rtv_step;
    return h;
}

static bool own_ready(DXGI_FORMAT fmt)
{
    if (s.own_pso) return s.own_fmt == fmt;    // another format in the same run doesn't happen today
    ID3DBlob* err = nullptr;
    bool ok = s.own_ps || SUCCEEDED(D3DCompile(k_own_ps, sizeof k_own_ps - 1, "gt5_own_ps", nullptr, nullptr, "main", "ps_5_0",
                                               0, 0, &s.own_ps, &err));
    if (err) err->Release();
    if (ok && !s.own_rtvs) {
        D3D12_DESCRIPTOR_HEAP_DESC hd = {};
        hd.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
        hd.NumDescriptors = 2 * OWN_VIEWS;
        ok = SUCCEEDED(s.dev->CreateDescriptorHeap(&hd, IID_PPV_ARGS(&s.own_rtvs)));
        s.own_rtv_step = s.dev->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
    }
    if (ok) s.own_pso = make_pso(s.own_ps, fmt);
    s.own_fmt = fmt;
    return s.own_pso && pso_for(fmt);
}

bool own_picture(unsigned w, unsigned h, DXGI_FORMAT fmt, ID3D12Resource** pic, D3D12_CPU_DESCRIPTOR_HANDLE* rtv)
{
    if (!s.dev || s.failed || s.own_failed || !w || !h) return false;
    old_tick();
    s.ticked = true;
    if (!s.own[0] || s.own_w != w || s.own_h != h) {
        if (!own_ready(fmt)) {
            s.own_failed = true;
            fprintf(stderr, "[look] no pictures of its own here: the look takes a copy of the window's\n");
            return false;
        }
        if (s.own[0]) {                        // the window has a new size: the old ones wait a few frames
            const int k1 = old_free(0), k2 = k1 < 0 ? -1 : old_free(k1 + 1);
            if (k2 < 0) return false;
            old_put(k1, s.own[0]);
            old_put(k2, s.own[1]);
            s.own[0] = s.own[1] = nullptr;
        }
        D3D12_HEAP_PROPERTIES hp = {};
        hp.Type = D3D12_HEAP_TYPE_DEFAULT;
        D3D12_RESOURCE_DESC rd = {};
        rd.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
        rd.Width = w; rd.Height = h; rd.DepthOrArraySize = 1; rd.MipLevels = 1;
        rd.Format = fmt; rd.SampleDesc.Count = 1;
        rd.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
        D3D12_CLEAR_VALUE cv = {};
        cv.Format = fmt;
        cv.Color[3] = 1.0f;
        for (int i = 0; i < 2; i++)
            if (FAILED(s.dev->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &rd, D3D12_RESOURCE_STATE_PRESENT, &cv,
                                                      IID_PPV_ARGS(&s.own[i])))) {
                if (i) s.own[0]->Release();
                s.own[0] = s.own[1] = nullptr;
                s.own_failed = true;
                fprintf(stderr, "[look] no memory for pictures of its own (%ux%u): the look takes a copy of the window's\n", w, h);
                return false;
            }
        s.own[0]->SetName(L"gt5-own-picture");
        s.own[1]->SetName(L"gt5-own-look");
        s.own_w = w; s.own_h = h;
        s.own_k = (s.own_k + 1) % OWN_VIEWS;
        for (int i = 0; i < 2; i++) {
            s.dev->CreateRenderTargetView(s.own[i], nullptr, own_rtv(i));
            s.dev->CreateShaderResourceView(s.own[i], nullptr, view_cpu(4 + 2 * s.own_k + i));
        }
        static bool said;
        if (!said) fprintf(stderr, "[look] drawn from a picture of our own, %ux%u (GT5_OWN_PICTURE=0: from a copy of the window's)\n", w, h);
        said = true;
    }
    *pic = s.own[0];
    *rtv = own_rtv(0);
    return true;
}

bool own_look(ID3D12GraphicsCommandList* l, const Params& p, ID3D12Resource** pic, D3D12_CPU_DESCRIPTOR_HANDLE* rtv)
{
    if (!s.own[0] || !s.pso || !l || *pic != s.own[0]) return false;
    lut_update(l);
    D3D12_RESOURCE_BARRIER b[2];
    trans(&b[0], s.own[0], D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    trans(&b[1], s.own[1], D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET);
    l->ResourceBarrier(2, b);
    const D3D12_CPU_DESCRIPTOR_HANDLE to = own_rtv(1);
    pass(l, s.pso, 4 + 2 * s.own_k, to, s.own_w, s.own_h);
    look_constants(l, p, s.own_h);
    l->DrawInstanced(3, 1, 0, 0);
    trans(&b[0], s.own[0], D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_PRESENT);
    l->ResourceBarrier(1, b);
    *pic = s.own[1];
    *rtv = to;
    return true;
}

bool own_show(ID3D12GraphicsCommandList* l, ID3D12Resource* pic, D3D12_RESOURCE_STATES state, ID3D12Resource* back_buffer,
              D3D12_CPU_DESCRIPTOR_HANDLE rtv)
{
    if (!l || !pic || !back_buffer || !s.own_pso || (pic != s.own[0] && pic != s.own[1])) return false;
    D3D12_RESOURCE_BARRIER b[2];
    trans(&b[0], back_buffer, D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET);
    trans(&b[1], pic, state, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    l->ResourceBarrier(2, b);
    pass(l, s.own_pso, 4 + 2 * s.own_k + (pic == s.own[1] ? 1 : 0), rtv, s.own_w, s.own_h);
    l->DrawInstanced(3, 1, 0, 0);
    trans(&b[0], back_buffer, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PRESENT);
    trans(&b[1], pic, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_PRESENT);
    l->ResourceBarrier(2, b);
    return true;
}

}  // namespace gt5look
