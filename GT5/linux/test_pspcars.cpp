// test_pspcars.cpp - GT5_PSP_CARS (src/gt5_pspcars.cpp): the number in the game's script, changed as the script is read. Without the game.
//   test_pspcars                  made-up scripts, read in every size
//   test_pspcars <script.adc>...  ... and the game's own packed_main_loop.adc (unpacked): one number of it changes, nothing else
// Build: clang++ -std=c++20 -O2 -I<runtime>/runtime/ppu -I<runtime>/include test_pspcars.cpp. Exit 0 = all right.
#include "../src/gt5_pspcars.cpp"

#include <random>
#include <vector>

extern "C" { unsigned char* vm_base; static int s_want; int gt5_setting_int(const char*, int def) { return s_want ? s_want : def; } int gt5_ppu_hook_in_build(const char*, unsigned*, int*) { return 1; } }
static int s_bad, s_n;
static void check(const char* what, bool ok, double v = 0) { s_n++; if (!ok) { s_bad++; printf("  WRONG %s (%.6g)\n", what, v); } }
typedef std::vector<uint8_t> Bytes;

static void num(Bytes& o, uint32_t v) { uint8_t b[3]; const uint32_t n = Script::put(b, v); o.insert(o.end(), b, b + n); }
static void word(Bytes& o, uint32_t v) { for (int k = 0; k < 4; k++) o.push_back((uint8_t)(v >> 8 * k)); }
// A function with nothing in it but a number, as the game's compiler writes it (op 0A or 14).
static uint32_t function(Bytes& o, uint8_t op, uint32_t name, uint32_t file, uint32_t value, uint32_t instructions = 2)
{
    o.push_back(op); num(o, name); o.push_back(1); o.push_back(0x0C); num(o, file); o.push_back(0);
    word(o, 0); word(o, 0); word(o, 0); word(o, 1); word(o, 1); word(o, 0); word(o, instructions);
    word(o, 706); o.push_back(0x0C); const uint32_t at = (uint32_t)o.size(); word(o, value); word(o, 0); o.push_back(0x37); num(o, 1);
    return at;
}
static const char kOther[] = "scripts/gt5/global_status/Garage2.ad";
// A script with `before` names ahead of the ones that matter; at: where the number is.
static Bytes script(uint32_t before, uint32_t* at, uint32_t value = 50, uint8_t op = 0x14, const char* file = kFile, uint32_t instructions = 2)
{
    Bytes o = {'A', 'D', 'C', 'H', '0', '1', '2', 0};
    std::vector<std::string> names;
    for (uint32_t i = 0; i < before; i++) names.push_back(i % 7 ? "n" + std::to_string(i) : std::string(i % 300, 'x'));
    names.push_back(kName); names.push_back(kOther); names.push_back(file); names.push_back("getMax");
    num(o, (uint32_t)names.size());
    for (const std::string& s : names) { num(o, (uint32_t)s.size()); o.insert(o.end(), s.begin(), s.end()); }
    o.push_back(1); o.push_back(0x0C);
    function(o, 0x14, before, before + 1, 100); function(o, 0x0A, before, before + 1, 50); function(o, 0x14, before + 3, before + 2, 50);
    *at = function(o, op, before, before + 2, value, instructions);
    function(o, 0x14, before, before + 1, 50); function(o, 0x14, before + 3, before + 2, 50);
    return o;
}

// The game's reader: file bytes into memory in pieces (piece 0: sizes at random, as names and numbers come), the hook after each.
static Bytes read(const Bytes& f, uint32_t piece, uint32_t reader = 0x30001000)
{
    static ppu_context ctx;
    static std::mt19937 rng(5);
    Bytes out;
    const uint32_t buf = 0x20000;
    for (size_t at = 0; at < f.size();) {
        uint32_t n = at == 0 ? 8 : piece ? piece : 1 + rng() % 9;
        if (n > f.size() - at) n = (uint32_t)(f.size() - at);
        memcpy(vm_base + buf, &f[at], n);
        ctx.gpr[3] = n;
        gt5_hook_script_read(&ctx, reader, buf, n, 0);
        out.insert(out.end(), vm_base + buf, vm_base + buf + n);
        at += n;
    }
    return out;
}
static Bytes with(Bytes f, uint32_t at, uint32_t v) { for (int k = 0; k < 4; k++) f[at + k] = (uint8_t)(v >> 8 * k); return f; }

int main(int argc, char** argv)
{
    std::vector<uint8_t> mem(0x100000);
    vm_base = mem.data();
    uint32_t at = 0;
    for (uint32_t before : {0u, 5u, 126u, 127u, 128u, 700u, 16381u, 16384u, 20000u}) {
        const Bytes f = script(before, &at);
        for (uint32_t piece : {0u, 1u, 4u, 5u, 1000u}) {
            s_want = 200; check("200", read(f, piece) == with(f, at, 200), before * 10000.0 + piece);
            s_want = 400; check("400, more than a byte holds", read(f, piece) == with(f, at, 400), before * 10000.0 + piece);
            s_want = 0; check("not set: the file as it is", read(f, piece) == f, before * 10000.0 + piece);
        }
    }
    s_want = 200;
    { const Bytes f = script(300, &at, 60); check("another number there: left", read(f, 0) == f); }
    { const Bytes f = script(300, &at, 50, 0x0A); check("another kind of function: left", read(f, 0) == f); }
    { const Bytes f = script(300, &at, 50, 0x14, "scripts/gt5/PhotoFileUtil.ad"); check("another source file: left", read(f, 0) == f); }
    { const Bytes f = script(300, &at, 50, 0x14, kFile, 3); check("a function with more in it: left", read(f, 0) == f); }
    { const Bytes f = script(300, &at); Bytes cut(f.begin(), f.begin() + 900); check("a file that ends early", read(cut, 0) == cut); check("the next one after it", read(f, 0) == with(f, at, 200)); }
    s_want = 5000; { const Bytes f = script(300, &at); check("a number out of reason: left", read(f, 0) == f); }
    s_want = 50; { const Bytes f = script(300, &at); check("the game's own 50: left", read(f, 0) == f); }
    for (int k = 1; k < argc; k++) {
        Bytes f;
        if (FILE* g = fopen(argv[k], "rb")) { uint8_t x[65536]; size_t n; while ((n = fread(x, 1, sizeof x, g)) > 0) f.insert(f.end(), x, x + n); fclose(g); }
        s_want = 400;
        const Bytes o = read(f, 0);
        int d = 0; size_t first = 0;
        for (size_t i = 0; i < f.size() && i < o.size(); i++) if (f[i] != o[i]) { if (!d++) first = i; }
        printf("%s: %zu bytes, %d changed, at 0x%zx: %u -> %u\n", argv[k], f.size(), d, first, f.size() > first + 4 ? (unsigned)(f[first] | f[first + 1] << 8) : 0, o.size() > first + 4 ? (unsigned)(o[first] | o[first + 1] << 8) : 0);
        check("two bytes of the game's script", f.size() == o.size() && d == 2 && o[first] == (400 & 255) && o[first + 1] == 1 && f[first] == 50);
        s_want = 0;
        check("not set", read(f, 0) == f);
    }
    printf("test_pspcars: %d checks, %d wrong\n", s_n, s_bad);
    return s_bad ? 1 : 0;
}
