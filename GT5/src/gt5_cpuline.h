// gt5_cpuline.h - [cpu] the PC's processor as Windows tells it to a program without administrator rights: the
// whole PC's use, the game's share, the average clock, and the warmest ACPI thermal zone where the PC has one.
// The sampler is gt5_cpuline.cpp (Windows); this header holds the parts without Windows calls, so a small test
// program can check them, and the type the in-game menu reads.
//
// Temperature: Windows gives a program no processor temperature without administrator rights or a driver. Its
// performance counters only have ACPI thermal zones (\Thermal Zone Information): on many desktops a single zone
// that never changes (this PC: 28 C all day) or none at all; on laptops often a real one, but not always the
// processor's. So a zone is reported as a "thermal zone", and the menu shows it only once it has moved.
// "% Passive Limit" under 100 means Windows itself holds the processor back for heat (ACPI passive cooling); a
// processor that slows itself for heat shows as a lower clock instead.
#pragma once
#include <stdio.h>

namespace cpuline {

struct Numbers {
    float pc_pct = -1.0f;        // the whole PC's processor use, 0-100 as Task Manager shows it; -1 = unknown
    float game_pct = -1.0f;      // the game's share of all the processors, 0-100
    int cpus = 0;                // logical processors
    float ghz = -1.0f;           // the average clock now: base x % Processor Performance
    float base_ghz = -1.0f;      // the processor's base clock
    int zones = 0;               // ACPI thermal zones Windows reports
    float zone_c = -1000.0f;     // the warmest of them, C (-1000 = none)
    bool zone_moved = false;     // changed by 1 C or more since the first look: a live sensor
    float passive_pct = -1.0f;   // the lowest "% Passive Limit": under 100 = Windows holds the processor back for heat
};

// A zone's "High Precision Temperature" is in tenths of a kelvin.
inline float zone_celsius(double tenths_kelvin) { return (float)(tenths_kelvin / 10.0 - 273.15); }

// Whether the warmest zone ever moved: a zone that keeps one value all day is not a sensor worth showing.
struct ZoneWatch {
    float first = -1000.0f;
    bool moved = false;
    void see(float c)
    {
        if (c <= -1000.0f) return;
        if (first <= -1000.0f) first = c;
        else if (c - first >= 1.0f || first - c >= 1.0f) moved = true;
    }
};

// The game's share of all processors from its process time (100 ns units) over the wall time (100 ns units).
inline float share_pct(unsigned long long cpu_100ns, unsigned long long wall_100ns, int cpus)
{
    if (!wall_100ns || cpus <= 0) return -1.0f;
    const double p = 100.0 * (double)cpu_100ns / ((double)wall_100ns * (double)cpus);
    return (float)(p > 100.0 ? 100.0 : p);
}

// The log line's words after "[cpu] ", without the newline. Returns the length written.
inline int log_text(const Numbers& v, char* out, int cap)
{
    int n = 0;
    auto put = [&](const char* fmt, auto... a) {
        if (n < cap) {
            const int w = snprintf(out + n, (size_t)(cap - n), fmt, a...);
            if (w > 0) n = n + w < cap ? n + w : cap - 1;
        }
    };
    if (cap <= 0) return 0;
    out[0] = 0;
    if (v.pc_pct >= 0.0f) put("whole PC %.0f %% busy", v.pc_pct);
    else put("whole PC: not known");
    if (v.game_pct >= 0.0f) put(", the game %.0f %% of all %d processors", v.game_pct, v.cpus);
    if (v.ghz > 0.0f && v.base_ghz > 0.0f) put(", clock %.1f GHz on average (base %.1f)", v.ghz, v.base_ghz);
    if (v.zones == 0) put(", no temperature (Windows offers none without administrator rights or a driver)");
    else if (v.zone_moved) put(", thermal zone %.0f C (ACPI: not always the processor's own)", v.zone_c);
    else put(", thermal zone %.0f C, unchanged so far (an ACPI zone, likely not a processor sensor)", v.zone_c);
    if (v.passive_pct >= 0.0f && v.passive_pct < 99.5f)
        put(", Windows holds the processor at %.0f %% for heat", v.passive_pct);
    return n;
}

}  // namespace cpuline

// gt5_cpuline.cpp: the latest numbers, for the in-game menu's readout, while Run cooler (GT5_COOL) or GT5_CPU_LOG is
// on; asking keeps the sampler at one look a second for 3 s. 1 = numbers there, 0 = not (yet: the first comes a
// second after the first ask; or neither switch is on, and then nothing starts). Windows only.
extern "C" int gt5_cpuline_get(cpuline::Numbers* out);
