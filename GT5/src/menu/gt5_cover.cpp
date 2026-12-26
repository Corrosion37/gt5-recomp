// gt5_cover.cpp - [cover] the picture on the launcher's first page (gt5_cover.h).
//
// After some seconds of a replay (the demo before the title is one), of the pages before and after a race or of Photo Mode the renderer
// is asked for a picture. Never in a race the player drives: the mirror is in the 3D picture, and it stayed for all who watch no replays
// (#229). Which of the two it is the renderer tells: the game puts a picture on those pages together in several steps
// (libs/video/rsx_picture_steps.h), a driven race's in one. It comes on one of the renderer's threads, which only copies it; making it smaller, looking at it and writing it happen on a
// thread of the lowest priority. A picture that is dark or nearly all one colour (a tunnel, a fade) isn't kept and the last one stays:
// another try half a minute later. After one that is kept the next comes five minutes later at the earliest; twelve tries a session.
#include "gt5_cover.h"

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <objbase.h>
#include <wincodec.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <algorithm>
#include <atomic>
#include <thread>
#include <vector>

#include "rsx_cover.h"

extern "C" int cellPad_race_pause_state(void);   // cellPad.c: below 0 not known, or nobody drives
extern "C" int rsx_replay_on(void);              // rsx_frame_rate.c: 1 a replay, 0 not, -1 can't tell
extern "C" long long gt5_race_view_age_ms(void);    // gt5_freecam.cpp: since a race's camera drew, below 0 = never
extern "C" double ps3_display_picture_shape(unsigned frame_w, unsigned frame_h);   // display_aspect.c

#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")

namespace gt5m {
namespace {

constexpr ULONGLONG kReplay = 5000, kPhoto = 4000, kAgain = 30000, kNext = 300000;
constexpr unsigned kWide = 1600;
enum { WAITS, WRITES, KEPT };
std::atomic<int> s_state{WAITS};

struct Picture { std::vector<uint8_t> px; unsigned w = 0, h = 0; };      // blue, green, red

// The mean of the pixels each new one covers, by their shares; rows of red, green, blue, unused come in.
bool smaller(const std::vector<uint8_t>& rgba, unsigned w, unsigned h, float shape, Picture* out)
{
    const unsigned W = w < kWide ? w : kWide, H = (unsigned)((float)W / shape + 0.5f);
    if (!w || !h || H < 100 || H > 4 * W) return false;
    out->w = W; out->h = H;
    out->px.resize((size_t)W * H * 3);
    std::vector<float> across((size_t)W * 3), sum((size_t)W * 3);
    const double fx = (double)w / W, fy = (double)h / H;
    long long have = -1;
    const auto row = [&](unsigned y) {
        if (have == (long long)y) return;
        have = y;
        const uint8_t* const src = rgba.data() + (size_t)y * w * 4;
        for (unsigned x = 0; x < W; x++) {
            const double a = x * fx, b = a + fx;
            unsigned i = (unsigned)a;
            float r = 0, g = 0, bl = 0, n = 0;
            for (; i < w && i < b; i++) {
                const double lo = a > i ? a : i, hi = b < i + 1.0 ? b : i + 1.0;
                const float k = (float)(hi - lo);
                if (k <= 0.0f) continue;
                r += k * src[i * 4]; g += k * src[i * 4 + 1]; bl += k * src[i * 4 + 2]; n += k;
            }
            if (n <= 0.0f) n = 1.0f;
            across[x * 3] = bl / n; across[x * 3 + 1] = g / n; across[x * 3 + 2] = r / n;
        }
    };
    for (unsigned y = 0; y < H; y++) {
        const double a = y * fy, b = a + fy;
        float n = 0;
        std::fill(sum.begin(), sum.end(), 0.0f);
        for (unsigned i = (unsigned)a; i < h && i < b; i++) {
            const double lo = a > i ? a : i, hi = b < i + 1.0 ? b : i + 1.0;
            const float k = (float)(hi - lo);
            if (k <= 0.0f) continue;
            row(i);
            for (size_t x = 0; x < sum.size(); x++) sum[x] += k * across[x];
            n += k;
        }
        if (n <= 0.0f) return false;
        uint8_t* const d = out->px.data() + (size_t)y * W * 3;
        for (size_t x = 0; x < sum.size(); x++) d[x] = (uint8_t)(sum[x] / n + 0.5f);
    }
    return true;
}

// Light enough, and not one plain surface.
bool worth_it(const Picture& p, double* light, double* spread)
{
    double s = 0, q = 0;
    size_t n = 0;
    for (size_t i = 0; i + 2 < p.px.size(); i += 3 * 7, n++) {
        const double v = 0.114 * p.px[i] + 0.587 * p.px[i + 1] + 0.299 * p.px[i + 2];
        s += v; q += v * v;
    }
    *light = n ? s / (double)n : 0;
    *spread = n ? sqrt(fmax(q / (double)n - *light * *light, 0.0)) : 0;
    return *light >= 26.0 && *spread >= 12.0;
}

bool write_jpeg(const wchar_t* file, const Picture& p)
{
    const HRESULT co = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    IWICImagingFactory* fac = nullptr;
    IWICStream* stream = nullptr;
    IWICBitmapEncoder* enc = nullptr;
    IWICBitmapFrameEncode* frame = nullptr;
    IPropertyBag2* props = nullptr;
    WICPixelFormatGUID fmt = GUID_WICPixelFormat24bppBGR;
    bool ok = SUCCEEDED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&fac))) &&
              SUCCEEDED(fac->CreateStream(&stream)) && SUCCEEDED(stream->InitializeFromFilename(file, GENERIC_WRITE)) &&
              SUCCEEDED(fac->CreateEncoder(GUID_ContainerFormatJpeg, nullptr, &enc)) && SUCCEEDED(enc->Initialize(stream, WICBitmapEncoderNoCache)) &&
              SUCCEEDED(enc->CreateNewFrame(&frame, &props));
    if (ok) {
        PROPBAG2 o = {};
        o.pstrName = const_cast<LPOLESTR>(L"ImageQuality");
        VARIANT v;
        VariantInit(&v);
        v.vt = VT_R4; v.fltVal = 0.92f;
        props->Write(1, &o, &v);
        ok = SUCCEEDED(frame->Initialize(props)) && SUCCEEDED(frame->SetSize(p.w, p.h)) && SUCCEEDED(frame->SetPixelFormat(&fmt)) &&
             IsEqualGUID(fmt, GUID_WICPixelFormat24bppBGR) &&
             SUCCEEDED(frame->WritePixels(p.h, p.w * 3, (UINT)p.px.size(), const_cast<BYTE*>(p.px.data()))) && SUCCEEDED(frame->Commit()) && SUCCEEDED(enc->Commit());
    }
    if (props) props->Release();
    if (frame) frame->Release();
    if (enc) enc->Release();
    if (stream) stream->Release();
    if (fac) fac->Release();
    if (SUCCEEDED(co)) CoUninitialize();
    return ok;
}

