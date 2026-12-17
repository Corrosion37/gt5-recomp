// gt5_photo_file.cpp - [photo] [plook] writing pictures (see gt5_photo_file.h). UTF-8.
//
// The framed copy is drawn on the CPU after the picture was read back, on the thread that writes the files:
// the crop is a copy of part of the rows, the border a fill around them, and the caption is drawn by Windows
// (GDI, the "Segoe UI" font, which brings other scripts' fonts along by itself) into the same picture.
#include "gt5_photo_file.h"

#include <wincodec.h>
#include <stdio.h>
#include <string.h>
#include <vector>

#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "user32.lib")

namespace gt5photofile {

namespace {

// The shape of a crop, width over height (0 = none).
double crop_aspect(int crop)
{
    switch (crop) {
    case CROP_4_5: return 4.0 / 5.0;
    case CROP_1_1: return 1.0;
    case CROP_3_2: return 3.0 / 2.0;
    case CROP_16_9: return 16.0 / 9.0;
    case CROP_21_9: return 21.0 / 9.0;
    case CROP_9_16: return 9.0 / 16.0;
    default: return 0.0;
    }
}

std::wstring wide(const char* s)
{
    if (!s || !*s) return std::wstring();
    // settings.bat is UTF-8 (the launcher and the menu write it so); a line typed in another code page by hand is
    // read in Windows' own, as the screenshot folder's name is.
    UINT cp = CP_UTF8;
    int n = MultiByteToWideChar(cp, MB_ERR_INVALID_CHARS, s, -1, nullptr, 0);
    if (n <= 0) { cp = CP_ACP; n = MultiByteToWideChar(cp, 0, s, -1, nullptr, 0); }
    if (n <= 1) return std::wstring();
    std::wstring w((size_t)n - 1, L'\0');
    MultiByteToWideChar(cp, 0, s, -1, &w[0], n);
    return w;
}

// One WIC PNG file from rows in a pixel format WIC's PNG encoder takes as it is.
bool write_png(const std::filesystem::path& file, const void* rows, unsigned w, unsigned h, unsigned stride,
               const WICPixelFormatGUID& want)
{
    const HRESULT co = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    IWICImagingFactory* fac = nullptr;
    IWICStream* stream = nullptr;
    IWICBitmapEncoder* enc = nullptr;
    IWICBitmapFrameEncode* frame = nullptr;
    IPropertyBag2* props = nullptr;
    WICPixelFormatGUID fmt = want;
    const UINT64 size = (UINT64)stride * h;
    bool ok = size > 0 && size < 0xFFFFFFFFull &&
              SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&fac))) &&
              SUCCEEDED(fac->CreateStream(&stream)) &&
              SUCCEEDED(stream->InitializeFromFilename(file.c_str(), GENERIC_WRITE)) &&
              SUCCEEDED(fac->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc)) &&
              SUCCEEDED(enc->Initialize(stream, WICBitmapEncoderNoCache)) &&
              SUCCEEDED(enc->CreateNewFrame(&frame, &props)) &&
              SUCCEEDED(frame->Initialize(props)) &&
              SUCCEEDED(frame->SetSize(w, h)) &&
              SUCCEEDED(frame->SetPixelFormat(&fmt)) &&
              IsEqualGUID(fmt, want) &&
              SUCCEEDED(frame->WritePixels(h, stride, (UINT)size, (BYTE*)const_cast<void*>(rows))) &&
              SUCCEEDED(frame->Commit()) &&
              SUCCEEDED(enc->Commit());
    if (props) props->Release();
    if (frame) frame->Release();
    if (enc) enc->Release();
    if (stream) stream->Release();
    if (fac) fac->Release();
    if (SUCCEEDED(co)) CoUninitialize();
    if (!ok) {
        std::error_code ec;
        std::filesystem::remove(file, ec);   // no half-written picture
    }
    return ok;
}

