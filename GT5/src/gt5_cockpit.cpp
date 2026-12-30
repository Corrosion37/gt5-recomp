// Cockpit view: a wider (or narrower) field of view, and the driver's eye moved in the seat.
//
// PS3_COCKPIT_FOV     degrees added to the cockpit view's field of view, top to bottom (20 = 20 wider)
// PS3_COCKPIT_SEAT    centimetres the eye moves forward (negative: back)
// PS3_COCKPIT_HEIGHT  centimetres the eye moves up (negative: down)
// PS3_COCKPIT_HEAD    percent of the driver's head movement kept (braking, cornering, bumps): 100 = the
//                     game's, 0 = none; unset = 100
// PS3_COCKPIT_LEVEL   1 = the horizon stays level: the view keeps its direction but never tilts sideways
// PS3_COCKPIT_STEADY  1 low, 2 medium, 3 high: bumps, kerbs and hits move the car around the eye (gt5_steadyview.h); 0 / unset = off
// PS3_COCKPIT_LOOK    degrees the view turns toward the steering at full lock (look into turns): the
//                     steering of a wheel or mouse steering (wheel_host_read), else the controller's left
//                     stick (gt5_pad_steer); 0 / unset = off
// The tilt and the shake come from the car body (the view is fixed to it, before InCarCamera); the head
// movement InCarCamera adds is small (measured 29 Nov: a few tenths of a degree, a millimetre or two).
// GT5's NoiseCamera never runs in a race, so there is nothing of it to turn down.
// What is left once the horizon is level is the nose going up and down, and that is slow (hills, braking):
// smoothing it over a few frames changed nothing measurable, so it is left as the game has it.
// PS3_HEADTRACK       head tracking (gt5_headtrack.cpp): the player's own head, from OpenTrack's UDP output,
//                     turns and moves the eye after everything above
// All are unset by default (play.bat, the launcher's and the F1 menu's All settings > Camera), and then nothing here
// touches the game: the wrapper is only put in the camera's way once one of them is set. They follow
// the settings registry, so the menu changes them while a race runs.
// GT5_COCKPIT_PROBE=1 wraps from the start and logs, every 300 frames of the cockpit view, how much the
// view tilts and shakes before and after the game's head movement (and after the two settings above).
//
// GT5 builds each race camera from a chain of small camera objects (namespace GTCamera), owned by
// GTCamera::CameraOnboard. The view from the driver's seat ends with GTCamera::InCarCamera, and its
// apply() is handed the camera state, whose first 64 bytes are the eye's matrix (rows: right, up,
// back, position; metres in the world). apply() adds the driver's head movement (braking, cornering).
// After the chain, CameraOnboard gives every in-car view the same field of view, its own field at
// +0x368: 52.4 degrees top to bottom unless the game picked one of its other two (42, 35).
//
// Here InCarCamera's apply() is wrapped. Its function descriptor, which the vtable points at, is
// pointed at a host function instead: that runs the game's apply(), moves the eye along the camera's
// own axes, and sets the owner's in-car field of view to the game's value plus the extra degrees. The
// class is found by its C++ type name in the executable and the field by the code that reads it, so
// every release that has both works the same way; one that doesn't is logged and left alone. The
// chase, bumper and roof views and the menus don't use either.
//
// PS3_OUTSIDE_FOV     degrees added to the field of view of the other views Select picks (bumper, roof,
//                     chase): the same, for the views from outside the cockpit. Unset = nothing touched.
// Those views come from the same CameraOnboard: it keeps one camera state per mount (16 of 0x330 bytes),
// and once a tick its update (a virtual function, found by the code that copies the chosen state) copies
// the chosen view's state to where the race camera reads it, plus a second copy the change between
// views works from. Each state names its mount (+0x300), and the game's table of mounts says which kind
// each is: kind 1 is in-car, whose field of view is the cockpit's (above). Here that update is wrapped:
// after it, a copy whose mount is any other kind gets the extra degrees on its field of view (+0x70,
// degrees top to bottom). The game builds the copies again every tick, so nothing adds up. The replay's
// TV cameras, the menus' cameras and the free camera are other cameras and never pass through here.
//
// [chasecam] (GitHub #65)
// PS3_CHASE_DIST      percent of each car's own distance of the chase view (the camera behind the car): 100 = the
//                     game's, 70 = closer, 150 = further back. Unset (or 0) = the game's.
// PS3_CHASE_HEIGHT    the same for its height above the car.
// Every car has its own place for each view's camera (numbers in the car's model data; car-file camera tools
// change them). When CameraOnboard sets up a view's camera state it copies that car's numbers for the view's
// mount into the state, +0x2D0 (x, height, distance back; then angles, field of view), all in one function
// (Europe 1.00 0x00523DF8, Europe and US 2.11 0x0048272C; r3 the CameraOnboard, r4 the state, r5 the mount), and
// for the chase view (mount 1) MountOffsetCamera then moves the camera up and back by those two numbers, plus a
// fixed 0.26 m up and 1.36 m back of the game's own. That function is hooked at build time
// (src/native/ppu_natives.txt, hook:chase_mount -> gt5_hook_chase_mount at the end of this file): after it has
// run for mount 1, the height and the distance are scaled. The game copies them again from the car every time it
// sets the view up, so nothing adds up; read statically, that is every tick in a race (not yet seen running), and
// then a change from the in-game menu counts at once, else at the next time the view is set up.
// The fixed part is left as it is: 68 and 72 here are the same as a car file edited to 0.68 and 0.72 of its
// numbers. GT5 has one chase view (mount 1 is the only mount of its kind in the game's table); the look-back
// button in it turns the same camera round, and the side looks use mounts 10 and 11 (not changed).
//
// [orbit]
// GT5_ORBIT_CAM       1 = in the chase view the controller's right stick swings the camera around the car, and it
//                     swings back when the stick is let go; in the bumper, cockpit and roof views it turns the view
//                     to the side in place ([look]). Unset (or 0) = off. See "The orbit camera" below.
#include <chrono>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gt5_find.h"
#include "gt5_paused_view.h"
#include "gt5_steadyview.h"
#include "ppu_context.h"

extern "C" unsigned char* vm_base;
extern "C" void ps3_on_loaded(void (*fn)(void));
extern "C" void ppu_register_function(uint64_t addr, void (*fn)(ppu_context*));
extern "C" PPU_THREAD_LOCAL void (*g_trampoline_fn)(void*);
// The settings registry (ps3recomp runtime/settings/gt5_settings.h).
extern "C" double gt5_setting_float(const char* key, double if_unset);
extern "C" void gt5_settings_on_change(const char* key,
                                       void (*fn)(const char* key, const char* old_value, const char* new_value, void* user),
                                       void* user);
extern "C" volatile unsigned g_gt5_settings_gen;   // counts every change (one load to test)   [chasecam]

// The lifted function table (generated/ppu_recomp_table.cpp): guest address -> lifted function.
struct gt5_func_entry {
    uint64_t addr;
    void (*func)(ppu_context*);
    const char* name;
};
extern "C" const gt5_func_entry function_table[];
extern "C" const uint64_t function_table_count;

