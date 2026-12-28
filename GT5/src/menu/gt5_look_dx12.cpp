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

extern "C" int gt5_menu_is_open(void);   // gt5_menu.cpp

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

// [look-check] The look's shader comes in three kinds: the small one for brightness, contrast, colour, warmth and sharpness; the full one
// (k_ps, Vulkan's too) for grain, vignette, table and blocks as well; and one more written another way. On a player's PC (#231, an RTX 4070
// Ti SUPER with driver 596.49) the game's picture is black with any look on, drawn from a copy of the window's buffer or from a picture of
// our own; it was never seen here. So the picture is looked at in a kind's first frames, and one that makes it black is not used again.
enum { SMALL, FULL, OTHER, KINDS };
enum { CK_ROWS = 32, CK_WIDE = 64, CK_PITCH = CK_WIDE * 4, CK_PARTS = 3 };   // the frame, the frame with the look, the window
struct Check {
    ID3D12Resource* buf = nullptr;
    ID3D12Fence* fence = nullptr;             // the caller's, held (frame generation's goes with each new window size)
    UINT64 value = 0;
    int state = 0;                            // 0 none, 1 on the list, 2 sent
    bool window = false, off = false;         // window: part 2 is what the window got
    bool raw = false;                         // part 2 is the window before the look (the look's source is a copy of it)
    bool nowin = false;                       // the window can't be compared (another size or format)
    bool file = false;                        // the picture is for a file, no window gets it
    int nocopy = 0;                           // looks at a copy that was black while the window was not
    unsigned said = 0;
    int kind = 0, good = 0, black = 0, dark = 0, tries = 0;
    unsigned wait = 0;                        // frames until the next one
    unsigned done = 0;                        // kinds seen to be right, a bit each
    Params p = {};
    unsigned w = 0, h = 0;                    // the pictures' size and format
    DXGI_FORMAT fmt = DXGI_FORMAT_UNKNOWN;
    int empty = 0;                            // looks in a row at a frame that was black itself
    int probe = 0;                            // 1 the next frame goes the old way (a copy of the window's), 2 it was drawn, to be read
};

struct Look {
    ID3D12Device* dev = nullptr;
    ID3D12DescriptorHeap* heap = nullptr;     // HEAP_VIEWS views: {copy, table} twice
    UINT view_step = 0;
    unsigned table = 0;                       // 0 or 1: the pair the shader reads
    ID3D12RootSignature* rs = nullptr;
    ID3DBlob* vs = nullptr;
    ID3DBlob* ps[KINDS] = {};
    ID3D12PipelineState* pso[KINDS] = {};
    DXGI_FORMAT pso_fmt[KINDS] = {};
    unsigned bad = 0;                         // [look-check] kinds that can't be used here, a bit each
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
    Check ck;
};
// [fglook] Two of them: the renderer's thread has the first, frame generation's presenter the second, with pictures, views and checks of
// its own, as the two draw at the same time on queues of their own. `s` is the calling thread's.
Look s_looks[2];
thread_local Look* t_look = &s_looks[0];
#define s (*t_look)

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

// [look-check] The everyday looks, with nothing in it that they don't need (no table, no constant array, no size asked of the texture:
// f.zw is it). The same arithmetic as above.
const char k_small_ps[] =
    "Texture2D<float4> Src : register(t0);\n"
    "cbuffer P : register(b0) { float4 a; float4 g; float4 e; float4 f; };\n"
    "float3 at(int2 q) { return Src.Load(int3(clamp(q, int2(0, 0), int2(f.zw) - 1), 0)).rgb; }\n"
    "float4 main(float4 pos : SV_Position) : SV_Target {\n"
    "    int2 q = int2(pos.xy);\n"
    "    float3 c = Src.Load(int3(q, 0)).rgb;\n"
    "    if (e.z > 0.0) {\n"
    "        float3 n0 = at(q + int2(0, -1)), n1 = at(q + int2(0, 1)), n2 = at(q + int2(-1, 0)), n3 = at(q + int2(1, 0));\n"
    "        float3 mn = min(c, min(min(n0, n1), min(n2, n3)));\n"
    "        float3 mx = max(c, max(max(n0, n1), max(n2, n3)));\n"
    "        c = clamp(c + e.z * (c - (n0 + n1 + n2 + n3) * 0.25), mn, mx);\n"
    "    }\n"
    "    c *= g.rgb;\n"
    "    float l = dot(c, float3(0.2126, 0.7152, 0.0722));\n"
    "    c = lerp(float3(l, l, l), c, a.z);\n"
    "    c = saturate((c - 0.5) * a.y + 0.5 + a.x);\n"
    "    if (a.w != 1.0) c = pow(c, a.w);\n"
    "    return float4(c, 1.0);\n"
    "}\n";
