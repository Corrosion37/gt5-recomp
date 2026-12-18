// gt5_cpuline.cpp - [cpu] the PC's processor as Windows tells it to a program without administrator rights (see
// gt5_cpuline.h for what it can and can't tell): for the in-game menu's readout, and a log line.
//
//   [cpu] whole PC 54 % busy, the game 38 % of all 16 processors, clock 4.1 GHz on average (base 3.2), thermal
//         zone 28 C, unchanged so far (an ACPI zone, likely not a processor sensor)
//
// Log (play.err): every 30 s while Run cooler (GT5_COOL) is on, so its testers can send what it did;
// GT5_CPU_LOG=<seconds> (5 to 600) for the line at any level, e.g. for a before-and-after with Run cooler off;
// GT5_CPU_LOG=0 none. The menu (F1, its readout): one more line, one look a second while it is on the screen,
// also only while one of the two is on. Nothing runs otherwise: the thread starts at the first ask and waits on
// an event while nobody wants numbers.
//
// The numbers are Windows' performance counters (pdh.dll, loaded when first needed, English counter names so a
// Windows in any language works): \Processor Information(_Total)\% Processor Utility (Task Manager's figure;
// \Processor(_Total)\% Processor Time before Windows 8), % Processor Performance x Processor Frequency (the average
// clock), \Thermal Zone Information(*)\High Precision Temperature and % Passive Limit. The game's share is its own
// process time. Windows only (GT5_WINDOWS_ONLY / $notOnLinux).
#ifdef _WIN32
#include <windows.h>
#include <pdh.h>
#include <pdhmsg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <atomic>
#include <thread>

#include "gt5_cpuline.h"

extern "C" void ps3_on_loaded(void (*fn)(void));
extern "C" int gt5_setting_int(const char* key, int if_unset);
extern "C" int gt5_cool_level(void);   // gt5_settings.c: [cool] Run cooler, 0 = off
extern "C" void gt5_settings_on_change(const char* key,
                                       void (*fn)(const char* key, const char* old_value, const char* new_value,
                                                  void* user),
                                       void* user);

namespace {

typedef PDH_STATUS(WINAPI* open_fn)(LPCWSTR, DWORD_PTR, PDH_HQUERY*);
typedef PDH_STATUS(WINAPI* add_fn)(PDH_HQUERY, LPCWSTR, DWORD_PTR, PDH_HCOUNTER*);
typedef PDH_STATUS(WINAPI* collect_fn)(PDH_HQUERY);
typedef PDH_STATUS(WINAPI* value_fn)(PDH_HCOUNTER, DWORD, LPDWORD, PPDH_FMT_COUNTERVALUE);
typedef PDH_STATUS(WINAPI* array_fn)(PDH_HCOUNTER, DWORD, LPDWORD, LPDWORD, PPDH_FMT_COUNTERVALUE_ITEM_W);
typedef PDH_STATUS(WINAPI* close_fn)(PDH_HQUERY);

struct Pdh {
    open_fn open = nullptr;
    add_fn add = nullptr;
    collect_fn collect = nullptr;
    value_fn value = nullptr;
    array_fn array = nullptr;
    close_fn close = nullptr;
    PDH_HQUERY q = nullptr;
    PDH_HCOUNTER util = nullptr, perf = nullptr, base = nullptr, zone = nullptr, passive = nullptr;
    bool zone_tenths = true;   // High Precision Temperature (tenths of a kelvin); false = Temperature (kelvin)