namespace {

// Where the executable and its data sit in guest memory: every GT5 release fits well inside this.
const uint32_t kImageLo = 0x00010000;
const uint32_t kImageHi = 0x02000000;

const uint32_t kInCarOwner = 0x08;       // InCarCamera: its CameraOnboard
const uint32_t kOwnerInCarFovy = 0x368;  // CameraOnboard: the in-car views' field of view, degrees

// CameraOnboard's own code that hands an in-car view that field of view (if (r5 == 1) state->fovy =
// this->incar_fovy): the same five instructions in every release looked at (Europe 01.00 and 2.17,
// Asia 01.00 and 2.01).
const uint32_t kInCarFovyCode[] = {0x2F850001, 0x4C9E0020, 0xC0030368, 0xD0040070, 0x4E800020};

float s_fov_extra;    // degrees
float s_seat_fwd;     // metres
float s_seat_up;      // metres
float s_head = 1.0f;  // the share of the game's head movement kept
bool s_level;         // keep the horizon level
int s_steady;         // PS3_COCKPIT_STEADY, 0 = off
float s_look;         // radians the view turns at full steering, 0 = off

// The player's steering, -1 (full left) .. +1 (full right). ps3recomp libs/hardware/wheel.h's WheelInput, the
// fields in the same order (a wheel, or the mouse with PS3_MOUSE_STEER); else the controller (gt5_freecam.cpp).
struct HostWheelInput {
    int connected;
    float steer, throttle, brake, clutch;
    int hat;
    unsigned buttons;
    int shifter, steer_g27;
};
extern "C" int wheel_host_read(HostWheelInput* out);
extern "C" float gt5_pad_steer(void);
extern "C" volatile long g_gt5_mirror_view;               // menu/gt5_menu.cpp: [mirror] the race the other way round
// Head tracking (gt5_headtrack.cpp): started here, asked once per update of the cockpit view.
extern "C" void gt5_headtrack_start(void);
extern "C" int gt5_headtrack_on(void);
extern "C" int gt5_headtrack_pose(float* out);
// The car's data for other programs and the menu's displays (gt5_telemetry.cpp): started here too.
extern "C" void gt5_telemetry_start(void);
// The game on the player's Discord profile (gt5_discord.cpp): started here as well, after the car's data.
extern "C" void gt5_discord_start(void);
// The game's own race display: its speedometer, its places on a wide picture (gt5_hud.cpp).
extern "C" void gt5_hud_start(void);
extern "C" int race_mirror_onboard_enter(uint32_t cam);   // gt5_mirror.cpp [bumper]: before the camera's update
extern "C" int gt5_ppu_hook_in_build(const char* name, unsigned* addr, int* how);   // gt5_carstats.cpp [chasecam]

float player_steer()
{
    HostWheelInput w;
    memset(&w, 0, sizeof w);
    const float turned = g_gt5_mirror_view ? -1.0f : 1.0f;   // [mirror] what the game is told
    if (wheel_host_read(&w) && w.steer == w.steer) return turned * fmaxf(-1.0f, fminf(1.0f, w.steer));
    return turned * gt5_pad_steer();
}
bool s_track;         // head tracking is on
bool s_probe;         // GT5_COCKPIT_PROBE=1
void (*s_apply)(ppu_context*);
uint32_t s_opd;       // InCarCamera::apply's function descriptor; 0 = no in-car camera in this executable
uint32_t s_code;      // the game's apply()
bool s_fov_ok;        // the in-car field of view is where it's expected
bool s_wrapped;       // the descriptor points at incar_apply

uint32_t rd32(uint32_t ea)
{
    uint32_t v;
    memcpy(&v, vm_base + ea, 4);
    return __builtin_bswap32(v);
}

void wr32(uint32_t ea, uint32_t v)
{
    v = __builtin_bswap32(v);
    memcpy(vm_base + ea, &v, 4);
}

float rdf(uint32_t ea)
{
    const uint32_t u = rd32(ea);
    float f;
    memcpy(&f, &u, 4);
    return f;
}

void wrf(uint32_t ea, float f)
{
    uint32_t u;
    memcpy(&u, &f, 4);
    wr32(ea, u);
}

float setting_number(const char* name, float lo, float hi)
{
    const float v = (float)gt5_setting_float(name, 0.0);   // "2.5" and "2,5" both, whatever the locale
    if (!(v == v)) return 0.0f;
    return v < lo ? lo : (v > hi ? hi : v);
}

// The first aligned word at or after `from` holding `value`, or 0.
uint32_t find_word(uint32_t value, uint32_t from)
{
    const uint32_t be = __builtin_bswap32(value);
    for (uint32_t ea = (from + 3) & ~3u; ea < kImageHi; ea += 4) {
        uint32_t w;
        memcpy(&w, vm_base + ea, 4);
        if (w == be) return ea;
    }
    return 0;
}

bool has_code(const uint32_t* words, int n)
{
    for (uint32_t ea = find_word(words[0], kImageLo); ea; ea = find_word(words[0], ea + 4)) {
        int i = 1;
        while (i < n && rd32(ea + 4 * i) == words[i]) i++;
        if (i == n) return true;
    }
    return false;
}

// A camera class's vtable entry for apply(), by its type name ("N8GTCamera11InCarCameraE"): the function
// descriptor's guest address, or 0.
uint32_t find_apply_opd(const char* kName)
{
    const size_t kLen = strlen(kName) + 1;   // with its terminating zero
    const unsigned char* lo = vm_base + kImageLo;
    const unsigned char* hi = vm_base + kImageHi;
    for (const unsigned char* p = lo; p + kLen <= hi; p++) {
        p = (const unsigned char*)memchr(p, 'N', (size_t)(hi - p));
        if (!p || p + kLen > hi) break;
        if (memcmp(p, kName, kLen) != 0 || p[-1] != 0) continue;
        const uint32_t name_ea = (uint32_t)(p - vm_base);
        // The type information object: {its own vtable, name, base class}; then the class's vtable:
        // {0, type information, virtual functions...}. apply() is the sixth function.
        for (uint32_t h = find_word(name_ea, kImageLo); h; h = find_word(name_ea, h + 4)) {
            const uint32_t ti = h - 4;
            if (!rd32(ti)) continue;
            for (uint32_t v = find_word(ti, kImageLo); v; v = find_word(ti, v + 4)) {
                const uint32_t vt = v - 4;
                if (rd32(vt) != 0) continue;
                const uint32_t opd = rd32(vt + 8 + 5 * 4);
                if (opd >= kImageLo && opd < kImageHi && (opd & 3) == 0) return opd;
            }
        }
    }
    return 0;
}

// A camera apply() as GT5 compiles it: opens a stack frame, makes calls, returns, and is short.
bool looks_like_apply(uint32_t code)
{
    if (code < kImageLo || code >= kImageHi || (code & 3)) return false;
    bool frame = false;
    for (uint32_t ea = code; ea < code + 16; ea += 4)
        if ((rd32(ea) & 0xFFFF0000u) == 0xF8210000u) frame = true;   // stdu r1,-N(r1)
    if (!frame) return false;
    int calls = 0;
    for (uint32_t ea = code; ea < code + 0x200; ea += 4) {
        const uint32_t w = rd32(ea);
        if ((w & 0xFC000003u) == 0x48000001u) calls++;             // bl
        if (w == 0x4E800020u) return calls >= 3;                    // blr
    }
    return false;
}

// The eye's matrix in a camera state: rows right, up, back, position (x, y, z; each row 16 bytes).
struct Eye {
    float r[4][3];
};

void eye_read(uint32_t st, Eye& e)
{
    for (int row = 0; row < 4; row++)
        for (int i = 0; i < 3; i++) e.r[row][i] = rdf(st + 0x10 * row + 4 * i);
}

void eye_write(uint32_t st, const Eye& e)
{
    for (int row = 0; row < 4; row++)
        for (int i = 0; i < 3; i++) wrf(st + 0x10 * row + 4 * i, e.r[row][i]);
}

float dot3(const float* a, const float* b) { return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]; }

void cross3(const float* a, const float* b, float* out)
{
    out[0] = a[1] * b[2] - a[2] * b[1];
    out[1] = a[2] * b[0] - a[0] * b[2];
    out[2] = a[0] * b[1] - a[1] * b[0];
}

bool norm3(float* v)
{
    const float l = sqrtf(dot3(v, v));
    if (!(l > 1e-6f)) return false;
    v[0] /= l; v[1] /= l; v[2] /= l;
    return true;
}

bool eye_sane(const Eye& e)
{
    for (int row = 0; row < 4; row++)
        for (int i = 0; i < 3; i++)
            if (!(e.r[row][i] == e.r[row][i]) || fabsf(e.r[row][i]) > 1e6f) return false;
    const float lb = dot3(e.r[2], e.r[2]), lr = dot3(e.r[0], e.r[0]);
    return lb > 0.9f && lb < 1.1f && lr > 0.9f && lr < 1.1f;
}

// Right and up again from "back" and a wanted right: square to each other, length 1, so that
// right x up = back as in the game's own matrices. False (nothing changed) when they can't be.
bool eye_square(Eye& e, const float* want_right)
{
    float back[3] = {e.r[2][0], e.r[2][1], e.r[2][2]};
    if (!norm3(back)) return false;
    const float d = dot3(want_right, back);
    float right[3] = {want_right[0] - d * back[0], want_right[1] - d * back[1], want_right[2] - d * back[2]};
    if (!norm3(right)) return false;
    float up[3];
    cross3(back, right, up);
    for (int i = 0; i < 3; i++) { e.r[0][i] = right[i]; e.r[1][i] = up[i]; e.r[2][i] = back[i]; }
    return true;
}

// GT5's world has y up. The sideways tilt (roll) and the nose up/down (pitch), in degrees.
float eye_roll(const Eye& e) { return asinf(fmaxf(-1.0f, fminf(1.0f, e.r[0][1]))) * 57.29578f; }
float eye_pitch(const Eye& e) { return asinf(fmaxf(-1.0f, fminf(1.0f, -e.r[2][1]))) * 57.29578f; }

// GT5_COCKPIT_PROBE: per 300 frames of the cockpit view, the tilt and how much it moves frame to frame
// (the shake), for the eye before the game's head movement, after it, and as finally used.
struct ProbeStage {
    double roll_sum, roll_sq, pitch_sum, pitch_sq, roll_step, pitch_step;
    float last_roll, last_pitch;
};
struct Probe {
    uint32_t st;
    int n;
    ProbeStage s[3];
    double move_sum, move_max, up_y_sum;
};

void probe_add(ProbeStage& p, const Eye& e, int n)
{
    const float roll = eye_roll(e), pitch = eye_pitch(e);
    p.roll_sum += roll; p.roll_sq += (double)roll * roll;
    p.pitch_sum += pitch; p.pitch_sq += (double)pitch * pitch;
    if (n) { p.roll_step += fabsf(roll - p.last_roll); p.pitch_step += fabsf(pitch - p.last_pitch); }
    p.last_roll = roll; p.last_pitch = pitch;
}

void probe_frame(uint32_t st, const Eye& pre, const Eye& game, const Eye& used)
{
    static Probe pr;
    static int lines;
    if (lines >= 120) return;
    if (pr.st != st) { memset(&pr, 0, sizeof pr); pr.st = st; }
    probe_add(pr.s[0], pre, pr.n);
    probe_add(pr.s[1], game, pr.n);
    probe_add(pr.s[2], used, pr.n);
    float d[3] = {game.r[3][0] - pre.r[3][0], game.r[3][1] - pre.r[3][1], game.r[3][2] - pre.r[3][2]};
    const double m = sqrt((double)dot3(d, d));
    pr.move_sum += m;
    if (m > pr.move_max) pr.move_max = m;
    pr.up_y_sum += pre.r[1][1];
    if (++pr.n < 300) return;
    static const char* const kName[3] = {"before", "game", "used"};
    for (int k = 0; k < 3; k++) {
        const ProbeStage& p = pr.s[k];
        const double rm = p.roll_sum / pr.n, pm = p.pitch_sum / pr.n;
        fprintf(stderr, "[cockpit-probe] %-6s roll %+6.2f (sd %5.2f, shake %.3f deg/frame)  pitch %+6.2f (sd %5.2f,"
                        " shake %.3f deg/frame)\n", kName[k], rm, sqrt(fmax(0.0, p.roll_sq / pr.n - rm * rm)),
                p.roll_step / (pr.n - 1), pm, sqrt(fmax(0.0, p.pitch_sq / pr.n - pm * pm)), p.pitch_step / (pr.n - 1));
    }
    fprintf(stderr, "[cockpit-probe] state 0x%08X: the game's head movement moves the eye %.3f m on average"
                    " (most %.3f m); up row y %.3f; head %.0f %%, level %d\n",
            st, pr.move_sum / pr.n, pr.move_max, pr.up_y_sum / pr.n, s_head * 100.0f, (int)s_level);
    lines += 4;
    memset(&pr, 0, sizeof pr);
    pr.st = st;
}

