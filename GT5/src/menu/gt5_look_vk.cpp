// gt5_look_vk.cpp - [look] the colour look's pass with Vulkan (see gt5_look_vk.h).
//
// The finished picture is copied out of the swap chain's image and drawn back into it through the look's shader, before the
// screenshot, the recording and the menu. One copy and one triangle, only while a look is chosen: nothing is made before that.
#include "gt5_look_vk.h"
#include "gt5_look_spirv.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace gt5lookvk {
namespace {

#define LOOK_FNS(X) \
    X(vkGetPhysicalDeviceMemoryProperties) X(vkCreateImage) X(vkDestroyImage) X(vkGetImageMemoryRequirements) X(vkBindImageMemory) \
    X(vkCreateImageView) X(vkDestroyImageView) X(vkAllocateMemory) X(vkFreeMemory) X(vkMapMemory) X(vkCreateBuffer) X(vkDestroyBuffer) \
    X(vkGetBufferMemoryRequirements) X(vkBindBufferMemory) X(vkCreateSampler) X(vkDestroySampler) X(vkCreateDescriptorSetLayout) \
    X(vkDestroyDescriptorSetLayout) X(vkCreateDescriptorPool) X(vkDestroyDescriptorPool) X(vkAllocateDescriptorSets) X(vkUpdateDescriptorSets) \
    X(vkCreatePipelineLayout) X(vkDestroyPipelineLayout) X(vkCreateShaderModule) X(vkDestroyShaderModule) X(vkCreateRenderPass) \
    X(vkDestroyRenderPass) X(vkCreateGraphicsPipelines) X(vkDestroyPipeline) X(vkCreateFramebuffer) X(vkDestroyFramebuffer) \
    X(vkCmdPipelineBarrier) X(vkCmdCopyImage) X(vkCmdCopyBufferToImage) X(vkCmdBeginRenderPass) X(vkCmdEndRenderPass) \
    X(vkCmdBindPipeline) X(vkCmdBindDescriptorSets) X(vkCmdSetViewport) X(vkCmdSetScissor) X(vkCmdPushConstants) X(vkCmdDraw)
#define X(n) PFN_##n n;
struct Fns { LOOK_FNS(X) };
#undef X

struct Img { VkImage img = VK_NULL_HANDLE; VkDeviceMemory mem = VK_NULL_HANDLE; VkImageView view = VK_NULL_HANDLE; };
struct Buf { VkBuffer buf = VK_NULL_HANDLE; VkDeviceMemory mem = VK_NULL_HANDLE; };
const unsigned IMAGES = 16, SETS = 3;
const unsigned QUIET = 16;                     // pictures after which no command buffer can still name something

struct State {
    Fns f = {};
    VkPhysicalDevice phys = VK_NULL_HANDLE;
    VkDevice dev = VK_NULL_HANDLE;
    bool failed = false;
    // the window
    VkFormat fmt = VK_FORMAT_UNDEFINED;
    uint32_t w = 0, h = 0, n = 0;
    VkImage img[IMAGES] = {};
    VkImageView view[IMAGES] = {};
    VkFramebuffer fb[IMAGES] = {};
    bool can = false;
    // made with the first look
    VkSampler smp = VK_NULL_HANDLE;
    VkDescriptorSetLayout dsl = VK_NULL_HANDLE;
    VkPipelineLayout layout = VK_NULL_HANDLE;
    VkDescriptorPool pool = VK_NULL_HANDLE;
    VkDescriptorSet set[SETS] = {};
    unsigned set_used[SETS] = {}, cur = 0;     // the frame a set was last drawn with, 0 = free
    bool set_stale = true;                     // the pictures it names are others now
    VkRenderPass rp = VK_NULL_HANDLE;
    VkPipeline pipe = VK_NULL_HANDLE;
    Img copy;
    // [looks2] the colour table: always one, two a side when none is chosen (the shader doesn't read it then)
    Img lut, lut_old;
    Buf up, up_old;
    unsigned lut_n = 0, lut_gen = 0, lut_at = 0;
    bool lut_there = false;
    unsigned frame = 0;
};
State s;

bool fail(const char* what)
{
    if (!s.failed) fprintf(stderr, "[look] the colour look is off in this run: %s could not be made\n", what);
    s.failed = true;
    return false;
}

bool memory(const VkMemoryRequirements& mr, VkMemoryPropertyFlags want, VkDeviceMemory* mem)
{
    VkPhysicalDeviceMemoryProperties mp;
    s.f.vkGetPhysicalDeviceMemoryProperties(s.phys, &mp);
    uint32_t t = 0;
    while (t < mp.memoryTypeCount && !((mr.memoryTypeBits >> t & 1u) && (mp.memoryTypes[t].propertyFlags & want) == want)) t++;
    VkMemoryAllocateInfo ai = {}; ai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO; ai.allocationSize = mr.size; ai.memoryTypeIndex = t;
    return t < mp.memoryTypeCount && s.f.vkAllocateMemory(s.dev, &ai, nullptr, mem) == VK_SUCCESS;
}

void drop(Img* i)
{
    if (i->view) s.f.vkDestroyImageView(s.dev, i->view, nullptr);
    if (i->img) s.f.vkDestroyImage(s.dev, i->img, nullptr);
    if (i->mem) s.f.vkFreeMemory(s.dev, i->mem, nullptr);
    *i = Img();
}
void drop(Buf* b)
{
    if (b->buf) s.f.vkDestroyBuffer(s.dev, b->buf, nullptr);
    if (b->mem) s.f.vkFreeMemory(s.dev, b->mem, nullptr);
    *b = Buf();
}

VkImageView make_view(VkImage img, VkImageViewType type, VkFormat fmt)
{
    VkImageViewCreateInfo vi = {}; vi.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    vi.image = img; vi.viewType = type; vi.format = fmt; vi.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };
    VkImageView v = VK_NULL_HANDLE;
    return s.f.vkCreateImageView(s.dev, &vi, nullptr, &v) == VK_SUCCESS ? v : VK_NULL_HANDLE;
}

