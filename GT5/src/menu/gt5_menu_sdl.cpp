// gt5_menu_sdl.cpp - the in-game menu on Linux: its window calls over SDL2 (gt5_menu_win.h), and the window's SDL events
// as the messages gt5_menu.cpp understands. The Vulkan renderer (rsx_vulkan_backend.c) hands every event of its window to
// gt5_menu_sdl_event first, as the window procedure does on Windows; everything about the menu itself is the same code.
//
// Also here: which of the system's fonts it is drawn with (fontconfig, found at run time), and short answers for the
// parts only Direct3D 12 has so far: the colour look, Photo Mode and the camera path, the video recorder.
//
// Everything runs on the window's thread, but GetAsyncKeyState, which the controller's thread asks too. UTF-8.
#include "gt5_menu_internal.h"

#ifdef GT5_MENU_IS_SDL
#include "gt5_photo.h"
#include "gt5_look_files.h"

#define SDL_MAIN_HANDLED
#include <SDL2/SDL.h>
#include <atomic>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <dlfcn.h>
#include <fcntl.h>
#include <sys/mman.h>
#endif

extern "C" int gt5_menu_ask_quit(void);
extern "C" int gt5_menu_sdl_ask_quit(void);

namespace {

SDL_Window* win(HWND w) { return reinterpret_cast<SDL_Window*>(w); }
HWND s_hwnd;                               // the game's window, from its first event
std::atomic<unsigned> s_buttons{0};        // mouse buttons held, SDL_BUTTON masks
int  s_mouse_x, s_mouse_y;                 // the pointer, in the window
bool s_quitting;                           // the player said Yes
bool s_asked_close;                        // the window's X was answered with the question: its SDL_QUIT goes too

// Windows' key codes for SDL's keys, by their place on the keyboard: cellPad.c reads the game's keys the same way, so a key
// chosen in the menu is the one the game then takes.
const struct { SDL_Scancode sc; int vk; } k_keys[] = {
    { SDL_SCANCODE_BACKSPACE, VK_BACK }, { SDL_SCANCODE_TAB, VK_TAB }, { SDL_SCANCODE_RETURN, VK_RETURN },
    { SDL_SCANCODE_KP_ENTER, VK_RETURN }, { SDL_SCANCODE_CAPSLOCK, VK_CAPITAL }, { SDL_SCANCODE_ESCAPE, VK_ESCAPE },
    { SDL_SCANCODE_SPACE, VK_SPACE }, { SDL_SCANCODE_PAGEUP, VK_PRIOR }, { SDL_SCANCODE_PAGEDOWN, VK_NEXT },
    { SDL_SCANCODE_END, VK_END }, { SDL_SCANCODE_HOME, VK_HOME }, { SDL_SCANCODE_LEFT, VK_LEFT }, { SDL_SCANCODE_UP, VK_UP },
    { SDL_SCANCODE_RIGHT, VK_RIGHT }, { SDL_SCANCODE_DOWN, VK_DOWN }, { SDL_SCANCODE_INSERT, VK_INSERT },
    { SDL_SCANCODE_DELETE, VK_DELETE }, { SDL_SCANCODE_KP_MULTIPLY, VK_MULTIPLY }, { SDL_SCANCODE_KP_PLUS, VK_ADD },
    { SDL_SCANCODE_KP_MINUS, VK_SUBTRACT }, { SDL_SCANCODE_KP_PERIOD, VK_DECIMAL }, { SDL_SCANCODE_KP_DIVIDE, VK_DIVIDE },
    { SDL_SCANCODE_LSHIFT, VK_LSHIFT }, { SDL_SCANCODE_RSHIFT, VK_RSHIFT }, { SDL_SCANCODE_LCTRL, VK_LCONTROL },
    { SDL_SCANCODE_RCTRL, VK_RCONTROL }, { SDL_SCANCODE_LALT, VK_LMENU }, { SDL_SCANCODE_RALT, VK_RMENU },
    { SDL_SCANCODE_SEMICOLON, VK_OEM_1 }, { SDL_SCANCODE_EQUALS, VK_OEM_PLUS }, { SDL_SCANCODE_COMMA, VK_OEM_COMMA },
    { SDL_SCANCODE_MINUS, VK_OEM_MINUS }, { SDL_SCANCODE_PERIOD, VK_OEM_PERIOD }, { SDL_SCANCODE_SLASH, VK_OEM_2 },
    { SDL_SCANCODE_GRAVE, VK_OEM_3 }, { SDL_SCANCODE_LEFTBRACKET, VK_OEM_4 }, { SDL_SCANCODE_BACKSLASH, VK_OEM_5 },
    { SDL_SCANCODE_RIGHTBRACKET, VK_OEM_6 }, { SDL_SCANCODE_APOSTROPHE, VK_OEM_7 }, { SDL_SCANCODE_NONUSBACKSLASH, VK_OEM_102 },
    { SDL_SCANCODE_KP_0, VK_NUMPAD0 },
};

int vk_of(SDL_Scancode sc)
{
    if (sc >= SDL_SCANCODE_A && sc <= SDL_SCANCODE_Z) return 'A' + (sc - SDL_SCANCODE_A);
    if (sc >= SDL_SCANCODE_1 && sc <= SDL_SCANCODE_9) return '1' + (sc - SDL_SCANCODE_1);
    if (sc == SDL_SCANCODE_0) return '0';
    if (sc >= SDL_SCANCODE_F1 && sc <= SDL_SCANCODE_F12) return VK_F1 + (sc - SDL_SCANCODE_F1);
    if (sc >= SDL_SCANCODE_F13 && sc <= SDL_SCANCODE_F24) return VK_F12 + 1 + (sc - SDL_SCANCODE_F13);
    if (sc >= SDL_SCANCODE_KP_1 && sc <= SDL_SCANCODE_KP_9) return VK_NUMPAD0 + 1 + (sc - SDL_SCANCODE_KP_1);
    for (const auto& k : k_keys) if (k.sc == sc) return k.vk;
    return 0;
}

bool held(int vk)
{
    const Uint8* now = SDL_GetKeyboardState(nullptr);
    if (!now) return false;
    if (vk == VK_SHIFT) return now[SDL_SCANCODE_LSHIFT] || now[SDL_SCANCODE_RSHIFT];
    if (vk == VK_CONTROL) return now[SDL_SCANCODE_LCTRL] || now[SDL_SCANCODE_RCTRL];
    if (vk == VK_MENU) return now[SDL_SCANCODE_LALT] || now[SDL_SCANCODE_RALT];
    const unsigned m = s_buttons.load(std::memory_order_relaxed);
    if (vk == 1) return (m & SDL_BUTTON_LMASK) != 0;
    if (vk == 2) return (m & SDL_BUTTON_RMASK) != 0;
    if (vk == 4) return (m & SDL_BUTTON_MMASK) != 0;
    if (vk < 8) return false;
    if (vk >= 'A' && vk <= 'Z') return now[SDL_SCANCODE_A + (vk - 'A')] != 0;
    if (vk >= '1' && vk <= '9') return now[SDL_SCANCODE_1 + (vk - '1')] != 0;
    if (vk == '0') return now[SDL_SCANCODE_0] != 0;
    if (vk >= VK_F1 && vk <= VK_F12) return now[SDL_SCANCODE_F1 + (vk - VK_F1)] != 0;
    if (vk > VK_F12 && vk <= VK_F24) return now[SDL_SCANCODE_F13 + (vk - VK_F12 - 1)] != 0;
    if (vk > VK_NUMPAD0 && vk <= VK_NUMPAD9) return now[SDL_SCANCODE_KP_1 + (vk - VK_NUMPAD0 - 1)] != 0;
    for (const auto& k : k_keys) if (k.vk == vk && now[k.sc]) return true;
    return false;
}

int send(UINT msg, WPARAM wp, LPARAM lp)
{
    LRESULT r = 0;
    return gt5_menu_wndproc(s_hwnd, msg, wp, lp, &r);
}
// Who has the pointer: the menu's arrow, the free camera's nothing, or nobody (then it is shown).
void cursor_ask() { if (!send(WM_SETCURSOR, (WPARAM)s_hwnd, MAKELPARAM(HTCLIENT, WM_MOUSEMOVE))) gt5mw::show_cursor(true); }

// ---- fonts --------------------------------------------------------------------------------------------
// A file Dear ImGui's rasteriser (stb_truetype) can read: TrueType or OpenType outlines, not a web font, not one with
// variable CFF2 outlines only. It stops the program on anything else, so it is looked at first.
unsigned be32(const unsigned char* p) { return (unsigned)p[0] << 24 | (unsigned)p[1] << 16 | (unsigned)p[2] << 8 | p[3]; }
bool font_ok(const unsigned char* d, size_t n, int face)
{
    size_t at = 0;
    if (n < 12) return false;
    if (!memcmp(d, "ttcf", 4)) {
        if (face < 0 || (unsigned)face >= be32(d + 8) || n < 16u + 4u * (size_t)face) return false;
        at = be32(d + 12 + 4 * (size_t)face);
    } else if (face) return false;
    if (at + 12 > n) return false;
    const unsigned v = be32(d + at), tables = (unsigned)d[at + 4] << 8 | d[at + 5];
    if ((v != 0x00010000u && v != 0x4F54544Fu && v != 0x74727565u) || at + 12 + 16u * (size_t)tables > n) return false;
    bool outlines = false, map = false, head = false;
    for (unsigned i = 0; i < tables; i++) {
        const unsigned char* t = d + at + 12 + 16u * (size_t)i;
        if ((size_t)be32(t + 8) + be32(t + 12) > n) return false;
        if (!memcmp(t, "glyf", 4) || !memcmp(t, "CFF ", 4)) outlines = true;
        if (!memcmp(t, "cmap", 4)) map = true;
        if (!memcmp(t, "head", 4)) head = true;
    }
    return outlines && map && head;
}
bool font_file(const char* path, int face, void** data, size_t* size)
{
#ifdef _WIN32
    FILE* f = fopen(path, "rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END);
    const long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    void* p = n > 0 ? malloc((size_t)n) : nullptr;
    const bool ok = p && fread(p, 1, (size_t)n, f) == (size_t)n && font_ok((const unsigned char*)p, (size_t)n, face);
    fclose(f);
    if (!ok) { free(p); return false; }
#else
    const int fd = open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0) return false;
    struct stat st;
    const off_t n = fstat(fd, &st) == 0 ? st.st_size : 0;
    void* p = n > 0 ? mmap(nullptr, (size_t)n, PROT_READ, MAP_PRIVATE, fd, 0) : MAP_FAILED;
    close(fd);
    if (p == MAP_FAILED) return false;
    if (!font_ok((const unsigned char*)p, (size_t)n, face)) { munmap(p, (size_t)n); return false; }
#endif
    *data = p;
    *size = (size_t)n;
    return true;
}

#ifndef _WIN32
// The best match of the system's own font list, through libfontconfig.so.1 (every desktop and SteamOS has it).
bool font_match(const char* pattern, char* path, size_t cap, int* face)
{
    typedef unsigned char C8;
    static void* lib;
    static void* cfg;
    static bool tried;
    static void* (*parse)(const C8*);
    static int   (*subst)(void*, void*, int);
    static void  (*defaults)(void*);
    static void* (*match)(void*, void*, int*);
    static int   (*get_str)(const void*, const char*, int, C8**);
    static int   (*get_int)(const void*, const char*, int, int*);
    static void  (*destroy)(void*);
    if (!tried) {
        tried = true;
        lib = dlopen("libfontconfig.so.1", RTLD_NOW | RTLD_LOCAL);
        if (lib) {
            void* (*init)(void);
            *(void**)&init = dlsym(lib, "FcInitLoadConfigAndFonts");
            *(void**)&parse = dlsym(lib, "FcNameParse");
            *(void**)&subst = dlsym(lib, "FcConfigSubstitute");
            *(void**)&defaults = dlsym(lib, "FcDefaultSubstitute");
            *(void**)&match = dlsym(lib, "FcFontMatch");
            *(void**)&get_str = dlsym(lib, "FcPatternGetString");
            *(void**)&get_int = dlsym(lib, "FcPatternGetInteger");
            *(void**)&destroy = dlsym(lib, "FcPatternDestroy");
            if (init && parse && subst && defaults && match && get_str && get_int && destroy) cfg = init();
        }
    }
    if (!cfg) return false;
    void* p = parse((const C8*)pattern);
    if (!p) return false;
    subst(cfg, p, 0);                      // FcMatchPattern
    defaults(p);
    int res = 0;
    void* m = match(cfg, p, &res);
    destroy(p);
    if (!m) return false;
    C8* file = nullptr;
    *face = 0;
    const bool ok = get_str(m, "file", 0, &file) == 0 && file && strlen((const char*)file) < cap;
    if (ok) snprintf(path, cap, "%s", (const char*)file);
    int i = 0;
    if (ok && get_int(m, "index", 0, &i) == 0) *face = i & 0xFFFF;     // the upper half names a variable font's instance
    destroy(m);
    return ok;
}
#endif

}  // namespace

