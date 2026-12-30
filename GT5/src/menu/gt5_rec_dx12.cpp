// gt5_rec_dx12.cpp - [rec] the video recorder (see gt5_rec_dx12.h).
//
// While a recording runs, the picture the window gets is copied into a read-back buffer of its own, on the list
// the menu's file sends anyway (the same place the screenshot key takes its picture, gt5_shot_dx12.cpp), or with
// frame generation on the renderer's own list, once per tick of the recording's frame rate (GT5_REC_FPS, 60).
// Everything slow happens on a thread of its own: it waits for the GPU, reads the buffer and hands the picture on.
// The game's frame pays for the copy only.
//
// Where the pictures go:
//   video     the install's own FFmpeg (<install>\ffmpeg\...\bin\ffmpeg.exe beside the GT5 folder, or
//             GT5_REC_FFMPEG, or one on the PATH) is started hidden, at below-normal priority, and the pictures
//             and the sound are piped into it as they come (gt5_rec_mux.h): it writes <folder>\<folder name>.mp4
//             while the recording runs. H.264 by the graphics card's own encoder (a part of its own on the card,
//             so the game loses next to nothing); where that doesn't start by OpenH264 on the processor, and
//             MPEG-4 Part 2 when that can't either. GT5_REC_CODEC=cpu: not the card; nvenc / amf / qsv: that one
//             first. The file is a fragmented MP4, so a recording the game crashed in still plays up to there.
//             FFmpeg's own messages go to <folder>\ffmpeg.log.
//   pictures  no FFmpeg found, every encoder failed, or GT5_REC_CODEC=png: <folder>\frame_000001.png and so on,
//             and sound.wav, made into a video afterwards by GT5\scripts\encode_replays.ps1.
//
// Timing: every picture belongs to a tick of the frame rate, counted by the clock from the start (tick_of), and goes
// out with its time. A tick with no picture of its own (the game drew slower than the frame rate, or every read-back
// buffer was still in the thread's hands) shows the previous picture again: FFmpeg fills it in; for picture files it
// is a hard link to the previous one. So the video always runs in real time. More than 10 s without a picture (a
// minimized window) are cut to 10, the sound with them.
//
// Sound: the game's mix as it goes to the sound device, at full volume whatever the player's is, from cellAudio's
// tap (rsx-neutral, libs/audio/cellAudio.h), each block with the time it is heard. GT5_REC_SOUND=0: without.
//
// [highlights] The ring (start_ring): the same pictures and sound, but no file: FFmpeg sends the video back through a pipe and the
// last seconds of it stay in memory (gt5_rec_ring.h). cut() takes a piece out, of the ring as of a video being written. The
// ring's pictures are made smaller on the card first, only the card's own encoder is used, and nothing is said on the screen.
//
// The pool is a few read-back buffers in turn, made for the window picture's size and format and kept between
// recordings. A picture is never held up by any of this: the copy on the game's list is the only work it does,
// and when the pool is busy the tick is left empty.
#include "gt5_rec_dx12.h"
#include "gt5_rec_mux.h"
#include "gt5_rec_ring.h"
#include "gt5_rec_small.h"
#include "gt5_rec_yuv.h"

#include <windows.h>
#include <wincodec.h>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cwctype>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <mutex>
#include <string>
#include <system_error>
#include <thread>
#include <vector>

#pragma comment(lib, "windowscodecs.lib")
#pragma comment(lib, "ole32.lib")

extern "C" void cellAudio_set_tap(void (*tap)(const float* stereo, unsigned frames, double heard_in_s));   // libs/audio/cellAudio.c
extern "C" int rsx_card_known(char* name, size_t n, unsigned* own_mb, int* shared);                          // libs/video/rsx_frame_rate.h

namespace gt5rec {

namespace {

const unsigned POOL = 3;   // read-back buffers in flight at once: the thread gets a few pictures of slack

struct Slot {
    ID3D12Resource* buf = nullptr;                       // a read-back buffer of the pool
    std::atomic<bool> busy{false};                       // a copy of it is on a list, or being handed on
};

struct Item {
    ID3D12Resource* buf = nullptr;                       // AddRef'd: the thread reads it when the GPU is there
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT fp = {};
    UINT64 total = 0;
    bool bgra = false;                                   // the back buffer's order of colours
    unsigned slot = 0;                                   // which pool buffer it is (its busy flag goes down last)
    ID3D12Fence* fence = nullptr;                        // AddRef'd: the thread waits for it
    UINT64 value = 0;
    unsigned tick = 0;                                   // the tick of the frame rate it is for (1 = first)
    Memory mem = {};                                     // px set: another renderer's picture, none of the above but tick
};

// What one recording's thread is given at the start (its own copy: a new recording may start while it finishes).
struct Job {
    std::wstring folder;                                 // <root>\<date>_<time>
    std::wstring ffmpeg;                                 // ffmpeg.exe, "" = none found
    std::wstring codec;                                  // GT5_REC_CODEC, lower case ("" = auto)
    std::wstring start_at;                               // the start's date and time, for rec_info.txt
    unsigned fps = 60;
    bool sound = false;                                  // the sound thread's blocks come in too
    bool ring = false;                                   // [highlights] no file: the last seconds, in memory
};

struct Want { double a, b; unsigned id; };               // [highlights] a piece that is asked for, in the recording's own time

struct Rec {
    std::atomic<bool> running{false};
    std::atomic<bool> quit{false};
    std::atomic<bool> worker_done{true};
    std::thread worker;
    std::mutex m;
    std::condition_variable cv;
    std::deque<Item> q;
    Slot pool[POOL];
    bool pool_ok = false;
    bool pool_said = false;                              // the pool's complaint went out once per recording
    unsigned long long pool_wait = 0;                    // a failed pool attempt: not before this tick to try again
    DXGI_FORMAT pool_fmt = DXGI_FORMAT_UNKNOWN;
    unsigned width = 0, height = 0;
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT pool_fp = {};
    UINT64 pool_total = 0;
    bool pool_bgra = false;
    double tick_qpc = 1.0;                               // one tick of the frame rate, in the clock's counts
    unsigned long long start_qpc = 0;
    unsigned long long hold_qpc = 0, hold_ms = 0;        // hold(): since when it stands still, 0 = it runs
    unsigned last_tick = 0;                              // the last tick a picture was taken in (window's thread)
    unsigned pending_tick = 0;
    unsigned long long free_check = 0;                   // the disk's free space, asked at most once a second
    bool free_said = false;                              // the nearly-full line went out once per recording
    std::atomic<unsigned> written{0};
    std::atomic<unsigned> dropped{0};
    std::atomic<unsigned> failed{0};
    std::atomic<bool> video{false};                      // the recording goes to FFmpeg
    unsigned long long start_ms = 0, stop_ms = 0;
    std::wstring folder;
    Slot* pending = nullptr;                             // the buffer record() took, for submitted()
    std::atomic<bool> ring{false};                       // [highlights] it is a ring, not a video
    std::atomic<unsigned> session{0};
    std::atomic<bool> ring_bad{false};                   // no encoder took a ring's pictures: not tried again
    unsigned lines = 0;                                  // the ring's pictures: no higher than this
    std::vector<Want> wants;                             // cut()'s, under m
    bool closed = true;                                  // ... and nobody answers them any more
    std::atomic<bool> asked{false};                      // there are some, or were
} r;

Small g_small;                                           // the window's thread only
std::atomic<void (*)(const Piece&)> g_piece{nullptr};

void piece_out(unsigned id, bool ok, const std::wstring& file, double from, double to)
{
    if (auto fn = g_piece.load()) fn(Piece{id, ok, file.c_str(), from, to});
}

// The sound thread's way in. Never taken apart: that thread may be inside the tap while a recording ends.
Sound g_sound;
std::atomic<unsigned long long> g_sound_t0{0};           // the recording's start, in the clock's counts
double g_sound_hz = 1.0;
std::atomic<bool> g_sound_held{false};                   // hold()

void sound_tap(const float* stereo, unsigned frames, double heard_in_s)
{
    if (g_sound_held.load()) return;
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    g_sound.push(stereo, frames, (double)((long long)now.QuadPart - (long long)g_sound_t0.load()) / g_sound_hz + heard_in_s);
}

void trans(ID3D12GraphicsCommandList* l, ID3D12Resource* rsrc, D3D12_RESOURCE_STATES from, D3D12_RESOURCE_STATES to)
{
    if (from == to) return;
    D3D12_RESOURCE_BARRIER b = {};
    b.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
    b.Transition.pResource = rsrc;
    b.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
    b.Transition.StateBefore = from;
    b.Transition.StateAfter = to;
    l->ResourceBarrier(1, &b);
}

std::string utf8(const std::wstring& w)
{
    if (w.empty()) return std::string();
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string out((size_t)(n > 0 ? n : 0), '\0');
    if (n > 0) WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), out.data(), n, nullptr, nullptr);
    return out;
}

