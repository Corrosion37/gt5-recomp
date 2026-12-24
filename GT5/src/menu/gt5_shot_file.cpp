// gt5_shot_file.cpp - [shot] a screenshot's file (see gt5_shot_file.h).
#include "gt5_menu_win.h"
#include "gt5_shot_file.h"
#include "gt5_photo.h"   // [photo] the framed copy

#include <cstdio>
#include <cstring>
#include <ctime>

#if defined(_WIN32) && !defined(GT5_MENU_SDL)
#include <wincodec.h>
#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")
#else
#include <vector>
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_IMAGE_WRITE_STATIC
#define STBI_WRITE_NO_STDIO
#include "stb_image_write.h"
#endif

namespace gt5shot {

std::string utf8(const std::filesystem::path& p)
{
#ifdef _WIN32
    const std::wstring& w = p.native();      // (u8string() throws for a name that is no proper UTF-16)
    const int n = w.empty() ? 0 : WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string out((size_t)(n > 0 ? n : 0), '\0');
    if (n > 0) WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), out.data(), n, nullptr, nullptr);
    return out;
#else
    return p.native();
#endif
}

namespace {

// <folder>/GT5_2026-12-04_18-30-05.png, then ..._2.png and so on: nothing is overwritten.
bool free_name(const std::filesystem::path& folder, std::filesystem::path* out)
{
    std::error_code ec;
    std::filesystem::create_directories(folder, ec);
    if (!std::filesystem::is_directory(folder, ec)) return false;
    const time_t now = time(nullptr);
    struct tm t = {};
#ifdef _WIN32
    localtime_s(&t, &now);
#else
    localtime_r(&now, &t);
#endif
    char stem[64];
    strftime(stem, sizeof stem, "GT5_%Y-%m-%d_%H-%M-%S", &t);
    for (int n = 1; n < 1000; n++) {
        char name[96];
        if (n == 1) snprintf(name, sizeof name, "%s.png", stem);
        else        snprintf(name, sizeof name, "%s_%d.png", stem, n);
        const auto p = folder / name;
        if (!std::filesystem::exists(p, ec)) { *out = p; return true; }
    }
    return false;
}

// Rows of blue, green, red bytes (no alpha: what the window's picture has there means nothing) as a PNG.
#if defined(_WIN32) && !defined(GT5_MENU_SDL)
bool write_png(const std::filesystem::path& file, const uint8_t* bgr, unsigned w, unsigned h)
{
    const HRESULT co = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    IWICImagingFactory* fac = nullptr;
    IWICStream* stream = nullptr;
    IWICBitmapEncoder* enc = nullptr;
    IWICBitmapFrameEncode* frame = nullptr;
    IPropertyBag2* props = nullptr;
    WICPixelFormatGUID fmt = GUID_WICPixelFormat24bppBGR;
    const bool ok = SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&fac))) &&
              SUCCEEDED(fac->CreateStream(&stream)) &&
              SUCCEEDED(stream->InitializeFromFilename(file.c_str(), GENERIC_WRITE)) &&
              SUCCEEDED(fac->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc)) &&
              SUCCEEDED(enc->Initialize(stream, WICBitmapEncoderNoCache)) &&
              SUCCEEDED(enc->CreateNewFrame(&frame, &props)) &&
              SUCCEEDED(frame->Initialize(props)) &&
              SUCCEEDED(frame->SetSize(w, h)) &&
              SUCCEEDED(frame->SetPixelFormat(&fmt)) &&
              IsEqualGUID(fmt, GUID_WICPixelFormat24bppBGR) &&
              SUCCEEDED(frame->WritePixels(h, w * 3, w * 3 * h, const_cast<BYTE*>(bgr))) &&
              SUCCEEDED(frame->Commit()) &&
              SUCCEEDED(enc->Commit());
    if (props) props->Release();
    if (frame) frame->Release();
    if (enc) enc->Release();
    if (stream) stream->Release();
    if (fac) fac->Release();
    if (SUCCEEDED(co)) CoUninitialize();
    return ok;
}
#else
void put(void* file, void* data, int size)
{
    FILE** f = (FILE**)file;
    if (*f && fwrite(data, 1, (size_t)size, *f) != (size_t)size) { fclose(*f); *f = nullptr; }
}
bool write_png(const std::filesystem::path& file, const uint8_t* bgr, unsigned w, unsigned h)
{
    std::vector<uint8_t> rgb;
    try { rgb.resize((size_t)w * h * 3); } catch (...) { return false; }
    for (size_t i = 0; i < (size_t)w * h * 3; i += 3) { rgb[i] = bgr[i + 2]; rgb[i + 1] = bgr[i + 1]; rgb[i + 2] = bgr[i]; }
    FILE* f = fopen(utf8(file).c_str(), "wb");
    if (!f) return false;
    const int made = stbi_write_png_to_func(put, &f, (int)w, (int)h, 3, rgb.data(), (int)w * 3);
    return f && fclose(f) == 0 && made;
}
#endif

}  // namespace

static void finish_or_throw(const uint8_t* bgr, unsigned w, unsigned h, const std::filesystem::path& folder, void (*done)(const char* name))
{
    std::filesystem::path file;
    bool ok = bgr && free_name(folder, &file);
    if (ok && !write_png(file, bgr, w, h)) {
        std::error_code ec;
        std::filesystem::remove(file, ec);   // no half-written picture
        ok = false;
    }
    if (ok) {
        fprintf(stderr, "[shot] %s (%ux%u)\n", utf8(file).c_str(), w, h);
        gt5m::photo_shot_framed(file, bgr, w, h);   // [photo] a crop, border or caption chosen: a copy with it
    } else fprintf(stderr, "[shot] the picture could not be written to %s\n", utf8(folder).c_str());
    if (done) {
        const std::string name = ok ? utf8(file.filename()) : std::string();
        done(ok ? name.c_str() : nullptr);
    }
}

void finish(const uint8_t* bgr, unsigned w, unsigned h, const std::filesystem::path& folder, void (*done)(const char* name))
{
    try { finish_or_throw(bgr, w, h, folder, done); }
    catch (const std::exception& e) {            // on a thread of its own: past here the game would end
        fprintf(stderr, "[shot] the picture could not be written: %s\n", e.what());
        if (done) done(nullptr);
    }
}

}  // namespace gt5shot
