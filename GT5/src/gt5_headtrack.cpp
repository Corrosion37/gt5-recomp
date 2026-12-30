// Head tracking for the cockpit view: the player's own head turns and moves the driver's.
//
// PS3_HEADTRACK       1 = listen on this PC only (127.0.0.1): OpenTrack, AITrack, FaceTrackNoIR or TrackIR
//                         through OpenTrack, running on the same PC
//                     2 = listen on the network too: a phone app that sends to this PC directly
//                     unset / 0 = off: nothing here runs and no port is opened
// PS3_HEADTRACK_PORT  the UDP port; unset = 4242, OpenTrack's own default
//
// What is listened for is OpenTrack's "UDP over network" output: one datagram per sample, 48 bytes, six
// little-endian doubles: x, y, z in centimetres, then yaw, pitch, roll in degrees. Here x is to the right,
// y up, z back (away from the windscreen), yaw to the right, pitch up, roll to the right, as flight
// simulators take them; a direction that comes out backwards is turned round in the tracker (OpenTrack:
// Options > Output, the Invert boxes).
//
// A thread keeps the newest sample; gt5_cockpit.cpp asks for it once per camera update of the cockpit view
// and turns and moves the eye by it, after the game's own head movement and the settings there. When the
// tracker stops sending, the view eases back to straight ahead within about a second. A tracker that sends fewer
// samples than the screen shows pictures (a phone, 30 a second) is eased from one to the next. Nothing is sent
// anywhere, and nothing but the cockpit view's eye is changed.
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <atomic>
#include <chrono>
#include <mutex>
#include <thread>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
typedef SOCKET ht_socket;
#define HT_BAD INVALID_SOCKET
#define ht_close closesocket
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
typedef int ht_socket;
#define HT_BAD (-1)
#define ht_close close
#endif

// The settings registry (ps3recomp runtime/settings/gt5_settings.h).
extern "C" int gt5_setting_int(const char* key, int if_unset);
extern "C" void gt5_settings_on_change(const char* key,
                                       void (*fn)(const char* key, const char* old_value, const char* new_value, void* user),
                                       void* user);

namespace {

std::atomic<int> s_want_mode{0};      // 0 off, 1 this PC, 2 network
std::atomic<int> s_want_port{4242};
std::atomic<bool> s_thread_started{false};

std::mutex s_lock;
double s_pose[6];                     // x, y, z (cm), yaw, pitch, roll (degrees): the newest sample
int64_t s_pose_ms = -1;               // when it came (ms_now), -1 = none yet
double s_gap_ms = 4.0;                // from one sample to the next, as a rule
double s_shown[6];                    // what the view had last (gt5_headtrack_pose only)
bool s_shown_have;
float s_weight;                       // 0..1: how much of the sample the view shows (eases in and out)
int64_t s_weight_ms;

int64_t ms_now()
{
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}

double clampd(double v, double lo, double hi) { return v < lo ? lo : v > hi ? hi : v; }

// Six little-endian doubles, whatever this machine's byte order.
bool parse(const unsigned char* p, int n, double* out)
{
    if (n < 48) return false;
    for (int i = 0; i < 6; i++) {
        uint64_t u = 0;
        for (int b = 7; b >= 0; b--) u = (u << 8) | p[8 * i + b];
        double d;
        memcpy(&d, &u, 8);
        if (!(d == d) || fabs(d) > 1e6) return false;
        out[i] = d;
    }
    return true;
}

ht_socket open_socket(int mode, int port)
{
#ifdef _WIN32
    static bool started;
    if (!started) {
        WSADATA w;
        if (WSAStartup(MAKEWORD(2, 2), &w) != 0) return HT_BAD;
        started = true;
    }
#endif
    ht_socket s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (s == HT_BAD) return HT_BAD;
    sockaddr_in a;
    memset(&a, 0, sizeof a);
    a.sin_family = AF_INET;
    a.sin_port = htons((unsigned short)port);
    a.sin_addr.s_addr = htonl(mode == 2 ? INADDR_ANY : INADDR_LOOPBACK);
    if (bind(s, (const sockaddr*)&a, sizeof a) != 0) {
        ht_close(s);
        return HT_BAD;
    }
    return s;
}

void listener()
{
    ht_socket s = HT_BAD;
    int mode = 0, port = 0;
    bool said_first = false;
    int64_t again = 0;                // the port was taken: tried once more then
    for (;;) {
        const int want_mode = s_want_mode.load(), want_port = s_want_port.load();
        const bool changed = want_mode != mode || want_port != port;
        if (changed || (mode && s == HT_BAD && ms_now() >= again)) {
            if (s != HT_BAD) { ht_close(s); s = HT_BAD; }
            mode = want_mode; port = want_port;
            said_first = false;
            if (mode) {
                s = open_socket(mode, port);
                if (s == HT_BAD) {
                    again = ms_now() + 1000;
                    if (changed) fprintf(stderr, "[headtrack] UDP port %d is taken by another program: waiting for it\n", port);
                } else {
                    fprintf(stderr, "[headtrack] listening on UDP port %d (%s)\n", port,
                            mode == 2 ? "this PC and the network" : "this PC only");
                }
            }
        }
        if (s == HT_BAD) {
            std::this_thread::sleep_for(std::chrono::milliseconds(250));
            continue;
        }
        fd_set rd;
        FD_ZERO(&rd);
        FD_SET(s, &rd);
        timeval tv;
        tv.tv_sec = 0;
        tv.tv_usec = 250 * 1000;
        if (select((int)s + 1, &rd, nullptr, nullptr, &tv) <= 0) continue;
        unsigned char buf[256];
        const int n = (int)recv(s, (char*)buf, sizeof buf, 0);
        double v[6];
        if (!parse(buf, n, v)) continue;
        {
            std::lock_guard<std::mutex> g(s_lock);
            memcpy(s_pose, v, sizeof s_pose);
            const int64_t at = ms_now();
            if (s_pose_ms >= 0 && at - s_pose_ms < 200) s_gap_ms += ((double)(at - s_pose_ms) - s_gap_ms) * 0.1;
            s_pose_ms = at;
        }
        if (!said_first) {
            said_first = true;
            fprintf(stderr, "[headtrack] the tracker is sending (first sample: turn %.1f, up %.1f, tilt %.1f degrees)\n",
                    v[3], v[4], v[5]);
        }
    }
}

void refresh()
{
    int mode = gt5_setting_int("PS3_HEADTRACK", 0);
    if (mode < 0 || mode > 2) mode = 0;
    int port = gt5_setting_int("PS3_HEADTRACK_PORT", 4242);
    if (port < 1024 || port > 65535) port = 4242;
    s_want_port.store(port);
    s_want_mode.store(mode);
    if (mode && !s_thread_started.exchange(true)) std::thread(listener).detach();
}

void setting_changed(const char*, const char*, const char*, void*) { refresh(); }

}  // namespace

