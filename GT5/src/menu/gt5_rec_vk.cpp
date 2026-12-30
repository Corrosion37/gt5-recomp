// gt5_rec_vk.cpp - [rec] the video recorder's pictures with Vulkan (see gt5_rec_vk.h).
//
// One vkCmdCopyImageToBuffer in the command buffer that puts the picture on the screen anyway, and an event set behind it: the
// renderer submits that command buffer with a fence of its own, which this file never sees, and an event can be asked about
// from any thread. The recorder's thread waits for the event, reads the buffer and gives it back.
//
// A few buffers in turn, made for the picture's size at the first one and kept while a recording runs. All in the recorder's
// hands: the tick is left empty (it shows the picture before it), nothing waits.
#include "gt5_rec_vk.h"
#include "gt5_rec_dx12.h"

#include <windows.h>
#include <atomic>
#include <cstdint>
#include <cstdio>

namespace gt5recvk {

namespace {

#define REC_FNS(X)                                                                                                             \
    X(vkCreateBuffer) X(vkDestroyBuffer) X(vkGetBufferMemoryRequirements) X(vkAllocateMemory) X(vkFreeMemory) X(vkBindBufferMemory) \
    X(vkMapMemory) X(vkInvalidateMappedMemoryRanges) X(vkCreateEvent) X(vkDestroyEvent) X(vkGetEventStatus) X(vkResetEvent)      \
    X(vkCmdSetEvent) X(vkCmdPipelineBarrier) X(vkCmdCopyImageToBuffer) X(vkGetPhysicalDeviceMemoryProperties)                  \
    X(vkCreateImage) X(vkDestroyImage) X(vkGetImageMemoryRequirements) X(vkBindImageMemory) X(vkCmdBlitImage)

const unsigned POOL = 4;                         // one more than Direct3D 12's: the present thread runs further ahead here
const unsigned LONG_GONE = 16;                   // pictures presented until no command buffer can still be under way

struct Slot {
    VkBuffer buf = VK_NULL_HANDLE;
    VkDeviceMemory mem = VK_NULL_HANDLE;
    VkEvent ev = VK_NULL_HANDLE;
    void* map = nullptr;
    std::atomic<bool> busy{false};               // the copy is on its way, or being read
};

struct {
#define X(n) PFN_##n n;
    struct { REC_FNS(X) } f;
#undef X
    VkPhysicalDevice phys = VK_NULL_HANDLE;
    VkDevice dev = VK_NULL_HANDLE;
    Slot slot[POOL];
    uint32_t w = 0, h = 0;                       // the size the buffers are for, 0 = there are none
    VkImage less = VK_NULL_HANDLE;              // [highlights] the picture made smaller on the card, of the buffers' size
    VkDeviceMemory less_mem = VK_NULL_HANDLE;
    VkFormat less_fmt = VK_FORMAT_UNDEFINED;
    unsigned since = 0;                          // pictures presented since the last copy
    bool said_fmt = false, said_mem = false;
    unsigned long long wait_until = 0;           // no memory a moment ago: not again before this
} s;

// Memory the processor reads fast, else any it can read.
int memory_type(uint32_t bits, bool card = false)          // card: its own memory, else any it takes
{
    VkPhysicalDeviceMemoryProperties mp = {};
    s.f.vkGetPhysicalDeviceMemoryProperties(s.phys, &mp);
    const VkMemoryPropertyFlags reads = VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT, fast = reads | VK_MEMORY_PROPERTY_HOST_CACHED_BIT, own = VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT;
    const VkMemoryPropertyFlags want[2] = {card ? own : fast, card ? 0u : reads};
    for (const VkMemoryPropertyFlags f : want)
        for (uint32_t i = 0; i < mp.memoryTypeCount; i++)
            if ((bits >> i & 1u) && (mp.memoryTypes[i].propertyFlags & f) == f) return (int)i;
    return -1;
}

void pool_drop()
{
    for (Slot& b : s.slot) {
        if (b.ev) s.f.vkDestroyEvent(s.dev, b.ev, nullptr);
        if (b.buf) s.f.vkDestroyBuffer(s.dev, b.buf, nullptr);
        if (b.mem) s.f.vkFreeMemory(s.dev, b.mem, nullptr);
        b.ev = VK_NULL_HANDLE; b.buf = VK_NULL_HANDLE; b.mem = VK_NULL_HANDLE; b.map = nullptr;
    }
    if (s.less) s.f.vkDestroyImage(s.dev, s.less, nullptr);
    if (s.less_mem) s.f.vkFreeMemory(s.dev, s.less_mem, nullptr);
    s.less = VK_NULL_HANDLE; s.less_mem = VK_NULL_HANDLE;
    s.w = s.h = 0;
}

bool pool_free()                                 // nobody has one of the buffers
{
    for (const Slot& b : s.slot) if (b.busy.load()) return false;
    return true;
}

// [highlights] An image to blit into, of the buffers' size and the window's format.
bool less_make(uint32_t w, uint32_t h, VkFormat fmt)
{
    VkImageCreateInfo ii = {}; ii.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    ii.imageType = VK_IMAGE_TYPE_2D; ii.format = fmt; ii.extent = {w, h, 1}; ii.mipLevels = ii.arrayLayers = 1; ii.samples = VK_SAMPLE_COUNT_1_BIT;
    ii.tiling = VK_IMAGE_TILING_OPTIMAL; ii.usage = VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
    VkMemoryRequirements mr = {};
    if (s.f.vkCreateImage(s.dev, &ii, nullptr, &s.less) != VK_SUCCESS) { s.less = VK_NULL_HANDLE; return false; }
    s.f.vkGetImageMemoryRequirements(s.dev, s.less, &mr);
    const int t = memory_type(mr.memoryTypeBits, true);
    VkMemoryAllocateInfo ai = {}; ai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO; ai.allocationSize = mr.size; ai.memoryTypeIndex = (uint32_t)(t < 0 ? 0 : t);
    s.less_fmt = fmt;
    if (t >= 0 && s.f.vkAllocateMemory(s.dev, &ai, nullptr, &s.less_mem) == VK_SUCCESS && s.f.vkBindImageMemory(s.dev, s.less, s.less_mem, 0) == VK_SUCCESS) return true;
    s.f.vkDestroyImage(s.dev, s.less, nullptr);
    if (s.less_mem) s.f.vkFreeMemory(s.dev, s.less_mem, nullptr);
    s.less = VK_NULL_HANDLE; s.less_mem = VK_NULL_HANDLE;
    return false;
}

bool pool_make(uint32_t w, uint32_t h)
{
    for (Slot& b : s.slot) {
        VkBufferCreateInfo bi = {}; bi.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
        bi.size = (VkDeviceSize)w * h * 4u; bi.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT;
        VkEventCreateInfo ei = {}; ei.sType = VK_STRUCTURE_TYPE_EVENT_CREATE_INFO;
        VkMemoryRequirements mr = {};
        bool ok = s.f.vkCreateBuffer(s.dev, &bi, nullptr, &b.buf) == VK_SUCCESS && s.f.vkCreateEvent(s.dev, &ei, nullptr, &b.ev) == VK_SUCCESS;
        if (ok) {
            s.f.vkGetBufferMemoryRequirements(s.dev, b.buf, &mr);
            const int t = memory_type(mr.memoryTypeBits);
            VkMemoryAllocateInfo ai = {}; ai.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO; ai.allocationSize = mr.size; ai.memoryTypeIndex = (uint32_t)(t < 0 ? 0 : t);
            ok = t >= 0 && s.f.vkAllocateMemory(s.dev, &ai, nullptr, &b.mem) == VK_SUCCESS && s.f.vkBindBufferMemory(s.dev, b.buf, b.mem, 0) == VK_SUCCESS &&
                 s.f.vkMapMemory(s.dev, b.mem, 0, VK_WHOLE_SIZE, 0, &b.map) == VK_SUCCESS && b.map;
        }
        if (!ok) {
            pool_drop();
            if (!s.said_mem) fprintf(stderr, "[rec] no memory for the pictures (%u x %u, %u of them)\n", w, h, POOL);
            s.said_mem = true;
            return false;
        }
    }
    s.w = w; s.h = h;
    return true;
}

// The recorder's thread: is the copy there? 1 yes, 0 not yet, -1 it never will be (the device is lost).
int ready(void* user)
{
    Slot& b = *(Slot*)user;
    const VkResult r = s.f.vkGetEventStatus(s.dev, b.ev);
    if (r == VK_EVENT_RESET) return 0;
    if (r != VK_EVENT_SET) return -1;
    VkMappedMemoryRange mr = {}; mr.sType = VK_STRUCTURE_TYPE_MAPPED_MEMORY_RANGE; mr.memory = b.mem; mr.size = VK_WHOLE_SIZE;
    s.f.vkInvalidateMappedMemoryRanges(s.dev, 1, &mr);
    return 1;
}
void give_back(void* user) { ((Slot*)user)->busy.store(false); }

}  // namespace

bool init(VkInstance inst, VkPhysicalDevice phys, VkDevice dev, PFN_vkGetInstanceProcAddr gipa)
{
    bool ok = true;
#define X(n) s.f.n = (PFN_##n)gipa(inst, #n); ok = ok && s.f.n;
    REC_FNS(X)
#undef X
    s.phys = phys;
    s.dev = ok ? dev : VK_NULL_HANDLE;
    return ok;
}

bool record(VkCommandBuffer cb, VkImage img, VkFormat fmt, uint32_t w, uint32_t h)
{
    if (!s.dev || !cb || !img || !w || !h || !gt5rec::running()) return false;
    const bool bgra = fmt == VK_FORMAT_B8G8R8A8_UNORM || fmt == VK_FORMAT_B8G8R8A8_SRGB;
    if (!bgra && fmt != VK_FORMAT_R8G8B8A8_UNORM && fmt != VK_FORMAT_R8G8B8A8_SRGB) {
        if (!s.said_fmt) fprintf(stderr, "[rec] the window's picture has a format (%d) the recorder does not know\n", (int)fmt);
        s.said_fmt = true;
        return false;
    }
    const unsigned tick = gt5rec::due();
    if (!tick) return false;
    const uint32_t full_w = w, full_h = h;
    const uint32_t lines = gt5rec::lines();
    const bool shrink = lines && h > lines;      // [highlights]
    if (shrink) { h = lines & ~1u; w = (uint32_t)((uint64_t)full_w * h / full_h) & ~1u; }
    if (w != s.w || h != s.h || (shrink && s.less && s.less_fmt != fmt)) {
        if (s.w && (!pool_free() || s.since < LONG_GONE)) return false;     // pictures of the old size are still on their way
        if (s.w) pool_drop();
        const unsigned long long now = GetTickCount64();
        if (now < s.wait_until) return false;
        if (!pool_make(w, h)) { s.wait_until = now + 1000; return false; }
    }
    Slot* b = nullptr;
    for (Slot& x : s.slot) {
        bool expect = false;
        if (x.busy.compare_exchange_strong(expect, true)) { b = &x; break; }
    }
    if (!b) return false;
    if (shrink && !s.less && !less_make(w, h, fmt)) {
        b->busy.store(false);
        if (!s.said_mem) fprintf(stderr, "[rec] no memory for the clips' small pictures\n");
        s.said_mem = true;
        return false;
    }
    s.f.vkResetEvent(s.dev, b->ev);              // the copy it belonged to is long done: its picture was read

    VkImageMemoryBarrier ib = {}; ib.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER;
    ib.srcQueueFamilyIndex = ib.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    ib.image = img; ib.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1};
    ib.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT; ib.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
    ib.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL; ib.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    const VkPipelineStageFlags X = VK_PIPELINE_STAGE_TRANSFER_BIT;
    s.f.vkCmdPipelineBarrier(cb, X, X, 0, 0, nullptr, 0, nullptr, 1, &ib);
    if (shrink) {
        VkImageMemoryBarrier sb = ib;
        sb.image = s.less;
        sb.srcAccessMask = VK_ACCESS_TRANSFER_READ_BIT; sb.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;   // behind the last picture's copy out of it
        sb.oldLayout = VK_IMAGE_LAYOUT_UNDEFINED; sb.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
        s.f.vkCmdPipelineBarrier(cb, X, X, 0, 0, nullptr, 0, nullptr, 1, &sb);
        VkImageBlit bl = {}; bl.srcSubresource = bl.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
        bl.srcOffsets[1] = {(int32_t)full_w, (int32_t)full_h, 1}; bl.dstOffsets[1] = {(int32_t)w, (int32_t)h, 1};
        s.f.vkCmdBlitImage(cb, img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, s.less, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &bl, VK_FILTER_LINEAR);
        sb.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT; sb.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
        sb.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL; sb.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
        s.f.vkCmdPipelineBarrier(cb, X, X, 0, 0, nullptr, 0, nullptr, 1, &sb);
    }
    VkBufferImageCopy r = {}; r.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1}; r.imageExtent = {w, h, 1};
    // (a buffer that comes round again: behind the copy before)
    VkBufferMemoryBarrier hb = {}; hb.sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER;
    hb.srcQueueFamilyIndex = hb.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED; hb.buffer = b->buf; hb.size = VK_WHOLE_SIZE;
    hb.srcAccessMask = hb.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    s.f.vkCmdPipelineBarrier(cb, X, X, 0, 0, nullptr, 1, &hb, 0, nullptr);
    s.f.vkCmdCopyImageToBuffer(cb, shrink ? s.less : img, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, b->buf, 1, &r);
    hb.dstAccessMask = VK_ACCESS_HOST_READ_BIT;
    s.f.vkCmdPipelineBarrier(cb, X, VK_PIPELINE_STAGE_HOST_BIT | X, 0, 0, nullptr, 1, &hb, 0, nullptr);
    s.f.vkCmdSetEvent(cb, b->ev, X);
    // back as it came: what is laid over the picture next waits for a transfer's write
    ib.srcAccessMask = VK_ACCESS_TRANSFER_READ_BIT; ib.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    ib.oldLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL; ib.newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    s.f.vkCmdPipelineBarrier(cb, X, X, 0, 0, nullptr, 0, nullptr, 1, &ib);

    s.since = 0;
    const gt5rec::Memory m = {(const uint8_t*)b->map, w, h, w * 4u, bgra, ready, give_back, b};
    gt5rec::hand_over(tick, m);
    return true;
}

void presented()
{
    if (!s.w || ++s.since < LONG_GONE * 8u || gt5rec::running() || !pool_free()) return;
    pool_drop();                                 // no recording for two seconds: 4 x 33 MB at 4K
}

void shutdown()
{
    for (int i = 0; i < 500 && !pool_free(); i++) Sleep(2);   // the recorder's thread is done, or was left behind
    if (s.dev && pool_free()) pool_drop();
    s.dev = VK_NULL_HANDLE;
}

}  // namespace gt5recvk