// Ticks that got the previous picture again: said at the first, the 10th, the 100th and every 1000th.
void repeat_say(unsigned n)
{
    const unsigned before = r.dropped.fetch_add(n);
    const unsigned d = before + n;
    if (before == 0 || (before < 10 && d >= 10) || (before < 100 && d >= 100) || d / 1000 != before / 1000)
        fprintf(stderr, "[rec] %u tick(s) so far show the previous picture again (the game drew slower than "
                        "GT5_REC_FPS, or the writing fell behind)\n", d);
}

void fail_say()
{
    const unsigned f = r.failed.fetch_add(1) + 1;
    if (f == 1 || f == 10 || f == 100 || f % 1000 == 0)
        fprintf(stderr, "[rec] %u picture(s) could not be written so far (the folder full, or gone?)\n", f);
}

// ---- the pictures way ----------------------------------------------------------------------------------------

// Rows of blue, green, red bytes (no alpha) as a PNG, with the thread's own factory: the screenshot's write_png
// (gt5_shot_dx12.cpp) with the "sub" row filter, the fastest and smallest of Windows' PNG filters on game
// pictures (7 Dec 2026, 1080p: 0.22 s and 2.1 MB a picture, against 0.50 s and 2.3 MB unset).
bool write_png(IWICImagingFactory* fac, const std::filesystem::path& file, const uint8_t* bgr, unsigned w, unsigned h)
{
    IWICStream* stream = nullptr;
    IWICBitmapEncoder* enc = nullptr;
    IWICBitmapFrameEncode* frame = nullptr;
    IPropertyBag2* props = nullptr;
    WICPixelFormatGUID fmt = GUID_WICPixelFormat24bppBGR;
    bool ok = fac &&
              SUCCEEDED(fac->CreateStream(&stream)) &&
              SUCCEEDED(stream->InitializeFromFilename(file.c_str(), GENERIC_WRITE)) &&
              SUCCEEDED(fac->CreateEncoder(GUID_ContainerFormatPng, nullptr, &enc)) &&
              SUCCEEDED(enc->Initialize(stream, WICBitmapEncoderNoCache)) &&
              SUCCEEDED(enc->CreateNewFrame(&frame, &props));
    if (ok && props) {
        PROPBAG2 opt = {};
        opt.pstrName = const_cast<LPOLESTR>(L"FilterOption");
        VARIANT v = {};
        v.vt = VT_UI1;
        v.bVal = (BYTE)WICPngFilterSub;
        props->Write(1, &opt, &v);   // an encoder without the option still writes the picture
    }
    ok = ok &&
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
    if (!ok) {
        std::error_code ec;
        std::filesystem::remove(file, ec);   // no half-written picture
    }
    return ok;
}

// The previous picture's file once more under the next number: a hard link (no room taken), or a copy where the
// disk has no hard links (FAT32, exFAT).
bool link_or_copy(const std::wstring& from, const std::wstring& to)
{
    if (CreateHardLinkW(to.c_str(), from.c_str(), nullptr)) return true;
    return CopyFileW(from.c_str(), to.c_str(), TRUE) != 0;
}

// ---- the video way -------------------------------------------------------------------------------------------

std::wstring env_w(const wchar_t* name)
{
    wchar_t b[1024];
    const DWORD n = GetEnvironmentVariableW(name, b, 1024);
    return (n && n < 1024) ? std::wstring(b, n) : std::wstring();
}

bool is_file(const std::filesystem::path& p)
{
    std::error_code ec;
    return std::filesystem::is_regular_file(p, ec);
}

// ffmpeg.exe: GT5_REC_FFMPEG; else the install's own, <install>\ffmpeg\<build>\bin\ffmpeg.exe, where <install> holds
// the GT5 folder (the game's working folder, and the folder above build\gt5.exe's); else one on the PATH.
std::wstring find_ffmpeg()
{
    const std::wstring set = env_w(L"GT5_REC_FFMPEG");
    if (!set.empty()) {
        if (is_file(set)) return set;
        fprintf(stderr, "[rec] GT5_REC_FFMPEG names no file (%s): looking for the install's own\n", utf8(set).c_str());
    }
    std::vector<std::filesystem::path> roots;
    std::error_code ec;
    const std::filesystem::path cwd = std::filesystem::current_path(ec);
    if (!ec) roots.push_back(cwd.parent_path());
    wchar_t exe[1024];
    const DWORD n = GetModuleFileNameW(nullptr, exe, 1024);
    if (n && n < 1024) roots.push_back(std::filesystem::path(exe).parent_path().parent_path().parent_path());
    for (const auto& root : roots) {
        try {
            const std::filesystem::path ff = root / L"ffmpeg";
            if (!std::filesystem::is_directory(ff, ec)) continue;
            for (const auto& d : std::filesystem::directory_iterator(ff, ec)) {
                const std::filesystem::path c = d.path() / L"bin" / L"ffmpeg.exe";
                if (is_file(c)) return c.wstring();
            }
        } catch (...) {
        }
    }
    wchar_t found[1024];
    const DWORD k = SearchPathW(nullptr, L"ffmpeg.exe", nullptr, 1024, found, nullptr);
    if (k && k < 1024) return found;
    return std::wstring();
}

// The encoders to try in turn. Not set: the graphics card's own first, by the card's name; GT5_REC_CODEC names one, or
// says cpu for none of the card's. MPEG-4 Part 2 (FFmpeg's own) is always the last.
int encoder_chain(const std::wstring& codec, bool ring, const char* out[4])
{
    int n = 0;
    char card[160] = "";
    if (codec.empty()) rsx_card_known(card, sizeof card, nullptr, nullptr);
    if (codec == L"nvenc" || strstr(card, "NVIDIA")) out[n++] = "h264_nvenc";
    else if (codec == L"amf" || strstr(card, "AMD") || strstr(card, "Radeon")) out[n++] = "h264_amf";
    else if (codec == L"qsv" || strstr(card, "Intel")) out[n++] = "h264_qsv";
    if (ring && codec != L"cpu") return n;               // beside a race only what the card does by itself
    if (codec != L"mpeg4") out[n++] = "libopenh264";
    if (!ring) out[n++] = "mpeg4";
    return n;
}