bool make_image(Img* i, VkImageType type, VkFormat fmt, uint32_t w, uint32_t h, uint32_t d)
{
    VkImageCreateInfo ii = {}; ii.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    ii.imageType = type; ii.format = fmt; ii.extent = { w, h, d }; ii.mipLevels = ii.arrayLayers = 1;
    ii.samples = VK_SAMPLE_COUNT_1_BIT; ii.tiling = VK_IMAGE_TILING_OPTIMAL; ii.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    VkMemoryRequirements mr;
    bool ok = s.f.vkCreateImage(s.dev, &ii, nullptr, &i->img) == VK_SUCCESS;
    if (ok) { s.f.vkGetImageMemoryRequirements(s.dev, i->img, &mr); ok = memory(mr, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &i->mem); }
    ok = ok && s.f.vkBindImageMemory(s.dev, i->img, i->mem, 0) == VK_SUCCESS;
    if (ok) { i->view = make_view(i->img, type == VK_IMAGE_TYPE_3D ? VK_IMAGE_VIEW_TYPE_3D : VK_IMAGE_VIEW_TYPE_2D, fmt); ok = i->view != VK_NULL_HANDLE; }
    if (!ok) drop(i);
    return ok;
}

void barrier(VkCommandBuffer cb, VkImage img, VkImageLayout a, VkImageLayout b, VkPipelineStageFlags from, VkAccessFlags wrote, VkPipelineStageFlags to,
             VkAccessFlags next)
{
    VkImageMemoryBarrier m = {}; m.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    m.srcAccessMask = wrote; m.dstAccessMask = next; m.oldLayout = a; m.newLayout = b;
    m.srcQueueFamilyIndex = m.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    m.image = img; m.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };
    s.f.vkCmdPipelineBarrier(cb, from, to, 0, 0, nullptr, 0, nullptr, 1, &m);
}

VkShaderModule module(const unsigned* code, size_t size)
{
    VkShaderModuleCreateInfo mi = {}; mi.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO; mi.codeSize = size; mi.pCode = code;
    VkShaderModule m = VK_NULL_HANDLE;
    return s.f.vkCreateShaderModule(s.dev, &mi, nullptr, &m) == VK_SUCCESS ? m : VK_NULL_HANDLE;
}

struct Consts { gt5look::Params p; float frame, lut_n, pad[2]; };
static_assert(sizeof(Consts) == 64, "the shader's four float4");