void incar_apply(ppu_context* ctx)
{
    const uint32_t self = (uint32_t)ctx->gpr[3];   // the InCarCamera
    const uint32_t st = (uint32_t)ctx->gpr[4];     // the camera state
    const float head = s_head;                     // the menu can change these on another thread
    const bool level = s_level, probe = s_probe, track = s_track;
    const int calm = s_steady;
    const float look = s_look;
    Eye pre;
    const bool steady = st && (head < 1.0f || level || calm || probe || look != 0.0f || track);
    if (steady) eye_read(st, pre);
    s_apply(ctx);
    while (g_trampoline_fn) {
        void (*tf)(void*) = g_trampoline_fn;
        g_trampoline_fn = nullptr;
        tf(ctx);
    }

    if (steady) {
        // apply() turned and moved the eye for the driver's head; keep only part of that, then (level)
        // take the sideways tilt out. Only for a matrix that looks like one, before and after.
        Eye game, e;
        eye_read(st, game);
        e = game;
        if (eye_sane(pre) && eye_sane(game)) {
            bool changed = false;
            if (head < 1.0f) {
                for (int row = 0; row < 4; row++)
                    for (int i = 0; i < 3; i++) e.r[row][i] = pre.r[row][i] + head * (game.r[row][i] - pre.r[row][i]);
                changed = eye_square(e, e.r[0]);
                if (!changed) e = game;
            }
            if (level) {
                Eye l = e;
                float* b = l.r[2];
                // The same direction, with "right" level: right = world up x back (y up).
                float right[3] = {b[2], 0.0f, -b[0]};
                if (norm3(right) && dot3(right, l.r[0]) > 0.0f && eye_square(l, right)) { e = l; changed = true; }
            }
            if (calm) {
                // One state per camera: a split screen has two.
                static struct { uint32_t of; double at; SteadyView v; } s_calm[4];
                int k = 0;
                while (k < 4 && s_calm[k].of != self) k++;
                if (k == 4) {                    // a new camera: a free place, or the one not used for longest
                    k = 0;
                    for (int i = 1; i < 4; i++) if (s_calm[i].at < s_calm[k].at) k = i;
                }
                if (s_calm[k].of != self) { s_calm[k].of = self; s_calm[k].at = 0.0; s_calm[k].v = SteadyView(); }
                const double now = std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
                const double dt = now - s_calm[k].at;
                s_calm[k].at = now;
                if (steady_step(s_calm[k].v, e.r, dt < 1.0 ? (float)dt : 1.0f, steady_amount(calm))) changed = true;
            }
            // Look into turns: the head turns about the view's own "up" toward the steering, smoothed over a few
            // frames. A positive angle looks left: right' = right cos - back sin, back' = back cos + right sin.
            static float s_look_now;
            const float want = look != 0.0f ? -player_steer() * look : 0.0f;
            s_look_now += 0.25f * (want - s_look_now);
            if (fabsf(s_look_now) < 1e-4f && want == 0.0f) s_look_now = 0.0f;
            if (s_look_now != 0.0f) {
                const float c = cosf(s_look_now), s = sinf(s_look_now);
                for (int i = 0; i < 3; i++) {
                    const float r = e.r[0][i], b = e.r[2][i];
                    e.r[0][i] = r * c - b * s;
                    e.r[2][i] = b * c + r * s;
                }
                changed = true;
            }
            // Head tracking: the player's head turns the view about its own axes (left, then up, then tilt),
            // and moves the eye along the axes the view had before that turn (the seat's).
            float hp[6];
            if (track && gt5_headtrack_pose(hp)) {
                float seat[3][3];
                memcpy(seat, e.r, sizeof seat);
                float c = cosf(hp[3]), s = sinf(hp[3]);
                for (int i = 0; i < 3; i++) {            // left: right' = right cos - back sin
                    const float r = e.r[0][i], b = e.r[2][i];
                    e.r[0][i] = r * c - b * s;
                    e.r[2][i] = b * c + r * s;
                }
                c = cosf(hp[4]); s = sinf(hp[4]);
                for (int i = 0; i < 3; i++) {            // up: back' = back cos - up sin
                    const float u = e.r[1][i], b = e.r[2][i];
                    e.r[1][i] = u * c + b * s;
                    e.r[2][i] = b * c - u * s;
                }
                c = cosf(hp[5]); s = sinf(hp[5]);
                for (int i = 0; i < 3; i++) {            // tilt to the right: right' = right cos - up sin
                    const float r = e.r[0][i], u = e.r[1][i];
                    e.r[0][i] = r * c - u * s;
                    e.r[1][i] = u * c + r * s;
                }
                for (int i = 0; i < 3; i++)
                    e.r[3][i] += hp[0] * seat[0][i] + hp[1] * seat[1][i] + hp[2] * seat[2][i];
                changed = true;
            }
            if (changed) eye_write(st, e);
            if (probe) probe_frame(st, pre, game, e);
        }
    }

    if (st && (s_seat_fwd != 0.0f || s_seat_up != 0.0f)) {
        // Rows of the eye's matrix: 0 right, 1 up, 2 back, 3 position. Forward is minus "back".
        for (int i = 0; i < 3; i++) {
            const float up = rdf(st + 0x10 + 4 * i), back = rdf(st + 0x20 + 4 * i);
            const float pos = rdf(st + 0x30 + 4 * i);
            wrf(st + 0x30 + 4 * i, pos + s_seat_up * up - s_seat_fwd * back);
        }
    }

    const uint32_t owner = self ? rd32(self + kInCarOwner) : 0;
    // The owner keeps the value from frame to frame, so the game's own number is what's there
    // unless it's the one written here last time (the game can switch between its three).
    static uint32_t last_owner;
    static float last_written, game_fov;
    static int logged;
    const float fov_extra = s_fov_extra;   // the menu can change it on another thread
    if (fov_extra == 0.0f && owner && owner == last_owner && last_written != 0.0f) {
        // Switched off while playing: the game's own number goes back, once.
        if (rdf(owner + kOwnerInCarFovy) == last_written) wrf(owner + kOwnerInCarFovy, game_fov);
        last_written = 0.0f;
        last_owner = 0;
    }
    if (fov_extra != 0.0f && owner) {
        const float now = rdf(owner + kOwnerInCarFovy);
        if (owner != last_owner || now != last_written) {
            if (now != game_fov && logged < 8) {
                logged++;
                fprintf(stderr, "[cockpit] the game's cockpit view: %.1f degrees, now %.1f\n", now,
                        fminf(fmaxf(now + fov_extra, 10.0f), 140.0f));
            }
            game_fov = now;
            last_owner = owner;
        }
        if (game_fov > 1.0f && game_fov < 179.0f) {
            last_written = fminf(fmaxf(game_fov + fov_extra, 10.0f), 140.0f);
            wrf(owner + kOwnerInCarFovy, last_written);
        }
    }
}

// Reads the three settings and, the first time one of them is set, points the descriptor at the wrapper
// (one aligned word of guest memory: a camera update on another thread sees the old or the new one).
// The wrapper stays once it is in: with all three back at zero it only runs the game's apply().
void cockpit_refresh()
{
    float fov = setting_number("PS3_COCKPIT_FOV", -30.0f, 60.0f);
    const float fwd = setting_number("PS3_COCKPIT_SEAT", -100.0f, 100.0f) / 100.0f;
    const float up = setting_number("PS3_COCKPIT_HEIGHT", -50.0f, 50.0f) / 100.0f;
    double head_pc = gt5_setting_float("PS3_COCKPIT_HEAD", 100.0);   // unset: all of the game's
    if (!(head_pc == head_pc)) head_pc = 100.0;
    const float head = (float)(head_pc < 0.0 ? 0.0 : head_pc > 100.0 ? 100.0 : head_pc) / 100.0f;
    const bool level = gt5_setting_float("PS3_COCKPIT_LEVEL", 0.0) != 0.0;
    const int calm = (int)setting_number("PS3_COCKPIT_STEADY", 0.0f, 3.0f);
    const float look = setting_number("PS3_COCKPIT_LOOK", 0.0f, 90.0f) * 0.01745329f;
    const bool track = gt5_headtrack_on() != 0;
    const bool steady = head < 1.0f || level || calm || s_probe || look != 0.0f || track;
    static bool said_none, said_fov;
    if (fov == 0.0f && fwd == 0.0f && up == 0.0f && !steady && !s_wrapped) return;   // the game as it is
    if (!s_opd || !s_apply) {
        if (!said_none) {
            said_none = true;
            if (!s_opd)
                fprintf(stderr, "[cockpit] no in-car camera found in this executable (0x%08X): cockpit settings"
                                " ignored\n", s_code);
            else
                fprintf(stderr, "[cockpit] the in-car camera (0x%08X) isn't in the lifted code: cockpit settings"
                                " ignored\n", s_code);
        }
        return;
    }
    if (fov != 0.0f && !s_fov_ok) {
        if (!said_fov) {
            said_fov = true;
            fprintf(stderr, "[cockpit] the in-car field of view isn't where it's expected in this executable:"
                            " PS3_COCKPIT_FOV ignored\n");
        }
        fov = 0.0f;
        if (fwd == 0.0f && up == 0.0f && !steady && !s_wrapped) return;
    }
    const bool changed = fov != s_fov_extra || fwd != s_seat_fwd || up != s_seat_up || head != s_head ||
                         level != s_level || calm != s_steady || look != s_look || track != s_track;
    s_fov_extra = fov; s_seat_fwd = fwd; s_seat_up = up; s_head = head; s_level = level; s_steady = calm; s_look = look;
    s_track = track;
    if (!s_wrapped) {
        // The descriptor's own address stands in for the function: the vtable call lands here.
        wr32(s_opd, s_opd);
        s_wrapped = true;
    }
    if (changed)
        fprintf(stderr, "[cockpit] field of view %+.0f degrees, seat %+.0f cm forward, %+.0f cm up, head movement"
                        " %.0f %%, horizon %s, steady view %d, look into turns %.0f degrees, head tracking %s (in-car camera"
                        " 0x%08X)\n", s_fov_extra,
                s_seat_fwd * 100.0f, s_seat_up * 100.0f, s_head * 100.0f, s_level ? "level" : "as in the game", s_steady,
                s_look * 57.29578f, s_track ? "on" : "off", s_code);
}

