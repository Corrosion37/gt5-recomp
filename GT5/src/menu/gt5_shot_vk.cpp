// gt5_shot_vk.cpp - [shot] the screenshot key with Vulkan (see gt5_shot_vk.h).
//
// One vkCmdCopyImageToBuffer in the command buffer that puts the picture on the screen anyway, and an event set behind it: the
// renderer submits that command buffer with a fence of its own, which this file never sees, and an event can be asked about
// from any thread. Everything slow (waiting for the card, the PNG) happens on a thread of its own. The buffer and the event stay
// until that command buffer has certainly been used again: 16 pictures later, more than the renderer has under way.
#include "gt5_shot_vk.h"
#include "gt5_shot_file.h"

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <thread>
#include <vector>

namespace gt5shotvk {
namespace {

#define SHOT_FNS(X) \
    X(vkCreateBuffer) X(vkDestroyBuffer) X(vkGetBufferMemoryRequirements) X(vkAllocateMemory) X(vkFreeMemory) X(vkBindBufferMemory) \
    X(vkMapMemory) X(vkInvalidateMappedMemoryRanges) X(vkCreateEvent) X(vkDestroyEvent) X(vkGetEventStatus) X(vkCmdSetEvent) \
    X(vkCmdPipelineBarrier) X(vkCmdCopyImageToBuffer) X(vkGetPhysicalDeviceMemoryProperties)
#define X(n) PFN_##n n;
struct Fns { SHOT_FNS(X) };
#undef X

struct Shot {
    Fns f = {};
    VkPhysicalDevice phys = VK_NULL_HANDLE;
    VkDevice dev = VK_NULL_HANDLE;
    std::atomic<bool> busy{false};
    VkBuffer buf = VK_NULL_HANDLE;
    VkDeviceMemory mem = VK_NULL_HANDLE;
    VkEvent ev = VK_NULL_HANDLE;
    unsigned since = 0;                    // pictures presented since the copy was recorded
    std::thread worker;
} s;

void drop()
{
    if (s.ev) s.f.vkDestroyEvent(s.dev, s.ev, nullptr);
    if (s.buf) s.f.vkDestroyBuffer(s.dev, s.buf, nullptr);
    if (s.mem) s.f.vkFreeMemory(s.dev, s.mem, nullptr);         // unmaps it
    s.ev = VK_NULL_HANDLE; s.buf = VK_NULL_HANDLE; s.mem = VK_NULL_HANDLE;
}

// Memory the processor reads: cached where there is any (reading the other kind takes seconds for a 4K picture).
int memory_type(uint32_t bits)
{
    VkPhysicalDeviceMemoryProperties mp;
    s.f.vkGetPhysicalDeviceMemoryProperties(s.phys, &mp);
    const VkMemoryPropertyFlags vis = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT;
    const VkMemoryPropertyFlags want[2] = { vis | VK_MEMORY_PROPERTY_HOST_CACHED_BIT, vis };
    for (const VkMemoryPropertyFlags w : want)
        for (uint32_t i = 0; i < mp.memoryTypeCount; i++)
            if ((bits >> i & 1u) && (mp.memoryTypes[i].propertyFlags & w) == w) return (int)i;
    return -1;
}

bool is_bgra(VkFormat f) { return f == VK_FORMAT_B8G8R8A8_UNORM || f == VK_FORMAT_B8G8R8A8_SRGB; }

void run(const uint8_t* px, uint32_t w, uint32_t h, bool bgra, std::filesystem::path folder, void (*done)(const char*))
{
    std::vector<uint8_t> bgr;
    bool ok = false;
    for (int i = 0; i < 5000 && !ok; i++) {      // ten seconds
        const VkResult r = s.f.vkGetEventStatus(s.dev, s.ev);
        if (r == VK_EVENT_SET) ok = true;
        else if (r != VK_EVENT_RESET) break;
        else std::this_thread::sleep_for(std::chrono::milliseconds(2));
    }
    if (ok) {
        VkMappedMemoryRange mr = {}; mr.sType = VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE; mr.memory = s.mem; mr.size = VK_WHOLE_SIZE;
        s.f.vkInvalidateMappedMemoryRanges(s.dev, 1, &mr);
        try { bgr.resize((size_t)w * h * 3); } catch (...) { ok = false; }
    }
    if (ok) {
        const int r = bgra ? 2 : 0, b = bgra ? 0 : 2;
        uint8_t* d = bgr.data();
        for (size_t i = 0, n = (size_t)w * h; i < n; i++, px += 4, d += 3) { d[0] = px[b]; d[1] = px[1]; d[2] = px[r]; }
    }
    gt5shot::finish(ok ? bgr.data() : nullptr, w, h, folder, done);
    s.busy.store(false);
}

}  // namespace

bool init(VkInstance inst, VkPhysicalDevice phys, VkDevice dev, PFN_vkGetInstanceProcAddr gipa)
{
    bool ok = true;
#define X(n) s.f.n = (PFN_##n)gipa(inst, #n); ok = ok && s.f.n;
    SHOT_FNS(X)
#undef X
    s.phys = phys;
    s.dev = ok ? dev : VK_NULL_HANDLE;
    return ok;
}

bool knows(VkFormat f)
{
    if (is_bgra(f) || f == VK_FORMAT_R8G8B8A8_UNORM || f == VK_FORMAT_R8G8B8A8_SRGB) return true;
    fprintf(stderr, "[shot] the window's picture has a format (%d) the screenshot does not know\n", (int)f);
    return false;
}

bool busy() { return s.busy.load() || (s.buf && s.since < 16u); }

bool record(VkCommandBuffer cb, VkImage img, VkFormat fmt, uint32_t w, uint32_t h, const std::filesystem::path& folder, void (*done)(const char*))
{
    if (!s.dev || !cb || !img || !w || !h || busy() || !knows(fmt)) return false;
    const bool bgra = is_bgra(fmt);
    if (s.worker.joinable()) s.worker.join();    // the last picture's thread has finished (busy was false)
    drop();
    VkBufferCreateInfo bi = {}; bi.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bi.size = (VkDeviceSize)w * h * 4u; bi.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    VkEventCreateInfo ei = {}; ei.sType = VK_STRUCTURE_TYPE_EVENT_CREATE_INFO;
    VkMemoryRequirements mr = {};
    void* map = nullptr;
    bool ok = s.f.vkCreateBuffer(s.dev, &bi, nullptr, &s.buf) == VK_SUCCESS && s.f.vkCreateEvent(s.dev, &ei, nullptr, &s.ev) == VK_SUCCESS;
    if (ok) {
        s.f.vkGetBufferMemoryRequirements(s.dev, s.buf, &mr);
        const int t = memory_type(mr.memoryTypeBits);
        VkMemoryAllocateInfo ai = {}; ai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO; ai.allocationSize = mr.size; ai.memoryTypeIndex = (uint32_t)(t < 0 ? 0 : t);
        ok = t >= 0 && s.f.vkAllocateMemory(s.dev, &ai, nullptr, &s.mem) == VK_SUCCESS &&
             s.f.vkBindBufferMemory(s.dev, s.buf, s.mem, 0) == VK_SUCCESS && s.f.vkMapMemory(s.dev, s.mem, 0, VK_WHOLE_SIZE, 0, &map) == VK_SUCCESS && map;
    }
    if (!ok) {
        fprintf(stderr, "[shot] no memory for the picture (%u x %u)\n", w, h);
        drop();
        return false;
    }

    VkImageMemoryBarrier b = {}; b.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    b.image = img; b.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };
    b.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT; b.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
    b.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL; b.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    const VkPipelineStageFlags X = VK_PIPELINE_STAGE_TRANSFER_BIT;
    s.f.vkCmdPipelineBarrier(cb, X, X, 0, 0, nullptr, 0, nullptr, 1, &b);
    VkBufferImageCopy r = {}; r.imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 }; r.imageExtent = { w, h, 1 };
    s.f.vkCmdCopyImageToBuffer(cb, img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, s.buf, 1, &r);
    VkBufferMemoryBarrier hb = {}; hb.sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER;
    hb.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT; hb.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
    hb.srcQueueFamilyIndex = hb.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED; hb.buffer = s.buf; hb.size = VK_WHOLE_SIZE;
    s.f.vkCmdPipelineBarrier(cb, X, VK_PIPELINE_STAGE_HOST_BIT | X, 0, 0, nullptr, 1, &hb, 0, nullptr);
    s.f.vkCmdSetEvent(cb, s.ev, X);
    // back as it came: what is laid over the picture next waits for a transfer's write
    b.srcAccessMask = VK_ACCESS_TRANSFER_READ_BIT; b.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    b.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL; b.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    s.f.vkCmdPipelineBarrier(cb, X, X, 0, 0, nullptr, 0, nullptr, 1, &b);

    s.since = 0;
    s.busy.store(true);
    try {
        s.worker = std::thread(run, (const uint8_t*)map, w, h, bgra, folder, done);
    } catch (...) {
        s.busy.store(false);
        return false;                      // the buffer and the event go with the next picture
    }
    return true;
}

void presented()
{
    if (!s.buf || ++s.since < 16u || s.busy.load()) return;
    drop();
}

void shutdown()
{
    if (s.worker.joinable()) s.worker.join();
    if (s.dev) drop();
    s.dev = VK_NULL_HANDLE;
}

}  // namespace gt5shotvk