// What doesn't depend on the window: once.
bool common()
{
    if (s.layout) return true;
    VkSamplerCreateInfo si = {}; si.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
    si.magFilter = si.minFilter = VK_FILTER_LINEAR; si.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    si.addressModeU = si.addressModeV = si.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    if (s.f.vkCreateSampler(s.dev, &si, nullptr, &s.smp) != VK_SUCCESS) return fail("its sampler");
    VkDescriptorSetLayoutBinding b[3] = {};
    for (uint32_t i = 0; i < 3; i++) {
        b[i].binding = i; b[i].descriptorCount = 1; b[i].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
        b[i].descriptorType = i < 2 ? VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE : VK_DESCRIPTOR_TYPE_SAMPLER;
    }
    VkDescriptorSetLayoutCreateInfo di = {}; di.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO; di.bindingCount = 3; di.pBindings = b;
    if (s.f.vkCreateDescriptorSetLayout(s.dev, &di, nullptr, &s.dsl) != VK_SUCCESS) return fail("its descriptor layout");
    const VkDescriptorPoolSize ps[2] = { { VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 2 * SETS }, { VK_DESCRIPTOR_TYPE_SAMPLER, SETS } };
    VkDescriptorPoolCreateInfo pi = {}; pi.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO; pi.maxSets = SETS; pi.poolSizeCount = 2; pi.pPoolSizes = ps;
    if (s.f.vkCreateDescriptorPool(s.dev, &pi, nullptr, &s.pool) != VK_SUCCESS) return fail("its descriptor pool");
    VkDescriptorSetLayout same[SETS];
    for (auto& l : same) l = s.dsl;
    VkDescriptorSetAllocateInfo ai = {}; ai.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO; ai.descriptorPool = s.pool; ai.descriptorSetCount = SETS; ai.pSetLayouts = same;
    if (s.f.vkAllocateDescriptorSets(s.dev, &ai, s.set) != VK_SUCCESS) return fail("its descriptor sets");
    const VkPushConstantRange pr = { VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(Consts) };
    VkPipelineLayoutCreateInfo li = {}; li.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO; li.setLayoutCount = 1; li.pSetLayouts = &s.dsl;
    li.pushConstantRangeCount = 1; li.pPushConstantRanges = &pr;
    return s.f.vkCreatePipelineLayout(s.dev, &li, nullptr, &s.layout) == VK_SUCCESS || fail("its pipeline layout");
}