void cockpit_setting_changed(const char*, const char*, const char*, void*) { cockpit_refresh(); }

// ---- The outside views (PS3_OUTSIDE_FOV) --------------------------------------------------------------

// A camera state (0x330 bytes):
const uint32_t kStateFovy = 0x70;       // its field of view, degrees top to bottom
const uint32_t kStateMount = 0x300;     // its mount (the game's table below)
const int kMounts = 16;
const int kKindInCar = 1;

float s_out_extra;         // degrees
uint32_t s_ob_opd;         // CameraOnboard's update: its function descriptor, 0 = not found
uint32_t s_ob_code;
void (*s_ob_update)(ppu_context*);
uint32_t s_ob_active;      // CameraOnboard: the chosen view's index (only logged)
uint32_t s_ob_out[2];      // CameraOnboard: the two copies of the chosen view's state
bool s_ob_wrapped;
bool s_ob_probe;           // GT5_OUTFOV_PROBE=1: wrapped from the start, and every change of view logged
volatile bool s_ob_mirror; // [bumper] PS3_NO_MIRROR was on once: every update asks gt5_mirror.cpp first (stays)
int32_t s_mount_id[kMounts], s_mount_kind[kMounts];

// The kind of a mount by the game's table, or -1 when it isn't there.
int mount_kind(int32_t mount)
{
    if (mount < 0) return -1;
    for (int i = 0; i < kMounts; i++)
        if (s_mount_id[i] == mount) return s_mount_kind[i];
    return -1;
}

// The game's table of camera mounts, {mount, kind} x 16, starting {0,0} {26,1} {1,3} {6,5} in every
// release looked at (Europe 1.00, 2.11 and 2.17, Asia 1.00 and 2.01). False when it isn't found once.
bool find_mount_table()
{
    static const uint32_t kStart[] = {0, 0, 26, 1, 1, 3, 6, 5};
    uint32_t found = 0;
    for (uint32_t ea = find_word(26, kImageLo + 8); ea; ea = find_word(26, ea + 4)) {
        int i = 0;
        while (i < 8 && rd32(ea - 8 + 4 * i) == kStart[i]) i++;
        if (i < 8) continue;
        if (found) return false;   // twice: don't guess
        found = ea - 8;
    }
    if (!found) return false;
    for (int i = 0; i < kMounts; i++) {
        s_mount_id[i] = (int32_t)rd32(found + 8 * i);
        s_mount_kind[i] = (int32_t)rd32(found + 8 * i + 4);
    }
    return true;
}

// Is this CameraOnboard's per-tick update? It copies the chosen state twice (memcpy, r5 = 0x330); next
// to the first: lwz r4,ACTIVE(rX); mulli r4,r4,0x330; addi r4,r4,STATES; addi r0,rY,OUT; and an
// addi rX,rY,OUT2 just before the second.
bool parse_onboard_update(uint32_t code)
{
    if (code < kImageLo || code + 0x600 >= kImageHi || (code & 3)) return false;
    bool frame = false;
    for (uint32_t k = 0; k < 4; k++)
        if ((rd32(code + 4 * k) & 0xFFFF0000u) == 0xF8210000u) frame = true;   // stdu r1,-N(r1)
    if (!frame) return false;
    const uint32_t n = 0x600 / 4;
    uint32_t li5[2], nli = 0;
    for (uint32_t k = 0; k < n && nli < 2; k++)
        if (rd32(code + 4 * k) == 0x38A00330u) li5[nli++] = k;              // li r5,0x330
    if (nli < 2) return false;
    int64_t act = -1, states = -1, out = -1, out2 = -1;
    bool mul = false;
    for (uint32_t j = li5[0] >= 4 ? li5[0] - 4 : 0; j < li5[0] + 6 && j < n; j++) {
        const uint32_t w = rd32(code + 4 * j);
        if ((w & 0xFFE00000u) == 0x80800000u && act < 0) act = w & 0xFFFF;              // lwz r4,D(rX)
        if ((w & 0xFFFF0000u) == 0x38840000u) states = w & 0xFFFF;                      // addi r4,r4,S
        if ((w & 0xFFE00000u) == 0x38000000u && ((w >> 16) & 31)) out = w & 0xFFFF;      // addi r0,rY,O
        if (w == 0x1C840330u) mul = true;                                               // mulli r4,r4,0x330
    }
    for (uint32_t j = li5[1] >= 6 ? li5[1] - 6 : 0; j < li5[1]; j++) {
        const uint32_t w = rd32(code + 4 * j);
        if ((w >> 26) == 14 && ((w >> 16) & 31) && (w & 0xFFFF) >= 0x1000 && !(w & 0x8000))
            out2 = w & 0xFFFF;                                                          // addi rX,rY,O2
    }
    if (!mul || act < 0 || states < 0 || out < 0 || out2 < 0) return false;
    s_ob_active = (uint32_t)act;
    s_ob_out[0] = (uint32_t)out;
    s_ob_out[1] = (uint32_t)out2;
    return true;
}

// CameraOnboard's vtable entry for the update: the function descriptor's guest address, or 0.
uint32_t find_onboard_update_opd()
{
    static const char kName[] = "N8GTCamera13CameraOnboardE";
    const unsigned char* lo = vm_base + kImageLo;
    const unsigned char* hi = vm_base + kImageHi;
    uint32_t found = 0;
    for (const unsigned char* p = lo; p + sizeof kName <= hi; p++) {
        p = (const unsigned char*)memchr(p, 'N', (size_t)(hi - p));
        if (!p || p + sizeof kName > hi) break;
        if (memcmp(p, kName, sizeof kName) != 0 || p[-1] != 0) continue;
        const uint32_t name_ea = (uint32_t)(p - vm_base);
        for (uint32_t h = find_word(name_ea, kImageLo); h; h = find_word(name_ea, h + 4)) {
            const uint32_t ti = h - 4;
            if (!rd32(ti)) continue;
            for (uint32_t v = find_word(ti, kImageLo); v; v = find_word(ti, v + 4)) {
                const uint32_t vt = v - 4;
                if (rd32(vt) != 0) continue;
                for (int i = 0; i < 48; i++) {
                    const uint32_t opd = rd32(vt + 8 + 4 * i);
                    if (opd < kImageLo || opd >= kImageHi || (opd & 3)) break;
                    const uint32_t code = rd32(opd);
                    if (code < kImageLo || code >= kImageHi || (code & 3)) break;
                    if (!parse_onboard_update(code)) continue;
                    if (found && found != opd) return 0;   // two of them: don't guess
                    found = opd;
                }
            }
        }
    }
    if (found) parse_onboard_update(rd32(found));   // its offsets again (a later candidate may have set them)
    return found;
}

// One copy of the chosen view's state: an outside view gets the extra degrees. A copy the game didn't
// build again since the last tick (it still holds what was written here) is left as it is.
void outside_fix(uint32_t st, float extra)
{
    static struct { uint32_t st; float written; } s_last[8];
    static int s_next;
    int e = -1;
    for (int i = 0; i < 8; i++) if (s_last[i].st == st) e = i;
    if (e < 0) { e = s_next; s_next = (s_next + 1) & 7; s_last[e].st = st; s_last[e].written = 0.0f; }
    const float now = rdf(st + kStateFovy);
    if (s_last[e].written != 0.0f && now == s_last[e].written) return;
    s_last[e].written = 0.0f;
    if (extra == 0.0f) return;
    const int kind = mount_kind((int32_t)rd32(st + kStateMount));
    if (kind < 0 || kind == kKindInCar) return;
    if (!(now > 1.0f && now < 179.0f)) return;
    const float v = fminf(fmaxf(now + extra, 10.0f), 140.0f);
    wrf(st + kStateFovy, v);
    s_last[e].written = v;
}