// The last one: sampled instead of loaded, one line of sums, no sharpening and no curve.
const char k_other_ps[] =
    "Texture2D<float4> Src : register(t0);\n"
    "SamplerState LutS : register(s0);\n"
    "cbuffer P : register(b0) { float4 a; float4 g; float4 e; float4 f; };\n"
    "float4 main(float4 pos : SV_Position) : SV_Target {\n"
    "    float3 c = Src.SampleLevel(LutS, pos.xy / f.zw, 0).rgb * g.rgb;\n"
    "    float l = c.r * 0.2126 + c.g * 0.7152 + c.b * 0.0722;\n"
    "    return float4(saturate((l + (c - l) * a.z) * a.y + (0.5 - 0.5 * a.y + a.x)), 1.0);\n"
    "}\n";
const char k_black_ps[] = "float4 main(float4 pos : SV_Position) : SV_Target { return float4(0.0, 0.0, 0.0, 1.0); }\n";   // GT5_LOOK_TEST_BLACK

// [own] The own picture into the window, pixel for pixel.
const char k_own_ps[] =
    "Texture2D<float4> Src : register(t0);\n"
    "float4 main(float4 pos : SV_Position) : SV_Target { return float4(Src.Load(int3(pos.xy, 0)).rgb, 1.0); }\n";