// FFmpeg's command line: the pictures (w x h, even, as I420 by HD video's rule: BT.709, which the file says) and the sound
// from the pipe, each with its time, out as an MP4 of a constant frame rate. The size the encoders get: no more than
// 3840x2160's worth of pixels (H.264's level 5.1; a larger window is scaled down). The bit rate: 0.2 bits a pixel up to 30 pictures a second, less for those above (they differ less
// from each other): 12 Mbit/s for 1080p at 30, 17 at 60. The sound follows its times (aresample): the sound card's
// clock and the PC's never run quite alike.
// A ring's (out is empty): a transport stream into the other pipe, a key frame every half second, no pictures out of order.
std::wstring ff_command(const std::wstring& exe, const char* enc, unsigned w, unsigned h, unsigned fps, bool sound,
                        const std::wstring& out)
{
    const bool ring = out.empty();
    unsigned ow = w, oh = h;
    const double most = 3840.0 * 2160.0;
    if ((double)ow * oh > most) {
        const double k = std::sqrt(most / ((double)w * h));
        ow = ((unsigned)(w * k)) & ~1u;
        oh = ((unsigned)(h * k)) & ~1u;
    }
    double br = (double)ow * oh * 0.2 * (fps > 30 ? 30.0 + (fps - 30) * 0.4 : (double)fps);
    if (br < 4e6) br = 4e6;
    if (br > 80e6) br = 80e6;
    char codec[160];
    if (!strcmp(enc, "mpeg4")) snprintf(codec, sizeof codec, "-c:v mpeg4 -q:v 3");
    else if (!strcmp(enc, "h264_nvenc")) snprintf(codec, sizeof codec, "-c:v h264_nvenc -preset p4 -b:v %.0f", br);
    else snprintf(codec, sizeof codec, "-c:v %s -b:v %.0f", enc, br);
    // (setparams says what the pictures are. As options of the output the same words make FFmpeg convert them.)
    char size[48] = "";
    if (ow != w || oh != h) snprintf(size, sizeof size, "scale=%u:%u,", ow, oh);
    const char* const pix = !strcmp(enc, "h264_qsv") || !strcmp(enc, "h264_amf") ? "nv12" : "yuv420p";
    char a[1024];
    snprintf(a, sizeof a,
             " -hide_banner -nostats -loglevel warning -f matroska -i pipe:0 -map 0:v"
             " -vf setparams=colorspace=bt709:color_primaries=bt709:color_trc=bt709:range=tv,%sformat=%s %s"
             " -fps_mode cfr -r %u -g %u"
             "%s %s",
             size, pix, codec, fps, ring ? (fps + 1) / 2 : fps * 2,
             sound ? " -map 0:a -af aresample=async=1000:first_pts=0 -c:a aac -b:a 192k" : "",
             ring ? "-bf 0 -f mpegts -muxdelay 0 -muxpreload 0 -flush_packets 1 pipe:1"
                  : "-movflags +frag_keyframe+empty_moov+delay_moov+default_base_moof -y ");
    std::wstring cmd = L"\"" + exe + L"\"";
    for (const char* p = a; *p; p++) cmd += (wchar_t)(unsigned char)*p;
    if (!ring) cmd += L"\"" + out + L"\"";
    return cmd;
}

// [highlights] What a ring's FFmpeg sends back: a thread of its own reads it into the ring and writes the pieces asked for, each
// as soon as the ring has it to its end, in files of their own.
struct Back {
    HANDLE pipe = nullptr;
    std::wstring folder;
    std::thread th;
    std::mutex m;
    TsRing ts;
    std::vector<Want> wants;                             // in the video's own time
    std::atomic<unsigned long long> got{0};

    void ask(const Want& w) { std::lock_guard<std::mutex> lk(m); wants.push_back(w); }
    void write(const Want& w)
    {
        std::vector<uint8_t> d;
        const std::wstring file = (std::filesystem::path(folder) / (std::to_wstring(w.id) + L".ts")).wstring();
        bool ok = ts.cut(w.a, w.b, &d);
        if (ok) {
            FILE* f = nullptr;
            ok = _wfopen_s(&f, file.c_str(), L"wb") == 0 && f;
            if (ok) ok = fwrite(d.data(), 1, d.size(), f) == d.size();
            if (f && fclose(f) != 0) ok = false;
        }
        piece_out(w.id, ok, file, 0.0, 0.0);
    }
    void due(bool end)
    {
        std::vector<Want> now;
        {
            std::lock_guard<std::mutex> lk(m);
            for (size_t i = 0; i < wants.size();)
                if (end || ts.newest() >= wants[i].b + 0.5) { now.push_back(wants[i]); wants.erase(wants.begin() + (long long)i); }
                else i++;
        }
        for (const Want& w : now) {
            try { write(w); } catch (...) { piece_out(w.id, false, std::wstring(), 0.0, 0.0); }
        }
    }
    void run()
    {
        std::vector<uint8_t> buf((size_t)1 << 18);
        DWORD n = 0;
        while (ReadFile(pipe, buf.data(), (DWORD)buf.size(), &n, nullptr) && n) {
            try { ts.push(buf.data(), n); } catch (...) {}
            got.store(ts.got());
            due(false);
        }
        due(true);
    }
    ~Back() { if (th.joinable()) th.join(); if (pipe) CloseHandle(pipe); }
};

struct Ff {
    HANDLE proc = nullptr, pipe = nullptr;
    unsigned fed = 0;                                    // pictures this FFmpeg has taken
    std::unique_ptr<Back> back;                          // a ring's
};

// FFmpeg started hidden (no window, below-normal priority) with the pipe as its input and ffmpeg.log as its
// output; it inherits those two handles and nothing else of the game's.
bool ff_start(Ff& f, const Job& job, const char* enc, unsigned w, unsigned h, const std::wstring& out)
{
    SECURITY_ATTRIBUTES sa = { sizeof sa, nullptr, TRUE };
    HANDLE rd = nullptr, wr = nullptr, brd = nullptr, bwr = nullptr;
    if (!CreatePipe(&rd, &wr, &sa, 16u << 20)) return false;
    SetHandleInformation(wr, HANDLE_FLAG_INHERIT, 0);
    if (job.ring) {
        if (!CreatePipe(&brd, &bwr, &sa, 4u << 20)) { CloseHandle(rd); CloseHandle(wr); return false; }
        SetHandleInformation(brd, HANDLE_FLAG_INHERIT, 0);
    }
    const std::wstring logp = (std::filesystem::path(job.folder) / L"ffmpeg.log").wstring();
    HANDLE log = CreateFileW(logp.c_str(), FILE_APPEND_DATA, FILE_SHARE_READ | FILE_SHARE_WRITE, &sa, OPEN_ALWAYS,
                             FILE_ATTRIBUTE_NORMAL, nullptr);
    if (log == INVALID_HANDLE_VALUE) log = nullptr;
    std::wstring cmd = ff_command(job.ffmpeg, enc, w, h, job.fps, job.sound, out);
    if (log) {
        const std::string line = "== " + utf8(cmd) + "\r\n";
        DWORD put = 0;
        WriteFile(log, line.data(), (DWORD)line.size(), &put, nullptr);
    }
    STARTUPINFOEXW si = {};
    si.StartupInfo.cb = sizeof si;
    si.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    si.StartupInfo.hStdInput = rd;
    si.StartupInfo.hStdOutput = bwr ? bwr : log;
    si.StartupInfo.hStdError = log;
    HANDLE inherit[3] = { rd };
    size_t handles = 1;
    if (log) inherit[handles++] = log;
    if (bwr) inherit[handles++] = bwr;
    SIZE_T sz = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &sz);
    std::vector<unsigned char> al(sz ? sz : 64);
    si.lpAttributeList = (LPPROC_THREAD_ATTRIBUTE_LIST)al.data();
    bool ok = InitializeProcThreadAttributeList(si.lpAttributeList, 1, 0, &sz) != 0;
    const bool list = ok;
    ok = ok && UpdateProcThreadAttribute(si.lpAttributeList, 0, PROC_THREAD_ATTRIBUTE_HANDLE_LIST, inherit,
                                         handles * sizeof(HANDLE), nullptr, nullptr) != 0;
    PROCESS_INFORMATION pi = {};
    DWORD err = 0;
    if (ok) {
        ok = CreateProcessW(job.ffmpeg.c_str(), cmd.data(), nullptr, nullptr, TRUE,
                            EXTENDED_STARTUPINFO_PRESENT | CREATE_NO_WINDOW | BELOW_NORMAL_PRIORITY_CLASS,
                            nullptr, nullptr, &si.StartupInfo, &pi) != 0;
        if (!ok) err = GetLastError();
    }
    if (list) DeleteProcThreadAttributeList(si.lpAttributeList);
    CloseHandle(rd);
    if (log) CloseHandle(log);
    if (bwr) CloseHandle(bwr);
    if (!ok) {
        CloseHandle(wr);
        if (brd) CloseHandle(brd);
        fprintf(stderr, "[rec] FFmpeg could not be started (%s, error %lu)\n", utf8(job.ffmpeg).c_str(), err);
        return false;
    }
    CloseHandle(pi.hThread);
    f.proc = pi.hProcess;
    f.pipe = wr;
    f.fed = 0;
    if (brd) {
        f.back.reset(new Back);
        f.back->pipe = brd;
        f.back->folder = job.folder;
        Back* const b = f.back.get();
        b->th = std::thread([b] { SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL); b->run(); });
    }
    return true;
}

