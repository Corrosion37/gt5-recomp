// gt5_camera_path.cpp - [campath] a camera path for the free camera, a small replay director (asked for on 17 Dec
// 2026). UTF-8.
//
// The player, in the free camera (F6): K adds the camera's place (and its turn and zoom) to the path, Shift+K
// adds a point the path cuts to instead of moving there, Backspace takes the last point away again and
// Shift+Backspace starts a new path (the old one is kept as a file of its own). L plays the path from its
// start, or stops it; Shift+L plays it and records it with the video recorder (F10's, gt5_rec_dx12.cpp), which
// stops at the path's end. While a path plays the camera follows it and the keys that fly it wait.
//
// Each new point takes GT5_CAMERA_PATH_SECS seconds to reach from the one before (4 unless set). The moves
// between points are smooth, start and stop gently and take the short way round (gt5_camera_path.h has the
// curve). The path plays in real time from when L is pressed: start the replay (or pause it) at the moment
// wanted, then press L. A camera path is in the track's own coordinates, so it fits the track it was made on.
//
// The path is a small text file, written at every change: GT5\camera\path.txt, or the file GT5_CAMERA_PATH
// names (a name alone: in GT5\camera; else relative to the GT5 folder). It is read again when that setting
// changes, so a shared path is used by copying its file into GT5\camera and naming it there (launcher > Game >
// Camera path file, or settings.bat). The format is in
// gt5_camera_path.h. Works wherever the free camera does; the recording part with Direct3D 12 only, as F10.
#include "gt5_menu_internal.h"
#include "gt5_photo.h"
#include "gt5_camera_path.h"

#include <atomic>
#include <filesystem>
#include <stdio.h>
#include <string>

// GT5/src/gt5_freecam.cpp
extern "C" int gt5_freecam_state(void);
extern "C" int gt5_freecam_pose(double pose[7]);
extern "C" void gt5_freecam_driver(int (*fn)(double now_s, double pose[7]));

namespace gt5m {
namespace {

// The notices' first lines, fixed, so the menu's other languages find them (a notice's first line is looked up).
[[maybe_unused]] const char* const kCampathNotices[][2] = {
    { "Camera path: point added", "镜头路径：已添加点" },
    { "Camera path: cut added", "镜头路径：已添加切换点" },
    { "Camera path: last point taken away", "镜头路径：已删除最后一个点" },
    { "Camera path: new path", "镜头路径：新路径" },
    { "Camera path: playing", "镜头路径：正在播放" },
    { "Camera path: playing and recording", "镜头路径：正在播放并录制" },
    { "Camera path: stopped", "镜头路径：已停止" },
    { "Camera path: finished", "镜头路径：播放完毕" },
    { "Camera path: add two points or more with K", "镜头路径：请先用 K 添加至少两个点" },
    { "Camera path: loaded", "镜头路径：已载入" },
    { "Camera path: the file can't be written", "镜头路径：无法写入文件" },
};

struct CamPath {
    SRWLOCK lk = SRWLOCK_INIT;       // the path, the times
    gt5campath::Path path;
    double length = 0.0;
    double start = -1.0;             // the free camera's clock at the path's start (-1: at its next step)
    std::atomic<int> playing{0};
    std::atomic<int> ended{0};
    bool rec_ours = false;           // the recording was started by Shift+L
    bool hooked = false;
    char setting[520] = "\x01";      // GT5_CAMERA_PATH as last read ("\x01": not yet)
    std::wstring file;
};
CamPath c;

std::wstring wide(const char* s)
{
    if (!s || !*s) return std::wstring();
    const int n = MultiByteToWideChar(CP_UTF8, 0, s, -1, nullptr, 0);
    if (n <= 1) return std::wstring();
    std::wstring w((size_t)n - 1, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s, -1, &w[0], n);
    return w;
}
std::string narrow(const std::wstring& w)
{
    if (w.empty()) return std::string();
    const int n = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), nullptr, 0, nullptr, nullptr);
    std::string out((size_t)(n > 0 ? n : 0), '\0');
    if (n > 0) WideCharToMultiByte(CP_UTF8, 0, w.c_str(), (int)w.size(), &out[0], n, nullptr, nullptr);
    return out;
}

void say(const char* en, const char* zh, const char* more)
{
    char e[240], z[240];
    snprintf(e, sizeof e, more && *more ? "%s\n%s" : "%s", en, more ? more : "");
    snprintf(z, sizeof z, more && *more ? "%s\n%s" : "%s", zh, more ? more : "");
    gt5_menu_notice(GT5_NOTICE_HUD, e, z, 3500);
}

