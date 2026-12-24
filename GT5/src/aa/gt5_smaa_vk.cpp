/*
 * gt5_smaa_vk.cpp - SMAA 1x for the Vulkan renderer (LD_AA=smaa), Windows, Linux and the Steam Deck.
 *
 * What gt5_smaa.cpp is for Direct3D 12, with the same passes, preset and lookup textures (third_party/smaa, MIT,
 * unmodified): luma edges, blending weights, neighbourhood blending, over the 3D scene at its own size, all of its
 * samples, before the game's own copy of it, its exposure, bloom and HUD. Each frame alone: no jitter, no history, no
 * motion vectors.
 *
 * It is a back end behind the renderer's Vulkan upscaler interface (gt5_upscale_vk.h), built in rather than a plug-in:
 * gt5_smaa_get_vk() here, and a stand-in that answers NULL in the runtime library (libs/video/rsx_smaa_vk_none.c). The
 * shaders are SPIR-V made ahead of time (gt5_smaa_spirv.h, GT5/scripts/smaa_spirv.py): nothing is compiled in the game.
 * Every image stays in VK_IMAGE_LAYOUT_GENERAL, as the renderer's do.
 *
 * A picture costs, for each of its samples: one copy, 3 texture reads for the edges (7 where there is one), 1 for the
 * weights (some 10 to 60 where there is an edge) and 4 for the blending (5 there); 3 dispatches, 12 bytes of writes a
 * sample beside the copy. What it really takes on the card is measured and said in the log ("[smaa] a picture takes").
 */
#include <stdio.h>
#include <string.h>
#include <stdarg.h>

#include "gt5_upscale_vk.h"
#include "AreaTex.h"
#include "SearchTex.h"
#include "gt5_smaa_spirv.h"