// What the shader gets: Params' twelve floats, then the frame, the table's size and the picture's (look_constants fills those).
struct Consts {
    Params p;
    float frame, lut_n, w, h;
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

// GT5_LOOK_TEST_BLACK, for tests: the first so many kinds of shader draw black; 9 = nothing arrives in the look's own picture.
int test_black()
{
    static const int n = [] { const char* e = getenv("GT5_LOOK_TEST_BLACK"); return e ? atoi(e) : 0; }();
    return n;
}

bool kind_ready(int k, DXGI_FORMAT fmt)
{
    if (s.pso[k] && s.pso_fmt[k] == fmt) return true;
    if (!s.ps[k]) {
        static const char* const text[KINDS] = { k_small_ps, k_ps, k_other_ps };
        const char* const t = k < test_black() && test_black() < 8 ? k_black_ps : text[k];
        ID3DBlob* err = nullptr;
        if (FAILED(D3DCompile(t, strlen(t), "gt5_look_ps", nullptr, nullptr, "main", "ps_5_0", 0, 0, &s.ps[k], &err)) || !s.ps[k]) {
            fprintf(stderr, "[look] shader %d could not be made: %.300s\n", k + 1, err ? (const char*)err->GetBufferPointer() : "");
            s.ps[k] = nullptr;
        }
        if (err) err->Release();
        if (!s.ps[k]) return false;
    }
    // A new target format in the same run does not happen today; if it ever does, the old pipeline may
    // still be on a list in flight, so it is kept (one object, once) and not released here.
    s.pso[k] = make_pso(s.ps[k], fmt);
    if (s.pso[k]) s.pso_fmt[k] = fmt;
    return s.pso[k] != nullptr;
}

// [look-check] The kind of shader for these settings, its pipeline made; -1 = none left, and the look is off in this run.
int kind_for(const Params& p, DXGI_FORMAT fmt)
{
    const bool more = p.rows > 0.0f || p.grain > 0.0f || p.vignette > 0.0f || p.lut_mix > 0.0f;
    const int order[KINDS] = { more ? FULL : SMALL, more ? SMALL : FULL, OTHER };
    for (int k : order) {
        if (s.bad & (1u << k)) continue;
        if (kind_ready(k, fmt)) return k;
        s.bad |= 1u << k;
    }
    fail("none of its shaders works on this PC");
    return -1;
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
    // Of the picture's own format where that can be, and a target like every other picture here.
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

void look_constants(ID3D12GraphicsCommandList* l, const Params& p, unsigned w, unsigned h)
{
    Consts q = {};
    q.p = p;
    q.p.rows = p.rows > 0.0f ? (float)block_size(p, h) : 0.0f;   // the shader gets the block size
    if (!s.lut_n) q.p.lut_mix = 0.0f;
    q.frame = (float)(s.frame++ & 0xFFFFu);
    q.lut_n = (float)s.lut_n;
    q.w = (float)w; q.h = (float)h;
    l->SetGraphicsRoot32BitConstants(1, 16, &q, 0);
}

// ---- [look-check] A few pixels of the frame, of the frame with the look and of the window, copied back and compared -------------------

bool ck_format(DXGI_FORMAT f)
{
    return f == DXGI_FORMAT_R8G8B8A8_UNORM || f == DXGI_FORMAT_B8G8R8A8_UNORM;
}

// Part 0..2 of the buffer: CK_ROWS runs of CK_WIDE pixels all over the picture (in the COPY_SOURCE state).
void ck_copy(ID3D12GraphicsCommandList* l, ID3D12Resource* from, int part)
{
    D3D12_TEXTURE_COPY_LOCATION dst = {}, src = {};
    dst.pResource = s.ck.buf;
    dst.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    dst.PlacedFootprint.Footprint = { s.ck.fmt, CK_WIDE, CK_ROWS * CK_PARTS, 1, CK_PITCH };
    src.pResource = from;
    src.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    for (unsigned i = 0; i < CK_ROWS; i++) {
        D3D12_BOX b = {};
        b.left = (s.ck.w - CK_WIDE) * (i * 7 % CK_ROWS) / (CK_ROWS - 1);
        b.top = (UINT)(((UINT64)i * 2 + 1) * s.ck.h / (2 * CK_ROWS));
        b.right = b.left + CK_WIDE; b.bottom = b.top + 1; b.back = 1;
        l->CopyTextureRegion(&dst, 0, (UINT)part * CK_ROWS + i, 0, &src, &b);
    }
}

// Whether this frame is one to look at; its buffer is there then.
bool ck_due(int kind, const Params& p, unsigned w, unsigned h, DXGI_FORMAT fmt)
{
    Check& c = s.ck;
    if (c.off || c.state || (c.done & (1u << kind)) || w < 4 * CK_WIDE || h < 2 * CK_ROWS) return false;
    if (kind != c.kind) { c.kind = kind; c.good = c.black = c.dark = c.tries = c.empty = 0; c.wait = 0; }
    if (c.wait && c.probe != 2) { c.wait--; return false; }
    if (!ck_format(fmt)) { c.off = true; return false; }
    c.w = w; c.h = h; c.fmt = fmt;
    if (!c.buf) {
        D3D12_HEAP_PROPERTIES hp = {};
        hp.Type = D3D12_HEAP_TYPE_READBACK;
        D3D12_RESOURCE_DESC bd = {};
        bd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
        bd.Width = CK_PITCH * CK_ROWS * CK_PARTS; bd.Height = 1; bd.DepthOrArraySize = 1; bd.MipLevels = 1;
        bd.Format = DXGI_FORMAT_UNKNOWN; bd.SampleDesc.Count = 1; bd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        if (FAILED(s.dev->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &bd, D3D12_RESOURCE_STATE_COPY_DEST, nullptr,
                                                  IID_PPV_ARGS(&c.buf)))) { c.buf = nullptr; c.off = true; return false; }
    }
    c.p = p;
    c.window = c.raw = c.nowin = c.file = false;
    return true;
}

// The one that was sent, when the card is through with it.
void ck_read()
{
    Check& c = s.ck;
    if (c.state != 2 || !c.fence || c.fence->GetCompletedValue() < c.value) return;
    c.fence->Release();
    c.fence = nullptr;
    c.state = 0;
    c.tries++;
    c.wait = c.tries < 60 ? 10 : 120;
    unsigned char* m = nullptr;
    const D3D12_RANGE all = { 0, CK_PITCH * CK_ROWS * CK_PARTS }, none = { 0, 0 };
    if (FAILED(c.buf->Map(0, &all, reinterpret_cast<void**>(&m))) || !m) { c.off = true; return; }
    double sum[CK_PARTS + 1] = {};                        // the frame, with the look, the window, and what the look should be
    for (unsigned i = 0; i < CK_ROWS * CK_WIDE; i++) {
        for (int k = 0; k < CK_PARTS; k++) {
            const unsigned char* q = m + (size_t)k * CK_PITCH * CK_ROWS + (size_t)i * 4;
            sum[k] += (q[0] + q[1] + q[2]) / 765.0;
            if (k) continue;
            const bool bgr = c.fmt == DXGI_FORMAT_B8G8R8A8_UNORM;
            const float in[3] = { q[bgr ? 2 : 0] / 255.0f, q[1] / 255.0f, q[bgr ? 0 : 2] / 255.0f };
            float out[3];
            model(c.p, in, out);
            sum[CK_PARTS] += (out[0] + out[1] + out[2]) / 3.0;
        }
    }
    c.buf->Unmap(0, &none);
    for (double& v : sum) v /= CK_ROWS * CK_WIDE;
    const double want = sum[CK_PARTS];
    if (c.raw && sum[2] >= 0.03 && sum[0] < 0.004) {      // the window has a picture, the copy of it none: no look without a source
        if (++c.nocopy < 2) {
            if (c.probe == 2) c.probe = 1;
            c.wait = 2;
            return;
        }
        fprintf(stderr, "[look] the copy of the window's picture is black on this PC (the window %.3f bright, the copy %.3f)%s\n", sum[2], sum[0],
                s.own_failed ? "" : ", and the look's own picture too");
        fail("the look gets no picture to work on");
        return;
    }
    if (c.raw) c.nocopy = 0;
    if (c.probe == 2) {                                   // the frame that went the old way, after a row of black ones in our own picture
        c.probe = 0;
        c.empty = 0;
        if (sum[0] < 0.03 && c.said < 6) {
            c.said++;
            fprintf(stderr, "[look] looked at: the game's picture is dark just now, in the window too (%.3f): nothing to compare yet\n", sum[2]);
        }
        if (sum[0] >= 0.03) {
            s.own_failed = true;
            fprintf(stderr, "[look] the frame doesn't get into the look's own picture on this PC (black there, %.3f bright in the window): the"
                            " look takes a copy of the window's\n", sum[0]);
        } else { c.wait = 120; return; }                  // the game's picture is black (a load)
    }
    if (sum[0] < 0.004 && !s.own_failed) {                // nothing at all in it, ten looks in a row: does the window get it?
        if (!c.file && ++c.empty >= 10) c.probe = 1;
        return;
    }
    c.empty = 0;
    if (sum[0] < 0.03 || want < 0.03) return;             // a dark picture says nothing
    char line[200];
    snprintf(line, sizeof line, "the frame %.3f bright, with the look %.3f (it should be about %.3f), in the window %.3f", sum[0], sum[1],
             want, c.raw ? sum[1] : c.window ? sum[2] : -1.0);     // raw: the look was drawn into the window itself
    // (a colour table isn't in `want`, and one may make a picture dark: only all black counts with it)
    const double black = c.p.lut_mix > 0.0f && s.lut_n ? 0.002 : want * 0.15;
    if (sum[1] < black) {                                 // black where there is a picture
        c.good = 0;
        if (++c.black < 2) { c.wait = 2; return; }
        s.bad |= 1u << c.kind;
        fprintf(stderr, "[look] shader %d of the colour look makes the picture black on this PC: another one is used. %s\n", c.kind + 1, line);
        c.black = 0;
        return;
    }
    c.black = 0;
    if (c.window && sum[2] < black) {
        c.good = 0;
        if (++c.dark < 4) { c.wait = 2; return; }
        fprintf(stderr, "[look] the picture with the colour look doesn't reach the window: %s\n", line);
        fail("the picture with it stays black");
        return;
    }
    c.dark = 0;
    if (!c.raw && !c.window && !c.nowin && !c.file) { c.wait = 30; return; }   // the F1 menu stands in the window: again when it is closed
    if (++c.good < 3) return;
    c.done |= 1u << c.kind;
    fprintf(stderr, "[look] looked at: shader %d is right here, %s\n", c.kind + 1, line);
}

}  // namespace

