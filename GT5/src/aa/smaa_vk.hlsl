/*
 * smaa_vk.hlsl - SMAA's three passes for the Vulkan renderer (gt5_smaa_vk.cpp): third_party/smaa/SMAA.hlsl, unmodified,
 * with the same porting macros, preset and passes as the Direct3D 12 ones (gt5_smaa.cpp's k_head and k_tail).
 *
 * Compiled ahead of time into gt5_smaa_spirv.h by GT5/scripts/smaa_spirv.py, so neither a build nor the game needs a
 * shader compiler for it. Change this file, then run that script. SPIR-V 1.0: any Vulkan driver takes it. The written
 * images are all rgba8, the one 8-bit format every driver must let a compute shader write.
 *
 * A compute shader has no discard: SMAA's edge detection writes "no edge" instead (its return type is float2 in all
 * three places it stands).
 */
#define discard return float2(0.0, 0.0)
#define SMAA_CUSTOM_SL 1
#define SMAA_PRESET_HIGH 1

[[vk::binding(0)]] Texture2D smaa_color;
[[vk::binding(1)]] Texture2D smaa_edges;
[[vk::binding(2)]] Texture2D smaa_blend;
[[vk::binding(3)]] Texture2D smaa_area;
[[vk::binding(4)]] Texture2D smaa_search;
[[vk::binding(5)]] SamplerState LinearSampler;
[[vk::binding(6)]] SamplerState PointSampler;
[[vk::binding(7), vk::image_format("rgba8")]] RWTexture2D<float4> smaa_edges_w;
[[vk::binding(8), vk::image_format("rgba8")]] RWTexture2D<float4> smaa_blend_w;
[[vk::binding(9), vk::image_format("rgba8")]] RWTexture2D<float4> smaa_out_w;
struct smaa_consts { float4 metrics; uint2 size; uint2 pad; };
[[vk::push_constant]] smaa_consts g_smaa;

#define SMAA_RT_METRICS g_smaa.metrics
#define SMAATexture2D(tex) Texture2D tex
#define SMAATexturePass2D(tex) tex
#ifdef SMAA_OWN_FILTER   /* a test's (smaa_spirv.py --own-filter): bilinear by hand, for a software driver whose filter is coarse */
float4 smaa_linear(Texture2D t, float2 uv, int2 o)
{
    uint w, h;
    t.GetDimensions(w, h);
    const float2 p = round((uv * float2(w, h) - 0.5) * 256.0) / 256.0, f = frac(p);
    const int2 a = int2(floor(p)) + o, m = int2(w, h) - 1;
    const float4 c00 = t.Load(int3(clamp(a, 0, m), 0)), c10 = t.Load(int3(clamp(a + int2(1, 0), 0, m), 0));
    const float4 c01 = t.Load(int3(clamp(a + int2(0, 1), 0, m), 0)), c11 = t.Load(int3(clamp(a + int2(1, 1), 0, m), 0));
    return lerp(lerp(c00, c10, f.x), lerp(c01, c11, f.x), f.y);
}
#define SMAASampleLevelZero(tex, coord) smaa_linear(tex, coord, int2(0, 0))
#define SMAASampleLevelZeroPoint(tex, coord) tex.SampleLevel(PointSampler, coord, 0)
#define SMAASampleLevelZeroOffset(tex, coord, offset) smaa_linear(tex, coord, offset)
#define SMAASample(tex, coord) smaa_linear(tex, coord, int2(0, 0))
#define SMAASamplePoint(tex, coord) tex.SampleLevel(PointSampler, coord, 0)
#define SMAASampleOffset(tex, coord, offset) smaa_linear(tex, coord, offset)
#else
#define SMAASampleLevelZero(tex, coord) tex.SampleLevel(LinearSampler, coord, 0)
#define SMAASampleLevelZeroPoint(tex, coord) tex.SampleLevel(PointSampler, coord, 0)
#define SMAASampleLevelZeroOffset(tex, coord, offset) tex.SampleLevel(LinearSampler, coord, 0, offset)
#define SMAASample(tex, coord) tex.SampleLevel(LinearSampler, coord, 0)
#define SMAASamplePoint(tex, coord) tex.SampleLevel(PointSampler, coord, 0)
#define SMAASampleOffset(tex, coord, offset) tex.SampleLevel(LinearSampler, coord, 0, offset)
#endif
#define SMAA_FLATTEN [flatten]
#define SMAA_BRANCH [branch]
#include "SMAA.hlsl"

float2 smaa_uv(uint2 p) { return (float2(p) + 0.5) * SMAA_RT_METRICS.xy; }

[numthreads(8, 8, 1)]
void smaa_edges_cs(uint3 id : SV_DispatchThreadID)
{
    if (any(id.xy >= g_smaa.size)) return;
    float2 uv = smaa_uv(id.xy);
    float4 offset[3];
    SMAAEdgeDetectionVS(uv, offset);
    smaa_edges_w[id.xy] = float4(SMAALumaEdgeDetectionPS(uv, offset, smaa_color), 0.0, 0.0);
}

[numthreads(8, 8, 1)]
void smaa_weights_cs(uint3 id : SV_DispatchThreadID)
{
    if (any(id.xy >= g_smaa.size)) return;
    float2 uv = smaa_uv(id.xy), pix;
    float4 offset[3];
    SMAABlendingWeightCalculationVS(uv, pix, offset);
    smaa_blend_w[id.xy] = SMAABlendingWeightCalculationPS(uv, pix, offset, smaa_edges, smaa_area, smaa_search, float4(0.0, 0.0, 0.0, 0.0));
}

[numthreads(8, 8, 1)]
void smaa_blend_cs(uint3 id : SV_DispatchThreadID)
{
    if (any(id.xy >= g_smaa.size)) return;
    float2 uv = smaa_uv(id.xy);
    float4 offset;
    SMAANeighborhoodBlendingVS(uv, offset);
    smaa_out_w[id.xy] = SMAANeighborhoodBlendingPS(uv, offset, smaa_color, smaa_blend);
}