bool ff_write(Ff& f, const uint8_t* p, size_t n)
{
    while (n) {
        const DWORD chunk = n > ((size_t)1 << 24) ? (DWORD)1 << 24 : (DWORD)n;
        DWORD put = 0;
        if (!WriteFile(f.pipe, p, chunk, &put, nullptr) || !put) return false;
        p += put;
        n -= put;
    }
    return true;
}

// The pipe is closed: FFmpeg finishes the file and ends. Its exit code (0 = the file is whole).
DWORD ff_end(Ff& f, DWORD wait_ms)
{
    if (f.pipe) { CloseHandle(f.pipe); f.pipe = nullptr; }
    DWORD code = (DWORD)-1;
    if (f.proc) {
        if (WaitForSingleObject(f.proc, wait_ms) != WAIT_OBJECT_0) {
            fprintf(stderr, "[rec] FFmpeg did not end in %lu s after the last picture: it is stopped\n", wait_ms / 1000);
            TerminateProcess(f.proc, 1);
            WaitForSingleObject(f.proc, 5000);
        }
        GetExitCodeProcess(f.proc, &code);
        CloseHandle(f.proc);
        f.proc = nullptr;
    }
    f.back.reset();                                      // its thread reads what is left, writes the last pieces and ends
    return code;
}

// ---- one recording's pictures, handed on ------------------------------------------------------------------------

struct Out {
    Job job;
    std::wstring name;                                   // the recording folder's own name
    const char* chain[4] = {};
    int nchain = 0, ci = 0;                              // the encoders to try, the one in use
    int part = 0;                                        // video files made: <name>.mp4, <name>_2.mp4, ...
    bool video = false;
    Ff f;
    std::wstring vfile;                                  // the video file being written
    std::vector<std::wstring> vfiles;                    // every one this recording made
    IWICImagingFactory* fac = nullptr;                   // the pictures way only, made when first needed
    bool fac_failed = false;
    std::vector<uint8_t> cur;                            // a picture as handed on (the video: in the stream, sound before it)
    std::wstring prev_png;
    Clock clock;                                         // the sound's times, and what was cut out of the recording
    Cuts cuts;
    double base = -1.0;                                  // the first picture's time in this file
    unsigned long long sounds = 0;                       // blocks of sound handed on
    Wav wav;
    unsigned png_n = 0;                                  // picture files written (repeats included)
    unsigned handed = 0;                                 // pictures handed on, both ways
    unsigned w = 0, h = 0;
    bool bgra = false;
    unsigned last_tick = 0;
    bool said_cap = false, said_size = false;

    void init(const Job& j)
    {
        job = j;
        name = std::filesystem::path(job.folder).filename().wstring();
        nchain = encoder_chain(job.codec, job.ring, chain);
        video = !job.ffmpeg.empty() && (job.codec != L"png" || job.ring);
    }

    // What FFmpeg has made of the pictures so far.
    unsigned long long made() const
    {
        if (job.ring) return f.back ? f.back->got.load() : 0;
        std::error_code ec;
        const uintmax_t size = std::filesystem::file_size(vfile, ec);
        return ec ? 0 : (unsigned long long)size;
    }

    // [highlights] The pieces asked for up to now, once the pictures have come to their end (all: whatever is there). A ring writes
    // them itself; of a video, its file and the times in it are the answer.
    void pieces(bool all, bool last = false)
    {
        std::vector<Want> now;
        const double t = last_tick ? (double)last_tick / job.fps : -1.0;
        {
            std::lock_guard<std::mutex> lk(r.m);
            if (last) r.closed = true;
            for (size_t i = 0; i < r.wants.size();)
                if (all || r.wants[i].b <= t) { now.push_back(r.wants[i]); r.wants.erase(r.wants.begin() + (long long)i); }
                else i++;
        }
        for (Want w : now) {
            double a, b;
            if (w.b > t) w.b = t;
            if (!video || base < 0.0 || w.b - w.a < 1.0 || !cuts.sound(w.b, &b)) { piece_out(w.id, false, std::wstring(), 0.0, 0.0); continue; }
            if (!cuts.sound(w.a, &a)) a = b - 5.0;       // it began in a part that was cut out
            a = a > base ? a - base : 0.0;
            b -= base;
            if (b - a < 1.0) piece_out(w.id, false, std::wstring(), 0.0, 0.0);
            else if (!job.ring) piece_out(w.id, true, vfile, a, b);
            else if (f.back) f.back->ask(Want{a, b, w.id});
            else piece_out(w.id, false, std::wstring(), 0.0, 0.0);
        }
    }

    // A new FFmpeg for the current size, from the encoder in use on. False: none could be started.
    bool video_open()
    {
        while (ci < nchain) {
            part++;
            wchar_t nm[300];
            if (part == 1) swprintf(nm, 300, L"%s.mp4", name.c_str());
            else swprintf(nm, 300, L"%s_%d.mp4", name.c_str(), part);
            if (!job.ring) vfile = (std::filesystem::path(job.folder) / nm).wstring();
            if (ff_start(f, job, chain[ci], w & ~1u, h & ~1u, vfile)) {
                if (job.ring) fprintf(stderr, "[rec] the last seconds are kept for clips: %u x %u at %u, FFmpeg (%s), %s\n", w & ~1u, h & ~1u, job.fps, chain[ci], job.sound ? "with sound" : "no sound");
                else fprintf(stderr, "[rec] FFmpeg (%s) writes %s, %s\n", chain[ci], utf8(vfile).c_str(), job.sound ? "with sound" : "no sound");
                std::vector<uint8_t> head;
                Mux::begin(head, w & ~1u, h & ~1u, job.fps, job.sound);
                ff_write(f, head.data(), head.size());   // one that is gone already: the first picture finds out
                return true;
            }
            part--;
            ci = nchain;                                 // the program itself does not start: no encoder will
        }
        return false;
    }

    // The first pictures an FFmpeg took (and the sound among them), kept until there is video in its file: an encoder
    // that could not start had them, and the next one gets them again. At most 256 MB of them.
    std::deque<std::vector<uint8_t>> early;
    size_t early_bytes = 0;
    bool early_done = false;

    void keep_early(std::vector<uint8_t>&& p)
    {
        if (early_done) return;
        if (made() >= 4096 || early_bytes + p.size() > (job.ring ? 64u << 20 : 256u << 20)) {
            early_done = true;
            early.clear();
            return;
        }
        early_bytes += p.size();
        early.push_back(std::move(p));
    }

    // One picture, with the sound before it, into FFmpeg. An FFmpeg that stops taking them before any video is in its
    // file had an encoder that could not start (no such graphics card, an old driver, say): its file is removed and the
    // next encoder of the chain takes its place, with the pictures it lost. One that stops later (a full disk?) keeps its
    // file, and the rest goes to a new one. p comes back empty or as it was; its memory is used again.
    bool video_feed(std::vector<uint8_t>& p)
    {
        std::deque<std::vector<uint8_t>> redo;
        for (;;) {
            if (!f.pipe) {
                if (!video_open()) return false;
                early.clear();
                early_bytes = 0;
                early_done = false;
            }
            bool ok = true;
            while (ok && !redo.empty()) {
                ok = ff_write(f, redo.front().data(), redo.front().size());
                if (ok) {
                    f.fed++;
                    keep_early(std::move(redo.front()));
                    redo.pop_front();
                }
            }
            if (ok && ff_write(f, p.data(), p.size())) {
                f.fed++;
                if (!early_done) keep_early(std::move(p));
                return true;
            }
            const unsigned fed = f.fed;
            unsigned long long size = made();
            const DWORD code = ff_end(f, 10000);
            if (!job.ring) size = made();
            // No video in its file: the encoder never got going.
            std::error_code ec;
            if (size < 4096) {
                if (!job.ring) std::filesystem::remove(vfile, ec);
                part--;
                fprintf(stderr, "[rec] FFmpeg's %s encoder did not start (exit 0x%lX; ffmpeg.log in the folder says why)%s\n",
                        chain[ci], code, ci + 1 < nchain ? ": the next one is tried" : "");
                ci++;
                if (ci >= nchain) return false;
                while (!early.empty()) { redo.push_front(std::move(early.back())); early.pop_back(); }
            } else {
                early.clear();
                redo.clear();
                if (job.ring) { fprintf(stderr, "[rec] FFmpeg stopped (exit 0x%lX; ffmpeg.log says why): no more clips of this race\n", code); return false; }
                vfiles.push_back(vfile);
                fprintf(stderr, "[rec] FFmpeg stopped after %u pictures (exit 0x%lX; ffmpeg.log in the folder says why): "
                                "%s is kept%s\n", fed, code, utf8(vfile).c_str(),
                        part < 8 ? ", the rest goes to a new file" : "");
                if (part >= 8) return false;             // it keeps failing (a full disk?): the pictures way, or nothing
            }
        }
    }