// The pass and its pipeline for the window's format.
bool pipeline()
{
    if (s.pipe) return true;
    VkAttachmentDescription a = {}; a.format = s.fmt; a.samples = VK_SAMPLE_COUNT_1_BIT; a.loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE; a.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    a.stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE; a.stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    a.initialLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL; a.finalLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    const VkAttachmentReference ar = { 0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL };
    VkSubpassDescription sp = {}; sp.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS; sp.colorAttachmentCount = 1; sp.pColorAttachments = &ar;
    // in: the copy has read it. Out: what comes next waits for a transfer's write (gt5_menu_vk.h), so the write is handed to transfers.
    const VkSubpassDependency dep[2] = {
        { VK_SUBPASS_EXTERNAL, 0, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_ACCESS_TRANSFER_READ_BIT, VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, 0 },
        { 0, VK_SUBPASS_EXTERNAL, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT | VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
          VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, VK_ACCESS_TRANSFER_READ_BIT | VK_ACCESS_TRANSFER_WRITE_BIT | VK_ACCESS_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT, 0 } };
    VkRenderPassCreateInfo ri = {}; ri.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO; ri.attachmentCount = 1; ri.pAttachments = &a; ri.subpassCount = 1; ri.pSubpasses = &sp;
    ri.dependencyCount = 2; ri.pDependencies = dep;
    if (s.f.vkCreateRenderPass(s.dev, &ri, nullptr, &s.rp) != VK_SUCCESS) return fail("its pass");
    const VkShaderModule vs = module(k_look_vs_spv, sizeof k_look_vs_spv), fs = module(k_look_ps_spv, sizeof k_look_ps_spv);
    VkPipelineShaderStageCreateInfo st[2] = {};
    for (int i = 0; i < 2; i++) { st[i].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO; st[i].pName = "main"; }
    st[0].stage = VK_SHADER_STAGE_VERTEX_BIT; st[0].module = vs; st[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT; st[1].module = fs;
    VkPipelineVertexInputStateCreateInfo vi = {}; vi.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    VkPipelineInputAssemblyStateCreateInfo ia = {}; ia.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO; ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo vp = {}; vp.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO; vp.viewportCount = vp.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo rs = {}; rs.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO; rs.polygonMode = VK_POLYGON_MODE_FILL; rs.lineWidth = 1.0f;
    VkPipelineMultisampleStateCreateInfo ms = {}; ms.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO; ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineColorBlendAttachmentState ca = {}; ca.colorWriteMask = 0xF;
    VkPipelineColorBlendStateCreateInfo cs = {}; cs.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO; cs.attachmentCount = 1; cs.pAttachments = &ca;
    const VkDynamicState dy[2] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
    VkPipelineDynamicStateCreateInfo ds = {}; ds.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO; ds.dynamicStateCount = 2; ds.pDynamicStates = dy;
    VkGraphicsPipelineCreateInfo gi = {}; gi.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO; gi.stageCount = 2; gi.pStages = st; gi.pVertexInputState = &vi;
    gi.pInputAssemblyState = &ia; gi.pViewportState = &vp; gi.pRasterizationState = &rs; gi.pMultisampleState = &ms; gi.pColorBlendState = &cs; gi.pDynamicState = &ds;
    gi.layout = s.layout; gi.renderPass = s.rp;
    const bool ok = vs && fs && s.f.vkCreateGraphicsPipelines(s.dev, VK_NULL_HANDLE, 1, &gi, nullptr, &s.pipe) == VK_SUCCESS;
    if (vs) s.f.vkDestroyShaderModule(s.dev, vs, nullptr);
    if (fs) s.f.vkDestroyShaderModule(s.dev, fs, nullptr);
    return ok || fail("its pipeline");
}

bool window(uint32_t i)
{
    if (!s.copy.img && !make_image(&s.copy, VK_IMAGE_TYPE_2D, s.fmt, s.w, s.h, 1)) return fail("room for the picture");
    if (s.fb[i]) return true;
    if (!s.view[i]) s.view[i] = make_view(s.img[i], VK_IMAGE_VIEW_TYPE_2D, s.fmt);
    if (!s.view[i]) return fail("a view of the window's picture");
    VkFramebufferCreateInfo fi = {}; fi.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO; fi.renderPass = s.rp; fi.attachmentCount = 1; fi.pAttachments = &s.view[i];
    fi.width = s.w; fi.height = s.h; fi.layers = 1;
    return s.f.vkCreateFramebuffer(s.dev, &fi, nullptr, &s.fb[i]) == VK_SUCCESS || fail("its frame buffer");
}

unsigned short half(float v)       // 0 .. 1
{
    if (!(v > 0.00006104f)) return 0;
    if (v >= 1.0f) return 0x3C00;
    uint32_t u;
    memcpy(&u, &v, 4);
    u += 0x1000u;                  // to the nearest
    return (unsigned short)((u >> 13) - (112u << 10));
}

// [looks2] A colour table set since the last frame goes to the card in this command buffer. The one before stays until no
// command buffer can still read it, and a third waits that long.
bool table(VkCommandBuffer cb)
{
    std::vector<float> rgb;
    unsigned n = 0, gen = 0;
    if (s.lut_old.img && s.frame - s.lut_at >= QUIET) { drop(&s.lut_old); drop(&s.up_old); }
    if (s.lut_there && s.lut_old.img) return true;
    if (gt5look::lut_take(s.lut_gen, &rgb, &n, &gen)) s.lut_gen = gen;
    else if (s.lut_there) return true;
    const unsigned a = n ? n : 2u;
    Img img;
    Buf up;
    VkBufferCreateInfo bi = {}; bi.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO; bi.size = (VkDeviceSize)a * a * a * 8u; bi.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
    VkMemoryRequirements mr;
    void* p = nullptr;
    bool ok = make_image(&img, VK_IMAGE_TYPE_3D, VK_FORMAT_R16G16B16A16_SFLOAT, a, a, a) && s.f.vkCreateBuffer(s.dev, &bi, nullptr, &up.buf) == VK_SUCCESS;
    if (ok) { s.f.vkGetBufferMemoryRequirements(s.dev, up.buf, &mr); ok = memory(mr, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT, &up.mem); }
    ok = ok && s.f.vkBindBufferMemory(s.dev, up.buf, up.mem, 0) == VK_SUCCESS && s.f.vkMapMemory(s.dev, up.mem, 0, VK_WHOLE_SIZE, 0, &p) == VK_SUCCESS && p;
    if (!ok) {
        drop(&img); drop(&up);
        if (!s.lut_there) return fail("room for a colour table");
        fprintf(stderr, "[look] the colour table (%ux%ux%u) has no room on the card: not used\n", a, a, a);
        s.lut_n = 0;
        return true;
    }
    unsigned short* o = (unsigned short*)p;
    for (size_t i = 0; i < (size_t)a * a * a; i++, o += 4) {
        for (size_t k = 0; k < 3; k++) o[k] = n ? half(rgb[i * 3 + k]) : 0;
        o[3] = 0x3C00;
    }
    const VkPipelineStageFlags T = VK_PIPELINE_STAGE_TRANSFER_BIT;
    barrier(cb, img.img, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, T, 0, T, VK_ACCESS_TRANSFER_WRITE_BIT);
    VkBufferImageCopy r = {}; r.imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 }; r.imageExtent = { a, a, a };
    s.f.vkCmdCopyBufferToImage(cb, up.buf, img.img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &r);
    barrier(cb, img.img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, T, VK_ACCESS_TRANSFER_WRITE_BIT,
            VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_ACCESS_SHADER_READ_BIT);
    s.lut_old = s.lut; s.up_old = s.up;
    s.lut = img; s.up = up;
    s.lut_at = s.frame;
    s.lut_n = n;
    s.lut_there = true;
    s.set_stale = true;
    return true;
}