    bool load()
    {
        if (open) return true;
        HMODULE m = LoadLibraryW(L"pdh.dll");
        if (!m) return false;
        open = (open_fn)(void*)GetProcAddress(m, "PdhOpenQueryW");
        add = (add_fn)(void*)GetProcAddress(m, "PdhAddEnglishCounterW");
        collect = (collect_fn)(void*)GetProcAddress(m, "PdhCollectQueryData");
        value = (value_fn)(void*)GetProcAddress(m, "PdhGetFormattedCounterValue");
        array = (array_fn)(void*)GetProcAddress(m, "PdhGetFormattedCounterArrayW");
        close = (close_fn)(void*)GetProcAddress(m, "PdhCloseQuery");
        if (open && add && collect && value && array && close) return true;
        open = nullptr;
        return false;
    }
    bool start()
    {
        if (q) return true;
        if (!load() || open(nullptr, 0, &q) != ERROR_SUCCESS) {
            q = nullptr;
            return false;
        }
        if (add(q, L"\\Processor Information(_Total)\\% Processor Utility", 0, &util) != ERROR_SUCCESS &&
            add(q, L"\\Processor(_Total)\\% Processor Time", 0, &util) != ERROR_SUCCESS)
            util = nullptr;
        if (add(q, L"\\Processor Information(_Total)\\% Processor Performance", 0, &perf) != ERROR_SUCCESS) perf = nullptr;
        if (add(q, L"\\Processor Information(_Total)\\Processor Frequency", 0, &base) != ERROR_SUCCESS) base = nullptr;
        zone_tenths = true;
        if (add(q, L"\\Thermal Zone Information(*)\\High Precision Temperature", 0, &zone) != ERROR_SUCCESS) {
            zone_tenths = false;
            if (add(q, L"\\Thermal Zone Information(*)\\Temperature", 0, &zone) != ERROR_SUCCESS) zone = nullptr;
        }
        if (add(q, L"\\Thermal Zone Information(*)\\% Passive Limit", 0, &passive) != ERROR_SUCCESS) passive = nullptr;
        collect(q);   // rates need two looks: this is the first
        return true;
    }
    void stop()
    {
        if (q) close(q);
        q = nullptr;
        util = perf = base = zone = passive = nullptr;
    }
    // One counter's value; false when Windows has none (yet).
    bool one(PDH_HCOUNTER c, double* out)
    {
        if (!c) return false;
        PDH_FMT_COUNTERVALUE v;
        DWORD type = 0;
        if (value(c, PDH_FMT_DOUBLE | PDH_FMT_NOCAP100, &type, &v) != ERROR_SUCCESS) return false;
        if (v.CStatus != PDH_CSTATUS_VALID_DATA && v.CStatus != PDH_CSTATUS_NEW_DATA) return false;
        *out = v.doubleValue;
        return true;
    }
    // Every instance of a wildcard counter: the highest (or lowest) value and how many there are.
    int each(PDH_HCOUNTER c, bool highest, double* out)
    {
        if (!c) return 0;
        DWORD size = 0, count = 0;
        if (array(c, PDH_FMT_DOUBLE | PDH_FMT_NOCAP100, &size, &count, nullptr) != PDH_MORE_DATA || !size) return 0;
        PDH_FMT_COUNTERVALUE_ITEM_W* items = (PDH_FMT_COUNTERVALUE_ITEM_W*)malloc(size);
        if (!items) return 0;
        int n = 0;
        if (array(c, PDH_FMT_DOUBLE | PDH_FMT_NOCAP100, &size, &count, items) == ERROR_SUCCESS)
            for (DWORD i = 0; i < count; i++) {
                if (items[i].FmtValue.CStatus != PDH_CSTATUS_VALID_DATA &&
                    items[i].FmtValue.CStatus != PDH_CSTATUS_NEW_DATA)
                    continue;
                const double d = items[i].FmtValue.doubleValue;
                if (!n || (highest ? d > *out : d < *out)) *out = d;
                n++;
            }
        free(items);
        return n;
    }
};

SRWLOCK s_lock = SRWLOCK_INIT;
cpuline::Numbers s_now;
bool s_have = false;
std::atomic<bool> s_thread{false};
std::atomic<unsigned long long> s_menu_ms{0};   // when the menu last asked
HANDLE s_wake = nullptr;                         // set when someone wants numbers again

unsigned long long now_ms() { return GetTickCount64(); }
unsigned long long ft64(const FILETIME& f) { return ((unsigned long long)f.dwHighDateTime << 32) | f.dwLowDateTime; }

// Seconds between log lines, 0 = none.
int log_period_s()
{
    const int v = gt5_setting_int("GT5_CPU_LOG", -1);
    if (v >= 0) return v == 0 ? 0 : (v < 5 ? 5 : v > 600 ? 600 : v);
    return gt5_cool_level() >= 1 ? 30 : 0;
}

void sampler()
{
    HMODULE k32 = GetModuleHandleA("kernel32.dll");
    typedef HRESULT(WINAPI * set_desc_fn)(HANDLE, PCWSTR);
    if (set_desc_fn set_desc = (set_desc_fn)(void*)GetProcAddress(k32, "SetThreadDescription"))
        set_desc(GetCurrentThread(), L"cpu line");
    Pdh pdh;
    cpuline::ZoneWatch watch;
    const int cpus = (int)GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
    unsigned long long last_log = 0, t_prev = 0, cpu_prev = 0;
    bool said = false, failed = false;
    for (;;) {
        const unsigned long long t = now_ms();
        const bool menu = t - s_menu_ms.load(std::memory_order_relaxed) < 3000;
        const int period = log_period_s();
        if (!menu && !period) {
            pdh.stop();
            t_prev = 0;
            WaitForSingleObject(s_wake, INFINITE);
            continue;
        }
        if (!said && period) {
            said = true;
            fprintf(stderr, "[cpu] every %d s: the whole PC's processor use, the game's share, the average clock and the"
                            " PC's ACPI thermal zone if it has one (Windows offers no processor temperature without"
                            " administrator rights or a driver; GT5_CPU_LOG=0 turns this line off)\n", period);
        }
        if (!pdh.start()) {
            if (!failed) fprintf(stderr, "[cpu] Windows' performance counters can't be read here (pdh.dll), so no numbers\n");
            failed = true;
            WaitForSingleObject(s_wake, 60000);
            continue;
        }
        FILETIME c, e, k, u, wall;
        GetSystemTimeAsFileTime(&wall);
        const bool cpu_ok = GetProcessTimes(GetCurrentProcess(), &c, &e, &k, &u) != 0;
        const unsigned long long cpu_now = cpu_ok ? ft64(k) + ft64(u) : 0;
        const unsigned long long t_now = ft64(wall);
        if (t_prev && t_now - t_prev < 5000000ull) {
            // Woken early (a new ask, a setting): rates over less than half a second are noise (the test program
            // saw a 7.8 GHz average from two looks a moment apart), so the next look waits.
            WaitForSingleObject(s_wake, 500);
            continue;
        }
        if (t_prev && pdh.collect(pdh.q) == ERROR_SUCCESS) {
            cpuline::Numbers v;
            double d = 0.0;
            v.cpus = cpus;
            if (pdh.one(pdh.util, &d)) v.pc_pct = (float)(d > 100.0 ? 100.0 : d);
            if (cpu_ok && cpu_now >= cpu_prev && t_now > t_prev)
                v.game_pct = cpuline::share_pct(cpu_now - cpu_prev, t_now - t_prev, cpus);
            double perf = 0.0, mhz = 0.0;
            if (pdh.one(pdh.base, &mhz) && mhz > 0.0) {
                v.base_ghz = (float)(mhz / 1000.0);
                if (pdh.one(pdh.perf, &perf) && perf > 0.0) v.ghz = (float)(mhz * perf / 100.0 / 1000.0);
            }
            v.zones = pdh.each(pdh.zone, true, &d);
            if (v.zones) {
                v.zone_c = pdh.zone_tenths ? cpuline::zone_celsius(d) : cpuline::zone_celsius(d * 10.0);
                watch.see(v.zone_c);
                v.zone_moved = watch.moved;
            }
            if (pdh.each(pdh.passive, false, &d)) v.passive_pct = (float)d;
            AcquireSRWLockExclusive(&s_lock);
            s_now = v;
            s_have = true;
            ReleaseSRWLockExclusive(&s_lock);
            if (period && (!last_log || t - last_log >= (unsigned long long)period * 1000ull - 500ull)) {
                last_log = t;
                char line[512];
                cpuline::log_text(v, line, (int)sizeof line);
                fprintf(stderr, "[cpu] %s\n", line);
            }
        }
        // (The first pass after a start only marks the time: pdh.start() took the counters' first look.)
        t_prev = t_now;
        cpu_prev = cpu_now;
        // A second between looks while the menu shows them, else the log's period (woken early by a change).
        WaitForSingleObject(s_wake, menu ? 1000 : (DWORD)period * 1000);
    }
}

void start()
{
    if (s_thread.exchange(true)) {
        SetEvent(s_wake);
        return;
    }
    s_wake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (!s_wake) return;
    std::thread(sampler).detach();
}

void setting_changed(const char*, const char*, const char*, void*)
{
    if (log_period_s() || s_thread.load()) start();
}

void loaded()
{
    gt5_settings_on_change("GT5_COOL", setting_changed, nullptr);
    gt5_settings_on_change("GT5_CPU_LOG", setting_changed, nullptr);
    if (log_period_s()) start();
}

const int s_registered = (ps3_on_loaded(loaded), 0);

}  // namespace

extern "C" volatile unsigned g_gt5_settings_gen;   // gt5_settings.c: changes with every setting

extern "C" int gt5_cpuline_get(cpuline::Numbers* out)
{
    // Only while Run cooler or GT5_CPU_LOG is on: otherwise nothing starts (the menu shows no line).
    static unsigned gen = ~0u;
    static bool wanted = false;
    if (gen != g_gt5_settings_gen) {
        gen = g_gt5_settings_gen;
        wanted = log_period_s() > 0;
    }
    if (!wanted) return 0;
    const unsigned long long t = now_ms(), was = s_menu_ms.exchange(t, std::memory_order_relaxed);
    if (!s_thread.load() || t - was >= 2000) start();   // asleep, or about to be: wake it
    AcquireSRWLockShared(&s_lock);
    const bool have = s_have;
    if (have && out) *out = s_now;
    ReleaseSRWLockShared(&s_lock);
    return have ? 1 : 0;
}
#endif