    // The sound up to `until` (the recording's own time), into b when a video takes it, or into sound.wav. Sound
    // before the first picture isn't in the video.
    void sound_until(double until, std::vector<uint8_t>* b)
    {
        for (const Sound::Piece* p; (p = g_sound.front()) != nullptr; g_sound.pop()) {
            if (p->t >= until) break;
            const double t = clock.at(p->t);
            double at;
            if (!cuts.sound(t, &at) || base < 0.0 || at < base) continue;
            if (b) Mux::sound(*b, at, p->s, Sound::kFrames);
            else if (wav.is_open()) wav.put(at - base, p->s);
            sounds++;
        }
    }

    // What came after the last picture, for the end of a file.
    void sound_tail()
    {
        if (!job.sound || !last_tick) return;
        cur.clear();
        sound_until((double)last_tick / job.fps, video ? &cur : nullptr);
        if (video && f.pipe && !cur.empty()) ff_write(f, cur.data(), cur.size());
    }

    void video_close()
    {
        if (!f.proc && !f.pipe) return;
        sound_tail();
        const unsigned fed = f.fed;
        pieces(true);
        const DWORD code = ff_end(f, 20000);
        if (job.ring) return;
        vfiles.push_back(vfile);
        fprintf(stderr, "[rec] the video is finished: %s (%u pictures%s)\n", utf8(vfile).c_str(), fed,
                code == 0 ? "" : "; FFmpeg ended with an error, ffmpeg.log in the folder says which");
    }

    std::wstring png_name(unsigned no) const
    {
        wchar_t nm[40];
        swprintf(nm, 40, L"frame_%06u.png", no);
        return (std::filesystem::path(job.folder) / nm).wstring();
    }

    bool png_put(const std::vector<uint8_t>& bgr)
    {
        if (!fac && !fac_failed) {
            if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&fac))) || !fac) {
                fac = nullptr;
                fac_failed = true;
                fprintf(stderr, "[rec] Windows' picture codecs are not there: no picture can be written\n");
            }
        }
        const std::wstring file = png_name(png_n + 1);
        if (fac && write_png(fac, file, bgr.data(), w, h)) {
            png_n++;
            prev_png = file;
            return true;
        }
        fail_say();
        // the previous picture stands in, so the numbers have no gap (the encode stops at the first one missing)
        if (!prev_png.empty() && link_or_copy(prev_png, file)) { png_n++; return true; }
        return false;
    }

    bool png_repeat()
    {
        if (prev_png.empty()) return false;
        const std::wstring file = png_name(png_n + 1);
        if (!link_or_copy(prev_png, file)) { fail_say(); return false; }
        png_n++;
        return true;
    }

    void to_pictures()
    {
        video = false;
        r.video.store(false);
        fprintf(stderr, "[rec] no encoder could take the pictures: the rest of this recording is PNG pictures in %s "
                        "(GT5\\scripts\\encode_replays.ps1 makes the video)\n", utf8(job.folder).c_str());
        base = -1.0;                                     // sound.wav begins with the first of them
    }

    bool gone = false;                                   // a ring nobody takes pictures for any more

    // A new picture from a read-back buffer, for `tick`; the ticks since the last picture show the last again.
    void take(const uint8_t* p, const D3D12_PLACED_SUBRESOURCE_FOOTPRINT& fp, bool is_bgra, unsigned tick)
    {
        if (gone) return;
        if (last_tick && tick <= last_tick) return;      // not newer than the last (cannot happen: said for safety)
        const unsigned pw = fp.Footprint.Width, ph = fp.Footprint.Height;
        if (pw < 2 || ph < 2) return;
        const bool resized = w && (pw != w || ph != h || is_bgra != bgra);
        if (resized) {
            if (!said_size) {
                said_size = true;
                fprintf(stderr, "[rec] the window's picture changed size (%ux%u to %ux%u)%s\n", w, h, pw, ph,
                        video ? ": a new video file starts" : "");
            }
            if (video) { video_close(); base = -1.0; }
        }
        w = pw; h = ph; bgra = is_bgra;
        const double t = (double)(tick - 1) / job.fps;
        const double at = cuts.picture(t, last_tick ? (double)(last_tick - 1) / job.fps : -1.0);
        unsigned gap = last_tick ? tick - last_tick - 1 : 0;
        if (gap > job.fps * 10) {
            if (!said_cap) {
                said_cap = true;
                fprintf(stderr, "[rec] no picture for %u s (the window hidden?): 10 s of the last one stand in\n",
                        gap / job.fps);
            }
            gap = job.fps * 10 - 1;
        }
        if (gap && !resized) {
            unsigned done = gap;
            if (!video) for (unsigned k = done = 0; k < gap; k++) done += png_repeat();
            if (done && !job.ring) repeat_say(done);
        }
        if (base < 0.0) base = at;
        last_tick = tick;
        if (video) {
            cur.clear();
            if (job.sound) sound_until(t, &cur);
            const unsigned vw = w & ~1u, vh = h & ~1u;   // the encoders want them even
            const size_t n = (size_t)vw * vh * 3 / 2;
            Mux::picture(cur, at, n);
            const size_t front = cur.size();
            cur.resize(front + n);
            to_i420(p + fp.Offset, fp.Footprint.RowPitch, vw, vh, bgra, cur.data() + front);
            if (video_feed(cur)) {
                handed++;
                if (r.asked.load(std::memory_order_acquire)) pieces(false);
                return;
            }
            if (job.ring) {                              // no encoder: no clips, nothing else
                if (ci >= nchain) r.ring_bad.store(true);
                video = false;
                gone = true;
                return;
            }
            to_pictures();
            base = at;
        }
        if (job.sound) {
            if (!wav.is_open()) {
                FILE* o = nullptr;
                if (_wfopen_s(&o, (std::filesystem::path(job.folder) / L"sound.wav").c_str(), L"wb") == 0 && o) wav.open(o);
            }
            sound_until(t, nullptr);
        }
        cur.resize((size_t)w * h * 3);
        const int rr = bgra ? 2 : 0, b = bgra ? 0 : 2;
        for (unsigned y = 0; y < h; y++) {
            const uint8_t* src = p + fp.Offset + (size_t)y * fp.Footprint.RowPitch;
            uint8_t* dst = cur.data() + (size_t)y * w * 3;
            for (unsigned x = 0; x < w; x++, src += 4, dst += 3) { dst[0] = src[b]; dst[1] = src[1]; dst[2] = src[rr]; }
        }
        if (png_put(cur)) handed++;
    }

    void finish()
    {
        if (video) video_close();
        else if (!job.ring) sound_tail();
        pieces(true, true);                              // (what a video's end didn't answer)
        wav.close();
        if (fac) { fac->Release(); fac = nullptr; }
    }
};

// No picture of the last recording is in the thread's hands (its queue is empty, no buffer busy).
bool worker_idle()
{
    {
        std::lock_guard<std::mutex> lk(r.m);
        if (!r.q.empty()) return false;
    }
    for (unsigned i = 0; i < POOL; i++) if (r.pool[i].busy.load()) return false;
    return true;
}