// A set that names the pictures of now. False: every set may still be read: the next frame.
bool name_pictures()
{
    if (!s.set_stale) return true;
    unsigned k = 0;
    while (k < SETS && s.set_used[k] && s.frame - s.set_used[k] < QUIET) k++;
    if (k == SETS) return false;
    const VkDescriptorImageInfo ii[3] = { { VK_NULL_HANDLE, s.copy.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL }, { VK_NULL_HANDLE, s.lut.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL },
                                          { s.smp, VK_NULL_HANDLE, VK_IMAGE_LAYOUT_UNDEFINED } };
    VkWriteDescriptorSet w[3] = {};
    for (uint32_t i = 0; i < 3; i++) {
        w[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET; w[i].dstSet = s.set[k]; w[i].dstBinding = i; w[i].descriptorCount = 1; w[i].pImageInfo = &ii[i];
        w[i].descriptorType = i < 2 ? VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE : VK_DESCRIPTOR_TYPE_SAMPLER;
    }
    s.f.vkUpdateDescriptorSets(s.dev, 3, w, 0, nullptr);
    s.cur = k;
    s.set_stale = false;
    return true;
}

void window_drop(bool format_too)
{
    for (uint32_t i = 0; i < IMAGES; i++) {
        if (s.fb[i]) s.f.vkDestroyFramebuffer(s.dev, s.fb[i], nullptr);
        if (s.view[i]) s.f.vkDestroyImageView(s.dev, s.view[i], nullptr);
        s.fb[i] = VK_NULL_HANDLE; s.view[i] = VK_NULL_HANDLE; s.img[i] = VK_NULL_HANDLE;
    }
    drop(&s.copy);
    s.set_stale = true;
    memset(s.set_used, 0, sizeof s.set_used);              // the card is at rest
    if (!format_too) return;
    if (s.pipe) s.f.vkDestroyPipeline(s.dev, s.pipe, nullptr);
    if (s.rp) s.f.vkDestroyRenderPass(s.dev, s.rp, nullptr);
    s.pipe = VK_NULL_HANDLE; s.rp = VK_NULL_HANDLE;
}

}  // namespace