namespace {

enum { P_EDGES = 0, P_WEIGHTS, P_BLEND, P_COUNT };
/* the one descriptor set, as smaa_vk.hlsl numbers it */
enum { B_COLOR = 0, B_EDGES, B_BLEND, B_AREA, B_SEARCH, B_LINEAR, B_POINT, B_EDGES_W, B_BLEND_W, B_OUT_W, B_COUNT };
const unsigned k_times = 8u;               /* pairs of timestamps in flight: more than the renderer has batches */

#define SMAA_DEV_FNS(X) \
    X(vkCreateImage) X(vkDestroyImage) X(vkGetImageMemoryRequirements) X(vkBindImageMemory) X(vkCreateImageView) \
    X(vkDestroyImageView) X(vkAllocateMemory) X(vkFreeMemory) X(vkMapMemory) X(vkUnmapMemory) X(vkCreateBuffer) \
    X(vkDestroyBuffer) X(vkGetBufferMemoryRequirements) X(vkBindBufferMemory) X(vkCreateSampler) X(vkDestroySampler) \
    X(vkCreateDescriptorSetLayout) X(vkDestroyDescriptorSetLayout) X(vkCreateDescriptorPool) X(vkDestroyDescriptorPool) \
    X(vkAllocateDescriptorSets) X(vkUpdateDescriptorSets) X(vkCreatePipelineLayout) X(vkDestroyPipelineLayout) \
    X(vkCreateShaderModule) X(vkDestroyShaderModule) X(vkCreateComputePipelines) X(vkDestroyPipeline) \
    X(vkCreateQueryPool) X(vkDestroyQueryPool) X(vkGetQueryPoolResults) X(vkCmdResetQueryPool) X(vkCmdWriteTimestamp) \
    X(vkCmdPipelineBarrier) X(vkCmdCopyImage) X(vkCmdCopyBufferToImage) X(vkCmdBindPipeline) X(vkCmdBindDescriptorSets) \
    X(vkCmdPushConstants) X(vkCmdDispatch)
#define X(n) PFN_##n n;
struct Fns { SMAA_DEV_FNS(X) };
#undef X

struct Image { VkImage img; VkDeviceMemory mem; VkImageView view; };
struct State {
    VkDevice dev;
    Fns f;
    VkPhysicalDeviceMemoryProperties mp;
    int pipes;                             /* 1 made, -1 could not be made (not tried again) */
    VkSampler smp[2];
    VkDescriptorSetLayout set_layout;
    VkPipelineLayout layout;
    VkDescriptorPool pool;
    VkDescriptorSet set;
    VkPipeline pipe[P_COUNT];
    Image area, search;
    VkBuffer up; VkDeviceMemory up_mem;    /* the lookup textures' bytes: kept until shutdown (the list may not have run) */
    Image copy, edges, blend;              /* w x h, R8G8B8A8_UNORM */
    unsigned w, h;
    VkImageView out_seen;                  /* the output whose view is in the set */
    /* what it takes on the card */
    VkQueryPool times; double tick_ms; unsigned long long tick_mask;
    unsigned n_time, n_said, n_ms; double sum_ms; bool have[k_times];
    char err[300];
};
State s;

void fail(const char* fmt, ...)
{
    va_list a;
    va_start(a, fmt);
    vsnprintf(s.err, sizeof s.err, fmt, a);
    va_end(a);
}

int memory_type(unsigned bits, VkMemoryPropertyFlags want)
{
    for (unsigned i = 0; i < s.mp.memoryTypeCount; i++)
        if (((bits >> i) & 1u) && (s.mp.memoryTypes[i].propertyFlags & want) == want) return (int)i;
    return -1;
}

void drop(Image& i)
{
    if (i.view) s.f.vkDestroyImageView(s.dev, i.view, nullptr);
    if (i.img) s.f.vkDestroyImage(s.dev, i.img, nullptr);
    if (i.mem) s.f.vkFreeMemory(s.dev, i.mem, nullptr);
    i = Image();
}

bool make(Image& i, unsigned w, unsigned h, VkFormat fmt, VkImageUsageFlags usage)
{
    VkImageCreateInfo ci = {};
    ci.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    ci.imageType = VK_IMAGE_TYPE_2D; ci.format = fmt;
    ci.extent.width = w; ci.extent.height = h; ci.extent.depth = 1;
    ci.mipLevels = ci.arrayLayers = 1; ci.samples = VK_SAMPLE_COUNT_1_BIT; ci.tiling = VK_IMAGE_TILING_OPTIMAL;
    ci.usage = usage; ci.sharingMode = VK_SHARING_MODE_EXCLUSIVE; ci.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    if (s.f.vkCreateImage(s.dev, &ci, nullptr, &i.img) != VK_SUCCESS) { i.img = VK_NULL_HANDLE; return false; }
    VkMemoryRequirements mr;
    s.f.vkGetImageMemoryRequirements(s.dev, i.img, &mr);
    int t = memory_type(mr.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    if (t < 0) t = memory_type(mr.memoryTypeBits, 0);
    VkMemoryAllocateInfo ai = {};
    ai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO; ai.allocationSize = mr.size; ai.memoryTypeIndex = (unsigned)(t < 0 ? 0 : t);
    if (t < 0 || s.f.vkAllocateMemory(s.dev, &ai, nullptr, &i.mem) != VK_SUCCESS) { i.mem = VK_NULL_HANDLE; drop(i); return false; }
    VkImageViewCreateInfo vi = {};
    vi.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO; vi.image = i.img; vi.viewType = VK_IMAGE_VIEW_TYPE_2D; vi.format = fmt;
    vi.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT; vi.subresourceRange.levelCount = vi.subresourceRange.layerCount = 1;
    if (s.f.vkBindImageMemory(s.dev, i.img, i.mem, 0) != VK_SUCCESS ||
        s.f.vkCreateImageView(s.dev, &vi, nullptr, &i.view) != VK_SUCCESS) { i.view = VK_NULL_HANDLE; drop(i); return false; }
    return true;
}

/* A new image's first layout. */
void first_layout(VkCommandBuffer cmd, VkImage img)
{
    VkImageMemoryBarrier b = {};
    b.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    b.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT | VK_ACCESS_SHADER_READ_BIT | VK_ACCESS_SHADER_WRITE_BIT;
    b.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED; b.newLayout = VK_IMAGE_LAYOUT_GENERAL;
    b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    b.image = img;
    b.subresourceRange.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT; b.subresourceRange.levelCount = b.subresourceRange.layerCount = 1;
    s.f.vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT,
                             VK_PIPELINE_STAGE_TRANSFER_BIT | VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 0, nullptr, 0, nullptr, 1, &b);
}

void after(VkCommandBuffer cmd, VkPipelineStageFlags stage, VkAccessFlags wrote)
{
    VkMemoryBarrier b = {};
    b.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER;
    b.srcAccessMask = wrote; b.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    s.f.vkCmdPipelineBarrier(cmd, stage, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, 0, 1, &b, 0, nullptr, 0, nullptr);
}

/* Samplers, set layout, the three pipelines and the set: once per run. */
bool make_pipelines()
{
    if (s.pipes > 0) return true;
    if (s.pipes < 0) { if (!s.err[0]) fail("SMAA's pipelines could not be made"); return false; }
    s.pipes = -1;
    for (int i = 0; i < 2; i++) {
        VkSamplerCreateInfo ci = {};
        ci.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
        ci.magFilter = ci.minFilter = i ? VK_FILTER_NEAREST : VK_FILTER_LINEAR;
        ci.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
        ci.addressModeU = ci.addressModeV = ci.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
        if (s.f.vkCreateSampler(s.dev, &ci, nullptr, &s.smp[i]) != VK_SUCCESS) { s.smp[i] = VK_NULL_HANDLE; fail("no samplers for SMAA"); return false; }
    }
    VkDescriptorSetLayoutBinding b[B_COUNT] = {};
    for (unsigned i = 0; i < B_COUNT; i++) {
        b[i].binding = i; b[i].descriptorCount = 1; b[i].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT;
        b[i].descriptorType = i <= B_SEARCH ? VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE : i <= B_POINT ? VK_DESCRIPTOR_TYPE_SAMPLER
                                                                                             : VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
    }
    b[B_LINEAR].pImmutableSamplers = &s.smp[0];
    b[B_POINT].pImmutableSamplers = &s.smp[1];
    VkDescriptorSetLayoutCreateInfo li = {};
    li.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO; li.bindingCount = B_COUNT; li.pBindings = b;
    VkPushConstantRange pc = { VK_SHADER_STAGE_COMPUTE_BIT, 0, 32 };
    VkPipelineLayoutCreateInfo pi = {};
    pi.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO; pi.setLayoutCount = 1; pi.pSetLayouts = &s.set_layout;
    pi.pushConstantRangeCount = 1; pi.pPushConstantRanges = &pc;
    VkDescriptorPoolSize ps[3] = { { VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 5 }, { VK_DESCRIPTOR_TYPE_SAMPLER, 2 }, { VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 3 } };
    VkDescriptorPoolCreateInfo di = {};
    di.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO; di.maxSets = 1; di.poolSizeCount = 3; di.pPoolSizes = ps;
    VkDescriptorSetAllocateInfo ai = {};
    ai.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO; ai.descriptorSetCount = 1; ai.pSetLayouts = &s.set_layout;
    if (s.f.vkCreateDescriptorSetLayout(s.dev, &li, nullptr, &s.set_layout) != VK_SUCCESS ||
        s.f.vkCreatePipelineLayout(s.dev, &pi, nullptr, &s.layout) != VK_SUCCESS ||
        s.f.vkCreateDescriptorPool(s.dev, &di, nullptr, &s.pool) != VK_SUCCESS) { fail("no pipeline layout for SMAA"); return false; }
    ai.descriptorPool = s.pool;
    if (s.f.vkAllocateDescriptorSets(s.dev, &ai, &s.set) != VK_SUCCESS) { fail("no descriptor set for SMAA"); return false; }
    static const struct { const unsigned* words; size_t bytes; const char* entry; } code[P_COUNT] = {
        { k_smaa_edges_spv, sizeof k_smaa_edges_spv, "smaa_edges_cs" },
        { k_smaa_weights_spv, sizeof k_smaa_weights_spv, "smaa_weights_cs" },
        { k_smaa_blend_spv, sizeof k_smaa_blend_spv, "smaa_blend_cs" } };
    for (int i = 0; i < P_COUNT; i++) {
        VkShaderModuleCreateInfo mi = {};
        mi.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO; mi.codeSize = code[i].bytes; mi.pCode = code[i].words;
        VkShaderModule m = VK_NULL_HANDLE;
        if (s.f.vkCreateShaderModule(s.dev, &mi, nullptr, &m) != VK_SUCCESS) { fail("SMAA's %s is not taken by the driver", code[i].entry); return false; }
        VkComputePipelineCreateInfo ci = {};
        ci.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
        ci.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        ci.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT; ci.stage.module = m; ci.stage.pName = code[i].entry;
        ci.layout = s.layout; ci.basePipelineIndex = -1;
        const VkResult r = s.f.vkCreateComputePipelines(s.dev, VK_NULL_HANDLE, 1, &ci, nullptr, &s.pipe[i]);
        s.f.vkDestroyShaderModule(s.dev, m, nullptr);
        if (r != VK_SUCCESS) { s.pipe[i] = VK_NULL_HANDLE; fail("SMAA's %s pipeline could not be made (%d)", code[i].entry, (int)r); return false; }
    }
    s.pipes = 1;
    return true;
}

/* The two lookup textures, uploaded once: the copies are recorded into the command buffer create() was given. */
bool make_luts(VkCommandBuffer cmd)
{
    const VkImageUsageFlags use = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    const size_t an = (size_t)AREATEX_PITCH * AREATEX_HEIGHT, sn = (size_t)SEARCHTEX_PITCH * SEARCHTEX_HEIGHT, at = (an + 255u) & ~(size_t)255u;
    VkBufferCreateInfo bi = {};
    bi.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO; bi.size = at + sn; bi.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
    VkMemoryRequirements mr;
    void* map = nullptr;
    bool ok = make(s.area, AREATEX_WIDTH, AREATEX_HEIGHT, VK_FORMAT_R8G8_UNORM, use) &&
              make(s.search, SEARCHTEX_WIDTH, SEARCHTEX_HEIGHT, VK_FORMAT_R8_UNORM, use) &&
              s.f.vkCreateBuffer(s.dev, &bi, nullptr, &s.up) == VK_SUCCESS;
    if (ok) {
        s.f.vkGetBufferMemoryRequirements(s.dev, s.up, &mr);
        const int t = memory_type(mr.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        VkMemoryAllocateInfo ai = {};
        ai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO; ai.allocationSize = mr.size; ai.memoryTypeIndex = (unsigned)(t < 0 ? 0 : t);
        ok = t >= 0 && s.f.vkAllocateMemory(s.dev, &ai, nullptr, &s.up_mem) == VK_SUCCESS &&
             s.f.vkBindBufferMemory(s.dev, s.up, s.up_mem, 0) == VK_SUCCESS &&
             s.f.vkMapMemory(s.dev, s.up_mem, 0, VK_WHOLE_SIZE, 0, &map) == VK_SUCCESS && map;
    }
    if (!ok) {
        drop(s.area); drop(s.search);
        if (s.up) s.f.vkDestroyBuffer(s.dev, s.up, nullptr);
        if (s.up_mem) s.f.vkFreeMemory(s.dev, s.up_mem, nullptr);
        s.up = VK_NULL_HANDLE; s.up_mem = VK_NULL_HANDLE;
        fail("no lookup textures for SMAA");
        return false;
    }
    memcpy(map, areaTexBytes, an);
    memcpy((unsigned char*)map + at, searchTexBytes, sn);
    s.f.vkUnmapMemory(s.dev, s.up_mem);
    first_layout(cmd, s.area.img);
    first_layout(cmd, s.search.img);
    VkBufferImageCopy r = {};
    r.imageSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT; r.imageSubresource.layerCount = 1;
    r.imageExtent.width = AREATEX_WIDTH; r.imageExtent.height = AREATEX_HEIGHT; r.imageExtent.depth = 1;
    s.f.vkCmdCopyBufferToImage(cmd, s.up, s.area.img, VK_IMAGE_LAYOUT_GENERAL, 1, &r);
    r.bufferOffset = at;
    r.imageExtent.width = SEARCHTEX_WIDTH; r.imageExtent.height = SEARCHTEX_HEIGHT;
    s.f.vkCmdCopyBufferToImage(cmd, s.up, s.search.img, VK_IMAGE_LAYOUT_GENERAL, 1, &r);
    after(cmd, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT);
    return true;
}

void drop_sized()
{
    drop(s.copy); drop(s.edges); drop(s.blend);
    s.w = s.h = 0;
    s.out_seen = VK_NULL_HANDLE;
}

/* The set names what is there now. Only while no command buffer that used it runs: after create (the renderer has
 * waited before it), at the first evaluate. */
void write_set(VkImageView out)
{
    const VkImageView v[B_COUNT] = { s.copy.view, s.edges.view, s.blend.view, s.area.view, s.search.view, VK_NULL_HANDLE, VK_NULL_HANDLE,
                                     s.edges.view, s.blend.view, out };
    VkDescriptorImageInfo ii[B_COUNT] = {};
    VkWriteDescriptorSet w[B_COUNT] = {};
    unsigned n = 0;
    for (unsigned i = 0; i < B_COUNT; i++) {
        if (i == B_LINEAR || i == B_POINT) continue;
        ii[i].imageView = v[i]; ii[i].imageLayout = VK_IMAGE_LAYOUT_GENERAL;
        w[n].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET; w[n].dstSet = s.set; w[n].dstBinding = i; w[n].descriptorCount = 1;
        w[n].descriptorType = i <= B_SEARCH ? VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE : VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
        w[n++].pImageInfo = &ii[i];
    }
    s.f.vkUpdateDescriptorSets(s.dev, n, w, 0, nullptr);
    s.out_seen = out;
}

/* A pair of timestamps round the passes, read when its turn comes again: by then its picture is long done, or it is
 * left out. Said once a minute or so. */
bool time_begin(VkCommandBuffer cmd)
{
    if (!s.times) return false;
    const unsigned k = s.n_time % k_times;
    unsigned long long t[2];
    if (s.have[k] && s.f.vkGetQueryPoolResults(s.dev, s.times, 2u * k, 2, sizeof t, t, sizeof t[0], VK_QUERY_RESULT_64_BIT) == VK_SUCCESS) {
        const double ms = (double)((t[1] - t[0]) & s.tick_mask) * s.tick_ms;
        if (ms < 100.0) { s.sum_ms += ms; s.n_ms++; }
        if (s.n_ms >= (s.n_said ? 3600u : 300u)) {
            fprintf(stderr, "[smaa] a picture takes the graphics card %.2f ms (%ux%u)\n", s.sum_ms / s.n_ms, s.w, s.h);
            s.n_said++; s.n_ms = 0; s.sum_ms = 0.0;
        }
    }
    s.f.vkCmdResetQueryPool(cmd, s.times, 2u * k, 2);
    s.f.vkCmdWriteTimestamp(cmd, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, s.times, 2u * k);
    s.have[k] = true;
    return true;
}

/* ---- gt5_upscale_vk_api ------------------------------------------------------------------------- */

int none_instance(unsigned* count, const char* const** names) { *count = 0; *names = nullptr; return 1; }
int none_device(VkInstance, VkPhysicalDevice, PFN_vkGetInstanceProcAddr, unsigned* count, const char* const** names)
{ *count = 0; *names = nullptr; return 1; }

int smaa_init(const gt5_vk_device* d, const wchar_t*, gt5_upscale_caps* caps)
{
    memset(caps, 0, sizeof *caps);
    snprintf(caps->name, sizeof caps->name, "%s", "SMAA");
    memset(&s, 0, sizeof s);
    if (!d || !d->device) { snprintf(caps->message, sizeof caps->message, "%s", "no Vulkan device"); return 0; }
    s.dev = d->device;
    bool all = true;
#define X(n) s.f.n = (PFN_##n)d->get_device_proc_addr(d->device, #n); all = all && s.f.n;
    SMAA_DEV_FNS(X)
#undef X
    const PFN_vkGetPhysicalDeviceMemoryProperties gm =
        (PFN_vkGetPhysicalDeviceMemoryProperties)d->get_instance_proc_addr(d->instance, "vkGetPhysicalDeviceMemoryProperties");
    const PFN_vkGetPhysicalDeviceProperties gp =
        (PFN_vkGetPhysicalDeviceProperties)d->get_instance_proc_addr(d->instance, "vkGetPhysicalDeviceProperties");
    const PFN_vkGetPhysicalDeviceQueueFamilyProperties gq =
        (PFN_vkGetPhysicalDeviceQueueFamilyProperties)d->get_instance_proc_addr(d->instance, "vkGetPhysicalDeviceQueueFamilyProperties");
    if (!all || !gm || !gp || !gq) { snprintf(caps->message, sizeof caps->message, "%s", "the driver is missing a function"); return 1; }
    gm(d->physical_device, &s.mp);
    VkQueueFamilyProperties q[16];
    unsigned n = 16u;
    gq(d->physical_device, &n, q);
    if (d->queue_family >= n || !(q[d->queue_family].queueFlags & VK_QUEUE_COMPUTE_BIT)) {
        snprintf(caps->message, sizeof caps->message, "%s", "the card's drawing queue can't compute");
        return 1;
    }
    VkPhysicalDeviceProperties p;
    gp(d->physical_device, &p);
    const unsigned bits = q[d->queue_family].timestampValidBits;
    if (bits && p.limits.timestampPeriod > 0.0f) {
        VkQueryPoolCreateInfo ci = {};
        ci.sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO; ci.queryType = VK_QUERY_TYPE_TIMESTAMP; ci.queryCount = 2u * k_times;
        if (s.f.vkCreateQueryPool(s.dev, &ci, nullptr, &s.times) != VK_SUCCESS) s.times = VK_NULL_HANDLE;
        s.tick_ms = (double)p.limits.timestampPeriod * 1e-6;
        s.tick_mask = bits >= 64u ? ~0ull : (1ull << bits) - 1ull;
    }
    caps->available = 1;
    return 1;
}

int smaa_optimal(unsigned out_w, unsigned out_h, gt5_upscale_mode, unsigned* render_w, unsigned* render_h)
{
    *render_w = out_w;
    *render_h = out_h;
    return 1;
}

int smaa_create(VkCommandBuffer cmd, unsigned render_w, unsigned render_h, unsigned out_w, unsigned out_h, gt5_upscale_mode, unsigned, int)
{
    s.err[0] = 0;
    if (!s.dev || !cmd) { fail("%s", "SMAA was not started"); return 0; }
    if (render_w != out_w || render_h != out_h) {
        fail("SMAA keeps the picture's size (asked for %ux%u to %ux%u)", render_w, render_h, out_w, out_h);
        return 0;
    }
    if (render_w < 16u || render_h < 16u || render_w > 16384u || render_h > 16384u) {
        fail("SMAA cannot work on a %ux%u picture", render_w, render_h);
        return 0;
    }
    if (!make_pipelines()) return 0;
    if (!s.area.img && !make_luts(cmd)) return 0;
    if (!s.copy.img || s.w != render_w || s.h != render_h) {
        drop_sized();
        const VkImageUsageFlags work = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_STORAGE_BIT;
        if (!make(s.copy, render_w, render_h, VK_FORMAT_R8G8B8A8_UNORM, VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT) ||
            !make(s.edges, render_w, render_h, VK_FORMAT_R8G8B8A8_UNORM, work) ||
            !make(s.blend, render_w, render_h, VK_FORMAT_R8G8B8A8_UNORM, work)) {
            drop_sized();
            fail("no textures of %ux%u for SMAA could be made", render_w, render_h);
            return 0;
        }
        s.w = render_w; s.h = render_h;
        first_layout(cmd, s.copy.img); first_layout(cmd, s.edges.img); first_layout(cmd, s.blend.img);
        fprintf(stderr, "[smaa] made for %ux%u\n", render_w, render_h);
    }
    s.out_seen = VK_NULL_HANDLE;   /* the output's view is written by the next evaluate */
    s.n_ms = 0; s.sum_ms = 0.0;
    memset(s.have, 0, sizeof s.have);
    return 1;
}

int smaa_evaluate(const gt5_upscale_vk_frame* f)
{
    if (!f || !f->cmd || !f->color.image || !f->output.view) { fail("%s", "SMAA was given nothing to work on"); return 0; }
    if (!s.copy.img || f->render_w != s.w || f->render_h != s.h) {
        fail("SMAA is made for %ux%u, the frame is %ux%u", s.w, s.h, f->render_w, f->render_h);
        return 0;
    }
    if (f->color.format != VK_FORMAT_R8G8B8A8_UNORM || f->color.w < s.w || f->color.h < s.h) {
        fail("the scene is not an 8-bit picture of at least %ux%u", s.w, s.h);
        return 0;
    }
    if (f->output.w < s.w || f->output.h < s.h || !(f->output.usage & VK_IMAGE_USAGE_STORAGE_BIT)) {
        fail("the output is smaller than %ux%u, or can't be written", s.w, s.h);
        return 0;
    }
    if (f->output.view != s.out_seen) {
        if (s.out_seen) { fail("%s", "SMAA's output changed without it being made again"); return 0; }
        write_set(f->output.view);
    }
    const VkCommandBuffer c = f->cmd;
    const bool timed = time_begin(c);
    /* the frame's part of the scene, into a texture of exactly its size (every pass reads textures of one size) */
    VkImageCopy r = {};
    r.srcSubresource.aspectMask = r.dstSubresource.aspectMask = VK_IMAGE_ASPECT_COLOR_BIT;
    r.srcSubresource.layerCount = r.dstSubresource.layerCount = 1;
    r.extent.width = s.w; r.extent.height = s.h; r.extent.depth = 1;
    s.f.vkCmdCopyImage(c, f->color.image, VK_IMAGE_LAYOUT_GENERAL, s.copy.img, VK_IMAGE_LAYOUT_GENERAL, 1, &r);
    after(c, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_ACCESS_TRANSFER_WRITE_BIT);

    struct { float metrics[4]; unsigned size[2], pad[2]; } k = { { 1.0f / (float)s.w, 1.0f / (float)s.h, (float)s.w, (float)s.h }, { s.w, s.h }, { 0, 0 } };
    s.f.vkCmdBindDescriptorSets(c, VK_PIPELINE_BIND_POINT_COMPUTE, s.layout, 0, 1, &s.set, 0, nullptr);
    s.f.vkCmdPushConstants(c, s.layout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof k, &k);
    const unsigned gx = (s.w + 7u) / 8u, gy = (s.h + 7u) / 8u;
    for (int i = 0; i < P_COUNT; i++) {
        s.f.vkCmdBindPipeline(c, VK_PIPELINE_BIND_POINT_COMPUTE, s.pipe[i]);
        s.f.vkCmdDispatch(c, gx, gy, 1);
        if (i != P_BLEND) after(c, VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT, VK_ACCESS_SHADER_WRITE_BIT);
    }
    if (timed) s.f.vkCmdWriteTimestamp(c, VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT, s.times, 2u * (s.n_time++ % k_times) + 1u);
    return 1;
}

void smaa_destroy(void)
{
    if (s.dev) drop_sized();
}

void smaa_shutdown(void)
{
    if (!s.dev) return;
    drop_sized();
    drop(s.area); drop(s.search);
    if (s.up) s.f.vkDestroyBuffer(s.dev, s.up, nullptr);
    if (s.up_mem) s.f.vkFreeMemory(s.dev, s.up_mem, nullptr);
    for (int i = 0; i < P_COUNT; i++) if (s.pipe[i]) s.f.vkDestroyPipeline(s.dev, s.pipe[i], nullptr);
    if (s.pool) s.f.vkDestroyDescriptorPool(s.dev, s.pool, nullptr);
    if (s.layout) s.f.vkDestroyPipelineLayout(s.dev, s.layout, nullptr);
    if (s.set_layout) s.f.vkDestroyDescriptorSetLayout(s.dev, s.set_layout, nullptr);
    for (int i = 0; i < 2; i++) if (s.smp[i]) s.f.vkDestroySampler(s.dev, s.smp[i], nullptr);
    if (s.times) s.f.vkDestroyQueryPool(s.dev, s.times, nullptr);
    memset(&s, 0, sizeof s);
}

const char* smaa_last_error(void) { return s.err; }

const gt5_upscale_vk_api k_api = {
    GT5_UPSCALE_VK_API_VERSION, none_instance, none_device,
    smaa_init, smaa_optimal, smaa_create, smaa_evaluate, smaa_destroy, smaa_shutdown, smaa_last_error,
    nullptr, nullptr, nullptr, nullptr, nullptr,   /* no frame generator */
};

} // namespace

/* The built-in back end (rsx_vulkan_backend.c). The runtime library's stand-in (rsx_smaa_vk_none.c) returns NULL. */
extern "C" const gt5_upscale_vk_api* gt5_smaa_get_vk(void) { return &k_api; }