// rec_info.txt beside the pictures or the video, written by the thread when it has finished: fps, width and height
// are what GT5\scripts\encode_replays.ps1 reads.
void info_write(const Out& o)
{
    const std::filesystem::path f = std::filesystem::path(o.job.folder) / L"rec_info.txt";
    FILE* out = nullptr;
    if (_wfopen_s(&out, f.c_str(), L"wb") != 0 || !out) {
        fprintf(stderr, "[rec] the recording's info file could not be written to %s\n", utf8(f.wstring()).c_str());
        return;
    }
    std::string files;
    for (const auto& v : o.vfiles) {
        if (!files.empty()) files += ", ";
        files += utf8(std::filesystem::path(v).filename().wstring());
    }
    const double secs = r.start_ms ? (double)((r.stop_ms ? r.stop_ms : GetTickCount64()) - r.start_ms) / 1000.0 : 0.0;
    const std::string at = utf8(o.job.start_at);
    fprintf(out, "fps=%u\nwidth=%u\nheight=%u\nframes=%u\ndropped=%u\nfailed=%u\nseconds=%.3f\nstart=%s\n"
                 "pictures=%u\nvideo=%s\nencoder=%s\nsound=%.1f\n",
            o.job.fps, o.w, o.h, o.handed, r.dropped.load(), r.failed.load(), secs, at.empty() ? "?" : at.c_str(),
            o.png_n, files.c_str(), o.vfiles.empty() ? "" : o.chain[o.ci < o.nchain ? o.ci : o.nchain - 1],
            (double)o.sounds * Sound::kFrames / 48000.0);
    fclose(out);
}

// The thread: every queued picture, in order: wait for the GPU, read the buffer, hand the picture on.
void worker_main(Job job)
{
    const HRESULT co = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    Out o;
    o.init(job);
    for (;;) {
        Item it;
        {
            std::unique_lock<std::mutex> lk(r.m);
            r.cv.wait(lk, [] { return !r.q.empty() || r.quit.load() != 0; });
            if (r.q.empty()) {
                if (r.quit.load()) break;
                continue;
            }
            it = r.q.front();
            r.q.pop_front();
        }
        if (it.mem.px) {                                 // another renderer's: its own memory
            int there = 0;
            for (const ULONGLONG t0 = GetTickCount64(); (there = it.mem.ready(it.mem.user)) == 0 && GetTickCount64() - t0 < 60000;) Sleep(1);
            if (there > 0) {
                D3D12_PLACED_SUBRESOURCE_FOOTPRINT fp = {};
                fp.Footprint.Width = it.mem.w;
                fp.Footprint.Height = it.mem.h;
                fp.Footprint.Depth = 1;
                fp.Footprint.RowPitch = it.mem.pitch;
                try {
                    o.take(it.mem.px, fp, it.mem.bgra, it.tick);
                } catch (...) {
                    fail_say();
                }
                r.written.store(o.handed);
            } else {
                fprintf(stderr, "[rec] a picture's GPU work never finished: it is left out\n");
                fail_say();
            }
            it.mem.give_back(it.mem.user);
            continue;
        }
        bool got = false;
        HANDLE ev = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        if (ev && it.fence && SUCCEEDED(it.fence->SetEventOnCompletion(it.value, ev)) &&
            WaitForSingleObject(ev, 60000) == WAIT_OBJECT_0)
            got = true;
        if (ev) CloseHandle(ev);
        if (!got) {
            fprintf(stderr, "[rec] a picture's GPU work never finished: it is left out\n");
            fail_say();
        } else {
            void* p = nullptr;
            const D3D12_RANGE all = { 0, (SIZE_T)it.total };
            if (SUCCEEDED(it.buf->Map(0, &all, &p)) && p) {
                try {
                    o.take((const uint8_t*)p, it.fp, it.bgra, it.tick);
                } catch (...) {
                    fail_say();   // no memory for the picture's copy
                }
                const D3D12_RANGE none = { 0, 0 };
                it.buf->Unmap(0, &none);
                r.written.store(o.handed);
            } else {
                fail_say();
            }
        }
        if (it.fence) it.fence->Release();
        if (it.buf) it.buf->Release();
        if (it.slot < POOL) r.pool[it.slot].busy.store(false);
        {
            std::lock_guard<std::mutex> lk(r.m);
            r.cv.notify_all();
        }
    }
    o.finish();
    r.written.store(o.handed);
    if (job.ring) {
        fprintf(stderr, "[rec] no more is kept for clips (%u pictures%s)\n", o.handed, g_sound.lost() ? ", some sound lost" : "");
        if (SUCCEEDED(co)) CoUninitialize();
        r.worker_done.store(true);
        return;
    }
    info_write(o);
    fprintf(stderr, "[rec] the recording is finished: %s (%u pictures, %u ticks without one of their own, %u not written, "
                    "%.1f s of sound%s)%s\n",
            utf8(job.folder).c_str(), o.handed, r.dropped.load(), r.failed.load(), (double)o.sounds * Sound::kFrames / 48000.0,
            g_sound.lost() ? ", some of it lost" : "",
            o.vfiles.empty() ? "; GT5\\scripts\\encode_replays.ps1 makes the video from its pictures" : "");
    if (SUCCEEDED(co)) CoUninitialize();
    r.worker_done.store(true);
}

// The pool: read-back buffers of the window picture's size, made once and kept between recordings.
bool pool_make(ID3D12Device* dev, const D3D12_RESOURCE_DESC& bb)
{
    bool bgra;
    switch (bb.Format) {
    case DXGI_FORMAT_R8G8B8A8_UNORM: case DXGI_FORMAT_R8G8B8A8_UNORM_SRGB: bgra = false; break;
    case DXGI_FORMAT_B8G8R8A8_UNORM: case DXGI_FORMAT_B8G8R8A8_UNORM_SRGB:
    case DXGI_FORMAT_B8G8R8X8_UNORM: case DXGI_FORMAT_B8G8R8X8_UNORM_SRGB: bgra = true; break;
    case DXGI_FORMAT_R8G8B8A8_TYPELESS: bgra = false; break;
    default:
        if (!r.pool_said) {
            r.pool_said = true;
            fprintf(stderr, "[rec] the window's picture has a format (%d) the recorder does not know\n", (int)bb.Format);
        }
        return false;
    }
    if (bb.Dimension != D3D12_RESOURCE_DIMENSION_TEXTURE2D || bb.SampleDesc.Count != 1 || !bb.Width || !bb.Height)
        return false;
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT fp = {};
    UINT64 total = 0;
    dev->GetCopyableFootprints(&bb, 0, 1, 0, &fp, nullptr, nullptr, &total);
    if (bb.Format == DXGI_FORMAT_R8G8B8A8_TYPELESS) fp.Footprint.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    if (!total || total > (UINT64)1 << 31) {
        if (!r.pool_said) {
            r.pool_said = true;
            fprintf(stderr, "[rec] the window's picture is too large to copy (%llu bytes)\n", (unsigned long long)total);
        }
        return false;
    }
    D3D12_HEAP_PROPERTIES hp = {};
    hp.Type = D3D12_HEAP_TYPE_READBACK;
    D3D12_RESOURCE_DESC bd = {};
    bd.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    bd.Width = total;
    bd.Height = 1;
    bd.DepthOrArraySize = 1;
    bd.MipLevels = 1;
    bd.SampleDesc.Count = 1;
    bd.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    for (unsigned i = 0; i < POOL; i++) {
        ID3D12Resource* buf = nullptr;
        if (FAILED(dev->CreateCommittedResource(&hp, D3D12_HEAP_FLAG_NONE, &bd, D3D12_RESOURCE_STATE_COPY_DEST, nullptr,
                                                IID_PPV_ARGS(&buf))) || !buf) {
            if (!r.pool_said) {
                r.pool_said = true;
                fprintf(stderr, "[rec] no memory for the pictures (%llu bytes each, %u of them)\n",
                        (unsigned long long)total, POOL);
            }
            for (unsigned k = 0; k < i; k++) if (r.pool[k].buf) { r.pool[k].buf->Release(); r.pool[k].buf = nullptr; }
            return false;
        }
        wchar_t nm[40];
        swprintf(nm, 40, L"gt5-rec-readback-%u", i);
        buf->SetName(nm);
        r.pool[i].buf = buf;
        r.pool[i].busy.store(false);
    }
    r.pool_fp = fp;
    r.pool_total = total;
    r.pool_bgra = bgra;
    r.pool_fmt = bb.Format;
    r.width = bb.Width;
    r.height = bb.Height;
    r.pool_ok = true;
    return true;
}

void pool_free()
{
    for (unsigned i = 0; i < POOL; i++)
        if (r.pool[i].buf) { r.pool[i].buf->Release(); r.pool[i].buf = nullptr; }
    r.pool_ok = false;
}

}  // namespace

