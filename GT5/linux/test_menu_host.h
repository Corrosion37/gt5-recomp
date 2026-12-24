// test_menu_host.h - the in-game menu on a real Vulkan device without the game and without a window (SDL's "dummy" video
// driver), for test_menu_sdl.cpp and test_menu_pages.cpp: the device, the "game's" picture with the menu over it, keys,
// controller and mouse.
#pragma once
#define SDL_MAIN_HANDLED
#ifndef VK_NO_PROTOTYPES
#define VK_NO_PROTOTYPES
#endif
#include <SDL2/SDL.h>
#include <SDL2/SDL_vulkan.h>
#include <vulkan/vulkan.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>

#include "gt5_menu.h"
#include "gt5_menu_vk.h"
#include "gt5_settings.h"

// ---- what the pages ask the rest of the game for -------------------------------------------------------
#define YES(n) extern "C" int n(void) { return 1; }
#define NO(n)  extern "C" int n(void) { return 0; }
#include "test_menu_stubs.h"

static int s_bad;
static void check(bool ok, const char* what) { printf("[%s] %s\n", ok ? "PASS" : "FAIL", what); if (!ok) s_bad = 1; }

// ---- a small Vulkan: a device, and images in the place of a swap chain's -------------------------------
#define FNS(X) X(vkCreateInstance) X(vkEnumeratePhysicalDevices) X(vkGetPhysicalDeviceQueueFamilyProperties) \
    X(vkGetPhysicalDeviceMemoryProperties) X(vkGetPhysicalDeviceProperties) X(vkCreateDevice) X(vkGetDeviceQueue) X(vkCreateImage) \
    X(vkGetImageMemoryRequirements) X(vkAllocateMemory) X(vkBindImageMemory) X(vkCreateBuffer) X(vkGetBufferMemoryRequirements) \
    X(vkBindBufferMemory) X(vkMapMemory) X(vkCreateCommandPool) X(vkAllocateCommandBuffers) X(vkBeginCommandBuffer) \
    X(vkEndCommandBuffer) X(vkCmdPipelineBarrier) X(vkCmdClearColorImage) X(vkCmdCopyImageToBuffer) X(vkCmdCopyBufferToImage) X(vkQueueSubmit) \
    X(vkQueueWaitIdle) X(vkDeviceWaitIdle)
#define X(n) static PFN_##n n;
FNS(X)
#undef X
static PFN_vkGetInstanceProcAddr gipa;
static VkInstance inst; static VkPhysicalDevice phys; static VkDevice dev; static VkQueue queue; static uint32_t family;
static uint32_t W = 1280, H = 800;                 // a Steam Deck's screen; test_menu_pages.cpp has others
static VkImage img[3]; static VkBuffer buf, pat; static void* map; static void* pat_map; static VkCommandBuffer cb;
#define VK(x) do { const VkResult r_ = (x); if (r_ != VK_SUCCESS) { printf("%s: %d\n", #x, (int)r_); exit(3); } } while (0)

