// gt5_pspcars.cpp - GT5_PSP_CARS: how many of the PSP's cars Arcade Mode takes. Not set: the game's own 50.
//
// Every car the PSP has is in the save (t_import_garage, a row each). Arcade Mode lists the ones ticked in the options' PSP page, and
// that page stops ticking at ImportGarage.getFavoriteMax(), a script function of one number (scripts/gt5/global_status/ImportGarage.ad
// line 706, the same in 1.00 and 2.11). Nothing else knows the number: the tick is a column of the row, the lists are script arrays as
// long as the answer of the database, and they are shown by the finder that also shows Arcade Mode's thousand cars and the page's own
// list of all PSP cars. The page's head ("12 / 50") and its message ask the same function. Leaving the page makes a small picture of
// each ticked car that has none yet, so the first time after many takes as many seconds.
//
// The number is changed as the script is read: every byte of a compiled script comes through one function (Europe 1.00 0x00B986DC;
// ppu_natives.txt, hook:script_read), file after file, each from its "ADCH012" on: the names first, then the code. Only the function of
// that name in that source file, with nothing in it but "50" and "return", is changed; anything else is left as it is.
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include <string>

#include "ppu_context.h"

extern "C" unsigned char* vm_base;
extern "C" int gt5_setting_int(const char* key, int def);
extern "C" int gt5_ppu_hook_in_build(const char* name, unsigned* addr, int* how);   // gt5_carstats.cpp

namespace {

constexpr int kOwn = 50, kMost = 1000;
const char kName[] = "getFavoriteMax", kFile[] = "scripts/gt5/global_status/ImportGarage.ad";

// One script while it is read.
struct Script {
    uint32_t reader = 0;                         // whose bytes; 0: none, or this one is of no interest (any more)
    int want = 0;
    enum { Count, Length, Text, Code } at = Count;
    uint32_t v = 0, m = 0;                       // a number of the names' part: 7 bits of the first byte, more while its next bit is set
    uint32_t names = 0, n = 0, left = 0;         // how many there are, how many were read, what is missing of this one
    std::string text;
    int name = -1, file = -1;
    uint8_t last[64];                            // the code's last bytes
    uint32_t have = 0;
    int number = -1;                             // 0 to 3: the next byte is that one of the number

    // One byte of a number; true when it was the last.
    bool number_of(uint8_t b)
    {
        if (!m) { v = b; m = 0x80; } else { v = ((v - m) << 8) + b; m <<= 7; }
        if (v & m) return false;
        m = 0;
        return true;
    }
    static uint32_t put(uint8_t* p, uint32_t v)  // the same number as the file has it
    {
        if (v < 0x80) { p[0] = (uint8_t)v; return 1; }
        if (v < 0x4000) { p[0] = (uint8_t)(0x80 | v >> 8); p[1] = (uint8_t)v; return 2; }
        p[0] = (uint8_t)(0xC0 | v >> 16); p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)v;
        return 3;
    }
    uint8_t back(uint32_t k) const { return last[(have - 1 - k) & 63]; }
    // The code so far ends with the function's head and its first instruction, up to the number:
    // 14 <name>  01 0C <file> 00  no parameters, nothing captured, four words  2 instructions  <line> 0C
    bool here() const
    {
        if (have < 34 + 4 || back(0) != 0x0C || back(5) || back(6) || back(7) || back(8) != 2) return false;
        uint8_t head[12];
        uint32_t k = 0;
        head[k++] = 0x14;
        k += put(head + k, (uint32_t)name);
        head[k++] = 0x01;
        head[k++] = 0x0C;
        k += put(head + k, (uint32_t)file);
        for (uint32_t i = 25; i < 34; i++) if (back(i)) return false;
        for (uint32_t i = 0; i < k; i++) if (back(34 + k - 1 - i) != head[i]) return false;
        return true;
    }
    void byte(uint8_t& b)
    {
        switch (at) {
        case Count:
            if (!number_of(b)) return;
            names = v;
            at = names && names < 100000 ? Length : Code;
            if (at == Code) reader = 0;
            return;
        case Length:
            if (!number_of(b)) return;
            left = v;
            text.clear();
            at = Text;
            if (left) return;
            break;
        case Text:
            text += (char)b;
            if (--left) return;
            break;
        case Code:
            if (number >= 0) {
                if (b != (number == 0 ? kOwn : 0)) { reader = 0; return; }           // not the 50 that was expected
                b = (uint8_t)(want >> 8 * number);
                if (++number < 4) return;
                reader = 0;
                fprintf(stderr, "[pspcars] Arcade Mode takes %d of the PSP's cars\n", want);
                return;
            }
            last[have++ & 63] = b;
            if (here()) number = 0;
            return;
        }
        // a name is complete
        if (text == kName) name = (int)n;
        else if (text == kFile) file = (int)n;
        at = Length;
        if (++n < names) return;
        at = Code;
        if (name < 0 || file < 0) reader = 0;    // another script
    }
};
thread_local Script t;

int wanted()
{
    const int n = gt5_setting_int("GT5_PSP_CARS", 0);
    return n > 0 && n <= kMost && n != kOwn ? n : 0;
}

}  // namespace

extern "C" int gt5_pspcars_found(void) { return gt5_ppu_hook_in_build("script_read", nullptr, nullptr); }

// r3 the reader, r4 where to, r5 how many; the answer: how many it read.
extern "C" void gt5_hook_script_read(ppu_context* ctx, uint64_t r3, uint64_t r4, uint64_t r5, uint64_t)
{
    const uint32_t reader = (uint32_t)r3, to = (uint32_t)r4, n = (uint32_t)r5;
    if (r5 == 8 && to >= 0x10000 && !memcmp(vm_base + to, "ADCH012", 8)) {           // the next script begins
        const int want = wanted();
        t.reader = 0;
        if (!want || (uint32_t)ctx->gpr[3] != 8) return;
        t = Script();
        t.reader = reader;
        t.want = want;
        return;
    }
    if (!t.reader || reader != t.reader) return;
    if ((uint32_t)ctx->gpr[3] != n || to < 0x10000 || (uint64_t)to + n > 0xE0000000ull) { t.reader = 0; return; }
    for (uint32_t i = 0; i < n && t.reader; i++) t.byte(vm_base[to + i]);
}