bool running() { return r.running.load(); }
bool saving() { return !r.running.load() && r.worker.joinable() && !r.worker_done.load(); }
bool disk_full() { return r.running.load() && r.free_said; }
bool ring() { return r.ring.load(); }
unsigned lines() { return r.lines; }
unsigned session() { return r.session.load(); }

bool copy_piece(const wchar_t* src, double from, double to, const wchar_t* out)
{
    static const std::wstring exe = find_ffmpeg();
    if (exe.empty()) return false;
    wchar_t at[96] = L"", len[48] = L"";
    if (to > from) {
        swprintf(at, 96, L" -ss %.3f", from);
        swprintf(len, 48, L" -t %.3f", to - from);
    }
    std::wstring cmd = L"\"" + exe + L"\" -hide_banner -nostats -loglevel error -y" + at + L" -i \"" + src + L"\"" + len +
                       L" -map 0 -c copy -avoid_negative_ts make_zero -movflags +faststart \"" + out + L"\"";
    STARTUPINFOW si = {};
    si.cb = sizeof si;
    PROCESS_INFORMATION pi = {};
    if (!CreateProcessW(exe.c_str(), cmd.data(), nullptr, nullptr, FALSE, CREATE_NO_WINDOW | IDLE_PRIORITY_CLASS, nullptr, nullptr, &si, &pi)) return false;
    CloseHandle(pi.hThread);
    DWORD code = 1;
    if (WaitForSingleObject(pi.hProcess, 120000) != WAIT_OBJECT_0) TerminateProcess(pi.hProcess, 1);
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    std::error_code ec;
    if (code == 0 && std::filesystem::file_size(out, ec) > 4096 && !ec) return true;
    std::filesystem::remove(out, ec);
    return false;
}
bool ring_failed() { return r.ring_bad.load(); }

double clock()
{
    if (!r.running.load() || g_sound_held.load()) return -1.0;
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    return (double)((long long)now.QuadPart - (long long)g_sound_t0.load()) / g_sound_hz;
}

void on_piece(void (*fn)(const Piece&)) { g_piece.store(fn); }

void cut(double a, double b, unsigned id)
{
    bool there = false;
    {
        std::lock_guard<std::mutex> lk(r.m);
        if (!r.closed) { r.wants.push_back(Want{a, b, id}); there = true; }
    }
    if (there) r.asked.store(true, std::memory_order_release);
    else piece_out(id, false, std::wstring(), 0.0, 0.0);
}

static bool begin(Job& job, const SYSTEMTIME& t);

