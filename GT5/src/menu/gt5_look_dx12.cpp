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
enum { HEAP_VIEWS = 4 };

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
    unsigned lut_n = 0;                       // its size, 0 = none
    unsigned lut_gen = 0;                     // the lut_set() it holds
    uint32_t frame = 0;                       // frames drawn: the grain's seed
};
Look s;

// [looks2] What lut_set() was given, waiting for record() (any thread may set it).
std::mutex g_lut_mx;
std::vector<float> g_lut_rgb;
unsigned g_lut_n = 0, g_lut_gen = 0;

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
const float k_bayer[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };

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

// The colour table's view in table pair t: the table, or an empty 3D view (the shader doesn't read it then).
void lut_view(unsigned t)
{
    D3D12_SHADER_RESOURCE_VIEW_DESC sd = {};
    sd.Format = DXGI_FORMAT_R16G16B16A16_UNORM;
    sd.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE3D;
    sd.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    sd.Texture3D.MipLevels = 1;
    s.dev->CreateShaderResourceView(s.lut, &sd, view_cpu(2 * t + 1));
}

bool pso_for(DXGI_FORMAT fmt)
{
    if (s.pso && s.pso_fmt == fmt) return true;
    // A new target format in the same run does not happen today; if it ever does, the old pipeline may
    // still be on a list in flight, so it is kept (one object, once) and not released here.
    s.pso = nullptr;
    D3D12_GRAPHICS_PIPELINE_STATE_DESC pd = {};
    pd.pRootSignature = s.rs;
    pd.VS = { s.vs->GetBufferPointer(), s.vs->GetBufferSize() };
    pd.PS = { s.ps->GetBufferPointer(), s.ps->GetBufferSize() };
    pd.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
    pd.SampleMask = UINT_MAX;
    pd.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
    pd.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
    pd.RasterizerState.DepthClipEnable = TRUE;
    pd.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    pd.NumRenderTargets = 1;
    pd.RTVFormats[0] = fmt;
    pd.SampleDesc.Count = 1;
    if (FAILED(s.dev->CreateGraphicsPipelineState(&pd, IID_PPV_ARGS(&s.pso)))) { s.pso = nullptr; return false; }
    s.pso_fmt = fmt;
    return true;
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
    rd.Format = tl; rd.SampleDesc.Count = 1;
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
    {
        std::lock_guard<std::mutex> lk(g_lut_mx);
        if (g_lut_gen == s.lut_gen) return;
        n = g_lut_n;
        gen = g_lut_gen;
        if (n) rgb = g_lut_rgb;
    }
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

uint32_t wang(uint32_t h)
{
    h = (h ^ 61u) ^ (h >> 16);
    h *= 9u;
    h = h ^ (h >> 4);
    h *= 0x27d4eb2du;
    return h ^ (h >> 15);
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
        D3D12_DESCRIPTOR_RANGE range = {};
        range.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
        range.NumDescriptors = 2;                  // t0 the copy, t1 the colour table
        D3D12_ROOT_PARAMETER param[2] = {};
        param[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
        param[0].DescriptorTable.NumDescriptorRanges = 1;
        param[0].DescriptorTable.pDescriptorRanges = &range;
        param[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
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
        rsd.NumParameters = 2;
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
        lut_view(0);                               // no table yet: empty views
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
    if (s.vs) s.vs->Release();
    if (s.ps) s.ps->Release();
    s = Look();
}

bool record(ID3D12GraphicsCommandList* l, ID3D12Resource* back_buffer, D3D12_CPU_DESCRIPTOR_HANDLE rtv,
            DXGI_FORMAT view_format, const Params& p)
{
    if (!s.dev || s.failed || !l || !back_buffer) return false;
    old_tick();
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
    const D3D12_VIEWPORT vp = { 0.0f, 0.0f, (float)bb.Width, (float)bb.Height, 0.0f, 1.0f };
    const D3D12_RECT sc = { 0, 0, (LONG)bb.Width, (LONG)bb.Height };
    l->SetDescriptorHeaps(1, &s.heap);
    l->SetGraphicsRootSignature(s.rs);
    l->SetPipelineState(s.pso);
    l->RSSetViewports(1, &vp);
    l->RSSetScissorRects(1, &sc);
    l->OMSetRenderTargets(1, &rtv, FALSE, nullptr);
    l->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    D3D12_GPU_DESCRIPTOR_HANDLE table = s.heap->GetGPUDescriptorHandleForHeapStart();
    table.ptr += (UINT64)(2 * s.table) * s.view_step;
    l->SetGraphicsRootDescriptorTable(0, table);
    Consts q = {};
    q.p = p;
    q.p.rows = p.rows > 0.0f ? (float)block_size(p, bb.Height) : 0.0f;   // the shader gets the block size
    if (!s.lut_n) q.p.lut_mix = 0.0f;
    q.frame = (float)(s.frame++ & 0xFFFFu);
    q.lut_n = (float)s.lut_n;
    l->SetGraphicsRoot32BitConstants(1, 16, &q, 0);
    l->DrawInstanced(3, 1, 0, 0);
    return true;
}

bool from_settings(const char* look, double colour_pct, double contrast_pct, double bright, double warmth, Params* out)
{
    float sat = 1.0f, con = 1.0f, bri = 0.0f, warm = 0.0f;
    if (!look) look = "";
    if (!_stricmp(look, "vivid"))     { sat = 1.25f; con = 1.08f; }
    else if (!_stricmp(look, "warm")) { sat = 1.05f; warm = 0.07f; }
    else if (!_stricmp(look, "cool")) { warm = -0.07f; }
    else if (!_stricmp(look, "soft")) { sat = 0.82f; con = 0.92f; bri = 0.015f; }
    else if (!_stricmp(look, "mono")) { sat = 0.0f; con = 1.05f; }
    // [looks2] five more
    else if (!_stricmp(look, "film"))     { sat = 0.9f; con = 1.06f; warm = 0.03f; }               // a little warm, less colour
    else if (!_stricmp(look, "dramatic")) { sat = 1.1f; con = 1.18f; bri = -0.02f; }              // deep shadows, strong colour
    else if (!_stricmp(look, "faded"))    { sat = 0.8f; con = 0.82f; bri = 0.03f; }                // washed out, light blacks
    else if (!_stricmp(look, "vintage"))  { sat = 0.65f; con = 0.94f; bri = 0.02f; warm = 0.1f; } // old print: brown, pale
    else if (!_stricmp(look, "bleach"))   { sat = 0.55f; con = 1.15f; }                            // bleach bypass: grey, hard
    const auto clampd = [](double v, double lo, double hi) { return v < lo ? lo : v > hi ? hi : v; };
    sat *= (float)(clampd(colour_pct, 0.0, 200.0) / 100.0);
    con *= (float)(clampd(contrast_pct, 50.0, 150.0) / 100.0);
    bri += (float)(clampd(bright, -20.0, 20.0) / 100.0);
    warm += (float)(clampd(warmth, -20.0, 20.0) / 100.0);
    if (out) {
        out->bright = bri; out->contrast = con; out->sat = sat; out->gamma = 1.0f;
        out->gain[0] = 1.0f + warm; out->gain[1] = 1.0f; out->gain[2] = 1.0f - warm;
        out->rows = 0.0f;
        out->grain = 0.0f; out->vignette = 0.0f; out->sharpen = 0.0f; out->lut_mix = 0.0f;
    }
    return fabsf(sat - 1.0f) > 0.001f || fabsf(con - 1.0f) > 0.001f || fabsf(bri) > 0.001f || fabsf(warm) > 0.001f;
}

void model(const Params& p, const float in[3], float out[3])
{
    float c[3];
    for (int i = 0; i < 3; i++) c[i] = in[i] * p.gain[i];
    const float l = c[0] * 0.2126f + c[1] * 0.7152f + c[2] * 0.0722f;
    for (int i = 0; i < 3; i++) {
        float v = l + (c[i] - l) * p.sat;
        v = (v - 0.5f) * p.contrast + 0.5f + p.bright;
        v = v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v;
        out[i] = powf(v, p.gamma);
    }
}

bool pixels_from_setting(const char* rows, Params* p)
{
    const int n = rows ? atoi(rows) : 0;
    const bool on = n == 480 || n == 360 || n == 240 || n == 144;
    if (p) p->rows = on ? (float)n : 0.0f;
    return on;
}

unsigned block_size(const Params& p, unsigned height)
{
    if (!(p.rows > 0.0f)) return 0;
    const unsigned b = (unsigned)((float)height / p.rows + 0.5f);
    return b < 1 ? 1 : b;
}

void block_source(unsigned block, unsigned x, unsigned y, unsigned w, unsigned h, unsigned* sx, unsigned* sy)
{
    if (!block) { *sx = x; *sy = y; return; }
    const unsigned qx = x / block * block + block / 2, qy = y / block * block + block / 2;
    *sx = qx < w - 1 ? qx : w - 1;
    *sy = qy < h - 1 ? qy : h - 1;
}

void block_colour(unsigned block, unsigned x, unsigned y, const float c[3], float out[3])
{
    if (!block) { for (int i = 0; i < 3; i++) out[i] = c[i]; return; }
    const float d = (k_bayer[(y / block & 3) * 4 + (x / block & 3)] + 0.5f) / 16.0f - 0.5f;
    for (int i = 0; i < 3; i++) {
        const float v = floorf(c[i] * 31.0f + 0.5f + d) / 31.0f;
        out[i] = v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v;
    }
}

// ---- [looks2] ----

void lut_set(const float* rgb, unsigned n)
{
    std::lock_guard<std::mutex> lk(g_lut_mx);
    if (!rgb || n < 2 || n > 64) n = 0;
    g_lut_n = n;
    g_lut_rgb.assign(rgb && n ? rgb : nullptr, rgb && n ? rgb + 3 * (size_t)n * n * n : nullptr);
    g_lut_gen++;
}

unsigned lut_size()
{
    std::lock_guard<std::mutex> lk(g_lut_mx);
    return g_lut_n;
}

void sharpen_model(const Params& p, const float c[3], const float nb[4][3], float out[3])
{
    for (int i = 0; i < 3; i++) {
        if (!(p.sharpen > 0.0f)) { out[i] = c[i]; continue; }
        float mn = c[i], mx = c[i], sum = 0.0f;
        for (int k = 0; k < 4; k++) {
            mn = nb[k][i] < mn ? nb[k][i] : mn;
            mx = nb[k][i] > mx ? nb[k][i] : mx;
            sum += nb[k][i];
        }
        const float v = c[i] + p.sharpen * (c[i] - sum * 0.25f);
        out[i] = v < mn ? mn : v > mx ? mx : v;
    }
}

void lut_model(const float* lut, unsigned n, float mix, const float in[3], float out[3])
{
    if (!lut || n < 2 || !(mix > 0.0f)) { for (int i = 0; i < 3; i++) out[i] = in[i]; return; }
    // The sampler's linear filter on the table, with the shader's coordinate (c * (n-1)/n + 0.5/n): texel
    // centres at c = 0 and c = 1.
    float f[3];
    unsigned i0[3], i1[3];
    for (int i = 0; i < 3; i++) {
        const float x = (in[i] < 0.0f ? 0.0f : in[i] > 1.0f ? 1.0f : in[i]) * (float)(n - 1);
        i0[i] = (unsigned)floorf(x);
        if (i0[i] > n - 2) i0[i] = n - 2;
        i1[i] = i0[i] + 1;
        f[i] = x - (float)i0[i];
    }
    float t[3] = {0, 0, 0};
    for (int corner = 0; corner < 8; corner++) {
        const unsigned r = corner & 1 ? i1[0] : i0[0], g = corner & 2 ? i1[1] : i0[1], b = corner & 4 ? i1[2] : i0[2];
        const float w = (corner & 1 ? f[0] : 1.0f - f[0]) * (corner & 2 ? f[1] : 1.0f - f[1]) * (corner & 4 ? f[2] : 1.0f - f[2]);
        const float* c = &lut[3 * ((size_t)b * n * n + (size_t)g * n + r)];
        for (int i = 0; i < 3; i++) t[i] += w * c[i];
    }
    for (int i = 0; i < 3; i++) out[i] = in[i] + (t[i] - in[i]) * mix;
}

float vignette_model(const Params& p, unsigned x, unsigned y, unsigned w, unsigned h)
{
    if (!(p.vignette > 0.0f) || !w || !h) return 1.0f;
    const float dx = (((float)x + 0.5f) / (float)w - 0.5f) * 2.0f, dy = (((float)y + 0.5f) / (float)h - 0.5f) * 2.0f;
    const float r2 = (dx * dx + dy * dy) * 0.5f;
    return 1.0f - p.vignette * r2 * r2;
}

float grain_model(const Params& p, unsigned x, unsigned y, unsigned frame)
{
    if (!(p.grain > 0.0f)) return 0.0f;
    const uint32_t s = wang(x * 1973u + y * 9277u + (frame & 0xFFFFu) * 26699u);
    return p.grain * ((float)(s >> 8) * (1.0f / 16777215.0f) - 0.5f);
}

}  // namespace gt5look