namespace gt5mw {

short GetKeyState(int vk) { return held(vk) ? (short)0x8000 : (short)0; }
short GetAsyncKeyState(int vk) { return held(vk) ? (short)0x8000 : (short)0; }
HWND GetForegroundWindow() { return reinterpret_cast<HWND>(SDL_GetKeyboardFocus()); }
BOOL GetClientRect(HWND w, RECT* r)
{
    int cw = 0, ch = 0;
    if (!w) return FALSE;
    SDL_GetWindowSize(win(w), &cw, &ch);
    r->left = r->top = 0;
    r->right = cw; r->bottom = ch;
    return TRUE;
}
// Places are the window's everywhere here: "the screen" is the window.
BOOL ClientToScreen(HWND, POINT*) { return TRUE; }
BOOL GetCursorPos(POINT* p) { p->x = s_mouse_x; p->y = s_mouse_y; return TRUE; }
BOOL SetCursorPos(int, int) { return TRUE; }      // SDL's relative mode has no place to go back to
HWND WindowFromPoint(POINT) { return reinterpret_cast<HWND>(SDL_GetMouseFocus()); }
BOOL ClipCursor(const RECT* r)
{
    const SDL_bool want = r ? SDL_TRUE : SDL_FALSE;
    if (SDL_GetRelativeMouseMode() != want) SDL_SetRelativeMouseMode(want);
    return TRUE;
}
static bool s_captured;
HWND SetCapture(HWND) { SDL_CaptureMouse(SDL_TRUE); s_captured = true; return nullptr; }
HWND GetCapture() { return s_captured ? s_hwnd : nullptr; }
BOOL ReleaseCapture() { SDL_CaptureMouse(SDL_FALSE); s_captured = false; return TRUE; }
void show_cursor(bool on) { if ((SDL_ShowCursor(SDL_QUERY) == SDL_ENABLE) != on) SDL_ShowCursor(on ? SDL_ENABLE : SDL_DISABLE); }

BOOL PostMessageW(HWND w, UINT msg, WPARAM, LPARAM)
{
    if (!s_hwnd) s_hwnd = w;
    if (msg == WM_SETCURSOR) cursor_ask();
    if (msg == GT5_MENU_QUIT_MSG && !s_quitting) {   // the question's Yes: the settings written, and the game ends as when its window closes
        s_quitting = true;
        fprintf(stderr, "[quit] the player quit\n");
        if (gt5_settings_dirty()) gt5_settings_save();
        SDL_Event e;
        memset(&e, 0, sizeof e);
        e.type = SDL_QUIT;
        SDL_PushEvent(&e);
    }
    return TRUE;
}

// The screen's own dots per inch, as large text as Windows would recommend for it: 96 for a screen that doesn't say, or
// says less, at most twice that (a Steam Deck's 215 on seven inches).
UINT window_dpi(HWND w)
{
    float d = 0.0f;
    const int i = w ? SDL_GetWindowDisplayIndex(win(w)) : -1;
    if (i < 0 || SDL_GetDisplayDPI(i, &d, nullptr, nullptr) != 0 || !(d > 96.0f)) return 96;
    return d > 192.0f ? 192 : (UINT)(d + 0.5f);
}

// The window's mode and size, as GT5_LAUNCH_WINDOW and PS3_WINDOW_SIZE have them now (0 x 0: no size asked for). The renderer
// hears of the new size as an event (rsx_vulkan_backend.c, vk_window_resized).
void window_mode(HWND w, const char* mode, unsigned width, unsigned height, bool mode_changed)
{
    SDL_Window* const sw = win(w);
    if (!sw) return;
    const Uint32 f = SDL_GetWindowFlags(sw);
    const bool full = (f & SDL_WINDOW_FULLSCREEN_DESKTOP) == SDL_WINDOW_FULLSCREEN_DESKTOP;
    if (!strcmp(mode, "borderless")) {
        if (!full && SDL_SetWindowFullscreen(sw, SDL_WINDOW_FULLSCREEN_DESKTOP) != 0) fprintf(stderr, "[win] no full screen: %s\n", SDL_GetError());
        return;
    }
    if (full) SDL_SetWindowFullscreen(sw, 0);                       // back to the size it had
    if (!strcmp(mode, "max")) { SDL_MaximizeWindow(sw); return; }
    if (f & SDL_WINDOW_MAXIMIZED && (mode_changed || width)) SDL_RestoreWindow(sw);
    if (width && (!full || !mode_changed)) SDL_SetWindowSize(sw, (int)width, (int)height);
}

bool screen_mode(HWND w, int* width, int* height, int* hz)
{
    SDL_DisplayMode m;
    const int i = w ? SDL_GetWindowDisplayIndex(win(w)) : 0;
    if (SDL_GetDesktopDisplayMode(i < 0 ? 0 : i, &m) != 0) return false;
    *width = m.w; *height = m.h; *hz = m.refresh_rate;
    return true;
}

bool font_open(int which, void** data, size_t* size, int* face)
{
#ifndef _WIN32
    static const char* const want[5] = { "Noto Sans,Segoe UI,DejaVu Sans,sans-serif:weight=80:slant=0:scalable=true",
                                         "sans-serif:charset=2715 25b3 25a1 25cb 25c0 25b6:scalable=true",
                                         "sans-serif:lang=zh-cn:scalable=true", "sans-serif:lang=ko:scalable=true",
                                         "Noto Sans,Segoe UI,DejaVu Sans,sans-serif:weight=180:slant=0:scalable=true" };
    char path[1024];
    if (font_match(want[which], path, sizeof path, face) && font_file(path, *face, data, size)) {
        fprintf(stderr, "[menu] font: %s\n", path);
        return true;
    }
    // without fontconfig, or with a file the menu can't read: where the usual ones are
    static const char* const files[][2] = {
        { "0", "/usr/share/fonts/noto/NotoSans-Regular.ttf" }, { "0", "/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf" },
        { "0", "/usr/share/fonts/google-noto/NotoSans-Regular.ttf" }, { "0", "/usr/share/fonts/TTF/DejaVuSans.ttf" },
        { "0", "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf" }, { "0", "/usr/share/fonts/dejavu-sans-fonts/DejaVuSans.ttf" },
        { "0", "/usr/share/fonts/truetype/liberation/LiberationSans-Regular.ttf" }, { "0", "/usr/share/fonts/liberation/LiberationSans-Regular.ttf" },
        { "1", "/usr/share/fonts/TTF/DejaVuSans.ttf" }, { "1", "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf" },
        { "2", "/usr/share/fonts/noto-cjk/NotoSansCJK-Regular.ttc" }, { "2", "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc" },
        { "4", "/usr/share/fonts/noto/NotoSans-SemiBold.ttf" }, { "4", "/usr/share/fonts/truetype/noto/NotoSans-Bold.ttf" },
        { "4", "/usr/share/fonts/google-noto/NotoSans-SemiBold.ttf" }, { "4", "/usr/share/fonts/TTF/DejaVuSans-Bold.ttf" },
        { "4", "/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf" }, { "4", "/usr/share/fonts/dejavu-sans-fonts/DejaVuSans-Bold.ttf" },
        { "3", "/usr/share/fonts/noto-cjk/NotoSansCJK-Regular.ttc" }, { "3", "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc" },
    };
    *face = 0;
    for (const auto& f : files)
        if (f[0][0] - '0' == which && font_file(f[1], 0, data, size)) { fprintf(stderr, "[menu] font: %s\n", f[1]); return true; }
    if (!which) fprintf(stderr, "[menu] no font of the system's could be read: the menu has a plain one of its own, without Chinese\n");
    return false;
#else   // the test on Windows
    static const char* const files[5] = { "C:/Windows/Fonts/segoeui.ttf", "C:/Windows/Fonts/seguisym.ttf", "C:/Windows/Fonts/msyh.ttc", "C:/Windows/Fonts/malgun.ttf", "C:/Windows/Fonts/seguisb.ttf" };
    *face = 0;
    return font_file(files[which], 0, data, size);
#endif
}
void font_close(void* data, size_t size)
{
#ifdef _WIN32
    (void)size;
    free(data);
#else
    munmap(data, size);
#endif
}

}  // namespace gt5mw