bool init(ID3D12Device* dev)
{
    if (s.dev) return !s.failed;
    if (!dev) return false;
    s.dev = dev;
    ID3DBlob *err = nullptr, *sig = nullptr;
    bool ok = SUCCEEDED(D3DCompile(k_vs, sizeof k_vs - 1, "gt5_look_vs", nullptr, nullptr, "main", "vs_5_0", 0, 0, &s.vs, &err));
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

static void shut_one()
{
    for (int i = 0; i < OLD_SLOTS; i++) if (s.old[i]) s.old[i]->Release();
    if (s.copy) s.copy->Release();
    if (s.lut) s.lut->Release();
    for (ID3D12PipelineState* p : s.pso) if (p) p->Release();
    if (s.rs) s.rs->Release();
    if (s.heap) s.heap->Release();
    for (ID3D12Resource* r : s.own) if (r) r->Release();
    if (s.lut_none) s.lut_none->Release();
    if (s.own_pso) s.own_pso->Release();
    if (s.own_rtvs) s.own_rtvs->Release();
    if (s.own_ps) s.own_ps->Release();
    if (s.vs) s.vs->Release();
    for (ID3DBlob* b : s.ps) if (b) b->Release();
    if (s.ck.buf) s.ck.buf->Release();
    if (s.ck.fence) s.ck.fence->Release();
    s = Look();
}

void shutdown()
{
    Look* const mine = t_look;
    for (Look& l : s_looks) { t_look = &l; shut_one(); }
    t_look = mine;
}

void presenter_thread() { t_look = &s_looks[1]; }

bool record(ID3D12GraphicsCommandList* l, ID3D12Resource* back_buffer, D3D12_CPU_DESCRIPTOR_HANDLE rtv,
            DXGI_FORMAT view_format, const Params& p)
{
    if (!s.dev || s.failed || !l || !back_buffer) return false;
    if (!s.ticked) old_tick();
    s.ticked = false;
    ck_read();                                 // [look-check]
    if (s.failed) return false;
    const D3D12_RESOURCE_DESC bb = back_buffer->GetDesc();
    const int kind = kind_for(p, view_format);
    if (kind < 0) return false;
    if (!copy_for(bb, view_format)) return false;
    lut_update(l);                             // [looks2] a new colour table, before it is read
    D3D12_RESOURCE_BARRIER b[2];
    trans(&b[0], back_buffer, D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_COPY_SOURCE);
    trans(&b[1], s.copy, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COPY_DEST);
    l->ResourceBarrier(2, b);
    if (test_black() != 8) l->CopyResource(s.copy, back_buffer);   // (8, a test: neither way gives the look a picture)
    const bool due = ck_due(kind, p, (unsigned)bb.Width, bb.Height, bb.Format);   // [look-check]
    if (due) {
        ck_copy(l, back_buffer, 2);
        s.ck.raw = true;
    }
    trans(&b[0], back_buffer, D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET);
    trans(&b[1], s.copy, D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    l->ResourceBarrier(2, b);
    pass(l, s.pso[kind], 2 * s.table, rtv, (unsigned)bb.Width, bb.Height);
    look_constants(l, p, (unsigned)bb.Width, bb.Height);
    l->DrawInstanced(3, 1, 0, 0);
    if (due) {
        trans(&b[0], back_buffer, D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_COPY_SOURCE);
        trans(&b[1], s.copy, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COPY_SOURCE);
        l->ResourceBarrier(2, b);
        ck_copy(l, s.copy, 0);
        ck_copy(l, back_buffer, 1);
        trans(&b[0], back_buffer, D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET);
        trans(&b[1], s.copy, D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        l->ResourceBarrier(2, b);
        s.ck.state = 1;
    }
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
    return s.own_pso != nullptr;
}

bool own_picture(unsigned w, unsigned h, DXGI_FORMAT fmt, ID3D12Resource** pic, D3D12_CPU_DESCRIPTOR_HANDLE* rtv)
{
    if (!s.dev || s.failed || s.own_failed || !w || !h) return false;
    old_tick();
    s.ticked = true;
    if (s.ck.probe == 1 && !s.ck.state) { s.ck.probe = 2; return false; }   // [look-check] this frame goes the old way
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
    if (!s.own[0] || !l || *pic != s.own[0]) return false;
    ck_read();                                 // [look-check]
    const int kind = s.failed ? -1 : kind_for(p, s.own_fmt);
    if (kind < 0) return false;
    lut_update(l);
    D3D12_RESOURCE_BARRIER b[2];
    if (test_black() >= 8) {                   // [look-check] a test: nothing arrives in it
        const float none[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
        trans(&b[0], s.own[0], D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET);
        l->ResourceBarrier(1, b);
        l->ClearRenderTargetView(own_rtv(0), none, 0, nullptr);
        trans(&b[0], s.own[0], D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_PRESENT);
        l->ResourceBarrier(1, b);
    }
    trans(&b[0], s.own[0], D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
    trans(&b[1], s.own[1], D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_RENDER_TARGET);
    l->ResourceBarrier(2, b);
    const D3D12_CPU_DESCRIPTOR_HANDLE to = own_rtv(1);
    pass(l, s.pso[kind], 4 + 2 * s.own_k, to, s.own_w, s.own_h);
    look_constants(l, p, s.own_w, s.own_h);
    l->DrawInstanced(3, 1, 0, 0);
    if (ck_due(kind, p, s.own_w, s.own_h, s.own_fmt)) {                     // [look-check]
        trans(&b[0], s.own[0], D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COPY_SOURCE);
        trans(&b[1], s.own[1], D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_COPY_SOURCE);
        l->ResourceBarrier(2, b);
        ck_copy(l, s.own[0], 0);
        ck_copy(l, s.own[1], 1);
        trans(&b[0], s.own[0], D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_PRESENT);
        trans(&b[1], s.own[1], D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_RENDER_TARGET);
        l->ResourceBarrier(2, b);
        s.ck.state = 1;
    } else {
        trans(&b[0], s.own[0], D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_PRESENT);
        l->ResourceBarrier(1, b);
    }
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
    D3D12_RESOURCE_STATES is = D3D12_RESOURCE_STATE_RENDER_TARGET;
    if (s.ck.state == 1 && !gt5_menu_is_open()) {   // [look-check] and what the window got (the F1 menu would stand in it)
        const D3D12_RESOURCE_DESC bb = back_buffer->GetDesc();
        if (bb.Format == s.own_fmt && bb.Width == s.own_w && bb.Height == s.own_h) {
            D3D12_RESOURCE_BARRIER r;
            trans(&r, back_buffer, is, D3D12_RESOURCE_STATE_COPY_SOURCE);
            l->ResourceBarrier(1, &r);
            is = D3D12_RESOURCE_STATE_COPY_SOURCE;
            ck_copy(l, back_buffer, 2);
            s.ck.window = true;
        } else s.ck.nowin = true;
    }
    trans(&b[0], back_buffer, is, D3D12_RESOURCE_STATE_PRESENT);
    trans(&b[1], pic, D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_PRESENT);
    l->ResourceBarrier(2, b);
    return true;
}

// [look-check]
void own_sent(ID3D12Fence* fence, UINT64 value)
{
    if (s.ck.state != 1) return;
    if (fence) fence->AddRef();
    if (s.ck.fence) s.ck.fence->Release();
    s.ck.fence = fence;
    s.ck.value = value;
    s.ck.state = fence ? 2 : 0;
}

void own_file() { if (s.ck.state == 1) s.ck.file = true; }

bool usable() { return s.dev && !s.failed; }

#undef s
}  // namespace gt5look
