// gt5_menu_win.h - the window calls the in-game menu makes, on Windows and everywhere else.
//
// On Windows this is <windows.h> and <d3d12.h>, as the menu's files have always used them. On Linux the same few names
// exist here: the window messages the menu understands, the key codes, and the calls it makes for the keyboard, the
// pointer and the window, each with an SDL2 body in gt5_menu_sdl.cpp. That file also turns the window's SDL events into
// those messages, so gt5_menu.cpp and the pages are the same code on both. The locks, clocks and atomics come from the
// runtime's win32_compat.h.
//
// GT5_MENU_SDL on Windows: the SDL side built there, for its test (GT5/linux/test_menu_sdl.cpp).
#pragma once

#if defined(_WIN32) && !defined(GT5_MENU_SDL)

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <d3d12.h>

#else
#define GT5_MENU_IS_SDL 1
#include <stddef.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#define NOUSER                         // its window half stays out: the one below is used, as on Linux
#include <windows.h>
#else
#include <stdint.h>
#include <strings.h>
#include "win32_compat.h"

typedef struct SDL_Window* HWND;       // the game's window, SDL's
typedef uintptr_t WPARAM;
typedef intptr_t  LPARAM;
typedef intptr_t  LRESULT;
struct RECT  { LONG left, top, right, bottom; };
struct POINT { LONG x, y; };
#define LOWORD(l) ((WORD)((uintptr_t)(l) & 0xFFFFu))
#define HIWORD(l) ((WORD)(((uintptr_t)(l) >> 16) & 0xFFFFu))
#define _stricmp  strcasecmp
#define _strnicmp strncasecmp
#endif

#define MAKELPARAM(lo, hi) ((LPARAM)(((unsigned)(WORD)(lo)) | ((unsigned)(WORD)(hi) << 16)))
#define GET_WHEEL_DELTA_WPARAM(w) ((short)HIWORD(w))
#define GET_XBUTTON_WPARAM(w) HIWORD(w)
static inline BOOL OffsetRect(RECT* r, int dx, int dy) { r->left += dx; r->right += dx; r->top += dy; r->bottom += dy; return TRUE; }
extern "C" int gt5_menu_wndproc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp, LRESULT* result);   // gt5_menu.cpp, as gt5_menu.h has it for Windows

enum {
    WM_SIZE = 0x0005, WM_SETFOCUS = 0x0007, WM_KILLFOCUS = 0x0008, WM_SETCURSOR = 0x0020,
    WM_KEYDOWN = 0x0100, WM_KEYUP = 0x0101, WM_CHAR = 0x0102, WM_DEADCHAR = 0x0103,
    WM_SYSKEYDOWN = 0x0104, WM_SYSKEYUP = 0x0105, WM_SYSCHAR = 0x0106, WM_SYSCOMMAND = 0x0112,
    WM_MOUSEMOVE = 0x0200, WM_LBUTTONDOWN = 0x0201, WM_LBUTTONUP = 0x0202, WM_LBUTTONDBLCLK = 0x0203,
    WM_RBUTTONDOWN = 0x0204, WM_RBUTTONUP = 0x0205, WM_RBUTTONDBLCLK = 0x0206,
    WM_MBUTTONDOWN = 0x0207, WM_MBUTTONUP = 0x0208, WM_MBUTTONDBLCLK = 0x0209, WM_MOUSEWHEEL = 0x020A,
    WM_XBUTTONDOWN = 0x020B, WM_XBUTTONUP = 0x020C, WM_XBUTTONDBLCLK = 0x020D, WM_APP = 0x8000
};
enum { SIZE_MINIMIZED = 1, HTCLIENT = 1, WHEEL_DELTA = 120, XBUTTON1 = 1, KF_EXTENDED = 0x0100, SC_KEYMENU = 0xF100 };
enum {
    VK_LBUTTON = 0x01, VK_RBUTTON = 0x02, VK_CANCEL = 0x03, VK_MBUTTON = 0x04, VK_XBUTTON1 = 0x05, VK_XBUTTON2 = 0x06,
    VK_BACK = 0x08, VK_TAB = 0x09, VK_RETURN = 0x0D, VK_SHIFT = 0x10, VK_CONTROL = 0x11, VK_MENU = 0x12, VK_CAPITAL = 0x14,
    VK_ESCAPE = 0x1B, VK_SPACE = 0x20, VK_PRIOR = 0x21, VK_NEXT = 0x22, VK_END = 0x23, VK_HOME = 0x24,
    VK_LEFT = 0x25, VK_UP = 0x26, VK_RIGHT = 0x27, VK_DOWN = 0x28, VK_INSERT = 0x2D, VK_DELETE = 0x2E,
    VK_NUMPAD0 = 0x60, VK_NUMPAD9 = 0x69, VK_MULTIPLY = 0x6A, VK_ADD = 0x6B, VK_SUBTRACT = 0x6D, VK_DECIMAL = 0x6E, VK_DIVIDE = 0x6F,
    VK_F1 = 0x70, VK_F4 = 0x73, VK_F5 = 0x74, VK_F6 = 0x75, VK_F7 = 0x76, VK_F8 = 0x77, VK_F9 = 0x78, VK_F10 = 0x79,
    VK_F11 = 0x7A, VK_F12 = 0x7B, VK_F24 = 0x87,
    VK_LSHIFT = 0xA0, VK_RSHIFT = 0xA1, VK_LCONTROL = 0xA2, VK_RCONTROL = 0xA3, VK_LMENU = 0xA4, VK_RMENU = 0xA5,
    VK_OEM_1 = 0xBA, VK_OEM_PLUS = 0xBB, VK_OEM_COMMA = 0xBC, VK_OEM_MINUS = 0xBD, VK_OEM_PERIOD = 0xBE, VK_OEM_2 = 0xBF,
    VK_OEM_3 = 0xC0, VK_OEM_4 = 0xDB, VK_OEM_5 = 0xDC, VK_OEM_6 = 0xDD, VK_OEM_7 = 0xDE, VK_OEM_102 = 0xE2
};

namespace gt5mw {   // gt5_menu_sdl.cpp

short GetKeyState(int vk);             // < 0: held
short GetAsyncKeyState(int vk);        // the same (any thread)
HWND  GetForegroundWindow();           // the game's window while it has the keyboard, else null
BOOL  GetClientRect(HWND w, RECT* r);
BOOL  ClientToScreen(HWND w, POINT* p);
BOOL  GetCursorPos(POINT* p);
BOOL  SetCursorPos(int x, int y);
HWND  WindowFromPoint(POINT p);
BOOL  ClipCursor(const RECT* r);       // a rectangle: the pointer is the free camera's alone (SDL's relative mode); null: let go
HWND  SetCapture(HWND w);
HWND  GetCapture();
BOOL  ReleaseCapture();
BOOL  PostMessageW(HWND w, UINT msg, WPARAM wp, LPARAM lp);   // WM_SETCURSOR and GT5_MENU_QUIT_MSG, all the menu posts
void  show_cursor(bool on);
UINT  window_dpi(HWND w);              // 96 = 100 %
void window_mode(HWND w, const char* mode, unsigned width, unsigned height, bool mode_changed);
bool  screen_mode(HWND w, int* width, int* height, int* hz);   // the screen the window is on
// A font file of the system's: which 0 the menu's own, 1 symbols, 2 Chinese and Japanese, 3 Korean, 4 its semibold. Its bytes (kept until
// font_close) and the face in it.
bool  font_open(int which, void** data, size_t* size, int* face);
void  font_close(void* data, size_t size);

}  // namespace gt5mw

using namespace gt5mw;

#endif   // SDL