// The date (and time) a picture was taken, in the player's own way of writing dates.
std::wstring date_text(const SYSTEMTIME& t)
{
    wchar_t d[96] = L"", tm[48] = L"";
    if (!GetDateFormatEx(LOCALE_NAME_USER_DEFAULT, 0, &t, L"d MMMM yyyy", d, 96, nullptr))
        swprintf(d, 96, L"%04u-%02u-%02u", t.wYear, t.wMonth, t.wDay);
    if (!GetTimeFormatEx(LOCALE_NAME_USER_DEFAULT, TIME_NOSECONDS, &t, nullptr, tm, 48))
        swprintf(tm, 48, L"%02u:%02u", t.wHour, t.wMinute);
    return std::wstring(d) + L"  " + tm;
}

// Text drawn into rows of blue, green, red bytes (w x h) inside a box, in a colour, by GDI. align: DT_LEFT or
// DT_RIGHT. shadow: a dark copy one step down and right first (text over the picture itself).
void draw_text(std::string* px, unsigned w, unsigned h, const std::wstring& text, int height_px, RECT box, UINT align,
               COLORREF colour, bool shadow, int weight)
{
    if (text.empty() || height_px < 6) return;
    BITMAPINFO bi = {};
    bi.bmiHeader.biSize = sizeof bi.bmiHeader;
    bi.bmiHeader.biWidth = (LONG)w;
    bi.bmiHeader.biHeight = -(LONG)h;           // top-down, as the rows are
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void* bits = nullptr;
    HDC dc = CreateCompatibleDC(nullptr);
    HBITMAP bmp = dc ? CreateDIBSection(dc, &bi, DIB_RGB_COLORS, &bits, nullptr, 0) : nullptr;
    if (!dc || !bmp || !bits) {
        if (bmp) DeleteObject(bmp);
        if (dc) DeleteDC(dc);
        return;
    }
    uint8_t* q = (uint8_t*)bits;
    const uint8_t* p = (const uint8_t*)px->data();
    for (size_t i = 0, n = (size_t)w * h; i < n; i++, p += 3, q += 4) { q[0] = p[0]; q[1] = p[1]; q[2] = p[2]; q[3] = 0; }
    HGDIOBJ old_bmp = SelectObject(dc, bmp);
    HFONT font = CreateFontW(-height_px, 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_TT_PRECIS,
                             CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Segoe UI");
    HGDIOBJ old_font = font ? SelectObject(dc, font) : nullptr;
    SetBkMode(dc, TRANSPARENT);
    const UINT fmt = align | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_END_ELLIPSIS;
    if (shadow) {
        const int o = height_px / 14 > 1 ? height_px / 14 : 1;
        RECT sb = box;
        OffsetRect(&sb, o, o);
        SetTextColor(dc, RGB(0, 0, 0));
        DrawTextW(dc, text.c_str(), (int)text.size(), &sb, fmt);
    }
    SetTextColor(dc, colour);
    DrawTextW(dc, text.c_str(), (int)text.size(), &box, fmt);
    GdiFlush();
    q = (uint8_t*)bits;
    uint8_t* d = (uint8_t*)&(*px)[0];
    for (size_t i = 0, n = (size_t)w * h; i < n; i++, d += 3, q += 4) { d[0] = q[0]; d[1] = q[1]; d[2] = q[2]; }
    if (old_font) SelectObject(dc, old_font);
    if (font) DeleteObject(font);
    SelectObject(dc, old_bmp);
    DeleteObject(bmp);
    DeleteDC(dc);
}

}  // namespace

std::string utf8(const std::wstring& w)
{
    if (w.empty()) return std::string();
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string out((size_t)(n > 0 ? n : 0), '\0');
    if (n > 0) WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), &out[0], n, nullptr, nullptr);
    return out;
}

