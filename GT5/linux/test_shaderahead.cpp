// The programs of a file the game loads (src/gt5_shaderahead.cpp) on the game's own executables, without the game: the two
// functions are found in each release and are the ones that take an entry apart; and with entries made here, the renderer is
// told of each program with the right place, size and word, and the game's function still runs, with its registers.
//   test_shaderahead <PPU ELF>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include "gt5_find.h"
#include "ppu_context.h"

typedef void (*Fn)(ppu_context*);
struct gt5_func_entry { uint64_t addr; Fn func; const char* name; };
static Fn s_reg[2]; static uint32_t s_reg_at[2]; static int s_regs;
struct Told { uint32_t stage, size, about; const uint8_t* code; };
static std::vector<Told> s_told;
static uint64_t s_ran[2], s_r3;
extern "C" {
unsigned char* vm_base;
PPU_THREAD_LOCAL void (*g_trampoline_fn)(void*);
extern gt5_func_entry function_table[4];
gt5_func_entry function_table[4];
extern uint64_t function_table_count;
uint64_t function_table_count;
void ps3_on_loaded(void (*)(void)) {}
void ppu_register_function(uint64_t a, Fn f) { if (s_regs < 2) { s_reg_at[s_regs] = (uint32_t)a; s_reg[s_regs] = f; } s_regs++; }
void rsx_shader_ahead(uint32_t stage, const uint8_t* code, uint32_t size, uint32_t about) { s_told.push_back({stage, size, about, code}); }
int gt5_shaderahead_test_find(uint32_t opd[2]);
void gt5_shaderahead_test_loaded(void);
}
static int s_bad;
#define WANT(what, ok) do { if (!(ok)) { printf("  WRONG %s (line %d)\n", what, __LINE__); s_bad++; } } while (0)
static uint32_t rd(uint32_t a) { uint32_t v; memcpy(&v, vm_base + a, 4); return __builtin_bswap32(v); }
static void put(uint32_t a, uint32_t v) { v = __builtin_bswap32(v); memcpy(vm_base + a, &v, 4); }
static void put16(uint32_t a, uint32_t v) { vm_base[a] = (uint8_t)(v >> 8); vm_base[a + 1] = (uint8_t)v; }
static uint64_t be64(const uint8_t* p) { uint64_t v; memcpy(&v, p, 8); return __builtin_bswap64(v); }
static void tail(void* c) { s_ran[1] += 100; (void)c; }
static void game_vertex(ppu_context* c) { s_ran[0]++; s_r3 = c->gpr[3]; }
static void game_fragment(ppu_context* c) { s_ran[1]++; s_r3 = c->gpr[3]; g_trampoline_fn = tail; }     // as a function that ends in a call

int main(int argc, char** argv)       // one a run: gt5_find.cpp looks once which release it is
{
    static const struct { int release; uint32_t vertex, fragment; } kTruth[] = { { GT5_REL_EU100, 0x96B320, 0x96B008 } };   // read by hand
    vm_base = (unsigned char*)calloc(1, 0x04000000);
    for (int i = 1; i < argc; i++) {
        FILE* f = fopen(argv[i], "rb");
        if (!f) { printf("%s: not there\n", argv[i]); return 1; }
        fseek(f, 0, SEEK_END); const long n = ftell(f); fseek(f, 0, SEEK_SET);
        std::vector<uint8_t> d((size_t)n); if (fread(d.data(), 1, d.size(), f) != d.size()) return 1; fclose(f);
        memset(vm_base, 0, 0x04000000);
        const uint64_t ph = be64(&d[32]); const int np = d[56] << 8 | d[57];
        for (int k = 0; k < np; k++) {
            const uint8_t* p = &d[ph + 56 * k];
            if (p[3] == 1 && be64(p + 16) + be64(p + 40) <= 0x04000000) memcpy(vm_base + be64(p + 16), &d[be64(p + 8)], be64(p + 32));
        }
        uint32_t opd[2] = {};
        const int ok = gt5_shaderahead_test_find(opd);
        printf("%s: %s\n  vertex programs %08X (code %08X), fragment programs %08X (code %08X)\n", argv[i], ok ? "found" : "NOT FOUND", opd[0], ok ? rd(opd[0]) : 0, opd[1], ok ? rd(opd[1]) : 0);
        WANT("found", ok);
        if (!ok) continue;
        for (auto& t : kTruth) if (t.release == gt5_find_release()) WANT("as read by hand", rd(opd[0]) == t.vertex && rd(opd[1]) == t.fragment);
        // the fragment one hands meta, code and bytes on: lwz r5, 8(r3); lwz r4, 4(r3); lwz r3, 0(r3) near its start
        int three = 0;
        for (uint32_t a = rd(opd[1]); a < rd(opd[1]) + 64; a += 4) three |= rd(a) == 0x80A30008u ? 1 : rd(a) == 0x80830004u ? 2 : rd(a) == 0x80630000u ? 4 : 0;
        WANT("the fragment function reads an entry's three words", three == 7);
        function_table[0] = { rd(opd[0]), game_vertex, "" }; function_table[1] = { rd(opd[1]), game_fragment, "" }; function_table_count = 2;
        s_regs = 0; s_told.clear(); s_ran[0] = s_ran[1] = 0;
        gt5_shaderahead_test_loaded();
        WANT("both descriptors point here", s_regs == 2 && s_reg_at[0] == opd[0] && s_reg_at[1] == opd[1] && rd(opd[0]) == opd[0] && rd(opd[1]) == opd[1]);
        const uint32_t E = 0x03000000, B = 0x03001000, M = 0x03002000, C = 0x03003000;
        put(E, B); put(E + 4, 0x14 + 160); put16(B, 10); put(B + 4, 0x10D); put16(B + 0x12, 0x14);
        put(E + 40, M); put(E + 44, C); put(E + 48, 0x240); put(M + 8, 0x0600044E);
        static ppu_context c;
        for (int k = 0; k < 2; k++) {
            memset(&c, 0, sizeof c); c.gpr[3] = E + 40 * k; c.gpr[4] = 7;
            s_reg[k](&c);
            WANT("the game's function ran with its own registers", s_r3 == E + 40u * k && c.gpr[4] == 7);
        }
        WANT("... once each, with the call one ends in", s_ran[0] == 1 && s_ran[1] == 101 && !g_trampoline_fn);
        WANT("the vertex program", s_told.size() == 2 && s_told[0].stage == 'V' && s_told[0].size == 160 && s_told[0].about == 0x10D && s_told[0].code == vm_base + B + 0x14);
        WANT("the fragment program", s_told.size() == 2 && s_told[1].stage == 'P' && s_told[1].size == 0x240 && s_told[1].about == 0x0600044E && s_told[1].code == vm_base + C);
        // an entry that isn't one: nothing told, the game's function runs all the same
        s_told.clear();
        put16(B, 0x7000); put(E + 40, 3);
        for (int k = 0; k < 2; k++) { memset(&c, 0, sizeof c); c.gpr[3] = E + 40 * k; s_reg[k](&c); }
        WANT("a broken entry tells nothing", s_told.empty() && s_ran[0] == 2 && s_ran[1] == 202);
    }
    puts(s_bad ? "FAILED" : "ok");
    return s_bad != 0;
}