// GT5_OUTFOV_PROBE: a line each time a CameraOnboard's chosen view changes (at most 200).
void outside_probe(uint32_t self)
{
    static struct { uint32_t self; int32_t key; } s_seen[8];
    static int s_lines;
    if (s_lines >= 200) return;
    const uint32_t a = self + s_ob_out[0], b = self + s_ob_out[1];
    const int32_t idx = (int32_t)rd32(self + s_ob_active);
    const int32_t ma = (int32_t)rd32(a + kStateMount), mb = (int32_t)rd32(b + kStateMount);
    const int32_t key = (idx & 0xFF) | ((ma & 0xFF) << 8) | ((mb & 0xFF) << 16);
    int e = -1, free_e = -1;
    for (int i = 0; i < 8; i++) {
        if (s_seen[i].self == self) e = i;
        if (!s_seen[i].self && free_e < 0) free_e = i;
    }
    if (e >= 0 && s_seen[e].key == key) return;
    if (e < 0) { if (free_e < 0) return; e = free_e; s_seen[e].self = self; }
    s_seen[e].key = key;
    s_lines++;
    fprintf(stderr, "[outfov-probe] onboard 0x%08X view %d: out mount %d kind %d fov %.2f | out2 mount %d kind %d fov %.2f\n",
            self, idx, ma, mount_kind(ma), rdf(a + kStateFovy), mb, mount_kind(mb), rdf(b + kStateFovy));
}

// ---- The orbit camera (GT5_ORBIT_CAM) [orbit] -------------------------------------------------------------------
// Asked for on Discord (6 Dec 2026): in the chase view, the controller's right stick swings the camera around the
// car, as in Forza, to see its side or its front; let go and it swings back to the game's own camera.
//
// It works on the same CameraOnboard update as the outside views' field of view above. After the game's update, a
// copy of the chosen view's state whose mount is the chase view's (kind 3 in the game's table: mount 1, the only
// one) is turned about the car. [look] (v0.1.206, the same player: "in bumper cam and interior cam use the right
// stick to look left and right") The other kinds in the game's table (the bumper, cockpit and roof views) turn in
// place instead, about the view's own up line through the eye, as a head turns: left and right only. The replay's
// TV cameras and the menus' cameras are other cameras and never in these copies.
// Where the car is: every camera state holds, at +0x40, the point its onboard view is built from (x, y, z; the
// world's metres, y up). RigidCamera::apply starts the bumper and roof views' eye there (the car's angles at +0x50),
// ChaseViewCamera::apply builds the chase view's frame on it (+0x1C0), and RoadCollisionCamera::apply makes the eye
// from that frame and the mount's offset (+0x240, MountOffsetCamera). DirectRaceCameraStatus, which the race view is
// drawn from, takes the eye's position from +0x30 and its rotation from the three rows above it, so turning the eye
// there turns what is drawn. (All read from the executables: the same code in Europe 1.00, 2.11 and 2.17, Asia 1.00
// and 2.01.)
// The turn: the whole camera turns about the upright line through that point (the stick across: up to 90 degrees
// at full deflection, the view looking to that side), then about the level line through it across the view (the
// stick up and down: up to 30 degrees higher or 10 lower, never under 2 degrees over the car). [orbit2] (v0.1.205,
// asked for by the same player: "look to that side, and back when pulled back, as Forza does") Where both halves of
// the stick are free (replays, or controls that leave it alone), its direction is where the view looks instead:
// right looks right, pulled back looks behind (the car's front), with no height change. Turned as one piece, the eye stays
// as far from the car as the game put it (PS3_CHASE_DIST and PS3_CHASE_HEIGHT included) and the car stays where it
// was in the picture. The angles follow the stick over about a tenth of a second, and go back to nothing when it is
// let go; at nothing the game's camera is left exactly as the game made it.
// The stick comes from the in-game menu's controller feed (gt5_freecam.cpp, gt5_pad_right_stick: every controller,
// and the keyboard's right-stick keys of PS3_KEYS); the game still gets the stick as before. GT5's own controls
// accelerate and brake with the right stick's up and down (GTController's default pad assignment, read from the
// executable; nothing on it across), so up and down only turn the camera where the game doesn't read them: in a
// replay, or when the player's controller settings in GT5 took them off (gt5_padmap.cpp reads the assignment in
// use: gt5_pad_right_stick_used). Across turns it unless the player put something there. The free camera (F6)
// draws over it while it is on, and the orbit lets go meanwhile. A build without the menu (Linux) has no feed, and
// the stick stays at rest here.
// A player's log: "[orbit]" lines when it is switched on or off, which halves of the stick turn it (at a change),
// and the first time it turned the chase view (with how far the eye is from the car).

extern "C" int gt5_pad_right_stick(float* x, float* y);   // gt5_freecam.cpp: the menu's controller feed
extern "C" float gt5_chat_view_turn(void);                // gt5_chat.cpp: [chat] radians
extern "C" int gt5_pad_right_stick_used(void);             // gt5_padmap.cpp: 1 across, 2 up and down, -1 not known
extern "C" int gt5_freecam_on(void);                       // gt5_freecam.cpp

const int kKindChase = 3;                 // the chase view's kind in the game's mount table
const uint32_t kStateCar = 0x40;          // a camera state: the point its onboard view is built from

// [orbit-math] The turn itself, apart from the game (orbit\test\orbit_test.cpp checks it on its own).
const double kOrbitPi = 3.14159265358979323846;
const double kOrbitSide = kOrbitPi / 2.0;              // radians at full stick across: the view looks to that side
                                                       // (v0.1.205; v0.1.195-204 swung on to the car's front)
const double kOrbitRise = 30.0 * kOrbitPi / 180.0;     // up to this much higher (the stick pulled down) ...
const double kOrbitDrop = 10.0 * kOrbitPi / 180.0;     // ... or lower (the stick pushed up)
const double kOrbitLowest = 2.0 * kOrbitPi / 180.0;    // the eye never lower than this over the car, seen from it
const double kOrbitHighest = 80.0 * kOrbitPi / 180.0;  // nor higher than this
const double kOrbitDead = 0.15;                        // the stick's dead zone
const double kOrbitTau = 0.10;                         // seconds the angles take for two thirds of the way
const double kOrbitNear = 2.5, kOrbitFar = 40.0;       // metres from the car for an eye to be turned

// One half axis of the stick past the dead zone: -1 .. +1.
double orbit_axis(double v)
{
    const double a = fabs(v);
    if (!(a > kOrbitDead)) return 0.0;
    const double s = a >= 1.0 ? 1.0 : (a - kOrbitDead) / (1.0 - kOrbitDead);
    return v < 0.0 ? -s : s;
}

// An angle dt seconds on toward the one wanted; exactly 0 once back within a tenth of a degree of it.
double orbit_follow(double now, double want, double dt)
{
    if (!(dt > 0.0)) return now;
    const double a = now + (want - now) * (1.0 - exp(-dt / kOrbitTau));
    return want == 0.0 && fabs(a) < 0.002 ? 0.0 : a;
}

// An angle within half a turn: views a whole turn apart are the same view.
double orbit_wrap(double a) { return a - 2.0 * kOrbitPi * floor(a / (2.0 * kOrbitPi) + 0.5); }

// [orbit3] The turn for a stick that points to ang (0 ahead, + right, half a turn = pulled back), pushed s (0..1) of its way, from the turn
// now: the view looks where the stick points once it is half pushed, below that a share of it. Always the short way there, so the stick can
// go round and round and the view with it. Barely pushed and straight back, left and right are two different views: the nearer one is kept.
double orbit_want(double ang, double s, double now)
{
    const double reach = s >= 0.5 ? 1.0 : s / 0.5;
    const double other = ang > 0.0 ? ang - 2.0 * kOrbitPi : ang + 2.0 * kOrbitPi;
    double want = -ang * reach;
    if (fabs(other) <= 1.1 * kOrbitPi && fabs(orbit_wrap(-other * reach - now)) < fabs(orbit_wrap(want - now))) want = -other * reach;
    return now + orbit_wrap(want - now);
}

// v turned by ang radians about the unit axis k (right hand).
void orbit_rot(const double k[3], double ang, double v[3])
{
    const double c = cos(ang), s = sin(ang);
    const double kv = k[0] * v[0] + k[1] * v[1] + k[2] * v[2];
    const double x[3] = {k[1] * v[2] - k[2] * v[1], k[2] * v[0] - k[0] * v[2], k[0] * v[1] - k[1] * v[0]};
    for (int i = 0; i < 3; i++) v[i] = v[i] * c + x[i] * s + k[i] * kv * (1.0 - c);
}