bool look_from_settings(const char* crop, const char* border, const char* caption, Look* out)
{
    Look l;
    const char* c = crop ? crop : "";
    if (!strcmp(c, "4:5")) l.crop = CROP_4_5;
    else if (!strcmp(c, "1:1")) l.crop = CROP_1_1;
    else if (!strcmp(c, "3:2")) l.crop = CROP_3_2;
    else if (!strcmp(c, "16:9")) l.crop = CROP_16_9;
    else if (!strcmp(c, "21:9")) l.crop = CROP_21_9;
    else if (!strcmp(c, "9:16")) l.crop = CROP_9_16;
    const char* b = border ? border : "";
    if (!_stricmp(b, "white")) l.border = BORDER_WHITE;
    else if (!_stricmp(b, "black")) l.border = BORDER_BLACK;
    else if (!_stricmp(b, "gallery")) l.border = BORDER_GALLERY;
    const char* t = caption ? caption : "";
    while (*t == ' ') t++;
    if (!_stricmp(t, "date")) l.caption_date = true;
    else if (*t) l.caption = wide(t);
    if (out) *out = l;
    return l.any();
}

void crop_rect(int crop, unsigned w, unsigned h, unsigned* x, unsigned* y, unsigned* cw, unsigned* ch)
{
    const double a = crop_aspect(crop);
    unsigned rw = w, rh = h;
    if (a > 0.0 && w && h) {
        if ((double)w / (double)h > a) rw = (unsigned)((double)h * a + 0.5);   // wider than the shape: cut the sides
        else rh = (unsigned)((double)w / a + 0.5);                             // taller: cut top and bottom
        if (rw < 1) rw = 1;
        if (rh < 1) rh = 1;
        if (rw > w) rw = w;
        if (rh > h) rh = h;
    }
    *x = (w - rw) / 2;
    *y = (h - rh) / 2;
    *cw = rw;
    *ch = rh;
}

std::wstring caption_text(const Look& look, const SYSTEMTIME& when)
{
    if (look.caption_date) return date_text(when);
    std::wstring t = look.caption;
    const size_t at = t.find(L"{date}");
    if (at != std::wstring::npos) t.replace(at, 6, date_text(when));
    return t;
}

bool free_name(const std::filesystem::path& folder, const SYSTEMTIME& t, const wchar_t* suffix, std::filesystem::path* out)
{
    std::error_code ec;
    std::filesystem::create_directories(folder, ec);
    if (!std::filesystem::is_directory(folder, ec)) return false;
    if (!suffix) suffix = L"";
    for (int n = 1; n < 1000; n++) {
        wchar_t name[120];
        if (n == 1)
            swprintf(name, 120, L"GT5_%04u-%02u-%02u_%02u-%02u-%02u%s.png", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, suffix);
        else
            swprintf(name, 120, L"GT5_%04u-%02u-%02u_%02u-%02u-%02u%s_%d.png", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond, suffix, n);
        const auto p = folder / name;
        if (!std::filesystem::exists(p, ec)) { *out = p; return true; }
    }
    return false;
}

bool write_png8(const std::filesystem::path& file, const uint8_t* bgr, unsigned w, unsigned h)
{
    return bgr && w && h && write_png(file, bgr, w, h, w * 3, GUID_WICPixelFormat24bppBGR);
}

bool write_png16(const std::filesystem::path& file, const uint16_t* rgb16, unsigned w, unsigned h)
{
    return rgb16 && w && h && write_png(file, rgb16, w, h, w * 6, GUID_WICPixelFormat48bppRGB);
}