// Called once by gt5_cockpit.cpp when the game is loaded (one start-up hook for both files).
extern "C" void gt5_headtrack_start(void)
{
    refresh();
    gt5_settings_on_change("PS3_HEADTRACK", setting_changed, nullptr);
    gt5_settings_on_change("PS3_HEADTRACK_PORT", setting_changed, nullptr);
}

// For gt5_cockpit.cpp: whether head tracking is switched on (the cockpit camera is then wrapped).
extern "C" int gt5_headtrack_on(void)
{
    const int mode = gt5_setting_int("PS3_HEADTRACK", 0);   // the setting itself: asked from other files' change callbacks
    return mode == 1 || mode == 2;
}

// For gt5_cockpit.cpp, once per update of the cockpit view: the head's pose, already eased. out[0..2] = right,
// up, back in metres; out[3..5] = turn to the left, up, tilt to the right, in radians. Returns 0 when there is
// nothing to apply (off, no tracker, or eased all the way back).
extern "C" int gt5_headtrack_pose(float* out)
{
    if (!s_want_mode.load()) return 0;
    double v[6], gap;
    int64_t at;
    {
        std::lock_guard<std::mutex> g(s_lock);
        memcpy(v, s_pose, sizeof v);
        at = s_pose_ms;
        gap = s_gap_ms;
    }
    const int64_t now = ms_now();
    // Full weight while samples come; none once the newest is half a second old. The weight moves toward that
    // over about 0.4 s, so the view never jumps when the tracker starts, stops or loses the face.
    const float target = (at >= 0 && now - at < 500) ? 1.0f : 0.0f;
    float dt = (float)(now - s_weight_ms) / 1000.0f;
    s_weight_ms = now;
    if (dt < 0.0f || dt > 0.25f) dt = 0.25f;
    // 250 samples a second (OpenTrack) are shown as they come; 30 a second would be seen as steps. In between, the fewer the more.
    if (gap > 6.0 && s_shown_have && s_weight > 0.0f) {
        const double k = 1.0 - exp(-1000.0 * dt / (fmin(gap, 60.0) - 6.0));
        for (int i = 0; i < 6; i++) {
            double by = v[i] - s_shown[i];
            if (i >= 3) by = remainder(by, 360.0);
            v[i] = s_shown[i] + by * k;
        }
    }
    memcpy(s_shown, v, sizeof s_shown);
    s_shown_have = true;
    const float step = dt / 0.4f;
    if (s_weight < target) s_weight = fminf(target, s_weight + step);
    else if (s_weight > target) s_weight = fmaxf(target, s_weight - step);
    if (s_weight <= 0.0f || at < 0) return 0;
    const float w = s_weight * s_weight * (3.0f - 2.0f * s_weight);   // smooth at both ends
    out[0] = (float)clampd(v[0], -50.0, 50.0) * 0.01f * w;
    out[1] = (float)clampd(v[1], -50.0, 50.0) * 0.01f * w;
    out[2] = (float)clampd(v[2], -50.0, 50.0) * 0.01f * w;
    out[3] = -(float)clampd(v[3], -180.0, 180.0) * 0.01745329f * w;   // the tracker's yaw is to the right
    out[4] = (float)clampd(v[4], -89.0, 89.0) * 0.01745329f * w;
    out[5] = (float)clampd(v[5], -89.0, 89.0) * 0.01745329f * w;
    return 1;
}
