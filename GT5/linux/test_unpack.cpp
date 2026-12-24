// test_unpack.cpp - the PC's unpacker (gt5_inflate.h) and the two places where it takes the game's (gt5_unpack.cpp), without the game.
//   test_unpack               small streams made by hand, damaged ones, and the game's job and file calls on made-up memory
//   test_unpack <file>        ... and the streams in a file made with zlib: count, then {size, packed size, crc32, packed bytes}
// Build: clang++ -std=c++17 -O2 -I<runtime>/runtime/ppu -I<runtime>/include test_unpack.cpp. Exit 0 = all right.
#include "../src/gt5_unpack.cpp"

#include <random>
#include <vector>

extern "C" { unsigned char* vm_base; static int s_off; int gt5_setting_is(const char*, const char*) { return s_off; } }
static int s_bad, s_n;
static void check(const char* what, bool ok, double v) { s_n++; if (!ok) { s_bad++; printf("  WRONG %s (%.6g)\n", what, v); } }
static uint32_t crc(const uint8_t* p, size_t n) { uint32_t c = ~0u; while (n--) { c ^= *p++; for (int k = 0; k < 8; k++) c = c >> 1 ^ (c & 1 ? 0xEDB88320u : 0); } return ~c; }
static void wr(uint32_t ea, uint32_t v) { v = __builtin_bswap32(v); memcpy(vm_base + ea, &v, 4); }

