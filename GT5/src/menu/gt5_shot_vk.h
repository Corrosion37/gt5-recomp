// gt5_shot_vk.h - [shot] the screenshot key on the Vulkan renderer: the finished picture out of the swap chain's image, at the
// window's size, before the port's menu and notices are laid over it. What gt5_shot_dx12.h is for Direct3D 12. Used by
// gt5_menu_vk.cpp only, on whichever thread presents (one at a time).
#pragma once
#ifndef VK_NO_PROTOTYPES
#define VK_NO_PROTOTYPES
#endif
#include <vulkan/vulkan.h>
#include <filesystem>

namespace gt5shotvk {

// The renderer's device. False: the driver lacks a function, no screenshots then.
bool init(VkInstance inst, VkPhysicalDevice phys, VkDevice dev, PFN_vkGetInstanceProcAddr gipa);

// The window's pictures are in a format this can write.
bool knows(VkFormat fmt);

// A picture is being copied or written, or was a few pictures ago (its command buffer may still run): a new one waits for the
// next press.
bool busy();

// Records the copy of a w x h image (made with TRANSFER_SRC usage; in TRANSFER_DST_OPTIMAL behind a transfer, and left so) into
// a buffer of its own. A thread waits for the card, writes the file into folder and calls done (gt5_shot_file.h). False:
// nothing was recorded (busy, a format this does not know, no memory).
bool record(VkCommandBuffer cb, VkImage img, VkFormat fmt, uint32_t w, uint32_t h, const std::filesystem::path& folder,
            void (*done)(const char* name));

// Once for every picture presented: what the last screenshot used goes once no command buffer can still name it.
void presented();

// Waits for a picture being written. The caller has let the card finish.
void shutdown();

}  // namespace gt5shotvk