static uint32_t mem_type(uint32_t bits, VkMemoryPropertyFlags f)
{
    VkPhysicalDeviceMemoryProperties mp;
    vkGetPhysicalDeviceMemoryProperties(phys, &mp);
    for (uint32_t i = 0; i < mp.memoryTypeCount; i++) if ((bits >> i & 1u) && (mp.memoryTypes[i].propertyFlags & f) == f) return i;
    return 0;
}
static void vulkan_start()
{
    if (SDL_Vulkan_LoadLibrary(nullptr) == 0) gipa = (PFN_vkGetInstanceProcAddr)SDL_Vulkan_GetVkGetInstanceProcAddr();
    if (!gipa) {                                   // the dummy video driver has no Vulkan of its own
#ifdef _WIN32
        void* l = SDL_LoadObject("vulkan-1.dll");
#else
        void* l = SDL_LoadObject("libvulkan.so.1");
#endif
        gipa = l ? (PFN_vkGetInstanceProcAddr)SDL_LoadFunction(l, "vkGetInstanceProcAddr") : nullptr;
    }
    if (!gipa) { printf("no Vulkan here\n"); exit(3); }
    vkCreateInstance = (PFN_vkCreateInstance)gipa(nullptr, "vkCreateInstance");
    VkApplicationInfo ai = {}; ai.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO; ai.apiVersion = VK_API_VERSION_1_0;
    VkInstanceCreateInfo ci = {}; ci.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO; ci.pApplicationInfo = &ai;
    const char* const surface = "VK_KHR_surface"; const char* const chain = "VK_KHR_swapchain";   // Dear ImGui's file asks for their functions
    ci.enabledExtensionCount = 1; ci.ppEnabledExtensionNames = &surface;
    VK(vkCreateInstance(&ci, nullptr, &inst));
#define X(n) n = (PFN_##n)gipa(inst, #n);
    FNS(X)
#undef X
    uint32_t n = 1;
    vkEnumeratePhysicalDevices(inst, &n, &phys);
    if (!n) { printf("no Vulkan device\n"); exit(3); }
    VkQueueFamilyProperties q[8]; n = 8;
    vkGetPhysicalDeviceQueueFamilyProperties(phys, &n, q);
    while (family < n && !(q[family].queueFlags & VK_QUEUE_GRAPHICS_BIT)) family++;
    const float one = 1.0f;
    VkDeviceQueueCreateInfo qi = {}; qi.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO; qi.queueFamilyIndex = family; qi.queueCount = 1; qi.pQueuePriorities = &one;
    VkDeviceCreateInfo di = {}; di.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO; di.queueCreateInfoCount = 1; di.pQueueCreateInfos = &qi;
    di.enabledExtensionCount = 1; di.ppEnabledExtensionNames = &chain;
    VK(vkCreateDevice(phys, &di, nullptr, &dev));
    vkGetDeviceQueue(dev, family, 0, &queue);
    for (VkImage& im : img) {
        VkImageCreateInfo ii = {}; ii.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO; ii.imageType = VK_IMAGE_TYPE_2D;
        ii.format = VK_FORMAT_R8G8B8A8_UNORM; ii.extent = { W, H, 1 }; ii.mipLevels = ii.arrayLayers = 1; ii.samples = VK_SAMPLE_COUNT_1_BIT;
        ii.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
        VK(vkCreateImage(dev, &ii, nullptr, &im));
        VkMemoryRequirements mr; vkGetImageMemoryRequirements(dev, im, &mr);
        VkMemoryAllocateInfo ma = {}; ma.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO; ma.allocationSize = mr.size; ma.memoryTypeIndex = mem_type(mr.memoryTypeBits, 0);
        VkDeviceMemory m; VK(vkAllocateMemory(dev, &ma, nullptr, &m)); VK(vkBindImageMemory(dev, im, m, 0));
    }
    VkBufferCreateInfo bi = {}; bi.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO; bi.size = W * H * 4; bi.usage = VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    VK(vkCreateBuffer(dev, &bi, nullptr, &buf));
    VkMemoryRequirements mr; vkGetBufferMemoryRequirements(dev, buf, &mr);
    VkMemoryAllocateInfo ma = {}; ma.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO; ma.allocationSize = mr.size;
    ma.memoryTypeIndex = mem_type(mr.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    VkDeviceMemory m; VK(vkAllocateMemory(dev, &ma, nullptr, &m)); VK(vkBindBufferMemory(dev, buf, m, 0)); VK(vkMapMemory(dev, m, 0, VK_WHOLE_SIZE, 0, &map));
    bi.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;                                       // a picture of the test's own
    VK(vkCreateBuffer(dev, &bi, nullptr, &pat)); vkGetBufferMemoryRequirements(dev, pat, &mr); ma.allocationSize = mr.size;
    VK(vkAllocateMemory(dev, &ma, nullptr, &m)); VK(vkBindBufferMemory(dev, pat, m, 0)); VK(vkMapMemory(dev, m, 0, VK_WHOLE_SIZE, 0, &pat_map));
    VkCommandPoolCreateInfo pi = {}; pi.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO; pi.queueFamilyIndex = family; pi.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    VkCommandPool pool; VK(vkCreateCommandPool(dev, &pi, nullptr, &pool));
    VkCommandBufferAllocateInfo ca = {}; ca.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO; ca.commandPool = pool; ca.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY; ca.commandBufferCount = 1;
    VK(vkAllocateCommandBuffers(dev, &ca, &cb));
}
static void to(VkImage im, VkImageLayout a, VkImageLayout b)
{
    VkImageMemoryBarrier mb = {}; mb.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER; mb.srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT;
    mb.dstAccessMask = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT; mb.oldLayout = a; mb.newLayout = b;
    mb.srcQueueFamilyIndex = mb.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED; mb.image = im; mb.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };
    vkCmdPipelineBarrier(cb, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 0, nullptr, 0, nullptr, 1, &mb);
}