int main(int argc, char** argv)
{
    static gt5_inflate t;
    std::mt19937 rng(7);
    // "hello hello hello hello\n" with the fixed code; the same bytes unpacked at every distance from the buffer's end
    const uint8_t hello[] = {0xCB, 0x48, 0xCD, 0xC9, 0xC9, 0x57, 0xC8, 0x40, 0x27, 0xB9, 0x00};
    uint8_t b[64];
    size_t used = 0;
    check("fixed code", t.run(hello, sizeof hello, b, 24, &used) == 24 && !memcmp(b, "hello hello hello hello\n", 24) && used == sizeof hello, (double)used);
    check("one byte too little room: refused", t.run(hello, sizeof hello, b, 23) == -1, 0);
    for (size_t n = 0; n < sizeof hello; n++) check("cut short: refused", t.run(hello, n, b, 24) == -1, (double)n);
    const uint8_t stored[] = {0x01, 0x03, 0x00, 0xFC, 0xFF, 'a', 'b', 'c', 'x'};
    check("stored", t.run(stored, sizeof stored, b, 64, &used) == 3 && !memcmp(b, "abc", 3) && used == 8, (double)used);
    const uint8_t empty[] = {0x03, 0x00}, wrong[] = {0x07, 0x00};
    check("nothing in it", t.run(empty, 2, b, 0) == 0, 0);
    check("a kind there isn't: refused", t.run(wrong, 2, b, 64) == -1, 0);
    unsigned long long bytes = 0;
    double sec = 0.0;
    if (argc > 1) {
        std::vector<uint8_t> f;
        if (FILE* g = fopen(argv[1], "rb")) { uint8_t x[65536]; size_t n; while ((n = fread(x, 1, sizeof x, g)) > 0) f.insert(f.end(), x, x + n); fclose(g); }
        size_t at = 4;
        const uint32_t count = f.size() >= 4 ? le(f.data()) : 0;
        int wrong_n = 0, damaged = 0, took = 0;
        for (uint32_t i = 0; i < count; i++) {
            const uint32_t size = le(&f[at]), n = le(&f[at + 4]), c = le(&f[at + 8]);
            at += 12;
            // exactly as large as they are: a tool that watches memory sees one byte outside
            std::vector<uint8_t> in(f.begin() + (long long)at, f.begin() + (long long)(at + n)), out(size + 16, 0xA5);
            const double t0 = now_s();
            const long long got = t.run(in.data(), n, out.data(), size, &used);
            sec += now_s() - t0;
            bytes += size;
            bool clean = true;
            for (int k = 0; k < 16; k++) clean = clean && out[size + (size_t)k] == 0xA5;
            if (got != (long long)size || crc(out.data(), size) != c || used != n || !clean) wrong_n++;
            for (int d = 0; d < 6 && n; d++) {                             // damaged: refused, or something that stays in its room
                std::vector<uint8_t> x = in;
                for (int k = 1 + (int)(rng() % 3); k; k--) x[rng() % n] = (uint8_t)rng();
                if (rng() % 4 == 0) x.resize(rng() % n);
                std::fill(out.begin(), out.end(), (uint8_t)0xA5);
                const long long g2 = t.run(x.data(), x.size(), out.data(), size);
                damaged++;
                took += g2 >= 0;
                for (int k = 0; k < 16; k++) if (out[size + (size_t)k] != 0xA5) wrong_n++;
                if (g2 > (long long)size) wrong_n++;
            }
            at += n;
        }
        printf("%u streams, %.1f MB, %.0f MB a second; %d damaged ones, %d of them still a stream\n", count, (double)bytes / 1048576.0, sec > 0 ? (double)bytes / 1048576.0 / sec : 0.0, damaged, took);
        check("the streams zlib made", !wrong_n && count, wrong_n);
    }
    // the game's calls
    std::vector<uint8_t> mem(0x61000000u - 0x60000000u + 65536);
    vm_base = mem.data() - 0x60000000u;
    static ppu_context ctx;
    const uint32_t obj = 0x60001000, job = 0x60002000, block = 0x60003000, word = 0x60004000, src = 0x60010000, dst = 0x60020000;
    const auto packed = [&](uint32_t at, bool header) {
        if (header) { const uint32_t h[2] = {kMark, (uint32_t)-24}; memcpy(vm_base + at, h, 8); at += 8; }
        memcpy(vm_base + at, hello, sizeof hello);
        return (uint32_t)sizeof hello + (header ? 8u : 0u);
    };
    const auto call = [&](int two, bool header, uint32_t size) {
        memset(vm_base + dst, 0, 64);
        const uint32_t n = packed(src, header);
        wr(obj + 4, job); wr(job + (two ? 0x100 : 0), block); wr(block + 4, word); wr(word, 0xFFFDFAACu);
        ctx.gpr[3] = obj; ctx.gpr[4] = dst; ctx.gpr[5] = size; ctx.gpr[6] = src; ctx.gpr[7] = n; ctx.gpr[8] = header;
        return two ? gt5_pre_unpack_start_2(&ctx) : gt5_pre_unpack_start(&ctx);
    };
    for (int two = 0; two < 2; two++) {
        check("a texture: done, and its word says so", call(two, false, 24) == 1 && !memcmp(vm_base + dst, "hello hello hello hello\n", 24) && rd(word) == 1 && ctx.gpr[3] == 1, two);
        check("a file with its header, size not said", call(two, true, 0xFFFFFFFFu) == 1 && !memcmp(vm_base + dst, "hello hello hello hello\n", 24) && rd(word) == 1, two);
        check("more room than it takes: done, nothing behind it", call(two, false, 40) == 1 && !memcmp(vm_base + dst, "hello hello hello hello\n", 24) && !vm_base[dst + 24], two);
        check("less room than it takes: the game's own way, its word still says busy", call(two, false, 23) == 0 && rd(word) == 0xFFFDFAACu, two);
        check("size not said and no header: the game's own way", call(two, false, 0xFFFFFFFFu) == 0, two);
        check("a header with another size: the game's own way", call(two, true, 23) == 0, two);
    }
    packed(src, true);
    memset(vm_base + dst, 0, 64);
    ctx.gpr[3] = obj; ctx.gpr[4] = dst; ctx.gpr[5] = src; ctx.gpr[6] = 1;
    check("a file read by the main processor", gt5_pre_unpack_file(&ctx) == 1 && !memcmp(vm_base + dst, "hello hello hello hello\n", 24) && !vm_base[dst + 24] && ctx.gpr[3] == obj, 0);
    ctx.gpr[6] = 0;
    check("... without a header: the game's own way", gt5_pre_unpack_file(&ctx) == 0, 0);
    ctx.gpr[6] = 1;
    vm_base[src] = 0x1F; vm_base[src + 1] = 0x8B;
    check("... a gzip file: the game's own way", gt5_pre_unpack_file(&ctx) == 0, 0);
    ctx.gpr[4] = 0;
    packed(src, true);
    check("... to nowhere: the game's own way", gt5_pre_unpack_file(&ctx) == 0, 0);
    printf("%s (%d checks)\n", s_bad ? "FAILED" : "all ok", s_n);
    return s_bad ? 1 : 0;
}