bool init(VkInstance inst, VkPhysicalDevice phys, VkDevice dev, PFN_vkGetInstanceProcAddr gipa)
{
    bool ok = true;
#define X(n) s.f.n = (PFN_##n)gipa(inst, #n); ok = ok && s.f.n;
    LOOK_FNS(X)
#undef X
    s.phys = phys;
    s.dev = ok ? dev : VK_NULL_HANDLE;
    return ok;
}

bool swapchain(VkFormat fmt, uint32_t w, uint32_t h, uint32_t count, const VkImage* images, VkImageUsageFlags usage)
{
    if (!s.dev) return false;
    window_drop(fmt != s.fmt);
    const VkImageUsageFlags need = VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    s.fmt = fmt; s.w = w; s.h = h; s.n = count < IMAGES ? count : IMAGES;
    for (uint32_t i = 0; i < s.n; i++) s.img[i] = images[i];
    s.can = (usage & need) == need && count <= IMAGES;
    return s.can;
}

unsigned frames() { return s.frame; }

bool record(VkCommandBuffer cb, uint32_t i, const gt5look::Params& p)
{
    if (!s.dev || s.failed || !s.can || i >= s.n || !s.w || !s.h) return false;
    s.frame++;
    if (!common() || !pipeline() || !window(i) || !table(cb) || !name_pictures()) return false;
    const VkPipelineStageFlags T = VK_PIPELINE_STAGE_TRANSFER_BIT, F = VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT;
    barrier(cb, s.img[i], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, T, VK_ACCESS_TRANSFER_WRITE_BIT, T, VK_ACCESS_TRANSFER_READ_BIT);
    barrier(cb, s.copy.img, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, F, 0, T, VK_ACCESS_TRANSFER_WRITE_BIT);
    VkImageCopy c = {}; c.srcSubresource = c.dstSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 }; c.extent = { s.w, s.h, 1 };
    s.f.vkCmdCopyImage(cb, s.img[i], VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, s.copy.img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &c);
    barrier(cb, s.copy.img, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, T, VK_ACCESS_TRANSFER_WRITE_BIT, F, VK_ACCESS_SHADER_READ_BIT);
    VkRenderPassBeginInfo rb = {}; rb.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO; rb.renderPass = s.rp; rb.framebuffer = s.fb[i]; rb.renderArea.extent = { s.w, s.h };
    s.f.vkCmdBeginRenderPass(cb, &rb, VK_SUBPASS_CONTENTS_INLINE);
    const VkViewport vp = { 0.0f, 0.0f, (float)s.w, (float)s.h, 0.0f, 1.0f };
    const VkRect2D sc = { { 0, 0 }, { s.w, s.h } };
    s.f.vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, s.pipe);
    s.f.vkCmdSetViewport(cb, 0, 1, &vp);
    s.f.vkCmdSetScissor(cb, 0, 1, &sc);
    s.f.vkCmdBindDescriptorSets(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, s.layout, 0, 1, &s.set[s.cur], 0, nullptr);
    s.set_used[s.cur] = s.frame;
    Consts q = {};
    q.p = p;
    q.p.rows = p.rows > 0.0f ? (float)gt5look::block_size(p, s.h) : 0.0f;          // the shader gets the block size
    if (!s.lut_n) q.p.lut_mix = 0.0f;
    q.frame = (float)(s.frame & 0xFFFFu);
    q.lut_n = (float)s.lut_n;
    s.f.vkCmdPushConstants(cb, s.layout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof q, &q);
    s.f.vkCmdDraw(cb, 3, 1, 0, 0);
    s.f.vkCmdEndRenderPass(cb);
    return true;
}

void shutdown()
{
    if (s.dev) {
        window_drop(true);
        drop(&s.lut); drop(&s.lut_old); drop(&s.up); drop(&s.up_old);
        if (s.pool) s.f.vkDestroyDescriptorPool(s.dev, s.pool, nullptr);
        if (s.layout) s.f.vkDestroyPipelineLayout(s.dev, s.layout, nullptr);
        if (s.dsl) s.f.vkDestroyDescriptorSetLayout(s.dev, s.dsl, nullptr);
        if (s.smp) s.f.vkDestroySampler(s.dev, s.smp, nullptr);
    }
    s = State();
}

}  // namespace gt5lookvk
