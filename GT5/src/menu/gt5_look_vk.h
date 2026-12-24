// gt5_look_vk.h - [look] the colour look on the Vulkan renderer: what gt5_look_dx12.h's record() is for Direct3D 12, with the
// same shader (scripts/look_spirv.py). Used by gt5_menu_vk.cpp only, on whichever thread presents (one at a time).
#pragma once
#ifndef VK_NO_PROTOTYPES
#define VK_NO_PROTOTYPES
#endif
#include <vulkan/vulkan.h>
#include "gt5_look_dx12.h"

namespace gt5lookvk {

// The renderer's device. False: no looks in this run (the driver lacks something).
bool init(VkInstance inst, VkPhysicalDevice phys, VkDevice dev, PFN_vkGetInstanceProcAddr gipa);

// The swap chain's images from now on (count 0: none), made with `usage`; with the card at rest. False: its images can't be
// read or drawn into, so no looks.
bool swapchain(VkFormat fmt, uint32_t w, uint32_t h, uint32_t count, const VkImage* images, VkImageUsageFlags usage);

// The picture in image i (in TRANSFER_DST_OPTIMAL behind a transfer, and left so) with the look. False: nothing was recorded.
bool record(VkCommandBuffer cb, uint32_t i, const gt5look::Params& p);

unsigned frames();               // recorded so far: the grain's seed (the test's)

// With the card at rest.
void shutdown();

}  // namespace gt5lookvk