bool start(const wchar_t* root, unsigned fps)
{
    if (r.running.load()) return false;
    if (saving()) {                             // waiting for it here would hold the picture up, for good if FFmpeg hangs
        fprintf(stderr, "[rec] the last recording is still being saved: no new one yet\n");
        return false;
    }
    if (r.worker.joinable()) r.worker.join();   // done: only its handle
    std::error_code ec;
    std::filesystem::path dir(root && *root ? root : L"screenshots\\replays");
    std::filesystem::create_directories(dir, ec);
    if (!std::filesystem::is_directory(dir, ec)) {
        fprintf(stderr, "[rec] %s is not a folder that can be made: the recording could not start\n", utf8(dir).c_str());
        return false;
    }
    SYSTEMTIME t;
    GetLocalTime(&t);
    wchar_t stamp[48];
    swprintf(stamp, 48, L"%04u-%02u-%02u_%02u-%02u-%02u", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    std::filesystem::path session = dir / stamp;
    for (int n = 2; std::filesystem::exists(session, ec); n++) {
        wchar_t nm[64];
        swprintf(nm, 64, L"%s_%d", stamp, n);
        session = dir / nm;
    }
    if (!std::filesystem::create_directory(session, ec)) {
        fprintf(stderr, "[rec] %s could not be made: the recording could not start\n", utf8(session).c_str());
        return false;
    }
    if (fps < 5) fps = 5;
    if (fps > 60) fps = 60;
    Job job;
    job.folder = std::filesystem::absolute(session, ec).wstring();
    if (ec || job.folder.empty()) job.folder = session.wstring();
    job.fps = fps;
    job.codec = env_w(L"GT5_REC_CODEC");
    for (auto& c : job.codec) c = (wchar_t)std::towlower(c);
    if (job.codec != L"png") job.ffmpeg = find_ffmpeg();
    wchar_t at[32];
    swprintf(at, 32, L"%04u-%02u-%02u %02u:%02u:%02u", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
    job.start_at = at;
    if (job.codec == L"png")
        fprintf(stderr, "[rec] GT5_REC_CODEC=png: the recording is PNG pictures (GT5\\scripts\\encode_replays.ps1 makes the video)\n");
    else if (job.ffmpeg.empty())
        fprintf(stderr, "[rec] no ffmpeg.exe found (the install's ffmpeg folder, GT5_REC_FFMPEG, the PATH): the recording "
                        "is PNG pictures (GT5\\scripts\\encode_replays.ps1 makes the video)\n");
    r.video.store(!job.ffmpeg.empty());
    r.lines = 0;
    return begin(job, t);
}

// [highlights] The ring. work: the folder its pieces go to (made here). False: it can't run now, or here.
bool start_ring(const wchar_t* work, unsigned fps, unsigned lines)
{
    if (r.running.load() || saving() || r.ring_bad.load()) return false;
    if (r.worker.joinable()) r.worker.join();
    std::error_code ec;
    std::filesystem::create_directories(work, ec);
    if (!std::filesystem::is_directory(work, ec)) return false;
    Job job;
    job.ring = true;
    job.folder = std::filesystem::absolute(work, ec).wstring();
    if (ec || job.folder.empty()) job.folder = work;
    job.fps = fps < 5 ? 5 : fps > 60 ? 60 : fps;
    job.codec = env_w(L"GT5_REC_CODEC");
    for (auto& c : job.codec) c = (wchar_t)std::towlower(c);
    job.ffmpeg = find_ffmpeg();
    const char* chain[4];
    if (job.ffmpeg.empty() || !encoder_chain(job.codec, true, chain)) {
        fprintf(stderr, "[rec] no clips: %s\n", job.ffmpeg.empty() ? "no ffmpeg.exe found" : "no video encoder known for this graphics card");
        r.ring_bad.store(true);
        return false;
    }
    std::filesystem::remove(std::filesystem::path(job.folder) / L"ffmpeg.log", ec);
    SYSTEMTIME t;
    GetLocalTime(&t);
    r.video.store(true);
    r.lines = lines;
    return begin(job, t);
}

// What a video and a ring have in common: the clock, the sound, the thread.
static bool begin(Job& job, const SYSTEMTIME&)
{
    const unsigned fps = job.fps;
    r.ring.store(job.ring);
    {
        std::lock_guard<std::mutex> lk(r.m);
        r.wants.clear();
        r.closed = false;
    }
    r.asked.store(false);
    r.folder = job.folder;
    r.written.store(0);
    r.dropped.store(0);
    r.failed.store(0);
    r.pool_said = false;
    r.pool_wait = 0;
    r.free_check = 0;
    r.free_said = false;
    r.pending = nullptr;
    r.last_tick = 0;
    r.pending_tick = 0;
    r.start_ms = GetTickCount64();
    r.stop_ms = 0;
    LARGE_INTEGER freq, now;
    if (!QueryPerformanceFrequency(&freq) || freq.QuadPart <= 0) freq.QuadPart = 1000000;
    QueryPerformanceCounter(&now);
    r.tick_qpc = (double)freq.QuadPart / (double)fps;
    r.start_qpc = (unsigned long long)now.QuadPart;   // the first picture is due at once (tick 1)
    g_sound_hz = (double)freq.QuadPart;
    g_sound_t0.store(r.start_qpc);
    r.hold_qpc = 0;
    g_sound_held.store(false);
    const char* const quiet = getenv("GT5_REC_SOUND");
    job.sound = !(quiet && *quiet == '0') && g_sound.open();
    if (job.sound) cellAudio_set_tap(sound_tap);
    r.quit.store(false);
    r.worker_done.store(false);
    r.session.fetch_add(1);
    r.running.store(true);
    try {
        r.worker = std::thread(worker_main, job);
    } catch (...) {
        r.running.store(false);
        r.worker_done.store(true);
        cellAudio_set_tap(nullptr);
        g_sound.close();
        fprintf(stderr, "[rec] the writing thread could not be started\n");
        return false;
    }
    return true;
}

void stop()
{
    if (!r.running.load()) return;
    r.running.store(false);
    r.stop_ms = r.hold_qpc ? r.hold_ms : GetTickCount64();
    cellAudio_set_tap(nullptr);
    g_sound.close();
    // The thread finishes what it has (the queued pictures, then the video's end) on its own; the game goes on.
    r.quit.store(true);
    {
        std::lock_guard<std::mutex> lk(r.m);
    }
    r.cv.notify_all();
}

void shutdown()
{
    stop();
    r.quit.store(true);
    {
        std::lock_guard<std::mutex> lk(r.m);
    }
    r.cv.notify_all();
    if (r.worker.joinable()) {
        // The thread finishes the video (FFmpeg writes the file's end). A pipe FFmpeg stopped reading is cut
        // after 30 s, and a thread that still does not end is left behind rather than holding the game's exit.
        const unsigned long long t0 = GetTickCount64();
        while (!r.worker_done.load() && GetTickCount64() - t0 < 30000) Sleep(20);
        if (!r.worker_done.load()) {
            CancelSynchronousIo((HANDLE)r.worker.native_handle());
            const unsigned long long t1 = GetTickCount64();
            while (!r.worker_done.load() && GetTickCount64() - t1 < 30000) Sleep(20);
        }
        if (r.worker_done.load()) r.worker.join();
        else r.worker.detach();
    }
    pool_free();
    g_small.release();
    r.folder.clear();
}

void hold(bool on)
{
    if (!r.running.load() || on == (r.hold_qpc != 0)) return;
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    const unsigned long long ms = GetTickCount64();
    if (on) {
        g_sound_held.store(true);
        r.hold_qpc = (unsigned long long)now.QuadPart;
        r.hold_ms = ms;
    } else {
        r.start_qpc += (unsigned long long)now.QuadPart - r.hold_qpc;     // the clock goes on where it stood
        r.start_ms += ms - r.hold_ms;
        g_sound_t0.store(r.start_qpc);
        r.hold_qpc = 0;
        g_sound_held.store(false);
    }
}

unsigned due()
{
    if (!r.running.load() || r.hold_qpc) return 0;
    // the frame rate's tick, by the clock's count from the start: one picture a tick at most
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    const unsigned long long el = (unsigned long long)now.QuadPart - r.start_qpc;
    const unsigned tick = tick_of((double)el / r.tick_qpc, r.last_tick);
    if (!tick) return 0;
    // the disk: below a gigabyte free no picture is taken until there is room, so a recording never fills the
    // player's disk up (the pictures way takes a few megabytes a picture)
    const ULONGLONG now_ms = GetTickCount64();
    if (now_ms - r.free_check >= 1000) {
        r.free_check = now_ms;
        ULONGLONG free_bytes = 0;
        const std::wstring q = r.folder.empty() ? std::wstring(L"C:\\") : r.folder;
        ULARGE_INTEGER free_li = {};
        if (GetDiskFreeSpaceExW(q.c_str(), nullptr, nullptr, &free_li)) free_bytes = free_li.QuadPart;
        r.free_said = free_bytes && free_bytes < ((ULONGLONG)1 << 30);
        if (r.free_said) {
            static ULONGLONG said_at = 0;
            if (!said_at || now_ms - said_at > 60000) {
                said_at = now_ms;
                fprintf(stderr, "[rec] the disk has less than 1 GB free: no pictures are taken until there is room\n");
            }
        }
    }
    return r.free_said ? 0 : tick;
}

void hand_over(unsigned tick, const Memory& m)
{
    r.last_tick = tick;
    r.width = m.w;
    r.height = m.h;
    Item it;
    it.tick = tick;
    it.mem = m;
    {
        std::lock_guard<std::mutex> lk(r.m);
        r.q.push_back(it);
    }
    r.cv.notify_one();
}

bool record(ID3D12Device* dev, ID3D12GraphicsCommandList* l, ID3D12Resource* back_buffer, D3D12_RESOURCE_STATES state,
            unsigned part_w, unsigned part_h)
{
    if (!dev || !l || !back_buffer) return false;
    const unsigned tick = due();
    if (!tick) return false;
    // the pool: for this picture's size and format; kept between recordings when it is
    D3D12_RESOURCE_DESC bb = back_buffer->GetDesc();
    if (part_w && part_w < bb.Width) bb.Width = part_w;
    if (part_h && part_h < bb.Height) bb.Height = part_h;
    if (r.lines && bb.Height > r.lines && !g_small.failed()) {     // [highlights] smaller, on the card
        const unsigned h = r.lines & ~1u, w = (unsigned)(bb.Width * h / bb.Height) & ~1u;
        ID3D12Resource* const less = g_small.draw(dev, l, back_buffer, state, (unsigned)bb.Width, bb.Height, w, h, !worker_idle());
        if (less) {
            back_buffer = less;
            state = D3D12_RESOURCE_STATE_COPY_SOURCE;
            bb = less->GetDesc();
        } else if (!g_small.failed()) return false;
    }
    if (!r.pool_ok || bb.Format != r.pool_fmt || bb.Width != r.width || bb.Height != r.height) {
        if (r.pool_ok && !worker_idle()) return false;   // the last pictures of the old size are still in the thread's hands
        if (r.pool_ok) pool_free();
        if (r.pool_wait && GetTickCount64() < r.pool_wait) return false;   // a failure a moment ago: not again yet
        if (!pool_make(dev, bb)) { r.pool_wait = GetTickCount64() + 1000; return false; }
    }
    Slot* sl = nullptr;
    for (unsigned i = 0; i < POOL; i++) {
        bool expect = false;
        if (r.pool[i].busy.compare_exchange_strong(expect, true, std::memory_order_acq_rel, std::memory_order_acquire)) {
            sl = &r.pool[i];
            break;
        }
    }
    if (!sl) return false;   // every buffer is in the thread's hands: the tick gets the previous picture
    trans(l, back_buffer, state, D3D12_RESOURCE_STATE_COPY_SOURCE);
    D3D12_TEXTURE_COPY_LOCATION dst = {};
    dst.pResource = sl->buf;
    dst.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
    dst.PlacedFootprint = r.pool_fp;
    D3D12_TEXTURE_COPY_LOCATION src = {};
    src.pResource = back_buffer;
    src.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
    src.SubresourceIndex = 0;
    const D3D12_BOX box = { 0, 0, 0, (UINT)bb.Width, bb.Height, 1 };
    l->CopyTextureRegion(&dst, 0, 0, 0, &src, &box);
    trans(l, back_buffer, D3D12_RESOURCE_STATE_COPY_SOURCE, state);
    r.last_tick = tick;
    r.pending_tick = tick;
    r.pending = sl;
    return true;
}

void submitted(ID3D12Fence* fence, UINT64 value)
{
    Slot* sl = r.pending;
    r.pending = nullptr;
    if (!sl || !sl->buf) return;
    if (fence) fence->AddRef();
    if (sl->buf) sl->buf->AddRef();
    Item it;
    it.buf = sl->buf;
    it.fp = r.pool_fp;
    it.total = r.pool_total;
    it.bgra = r.pool_bgra;
    it.slot = (unsigned)(sl - r.pool);
    it.fence = fence;
    it.value = value;
    it.tick = r.pending_tick;
    {
        std::lock_guard<std::mutex> lk(r.m);
        r.q.push_back(it);
    }
    r.cv.notify_one();
}

void cancel()
{
    if (!r.pending) return;
    r.pending->busy.store(false);
    r.pending = nullptr;
}

Stats stats()
{
    Stats st = {};
    st.frames = r.written.load();
    st.dropped = r.dropped.load();
    st.failed = r.failed.load();
    st.seconds = r.start_ms ? (double)((r.hold_qpc ? r.hold_ms : GetTickCount64()) - r.start_ms) / 1000.0 : 0.0;
    st.width = r.width;
    st.height = r.height;
    st.video = r.video.load();
    return st;
}

const wchar_t* folder() { return r.folder.c_str(); }

}  // namespace gt5rec