// The free camera asks once a frame (its thread, under its own lock: nothing here calls back into it).
int drive(double now, double pose[7])
{
    if (!c.playing.load(std::memory_order_acquire)) return 0;
    AcquireSRWLockExclusive(&c.lk);
    if (c.start < 0.0) c.start = now;
    const double t = now - c.start;
    const bool ok = c.path.at(t, pose);
    const bool done = t >= c.length;
    ReleaseSRWLockExclusive(&c.lk);
    if (!ok) { c.playing.store(0); return 0; }
    if (done) { c.playing.store(0); c.ended.store(1); }
    return 1;
}

bool save_path()   // under c.lk
{
    std::error_code ec;
    const std::filesystem::path f(c.file);
    if (f.has_parent_path()) std::filesystem::create_directories(f.parent_path(), ec);
    FILE* fp = nullptr;
    if (_wfopen_s(&fp, c.file.c_str(), L"wb") != 0 || !fp) return false;
    const std::string t = c.path.text();
    const bool ok = fwrite(t.data(), 1, t.size(), fp) == t.size();
    return fclose(fp) == 0 && ok;
}

// GT5_CAMERA_PATH read; a new name loads its file (window or render thread).
void follow_setting()
{
    char b[520];
    gt5_setting_str("GT5_CAMERA_PATH", b, sizeof b);
    if (!strcmp(b, c.setting)) return;
    snprintf(c.setting, sizeof c.setting, "%s", b);
    std::wstring f = wide(b[0] ? b : "camera\\path.txt");
    if (f.find(L'\\') == std::wstring::npos && f.find(L'/') == std::wstring::npos) f = L"camera\\" + f;   // a bare name: in GT5\camera
    AcquireSRWLockExclusive(&c.lk);
    c.file = f;
    c.path.pts.clear();
    std::string text;
    FILE* fp = nullptr;
    if (_wfopen_s(&fp, f.c_str(), L"rb") == 0 && fp) {
        char buf[4096];
        size_t n;
        while ((n = fread(buf, 1, sizeof buf, fp)) > 0 && text.size() < (1u << 20)) text.append(buf, n);
        fclose(fp);
    }
    int bad = 0;
    const bool got = !text.empty() && c.path.parse(text.c_str(), &bad);
    c.length = c.path.length();
    const size_t pts = c.path.pts.size();
    const double len = c.length;
    ReleaseSRWLockExclusive(&c.lk);
    c.playing.store(0);
    if (got) {
        fprintf(stderr, "[campath] %s: %zu point(s), %.1f s%s\n", narrow(f).c_str(), pts, len, bad ? " (some lines could not be read)" : "");
        char more[160];
        snprintf(more, sizeof more, "%zu / %.1f s", pts, len);
        say("Camera path: loaded", "镜头路径：已载入", more);
    }
}

void hook()
{
    if (c.hooked) return;
    c.hooked = true;
    gt5_freecam_driver(drive);
}

const gt5_choice k_ch_secs[] = {
    { "2",  "2 s", "2 秒", 0 },
    { "3",  "3 s", "3 秒", 0 },
    { "",   "4 s", "4 秒", 0 },
    { "6",  "6 s", "6 秒", 0 },
    { "8",  "8 s", "8 秒", 0 },
    { "12", "12 s", "12 秒", 0 },
};
const gt5_setting_def k_campath_rows[] = {
    { "GT5_CAMERA_PATH_SECS", GT5_SET_CHOICE, GT5_APPLY_LIVE, GT5_PAGE_GAME, 0, "",
      "Camera path: time to each new point", "镜头路径：到达每个新点的时间",
      "In the free camera: K adds the camera's place to the path, Shift+K a point it cuts to, Backspace takes the last one away, L plays the path, Shift+L plays it and records a video (F10). The path is kept in GT5\\camera\\path.txt: share that file.",
      "在自由视角中：K 将当前镜头位置加入路径，Shift+K 加入一个直接切换到的点，Backspace 删除最后一个点，L 播放路径，Shift+L 播放并录制视频（F10）。路径保存在 GT5\\camera\\path.txt：分享该文件即可。",
      NULL, NULL, 0, 0, 0, 0, NULL, k_ch_secs, (int)(sizeof k_ch_secs / sizeof k_ch_secs[0]) },
};

}  // namespace

const gt5_setting_def* campath_rows(int* n)
{
    if (n) *n = (int)(sizeof k_campath_rows / sizeof k_campath_rows[0]);
    return k_campath_rows;
}