// ---- the game's picture, as the renderer presents it ---------------------------------------------------
static SDL_Window* win;
static std::string dir;
static gt5_menu_pad pad = { 1, 0, 128, 128, 128, 128, 0, 0, 0 };
static bool quit;
static bool s_pattern;                            // the game's picture: one blue, or the test's own picture
static int left_over;                              // events the menu didn't take, last time round
// One picture: the events, the menu, the "frame" (one blue), the menu over it. How many pixels aren't the frame's.
static uint32_t s_lowest;                    // the lowest row of the last picture that isn't the game's, + 1
static unsigned picture(const char* save = nullptr)
{
    static uint32_t turn;
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (gt5_menu_sdl_event(&e)) continue;
        if (e.type == SDL_KEYDOWN || e.type == SDL_MOUSEBUTTONDOWN) left_over++;
        if (e.type == SDL_QUIT) quit = true;
        if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE && !gt5_menu_sdl_ask_quit()) quit = true;   // rsx_vulkan_backend.c vk_esc_quits
    }
    gt5_menu_feed_pad(&pad);
    gt5_menu_vk_frame();
    const uint32_t i = turn++ % 3u;
    VkCommandBufferBeginInfo bi = {}; bi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO; bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    VK(vkBeginCommandBuffer(cb, &bi));
    to(img[i], VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    VkClearColorValue c = { { 51 / 255.0f, 77 / 255.0f, 128 / 255.0f, 1.0f } }; const VkImageSubresourceRange all = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };
    if (!s_pattern) vkCmdClearColorImage(cb, img[i], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &c, 1, &all);
    else {
        VkBufferImageCopy p = {}; p.imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 }; p.imageExtent = { W, H, 1 };
        vkCmdCopyBufferToImage(cb, pat, img[i], VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &p);
    }
    const VkImageLayout shown = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    const int over = gt5_menu_vk_composite(cb, i, 0);
    to(img[i], over ? shown : VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
    VkBufferImageCopy r = {}; r.imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 }; r.imageExtent = { W, H, 1 };
    vkCmdCopyImageToBuffer(cb, img[i], VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, buf, 1, &r);
    VK(vkEndCommandBuffer(cb));
    VkSubmitInfo si = {}; si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO; si.commandBufferCount = 1; si.pCommandBuffers = &cb;
    VK(vkQueueSubmit(queue, 1, &si, VK_NULL_HANDLE)); VK(vkQueueWaitIdle(queue));
    const unsigned char* p = (const unsigned char*)map;
    unsigned n = 0;
    s_lowest = 0;
    for (uint32_t k = 0; k < W * H; k++) if (memcmp(p + k * 4u, p, 3) != 0 || p[k * 4u] != 51) { n++; s_lowest = k / W + 1; }
    if (save && !dir.empty()) {
        FILE* f = fopen((dir + "/" + save + ".ppm").c_str(), "wb");
        if (f) { fprintf(f, "P6\n%u %u\n255\n", W, H); for (uint32_t k = 0; k < W * H; k++) fwrite(p + k * 4u, 1, 3, f); fclose(f); }
    }
    return n;
}
static unsigned wait_ms(int ms, const char* save = nullptr)
{
    const Uint32 end = SDL_GetTicks() + (Uint32)ms;
    unsigned n = 0;
    do { n = picture(); SDL_Delay(8); } while (!SDL_TICKS_PASSED(SDL_GetTicks(), end));
    return save ? picture(save) : n;
}
static void key(SDL_Scancode sc)
{
    for (int up = 0; up < 2; up++) {
        SDL_Event e; memset(&e, 0, sizeof e);
        e.type = up ? SDL_KEYUP : SDL_KEYDOWN; e.key.windowID = SDL_GetWindowID(win); e.key.state = up ? SDL_RELEASED : SDL_PRESSED;
        e.key.keysym.scancode = sc; e.key.keysym.sym = SDL_GetKeyFromScancode(sc);
        SDL_PushEvent(&e);
        picture(); picture();
    }
}
static void press(unsigned buttons, int ms = 60) { pad.buttons = (unsigned short)buttons; wait_ms(ms); pad.buttons = 0; wait_ms(60); }
static void window_event(Uint8 what)
{
    SDL_Event e; memset(&e, 0, sizeof e);
    e.type = SDL_WINDOWEVENT; e.window.windowID = SDL_GetWindowID(win); e.window.event = what;
    SDL_PushEvent(&e);
}
static void mouse(int x, int y, bool click)
{
    SDL_Event e; memset(&e, 0, sizeof e);
    e.type = SDL_MOUSEMOTION; e.motion.windowID = SDL_GetWindowID(win); e.motion.x = x; e.motion.y = y;
    SDL_PushEvent(&e); picture(); picture();
    for (int up = 0; click && up < 2; up++) {
        memset(&e, 0, sizeof e);
        e.type = up ? SDL_MOUSEBUTTONUP : SDL_MOUSEBUTTONDOWN; e.button.windowID = SDL_GetWindowID(win); e.button.button = SDL_BUTTON_LEFT; e.button.x = x; e.button.y = y;
        SDL_PushEvent(&e); picture(); picture();
    }
}