void work(std::vector<uint8_t> rgba, unsigned w, unsigned h, float shape)
{
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_IDLE);
    int state = WAITS;
    try {
        Picture p;
        double light = 0, spread = 0;
        if (smaller(rgba, w, h, shape, &p) && worth_it(p, &light, &spread)) {
            CreateDirectoryW(L"scratch", nullptr);
            // the launcher may be reading the last one: a whole file takes its place
            if (write_jpeg(L"scratch\\launcher.new", p) && MoveFileExW(L"scratch\\launcher.new", L"scratch\\launcher.jpg", MOVEFILE_REPLACE_EXISTING)) state = KEPT;
            else DeleteFileW(L"scratch\\launcher.new");
        }
        fprintf(stderr, "[cover] %ux%u, light %.0f, spread %.0f: %s\n", p.w, p.h, light, spread, state == KEPT ? "scratch/launcher.jpg" : "not kept");
    } catch (...) {}
    s_state.store(state);
}

// On a renderer's thread.
void take(const unsigned char* rgba, unsigned w, unsigned h, unsigned pitch, unsigned frame_w, unsigned frame_h)
{
    const float shape = (float)ps3_display_picture_shape(frame_w, frame_h);      // an ultrawide view is drawn squeezed into a 16:9 frame
    if (!rgba || !w || !h || !(shape > 0.5f && shape < 6.0f)) return;
    int waits = WAITS;
    if (!s_state.compare_exchange_strong(waits, WRITES)) return;
    try {
        std::vector<uint8_t> px((size_t)w * h * 4);
        if (pitch == w * 4) memcpy(px.data(), rgba, px.size());
        else for (unsigned y = 0; y < h; y++) memcpy(px.data() + (size_t)y * w * 4, rgba + (size_t)y * pitch, (size_t)w * 4);
        std::thread(work, std::move(px), w, h, shape).detach();
    } catch (...) { s_state.store(WAITS); }
}

}  // namespace

void cover_frame(bool free, bool photo)
{
    static ULONGLONG since, last, after;
    static int asked;
    // the demo is a race nobody drives: a race's camera draws, and there is no driver to ask whether it is paused
    const int pause = cellPad_race_pause_state();
    const long long view = gt5_race_view_age_ms();
    const long long steps = g_rsx_steps_ms;
    const bool around = steps && (long long)cellPad_now_ms() - steps < 300;      // a replay, or the page before or after a race
    const bool any = photo || rsx_replay_on() == 1 || (pause < 0 && view >= 0 && view < 300);
    const ULONGLONG want = photo ? kPhoto : free && (any || around) ? kReplay : 0;
    const long only_steps = !(want && any);         // what was asked for in a replay isn't taken in the race after it
    if (g_rsx_cover_steps != only_steps) InterlockedExchange(&g_rsx_cover_steps, only_steps);
    if (!want) InterlockedCompareExchange(&g_rsx_cover, 0, 1);

    const int state = s_state.load(std::memory_order_relaxed);
    if (state == WRITES || asked >= 12) return;
    if (state == KEPT) {
        if (GetTickCount64() - last < kNext) return;
        s_state.store(WAITS);
        since = 0;
    }
    if (!want) { since = 0; return; }
    if (want != after) { after = want; since = 0; }
    const ULONGLONG now = GetTickCount64();
    if (!since) since = now;
    if (now - since < want || (last && now - last < kAgain) || g_rsx_cover) return;
    last = now;
    asked++;
    g_rsx_cover_take = take;
    InterlockedExchange(&g_rsx_cover, 1);
}

}  // namespace gt5m

#else   // no launcher there reads it
namespace gt5m {
void cover_frame(bool, bool) {}
}  // namespace gt5m
#endif
