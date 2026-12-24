// gt5_rec_vk.h - [rec] the video recorder's pictures on the Vulkan renderer: what record() of gt5_rec_dx12.h is for Direct3D 12.
// Start, stop, the clock, the sound, FFmpeg and the files are gt5_rec_dx12.cpp's for both. Windows only, as that is. Used by
// gt5_menu_vk.cpp, on whichever thread presents (one at a time).
#pragma once
#ifndef VK_NO_PROTOTYPES
#define VK_NO_PROTOTYPES
#endif
#include <vulkan/vulkan.h>

namespace gt5recvk {

// The renderer's device. False: the driver lacks a function, no videos then.
bool init(VkInstance inst, VkPhysicalDevice phys, VkDevice dev, PFN_vkGetInstanceProcAddr gipa);

// Records the copy of a w x h image (made with TRANSFER_SRC usage; in TRANSFER_DST_OPTIMAL behind a transfer, and left so) when a
// recording runs and its next tick is due. False: nothing was recorded.
bool record(VkCommandBuffer cb, VkImage img, VkFormat fmt, uint32_t w, uint32_t h);

// Once for every picture presented: buffers nobody needs any more go once no command buffer can still name them.
void presented();

// After gt5rec::shutdown() and with the card at rest.
void shutdown();

}  // namespace gt5recvk