bool campath_key(unsigned vk, bool repeat, bool shift)
{
    if (gt5_freecam_state() != 2) return false;
    if (vk != 'K' && vk != 'L' && vk != VK_BACK) return false;
    if (repeat) return true;
    hook();
    follow_setting();
    char more[200];
    if (vk == 'L') {
        if (c.playing.exchange(0)) {
            if (c.rec_ours && rec_is_on()) rec_switch(false);
            c.rec_ours = false;
            say("Camera path: stopped", "镜头路径：已停止", nullptr);
            return true;
        }
        AcquireSRWLockExclusive(&c.lk);
        const size_t pts = c.path.pts.size();
        c.length = c.path.length();
        c.start = -1.0;
        const double len = c.length;
        ReleaseSRWLockExclusive(&c.lk);
        if (pts < 2) { say("Camera path: add two points or more with K", "镜头路径：请先用 K 添加至少两个点", nullptr); return true; }
        c.ended.store(0);
        c.playing.store(1, std::memory_order_release);
        snprintf(more, sizeof more, "%.1f s", len);
        if (shift && !rec_is_on()) {
            rec_switch(true);
            c.rec_ours = true;
            say("Camera path: playing and recording", "镜头路径：正在播放并录制", more);
        } else {
            say("Camera path: playing", "镜头路径：正在播放", more);
        }
        fprintf(stderr, "[campath] playing %zu point(s), %.1f s%s\n", pts, len, c.rec_ours ? ", recording" : "");
        return true;
    }
    if (c.playing.load()) return true;   // the path has the camera: points wait until it stops
    gt5campath::Point pt = {};
    if (vk == 'K' && !gt5_freecam_pose(pt.pose)) return true;   // (before the lock: the free camera's own is taken)
    AcquireSRWLockExclusive(&c.lk);
    bool ok = true;
    if (vk == 'K') {
        const int secs = gt5_setting_int("GT5_CAMERA_PATH_SECS", 4);
        pt.secs = c.path.pts.empty() ? 0.0 : (double)(secs >= 1 && secs <= 60 ? secs : 4);
        pt.cut = shift && !c.path.pts.empty();
        c.path.pts.push_back(pt);
        ok = save_path();
        c.length = c.path.length();
        snprintf(more, sizeof more, "%zu / %.1f s", c.path.pts.size(), c.length);
        ReleaseSRWLockExclusive(&c.lk);
        if (pt.cut) say("Camera path: cut added", "镜头路径：已添加切换点", more);
        else say("Camera path: point added", "镜头路径：已添加点", more);
    } else if (shift) {
        // A new path: the one there is kept as a file of its own first, nothing is lost.
        more[0] = 0;
        if (!c.path.pts.empty()) {
            SYSTEMTIME t;
            GetLocalTime(&t);
            wchar_t tail[64];
            swprintf(tail, 64, L"_%04u-%02u-%02u_%02u-%02u-%02u.txt", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, t.wSecond);
            std::filesystem::path keep(c.file);
            keep.replace_filename(keep.stem().wstring() + tail);
            const std::wstring now_file = c.file;
            c.file = keep.wstring();
            ok = save_path();
            c.file = now_file;
            snprintf(more, sizeof more, "%s", narrow(keep.filename().wstring()).c_str());
        }
        c.path.pts.clear();
        c.length = 0.0;
        ok = save_path() && ok;
        ReleaseSRWLockExclusive(&c.lk);
        say("Camera path: new path", "镜头路径：新路径", more);
    } else {
        if (!c.path.pts.empty()) c.path.pts.pop_back();
        ok = save_path();
        c.length = c.path.length();
        snprintf(more, sizeof more, "%zu / %.1f s", c.path.pts.size(), c.length);
        ReleaseSRWLockExclusive(&c.lk);
        say("Camera path: last point taken away", "镜头路径：已删除最后一个点", more);
    }
    if (!ok) {
        fprintf(stderr, "[campath] %s can't be written\n", narrow(c.file).c_str());
        say("Camera path: the file can't be written", "镜头路径：无法写入文件", nullptr);
    }
    return true;
}

void campath_frame()
{
    if (c.ended.exchange(0)) {
        if (c.rec_ours && rec_is_on()) rec_switch(false);
        c.rec_ours = false;
        say("Camera path: finished", "镜头路径：播放完毕", nullptr);
        fprintf(stderr, "[campath] finished\n");
    }
    if (c.playing.load() && gt5_freecam_state() != 2) {   // the free camera went off: the path stops with it
        c.playing.store(0);
        if (c.rec_ours && rec_is_on()) rec_switch(false);
        c.rec_ours = false;
    }
}

}  // namespace gt5m