// The eye (16 floats: rows right, up, back, position, each x y z w) turned as one piece about car: yaw radians
// about the upright line through it (+ turns the view left), then pitch about the level line through it across the
// view (+ = the eye higher, looking down more), the pitch kept within the limits above. dist: how far the eye is
// from car. false (out untouched): not 2.5-40 m from it, or not numbers.
bool orbit_turn(const float in[16], const float car[3], double yaw, double pitch, float out[16], double* dist)
{
    double R[3][3], p[3];
    for (int r = 0; r < 3; r++)
        for (int i = 0; i < 3; i++) R[r][i] = in[4 * r + i];
    for (int i = 0; i < 3; i++) p[i] = (double)in[12 + i] - (double)car[i];
    const double d = sqrt(p[0] * p[0] + p[1] * p[1] + p[2] * p[2]);
    if (dist) *dist = d;
    if (!(d >= kOrbitNear && d <= kOrbitFar)) return false;   // NaN too
    for (int i = 0; i < 12; i++)
        if (!(fabs((double)in[i]) < 1e6)) return false;
    static const double kUp[3] = {0.0, 1.0, 0.0};
    if (yaw != 0.0) {
        for (int r = 0; r < 3; r++) orbit_rot(kUp, yaw, R[r]);
        orbit_rot(kUp, yaw, p);
    }
    const double bx = R[2][0], bz = R[2][2], lb = sqrt(bx * bx + bz * bz);
    if (pitch != 0.0 && lb > 1e-3) {
        const double h = p[1] / d;
        const double e0 = asin(h < -1.0 ? -1.0 : h > 1.0 ? 1.0 : h);   // the eye's height over the car, as an angle
        const double lo = -fmin(kOrbitDrop, fmax(0.0, e0 - kOrbitLowest));
        const double hi = fmin(kOrbitRise, fmax(0.0, kOrbitHighest - e0));
        pitch = pitch < lo ? lo : pitch > hi ? hi : pitch;
        // The view's level right (up x back): turning by -pitch about it lifts the eye behind the car.
        const double k[3] = {bz / lb, 0.0, -bx / lb};
        for (int r = 0; r < 3; r++) orbit_rot(k, -pitch, R[r]);
        orbit_rot(k, -pitch, p);
    }
    memcpy(out, in, 16 * sizeof(float));
    for (int r = 0; r < 3; r++)
        for (int i = 0; i < 3; i++) out[4 * r + i] = (float)R[r][i];
    for (int i = 0; i < 3; i++) out[12 + i] = (float)((double)car[i] + p[i]);
    return true;
}

// [look] The eye turned in place, about its own up row through its position (a head turning): yaw radians, + turns
// the view left. The up row and the position stay. false (out untouched): not numbers, or no up row.
bool look_turn(const float in[16], double yaw, float out[16])
{
    for (int i = 0; i < 15; i++)
        if (!(fabs((double)in[i]) < 1e6)) return false;
    double k[3] = {in[4], in[5], in[6]};
    const double l = sqrt(k[0] * k[0] + k[1] * k[1] + k[2] * k[2]);
    if (!(l > 0.5 && l < 2.0)) return false;
    for (int i = 0; i < 3; i++) k[i] /= l;
    double r[3] = {in[0], in[1], in[2]}, b[3] = {in[8], in[9], in[10]};
    orbit_rot(k, yaw, r);
    orbit_rot(k, yaw, b);
    memcpy(out, in, 16 * sizeof(float));
    for (int i = 0; i < 3; i++) {
        out[i] = (float)r[i];
        out[8 + i] = (float)b[i];
    }
    return true;
}
// [/orbit-math]

volatile bool s_orbit_on;                 // GT5_ORBIT_CAM
volatile bool s_orb_active;               // angles not at nothing, or a copy turned: the work goes on when off
volatile char s_orb_lock;                 // the onboard updates of a split screen may come from two threads
double s_orb_yaw, s_orb_pitch;            // radians now
double s_orb_t = -1.0;                    // seconds (steady clock) of the last step
int s_orb_said_halves = -1, s_orb_lines;
bool s_orb_said_turn, s_orb_said_far, s_orb_said_look;

// One copy of the chosen view's state, as last turned here.
struct OrbitCopy {
    uint32_t st;
    bool turned;                          // it holds what was written here (written[]), from game[] and car[]
    float game[16], car[3];
    uint32_t written[16];
};
OrbitCopy s_orb_copy[4];
int s_orb_next;

double orbit_clock()
{
    using namespace std::chrono;
    static const steady_clock::time_point t0 = steady_clock::now();
    return duration<double>(steady_clock::now() - t0).count();
}

// The angles toward the stick's, once per camera update (its two copies, and a split screen's two onboards, share a
// step taken within 4 ms).
void orbit_step()
{
    const double now = orbit_clock();
    if (s_orb_t >= 0.0 && now - s_orb_t < 0.004) return;
    double dt = s_orb_t < 0.0 ? 0.0 : now - s_orb_t;
    s_orb_t = now;
    if (dt > 0.1) dt = 0.1;   // after a pause or a load: no jump
    double want_yaw = 0.0, want_pitch = 0.0;
    float sx = 0.0f, sy = 0.0f;
    if (s_orbit_on && gt5_pad_right_stick(&sx, &sy) && !gt5_freecam_on()) {
        const int used = gt5_pad_right_stick_used();
        const bool across = used < 0 || !(used & 1);     // GT5's defaults leave it free
        const bool updown = used >= 0 && !(used & 2);    // GT5's defaults accelerate and brake with it
        const double x = orbit_axis(sx), y = orbit_axis(sy);
        const int halves = (across ? 1 : 0) | (updown ? 2 : 0);
        if ((x != 0.0 || y != 0.0) && halves != s_orb_said_halves && s_orb_lines < 8) {
            s_orb_said_halves = halves;
            s_orb_lines++;
            static const char* const kHalves[4] = {
                "neither half (the game's controls use both)",
                "across only (the game's controls use its up and down: the accelerator and the brake)",
                "up and down only (the game's controls use it across)",
                "across, and up and down (the game doesn't read them now)"};
            fprintf(stderr, "[orbit] the right stick turns the camera %s\n", kHalves[halves]);
        }
        if (across && updown) {
            // [orbit2] Both halves free: the stick's direction is where the view looks (right looks right, pushed
            // away is the game's camera, pulled back looks behind); how far it is pushed, how far the view turns.
            const double m = hypot((double)sx, (double)sy);
            if (m > kOrbitDead) {
                const double s = m >= 1.0 ? 1.0 : (m - kOrbitDead) / (1.0 - kOrbitDead);
                want_yaw = orbit_want(atan2((double)sx, -(double)sy), s, s_orb_yaw);   // 0 ahead, +pi/2 right, +-pi behind (y > 0: pulled back)
            }
        } else {
            if (across) want_yaw = -x * kOrbitSide;                            // right: the view looks right
            if (updown) want_pitch = y > 0.0 ? y * kOrbitRise : y * kOrbitDrop;   // pulled down: from higher up
        }
        if (g_gt5_mirror_view) want_yaw = -want_yaw;   // [chat] the picture is the other way round
    }
    if (want_yaw == 0.0) want_yaw = gt5_chat_view_turn();   // [chat]
    s_orb_yaw = orbit_wrap(orbit_follow(s_orb_yaw, want_yaw, dt));
    s_orb_pitch = orbit_follow(s_orb_pitch, want_pitch, dt);
}

void orbit_put(uint32_t st, const float m[16], uint32_t raw[16])
{
    for (int i = 0; i < 16; i++) {
        uint32_t u;
        memcpy(&u, &m[i], 4);
        wr32(st + 4 * i, u);
        if (raw) raw[i] = u;
    }
}

// One copy (st): turned by the angles now when it is the chase view's, turned in place by the angle across when it is
// another race view's ([look]), else left as the game made it.
void orbit_copy(uint32_t st)
{
    OrbitCopy* c = nullptr;
    for (OrbitCopy& x : s_orb_copy) if (x.st == st) c = &x;
    if (!c) {
        c = &s_orb_copy[s_orb_next];
        s_orb_next = (s_orb_next + 1) & 3;
        memset(c, 0, sizeof *c);
        c->st = st;
    }
    uint32_t cur[16];
    for (int i = 0; i < 16; i++) cur[i] = rd32(st + 4 * i);
    // The game builds the copies again every tick; one that still holds what was written here wasn't, and is turned
    // from the game's own view behind it (never twice), or given that back.
    const bool stale = c->turned && !memcmp(cur, c->written, sizeof cur);
    float eye[16], car[3];
    if (stale) {
        memcpy(eye, c->game, sizeof eye);
        memcpy(car, c->car, sizeof car);
    } else {
        for (int i = 0; i < 16; i++) memcpy(&eye[i], &cur[i], 4);
        for (int i = 0; i < 3; i++) car[i] = rdf(st + kStateCar + 4 * i);
    }
    c->turned = false;
    const double yaw = s_orb_yaw, pitch = s_orb_pitch;
    const int32_t mount = (int32_t)rd32(st + kStateMount);
    const int kind = mount_kind(mount);
    const bool chase = kind == kKindChase, onboard = kind >= 0 && !chase;   // [look] bumper, cockpit, roof
    if (chase ? yaw == 0.0 && pitch == 0.0 : !onboard || yaw == 0.0) {
        if (stale) orbit_put(st, eye, nullptr);   // the game's own back
        return;
    }
    float out[16];
    if (onboard) {
        if (!look_turn(eye, yaw, out)) {
            if (stale) orbit_put(st, eye, nullptr);
            return;
        }
        orbit_put(st, out, c->written);
        memcpy(c->game, eye, sizeof eye);
        memcpy(c->car, car, sizeof car);
        c->turned = true;
        if (!s_orb_said_look) {
            s_orb_said_look = true;
            fprintf(stderr, "[orbit] a view from the car (mount %d) turned for the first time: %.0f degrees\n", (int)mount,
                    -yaw * 180.0 / kOrbitPi);
        }
        return;
    }
    double dist = 0.0;
    if (!orbit_turn(eye, car, yaw, pitch, out, &dist)) {
        if (stale) orbit_put(st, eye, nullptr);
        if (!s_orb_said_far) {
            s_orb_said_far = true;
            fprintf(stderr, "[orbit] the chase view's eye is %.1f m from the car (not 2.5-40 m): left as it is\n", dist);
        }
        return;
    }
    orbit_put(st, out, c->written);
    memcpy(c->game, eye, sizeof eye);
    memcpy(c->car, car, sizeof car);
    c->turned = true;
    if (!s_orb_said_turn) {
        s_orb_said_turn = true;
        fprintf(stderr, "[orbit] the chase view turned for the first time: the eye is %.1f m from the car (%.0f degrees"
                        " around, %.0f up)\n", dist, -yaw * 180.0 / kOrbitPi, pitch * 180.0 / kOrbitPi);
    }
}