// ---- the window's events ------------------------------------------------------------------------------
// One event of the game's window: 1 = the menu took it, the caller does nothing with it.
extern "C" int gt5_menu_sdl_event(const void* sdl_event)
{
    const SDL_Event& e = *(const SDL_Event*)sdl_event;
    const auto ours = [](Uint32 id) {
        SDL_Window* const w = SDL_GetWindowFromID(id);
        if (!w) return false;
        if (!s_hwnd) s_hwnd = reinterpret_cast<HWND>(w);
        return win(s_hwnd) == w;
    };
    switch (e.type) {
    case SDL_KEYDOWN: case SDL_KEYUP: {
        const int vk = ours(e.key.windowID) ? vk_of(e.key.keysym.scancode) : 0;
        if (!vk) return 0;
        const bool down = e.type == SDL_KEYDOWN, alt = (e.key.keysym.mod & KMOD_LALT) != 0;
        LPARAM lp = 1 | (e.key.repeat ? (LPARAM)1 << 30 : 0) | (alt ? (LPARAM)1 << 29 : 0);
        if (e.key.keysym.scancode == SDL_SCANCODE_KP_ENTER) lp |= (LPARAM)KF_EXTENDED << 16;
        return send(down ? (alt ? WM_SYSKEYDOWN : WM_KEYDOWN) : (alt ? WM_SYSKEYUP : WM_KEYUP), (WPARAM)vk, lp);
    }
    case SDL_MOUSEMOTION: {
        if (!ours(e.motion.windowID)) return 0;
        int x = e.motion.x, y = e.motion.y;
        s_mouse_x = x; s_mouse_y = y;
        s_buttons.store(e.motion.state, std::memory_order_relaxed);
        if (SDL_GetRelativeMouseMode()) {            // the free camera: from the window's middle, where Windows' pointer is put back to
            SDL_GetWindowSize(win(s_hwnd), &x, &y);
            x = x / 2 + e.motion.xrel; y = y / 2 + e.motion.yrel;
        }
        const int took = send(WM_MOUSEMOVE, 0, MAKELPARAM((short)x, (short)y));
        cursor_ask();
        return took;
    }
    case SDL_MOUSEBUTTONDOWN: case SDL_MOUSEBUTTONUP: {
        if (!ours(e.button.windowID)) return 0;
        const bool down = e.type == SDL_MOUSEBUTTONDOWN;
        const unsigned bit = SDL_BUTTON(e.button.button);
        if (down) s_buttons |= bit; else s_buttons &= ~bit;
        const LPARAM lp = MAKELPARAM((short)e.button.x, (short)e.button.y);
        switch (e.button.button) {
        case SDL_BUTTON_LEFT:   return send(down ? WM_LBUTTONDOWN : WM_LBUTTONUP, 0, lp);
        case SDL_BUTTON_RIGHT:  return send(down ? WM_RBUTTONDOWN : WM_RBUTTONUP, 0, lp);
        case SDL_BUTTON_MIDDLE: return send(down ? WM_MBUTTONDOWN : WM_MBUTTONUP, 0, lp);
        case SDL_BUTTON_X1:     return send(down ? WM_XBUTTONDOWN : WM_XBUTTONUP, (WPARAM)1 << 16, lp);
        case SDL_BUTTON_X2:     return send(down ? WM_XBUTTONDOWN : WM_XBUTTONUP, (WPARAM)2 << 16, lp);
        default:                return 0;
        }
    }
    case SDL_MOUSEWHEEL: {
        if (!ours(e.wheel.windowID) || !e.wheel.y) return 0;
        const int y = e.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -e.wheel.y : e.wheel.y;
        return send(WM_MOUSEWHEEL, (WPARAM)(UINT)((unsigned)(unsigned short)(short)(y * WHEEL_DELTA) << 16), 0);
    }
    case SDL_WINDOWEVENT:
        if (!ours(e.window.windowID)) return 0;
        switch (e.window.event) {
        case SDL_WINDOWEVENT_SIZE_CHANGED:
            return send(WM_SIZE, 0, MAKELPARAM(e.window.data1, e.window.data2));
        case SDL_WINDOWEVENT_FOCUS_GAINED: return send(WM_SETFOCUS, 0, 0);
        case SDL_WINDOWEVENT_FOCUS_LOST:   s_buttons = 0; return send(WM_KILLFOCUS, 0, 0);
        case SDL_WINDOWEVENT_CLOSE:        // the window's X: "Quit the game?" first, as on Windows; asked twice, or not to be shown: it closes
            if (!s_quitting && gt5_menu_sdl_ask_quit()) { s_asked_close = true; return 1; }
            return 0;
        default: return 0;
        }
    case SDL_QUIT:                         // SDL sends one after the last window's close; a signal (Ctrl+C) sends only this
        if (s_asked_close) { s_asked_close = false; return 1; }
        return 0;
    default:
        return 0;
    }
}

// Esc with the menu closed, or the window's X: 1 when the overlay asks "Quit the game?" now (its Yes ends the game).
extern "C" int gt5_menu_sdl_ask_quit(void)
{
    const char* e = getenv("PS3_QUIT_OVERLAY");
    return !s_quitting && !(e && e[0] == '0' && !e[1]) && gt5_menu_ask_quit() == 1;
}

// ---- what only Direct3D 12 has so far -------------------------------------------------------------------
namespace gt5m {
bool photo_key(unsigned, bool) { return false; }
bool photo_take_key() { return false; }
void photo_pad(bool, unsigned) {}
bool photo_panel_shown() { return false; }
void photo_shot_framed(const std::filesystem::path&, const uint8_t*, unsigned, unsigned) {}   // borders and captions: Windows only
void ui_build_photo() {}
bool campath_key(unsigned, bool, bool) { return false; }
void campath_frame() {}
}

#endif   // GT5_MENU_IS_SDL