bool frame(const Look& look, const uint8_t* bgr, unsigned w, unsigned h, const SYSTEMTIME& when, std::string* out,
           unsigned* ow, unsigned* oh)
{
    if (!bgr || !w || !h || !out) return false;
    unsigned cx, cy, cw, ch;
    crop_rect(look.crop, w, h, &cx, &cy, &cw, &ch);
    const std::wstring text = caption_text(look, when);
    const unsigned long_side = cw > ch ? cw : ch, short_side = cw < ch ? cw : ch;
    // The border around the picture, and where the caption goes: in the border's bottom (made taller for it),
    // or on the picture itself in its bottom right corner when there is no border.
    unsigned side = 0, top = 0, bottom = 0;
    int text_px = (int)(short_side * 0.028 + 0.5);
    if (text_px < 12) text_px = 12;
    uint8_t fill = 0;
    COLORREF ink = RGB(255, 255, 255);
    switch (look.border) {
    case BORDER_WHITE:
    case BORDER_BLACK:
        side = top = bottom = (unsigned)(long_side * 0.025 + 0.5);
        if (!text.empty()) bottom = side + (unsigned)(text_px * 1.9);
        fill = look.border == BORDER_WHITE ? 255 : 0;
        ink = look.border == BORDER_WHITE ? RGB(60, 60, 60) : RGB(225, 225, 225);
        break;
    case BORDER_GALLERY:   // a print on a white mat: wide margins, the caption small and dark in the deeper bottom
        side = top = (unsigned)(long_side * 0.05 + 0.5);
        bottom = side * 3;
        fill = 246;
        ink = RGB(70, 70, 70);
        break;
    default:
        break;
    }
    const uint64_t W = (uint64_t)cw + 2ull * side, H = (uint64_t)ch + top + bottom;
    if (W > 32768 || H > 32768) return false;
    try { out->assign((size_t)(W * H * 3), (char)fill); } catch (...) { return false; }
    for (unsigned y = 0; y < ch; y++)
        memcpy(&(*out)[(size_t)(((y + top) * W + side) * 3)], bgr + ((size_t)(y + cy) * w + cx) * 3, (size_t)cw * 3);
    if (!text.empty()) {
        RECT box;
        if (look.border == BORDER_NONE) {
            const int m = text_px;
            box = { (LONG)side + m, (LONG)(top + ch) - (LONG)(text_px * 2.2) - m / 2, (LONG)(side + cw) - m, (LONG)(top + ch) - m / 2 };
            draw_text(out, (unsigned)W, (unsigned)H, text, text_px, box, DT_RIGHT, RGB(245, 245, 245), true, FW_SEMIBOLD);
        } else if (look.border == BORDER_GALLERY) {
            box = { (LONG)side, (LONG)(top + ch), (LONG)(side + cw), (LONG)H };
            draw_text(out, (unsigned)W, (unsigned)H, text, (int)(text_px * 1.05), box, DT_LEFT, ink, false, FW_NORMAL);
        } else {
            box = { (LONG)side, (LONG)(top + ch), (LONG)(side + cw), (LONG)H - (LONG)side / 2 };
            draw_text(out, (unsigned)W, (unsigned)H, text, text_px, box, DT_RIGHT, ink, false, FW_NORMAL);
        }
    }
    *ow = (unsigned)W;
    *oh = (unsigned)H;
    return true;
}

bool write_framed(const std::filesystem::path& original, const Look& look, const uint8_t* bgr, unsigned w, unsigned h,
                  const SYSTEMTIME& when, std::filesystem::path* out)
{
    if (!look.any()) return false;
    std::string px;
    unsigned W = 0, H = 0;
    if (!frame(look, bgr, w, h, when, &px, &W, &H)) return false;
    std::error_code ec;
    std::filesystem::path file;
    const std::wstring stem = original.stem().wstring();
    for (int n = 1; n < 100; n++) {
        wchar_t tail[32];
        swprintf(tail, 32, n == 1 ? L"_framed.png" : L"_framed_%d.png", n);
        file = original.parent_path() / (stem + tail);
        if (!std::filesystem::exists(file, ec)) break;
        file.clear();
    }
    if (file.empty() || !write_png8(file, (const uint8_t*)px.data(), W, H)) return false;
    if (out) *out = file;
    return true;
}

}  // namespace gt5photofile