// After the game's update of a CameraOnboard (self): both copies of the chosen view's state.
void orbit_update(uint32_t self)
{
    if (!s_orbit_on && !s_orb_active && gt5_chat_view_turn() == 0.0f) return;   // off and back at the game's camera: nothing to do
    while (__atomic_test_and_set(&s_orb_lock, __ATOMIC_ACQUIRE)) {}
    orbit_step();
    orbit_copy(self + s_ob_out[0]);
    orbit_copy(self + s_ob_out[1]);
    bool any = s_orb_yaw != 0.0 || s_orb_pitch != 0.0;
    for (const OrbitCopy& c : s_orb_copy) any = any || c.turned;
    s_orb_active = any;
    __atomic_clear(&s_orb_lock, __ATOMIC_RELEASE);
}

// Reads GT5_ORBIT_CAM and, the first time it is on, points the update's descriptor at the wrapper (as
// outside_refresh does; the wrapper then stays, and with both off only runs the game's update).
void orbit_refresh()
{
    const bool on = gt5_setting_float("GT5_ORBIT_CAM", 0.0) > 0.5;
    static bool said_none;
    if (on == s_orbit_on) return;
    if (on && (!s_ob_opd || !s_ob_update)) {
        if (!said_none) {
            said_none = true;
            fprintf(stderr, "[orbit] the race camera's update %s: GT5_ORBIT_CAM ignored\n",
                    !s_ob_opd ? "isn't found in this executable" : "isn't in the lifted code");
        }
        return;
    }
    s_orbit_on = on;
    if (on && !s_ob_wrapped) {
        wr32(s_ob_opd, s_ob_opd);
        s_ob_wrapped = true;
    }
    if (on)
        fprintf(stderr, "[orbit] on: in the chase view the controller's right stick turns the camera about the car, in the"
                        " bumper, cockpit and roof views it turns the view to the side (race camera 0x%08X)\n", s_ob_code);
    else
        fprintf(stderr, "[orbit] off\n");
}

// [chat] The view can be turned by the chat too, whatever GT5_ORBIT_CAM says (gt5_chat.cpp asks once, when it is switched on).
bool s_turn_wanted;
void turn_wrap()
{
    if (!s_turn_wanted || s_ob_wrapped || !s_ob_opd || !s_ob_update) return;
    wr32(s_ob_opd, s_ob_opd);
    s_ob_wrapped = true;
}

void orbit_setting_changed(const char*, const char*, const char*, void*) { orbit_refresh(); }

void onboard_update(ppu_context* ctx)
{
    const uint32_t self = (uint32_t)ctx->gpr[3];   // the CameraOnboard
    if (s_ob_mirror && self) race_mirror_onboard_enter(self);   // [bumper] before the update builds the views' flags
    s_ob_update(ctx);
    while (g_trampoline_fn) {
        void (*tf)(void*) = g_trampoline_fn;
        g_trampoline_fn = nullptr;
        tf(ctx);
    }
    if (!self) return;
    const float extra = s_out_extra;   // the menu can change it on another thread
    outside_fix(self + s_ob_out[0], extra);
    outside_fix(self + s_ob_out[1], extra);
    if (s_ob_probe) outside_probe(self);
    orbit_update(self);   // [orbit] after the field of view: it only turns the eye
}

// Reads PS3_OUTSIDE_FOV and, the first time it is set, points the descriptor at the wrapper (which then
// stays; at zero it only runs the game's update).
void outside_refresh()
{
    const float fov = setting_number("PS3_OUTSIDE_FOV", -30.0f, 60.0f);
    static bool said_none;
    if (fov == 0.0f && !s_ob_wrapped && !s_ob_probe) return;   // the game as it is
    if (!s_ob_opd || !s_ob_update) {
        if (!said_none) {
            said_none = true;
            fprintf(stderr, "[cockpit] the race camera's update %s: PS3_OUTSIDE_FOV ignored\n",
                    !s_ob_opd ? "isn't found in this executable" : "isn't in the lifted code");
        }
        return;
    }
    const bool changed = fov != s_out_extra;
    s_out_extra = fov;
    if (!s_ob_wrapped) {
        wr32(s_ob_opd, s_ob_opd);
        s_ob_wrapped = true;
    }
    if (changed)
        fprintf(stderr, "[cockpit] outside views: field of view %+.0f degrees (race camera 0x%08X)\n", s_out_extra, s_ob_code);
}

void outside_setting_changed(const char*, const char*, const char*, void*) { outside_refresh(); }

// ---- The chase view's distance and height (PS3_CHASE_DIST, PS3_CHASE_HEIGHT) [chasecam] -----------------------

const int32_t kChaseMount = 1;            // the view behind the car: the only kind-3 mount in the game's table
const uint32_t kStateMountUp = 0x2D4;     // a camera state: its mount's height (the car's number, metres)
const uint32_t kStateMountBack = 0x2D8;   // and its distance back

// The function the build-time hook is on (src/native/ppu_natives.txt, hook:chase_mount) and its first words (word 7
// is a `bl`, compared by its opcode only; word 9 makes the camera state's +0x2D0 block the fix writes in). [releases]
// Until the overhaul this was looked for at the two places the hook's lines were made for (Europe 1.00 0x00523DF8,
// Europe / US 2.11 0x0048272C); now at the place the build's hook is on, so the menu row and the log follow what the
// build has. The same words are at one place in each of the five releases looked at (overhaul\releases\INVENTORY.md).
const uint32_t kChaseFnWords[] = {0xF821FF41, 0x7C0802A6, 0xFBA100A8, 0x7C9D2378, 0x7C641B78,
                                  0x38610070, 0xF80100D0, 0x48000001, 0x38000070, 0x3BBD02D0};
const int kChaseFnN = (int)(sizeof kChaseFnWords / sizeof kChaseFnWords[0]);

float s_chase_back = 1.0f;     // the share of each car's own distance kept
float s_chase_up = 1.0f;       // and of its height
unsigned s_chase_gen = ~0u;    // the settings generation they were read at
volatile bool s_chase_live;    // gt5_hook_chase_mount has run: the hook is in this build
uint32_t s_chase_fn;           // the function the build's hook is on, when its words are kChaseFnWords; 0 = none

// A share of the car's own, from a percent setting: unset, 0 or not a number = 1 (the game's); else 25..300 %.
float chase_share(const char* key)
{
    const double v = gt5_setting_float(key, 100.0);
    if (!(v == v) || v <= 0.0) return 1.0f;
    return (float)(v < 25.0 ? 25.0 : v > 300.0 ? 300.0 : v) / 100.0f;
}

// Reads both settings again when the registry has changed (one load of a global when it hasn't). Called from the
// hook, on the thread that runs the race camera.
void chase_read()
{
    const unsigned gen = g_gt5_settings_gen;
    if (gen == s_chase_gen) return;
    s_chase_gen = gen;
    const float back = chase_share("PS3_CHASE_DIST"), up = chase_share("PS3_CHASE_HEIGHT");
    if (back == s_chase_back && up == s_chase_up) return;
    s_chase_back = back;
    s_chase_up = up;
    fprintf(stderr, "[chasecam] chase view: distance %.0f %%, height %.0f %% of each car's own\n", back * 100.0f,
            up * 100.0f);
}

// At load: which of the hooked functions this executable has (for the menu and the log).
void chase_start()
{
    unsigned at = 0;
    bool words = false;
    if (gt5_ppu_hook_in_build("chase_mount", &at, nullptr) && gt5_find_in_code(at)) {
        int k = 0;
        for (; k < kChaseFnN; k++) {
            const uint32_t w = rd32(at + 4 * k);
            if (kChaseFnWords[k] == 0x48000001u ? (w & 0xFC000003u) != 0x48000001u : w != kChaseFnWords[k]) break;
        }
        words = k == kChaseFnN;
        if (words) s_chase_fn = at;
    }
    const float back = chase_share("PS3_CHASE_DIST"), up = chase_share("PS3_CHASE_HEIGHT");
    if (back == 1.0f && up == 1.0f) return;   // the game as it is: nothing to say
    if (s_chase_fn)
        fprintf(stderr, "[chasecam] PS3_CHASE_DIST %.0f %%, PS3_CHASE_HEIGHT %.0f %%: for the chase view's camera"
                        " (0x%08X, %s); a \"chase view of a car\" line follows when a race uses it\n",
                back * 100.0f, up * 100.0f, s_chase_fn, gt5_find_release_name());
    else if (at)
        fprintf(stderr, "[chasecam] PS3_CHASE_DIST / PS3_CHASE_HEIGHT are set; the chase view's hook is in this build"
                        " (0x%08X) but its code is not the one it was made for: the hook still runs\n", at);
    else
        fprintf(stderr, "[chasecam] PS3_CHASE_DIST / PS3_CHASE_HEIGHT are set, but the chase view's hook is not in"
                        " this build for this version of the game (%s): ignored\n", gt5_find_release_name());
}

