// test_purecall.cpp -- gt5_purecall.cpp: the call does nothing and is noted; a tight loop, and GT5_PURE_CALL=0, end the game.
//
//   test_purecall        the usual way, then a loop
//   test_purecall off    with GT5_PURE_CALL=0
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#ifdef _WIN32
#include <io.h>
#define dup _dup
#define dup2 _dup2
#define fileno _fileno
#else
#include <unistd.h>
#endif

#include "ppu_context.h"

extern "C" uint8_t* vm_base;
uint8_t* vm_base;
extern "C" int gt5_pre_pure_call(ppu_context* ctx);

static void put32(uint32_t a, uint32_t v) { v = __builtin_bswap32(v); memcpy(vm_base + a, &v, 4); }
static void frame(uint32_t sp, uint32_t up, uint32_t lr) { put32(sp + 4, up); put32(up + 0x14, lr); }

int main(int argc, char** argv)
{
    const bool off = argc > 1 && !strcmp(argv[1], "off");
#ifdef _WIN32
    if (off) _putenv("GT5_PURE_CALL=0");
#else
    if (off) setenv("GT5_PURE_CALL", "0", 1);
#endif
    vm_base = (uint8_t*)calloc(1, 4u << 20);
    static ppu_context c;
    memset(&c, 0, sizeof c);
    put32(0x30000, 0x0170AF78);                                    // the object: its table of methods
    frame(0x20000, 0x20100, 0x00832460); frame(0x20100, 0x20200, 0x008327C4);
    c.gpr[1] = 0x20000; c.gpr[3] = 0x30000; c.lr = 0x00870E20;

    fflush(stderr);
    const int old = dup(fileno(stderr));
    FILE* const out = fopen("test_purecall.log", "w");
    dup2(fileno(out), fileno(stderr));
    const int first = gt5_pre_pure_call(&c);
    const uint64_t answer = c.gpr[3];
    int more = 0;
    for (int i = 0; i < 25000 && gt5_pre_pure_call(&c); i++) more++;    // well under a second: ended after 10,000
    fflush(stderr);
    dup2(old, fileno(stderr));
    fclose(out);

    std::string log;
    if (FILE* f = fopen("test_purecall.log", "r")) { char b[4096]; size_t n; while ((n = fread(b, 1, sizeof b, f)) > 0) log.append(b, n); fclose(f); }
    remove("test_purecall.log");
    const bool said = strstr(log.c_str(), "object 00030000, its methods 0170AF78; called from 00870E20 00832460 008327C4: ") != nullptr;
    const bool ok = said && (off ? first == 0 && answer == 0x30000 && more == 0 && strstr(log.c_str(), "GT5_PURE_CALL=0")
                                 : first == 1 && answer == 0 && more >= 9999 && more < 25000 && strstr(log.c_str(), "again and again"));
    printf("test_purecall%s: %s (first %d, then %d)\n", off ? " off" : "", ok ? "ok" : "FAILED", first, more);
    if (!ok) printf("%.2000s", log.c_str());
    return ok ? 0 : 1;
}