// After the game copied a car's numbers for a view into a camera state (st): the chase view's height and distance
// scaled. A few lines (each new pair of the game's numbers, at most 8) say it happened and what the numbers were.
void chase_fix(uint32_t st, int32_t mount)
{
    if (!s_chase_live) s_chase_live = true;
    chase_read();
    if (mount != kChaseMount || !st) return;
    const float kb = s_chase_back, ku = s_chase_up;   // the menu can change them on another thread
    if (kb == 1.0f && ku == 1.0f) return;
    const float up = rdf(st + kStateMountUp), back = rdf(st + kStateMountBack);
    if (!(fabsf(up) < 100.0f) || !(fabsf(back) < 100.0f)) return;   // not numbers a car has
    wrf(st + kStateMountUp, up * ku);
    wrf(st + kStateMountBack, back * kb);
    static float s_said[8][2];
    static int s_n_said;
    if (s_n_said >= 8) return;
    for (int i = 0; i < s_n_said; i++)
        if (s_said[i][0] == back && s_said[i][1] == up) return;
    s_said[s_n_said][0] = back;
    s_said[s_n_said][1] = up;
    s_n_said++;
    fprintf(stderr, "[chasecam] chase view of a car: distance %.2f -> %.2f m, height %.2f -> %.2f m (the game adds"
                    " 1.36 m back and 0.26 m up of its own)\n", back, back * kb, up, up * ku);
}

void outside_find()
{
    static bool done;   // once: gt5_mirror.cpp's load hook can ask first (gt5_cockpit_nomirror_wrap)
    if (done) return;
    done = true;
    const char* probe = getenv("GT5_OUTFOV_PROBE");
    s_ob_probe = probe && probe[0] == '1';
    const uint32_t opd = find_onboard_update_opd();
    if (!opd || !find_mount_table()) return;
    s_ob_code = rd32(opd);
    for (uint64_t i = 0; i < function_table_count; i++)
        if (function_table[i].addr == s_ob_code) s_ob_update = function_table[i].func;
    s_ob_opd = opd;
    if (s_ob_update) ppu_register_function(opd, onboard_update);
    if (s_ob_probe)
        fprintf(stderr, "[outfov-probe] update 0x%08X (descriptor 0x%08X): view +0x%X, copies +0x%X +0x%X\n",
                s_ob_code, opd, s_ob_active, s_ob_out[0], s_ob_out[1]);
}

void gt5_cockpit_apply()
{
    // Found once, when the game is loaded; the wrapper is registered under the descriptor's address
    // (which nothing calls until cockpit_refresh points the descriptor at itself).
    const char* probe = getenv("GT5_COCKPIT_PROBE");
    s_probe = probe && probe[0] == '1';
    const uint32_t opd = find_apply_opd("N8GTCamera11InCarCameraE");
    s_code = opd ? rd32(opd) : 0;
    if (opd && looks_like_apply(s_code)) {
        s_opd = opd;
        s_fov_ok = has_code(kInCarFovyCode, 5);
        for (uint64_t i = 0; i < function_table_count; i++)
            if (function_table[i].addr == s_code) s_apply = function_table[i].func;
        if (s_apply) ppu_register_function(opd, incar_apply);
    }
    gt5_headtrack_start();   // reads PS3_HEADTRACK first: cockpit_refresh asks whether it is on
    cockpit_refresh();
    gt5_settings_on_change("PS3_HEADTRACK", cockpit_setting_changed, nullptr);
    gt5_settings_on_change("PS3_COCKPIT_FOV", cockpit_setting_changed, nullptr);
    gt5_settings_on_change("PS3_COCKPIT_SEAT", cockpit_setting_changed, nullptr);
    gt5_settings_on_change("PS3_COCKPIT_HEIGHT", cockpit_setting_changed, nullptr);
    gt5_settings_on_change("PS3_COCKPIT_HEAD", cockpit_setting_changed, nullptr);
    gt5_settings_on_change("PS3_COCKPIT_LEVEL", cockpit_setting_changed, nullptr);
    gt5_settings_on_change("PS3_COCKPIT_STEADY", cockpit_setting_changed, nullptr);
    gt5_settings_on_change("PS3_COCKPIT_LOOK", cockpit_setting_changed, nullptr);

    outside_find();
    outside_refresh();
    gt5_settings_on_change("PS3_OUTSIDE_FOV", outside_setting_changed, nullptr);
    orbit_refresh();   // [orbit]
    turn_wrap();       // [chat]
    gt5_settings_on_change("GT5_ORBIT_CAM", orbit_setting_changed, nullptr);

    chase_start();   // [chasecam] only looks and logs: the settings are read by the hook itself

    gt5_telemetry_start();
    gt5_discord_start();
    gt5_hud_start();
}

const int s_registered = (ps3_on_loaded(gt5_cockpit_apply), 0);

}  // namespace

// For the in-game menu: whether the outside views' field of view can be changed in this executable.
extern "C" int gt5_outside_fov_found(void) { return s_ob_opd && s_ob_update ? 1 : 0; }

// [orbit] For the in-game menu: whether the chase view can be turned with the right stick in this executable.
extern "C" int gt5_orbit_found(void) { return s_ob_opd && s_ob_update ? 1 : 0; }

// [bumper] For gt5_mirror.cpp, the first time PS3_NO_MIRROR is on: points the race camera's update at the wrapper
// (which then stays, as for PS3_OUTSIDE_FOV), and from then on the wrapper calls race_mirror_onboard_enter before
// every update, so that the camera's own no-mirror byte is set before the views' flags are built. 1 = done, 0 = the
// update isn't found in this executable, -1 = it isn't in the lifted code.
extern "C" int gt5_cockpit_nomirror_wrap(void)
{
    outside_find();   // once
    if (!s_ob_opd) return 0;
    if (!s_ob_update) return -1;
    s_ob_mirror = true;
    if (!s_ob_wrapped) {
        wr32(s_ob_opd, s_ob_opd);
        s_ob_wrapped = true;
    }
    return 1;
}

// For the in-game menu: whether the cockpit view's head movement and level horizon can be set.
extern "C" int gt5_cockpit_steady_found(void) { return s_opd && s_apply ? 1 : 0; }

// [pausedview] (gt5_paused_view.h) What each race camera had in its last step: written by the race's own thread, read by the scene's
// only while the race is paused.
extern "C" int cellPad_race_pause_state(void);   // libs/input/cellPad.c: 1 paused, 0 running, -1 not known
namespace {
struct CameraStep {
    uint32_t self;            // the CameraOnboard, 0 = none yet
    unsigned gen;             // the settings it was made with
    float cockpit, outside;   // the player's extra degrees for either kind of view
    float back, up;           // the car's own numbers for the chase view
    float share_back, share_up;
} s_step[4];
volatile unsigned s_step_gen;   // the settings of the last step of any

void step_note(uint32_t self, uint32_t st, int32_t mount)     // before chase_fix: the car's own numbers are still there
{
    static int next;
    CameraStep* c = nullptr;
    for (CameraStep& x : s_step) if (x.self == self) c = &x;
    if (!c) { c = &s_step[next]; next = (next + 1) & 3; *c = CameraStep(); c->self = self; }
    if (mount == kChaseMount && st) { c->up = rdf(st + kStateMountUp); c->back = rdf(st + kStateMountBack); }
    s_step_gen = c->gen = g_gt5_settings_gen;
    c->cockpit = s_wrapped ? s_fov_extra : 0.0f;
    c->outside = s_ob_wrapped ? s_out_extra : 0.0f;
    chase_read();
    c->share_back = s_chase_back;
    c->share_up = s_chase_up;
}
}  // namespace
// Whether the player changed a setting since the race was paused: asked for each view the scene wants, so no more than two loads
// while driving.
extern "C" int gt5_paused_view_due(void)
{
    return s_step_gen && s_step_gen != g_gt5_settings_gen && s_ob_opd && cellPad_race_pause_state() == 1;
}
// Then for a view (is_view) or a projection the scene got: 1 = changed.
extern "C" int gt5_paused_view_apply(int is_view, float m[16])
{
    for (const CameraStep& c : s_step) {
        if (!c.self || c.gen != s_step_gen) continue;                  // (a race before this one)
        const uint32_t st = c.self + s_ob_out[0];
        const int32_t mount = (int32_t)rd32(st + kStateMount);
        const int kind = mount_kind(mount);
        if (kind < 0) continue;
        gt5_paused_view v;
        for (int i = 0; i < 3; i++) { v.behind[i] = rdf(st + 0x20 + 4 * i); v.eye[i] = rdf(st + 0x30 + 4 * i); }
        v.fovy = rdf(st + kStateFovy);
        v.extra = kind == kKindInCar ? c.cockpit : c.outside;
        v.chase = mount == kChaseMount;
        v.back = c.back; v.up = c.up; v.share_back = c.share_back; v.share_up = c.share_up;
        if (is_view ? v.view(m, chase_share("PS3_CHASE_DIST"), chase_share("PS3_CHASE_HEIGHT"))
                    : v.projection(m, kind == kKindInCar ? s_fov_extra : s_out_extra)) return 1;
    }
    return 0;
}

// [chasecam] The build-time hook (src/native/ppu_natives.txt, hook:chase_mount): runs after the game's function that
// copies a car's numbers for one view into a camera state (r3 the CameraOnboard, r4 the state, r5 the mount; the
// values they had on entry).
extern "C" void gt5_hook_chase_mount(ppu_context*, uint64_t r3, uint64_t r4, uint64_t r5, uint64_t)
{
    if (r3) step_note((uint32_t)r3, (uint32_t)r4, (int32_t)(uint32_t)r5);
    chase_fix((uint32_t)r4, (int32_t)(uint32_t)r5);
}

// [chat]
extern "C" int gt5_view_turn_found(void) { return s_ob_opd && s_ob_update ? 1 : 0; }
extern "C" void gt5_view_turn_wanted(void) { s_turn_wanted = true; turn_wrap(); }

// For the in-game menu: whether the chase view's distance and height can be set (the build's hook is on the function
// it was made for, or the hook has already run).
extern "C" int gt5_chasecam_found(void) { return s_chase_fn || s_chase_live ? 1 : 0; }
