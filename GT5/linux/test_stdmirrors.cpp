// test_stdmirrors.cpp - the door mirrors' housings of the standard cars with a borrowed cockpit (src/gt5_stdcockpit.cpp), without the
// game: the list itself, the triangle lists read and written, a shape made in the layout the game's files have and the part made from
// it, broken shapes, and which of the game's draw calls get the other model. The game's own 42 car files: wip_v0102/deck1221/wish2.
// g++ -std=c++17 -O2 -I<runtime>/runtime/ppu -I<runtime>/include test_stdmirrors.cpp && ./a.out       Exit 0 = everything right.
#include "../src/gt5_stdcockpit.cpp"

#include <algorithm>
#include <array>
#include <random>
#include <vector>

static std::vector<unsigned char> mem(0x400000);
unsigned char* vm_base;
void ps3_on_loaded(void (*)(void)) {}
int gt5_ppu_hook_in_build(const char*, unsigned*, int*) { return 1; }
static uint32_t s_own = 0x300000;
uint32_t gt5_memwatch_own(uint32_t size, uint32_t align) { const uint32_t p = (s_own + align - 1) & ~(align - 1); s_own = p + size; return p; }
static int fails;
#define CHECK(x) do { if (!(x)) { fails++; printf("FAILED line %d: %s\n", __LINE__, #x); } } while (0)

static void w16(uint32_t a, uint32_t v) { mem[a] = (unsigned char)(v >> 8); mem[a + 1] = (unsigned char)v; }
typedef std::array<uint16_t, 3> Tri;

// The game's own way of writing them: the indexes, and for every triangle which edge of the one before it goes on from.
static uint32_t pack(uint32_t at, uint32_t bits, const std::vector<int>& codes, const std::vector<uint16_t>& ix)
{
    const uint32_t n = (uint32_t)ix.size(), c = 8 + (n * bits + 15) / 16 * 2, all = c + ((uint32_t)codes.size() * 2 + 7) / 8;
    std::fill(mem.begin() + at, mem.begin() + at + all + 2, (unsigned char)0);
    w16(at, bits); w16(at + 2, n); w16(at + 4, n);
    uint32_t bit = 0;
    for (uint16_t v : ix) for (int k = (int)bits - 1; k >= 0; k--, bit++) if (v >> k & 1) mem[at + 8 + bit / 8] |= (unsigned char)(0x80 >> bit % 8);
    for (size_t i = 0; i < codes.size(); i++) mem[at + c + i / 4] |= (unsigned char)(codes[i] << (6 - i % 4 * 2));
    return all;
}

static void lists()
{
    std::mt19937 r(7);
    static uint16_t got[kMostTris][3];
    for (uint32_t bits = 1; bits <= 16; bits++)
        for (uint32_t n : {1u, 2u, 3u, 4u, 5u, 63u, 257u, kMostTris}) {
            std::vector<Tri> t(n);
            for (Tri& x : t) for (uint16_t& v : x) v = (uint16_t)(r() & ((1u << bits) - 1));
            const uint32_t at = 0x20000, size = list_bytes(bits, n);
            std::fill(mem.begin() + at - 64, mem.begin() + at + size + 64, (unsigned char)0);
            list_write(at, bits, (const uint16_t(*)[3])t.data(), n);
            CHECK(list_read(at, size, n, got) && !memcmp(got, t.data(), 6 * n));
            CHECK(!list_read(at, size - 3, n, got));                                   // shorter than it says
            CHECK(!list_read(at, size, n - 1, got));                                   // indexes left over
            for (uint32_t i = size - 2; i < size + 64; i++) if (mem[at + i]) { CHECK(!"written behind the end"); break; }
        }
    // edges kept: 0 1 2, then on from 0-2, 2-1 and 1-0
    const uint32_t size = pack(0x20000, 5, {3, 0, 1, 2, 3}, {0, 1, 2, 3, 4, 5, 7, 8, 9});
    const uint16_t want[5][3] = {{0, 1, 2}, {0, 2, 3}, {3, 2, 4}, {2, 3, 5}, {7, 8, 9}};
    CHECK(list_read(0x20000, size, 5, got) && !memcmp(got, want, sizeof want));
    memcpy(&mem[0x20000], "123456789", 9);
    CHECK(check_sum(0x20000, 9, 0) == 0xCBF43926u && check_sum(0x20004, 5, check_sum(0x20000, 4, 0)) == 0xCBF43926u);
}

static void the_list()
{
    const int shells = (int)(sizeof kStdShells / sizeof kStdShells[0]), housings = (int)(sizeof kStdHousings / sizeof kStdHousings[0]);
    int next = 0;
    const int kMirrors = (int)(sizeof kStdMirrors / sizeof kStdMirrors[0]);
    for (int i = 0; i < kMirrors; i++) {
        const StdMirrors& m = kStdMirrors[i];
        if (i) CHECK(strcmp(kStdMirrors[i - 1].code, m.code) < 0);
        CHECK(pair_of(m.code, strlen(m.code)) && glass_listed(m.glass));
        CHECK(m.first == next);
        next += m.count;
        int side[2] = {0, 0};
        for (int k = m.first; k < next && k < housings; k++) {
            const StdHousing& h = kStdHousings[k];
            if (h.shell >= shells || h.side > 1) { CHECK(!"a housing's shell or side"); continue; }
            side[h.side]++;
            const StdShell& s = kStdShells[h.shell];
            uint32_t n = 0, last = 0;
            for (const auto& r : s.run[h.side]) { CHECK(r[0] <= r[1] && r[1] <= s.tris && (r[0] == r[1] || r[0] >= last)); n += r[1] - r[0]; last = r[1] ? r[1] : last; }
            CHECK(n && n <= s.tris && s.tris <= kMostTris);
        }
        CHECK(side[0] && side[1]);                                                     // both glasses, or none
        for (const auto& s : m.side) CHECK(std::fabs(s.turn) < 0.35f && std::fabs(s.move[0]) < 0.4f && std::fabs(s.move[1]) < 0.1f && std::fabs(s.move[2]) < 0.4f);
    }
    CHECK(next == housings);
    // the car is told by its cabin's glasses and its body's triangles alone: two that are the same in both have to be the same in the rest
    int twins = 0;
    for (const StdMirrors& a : kStdMirrors)
        for (const StdMirrors& b : kStdMirrors) {
            bool same = &a < &b && a.glass == b.glass && a.count == b.count;
            for (int k = 0; same && k < a.count; k++) same = !memcmp(&kStdHousings[a.first + k], &kStdHousings[b.first + k], sizeof(StdHousing));
            if (!same) continue;
            twins++;
            for (int d = 0; d < 2; d++) {
                CHECK(std::fabs(a.side[d].turn - b.side[d].turn) < 0.001f);
                for (int k = 0; k < 3; k++) CHECK(std::fabs(a.side[d].move[k] - b.side[d].move[k]) < 0.0005f);
            }
        }
    CHECK(twins > 0);
}

// One part with a shape of two pieces, as a loaded file has it.
const uint32_t kP = 0x40000, kRec = 0x40100, kBlock = 0x40200, kZ[2] = {0x40300, 0x40500}, kIx[2] = {0x41000, 0x42000}, kElse = 0x43000;
static StdShell shape(uint32_t second_tris)
{
    std::fill(mem.begin() + 0x40000, mem.begin() + 0x50000, (unsigned char)0);
    for (uint32_t i = 0; i < kPartLen; i += 4) wr32(kP + i, 0x51000000 + i);
    wr32(kP + 0x0C, 0); wr32(kP + 0x24, 0x02000000 + 40 + second_tris); wr32(kP + 0x2C, kRec);
    wr32(kRec + 0x2C, kElse); wr32(kRec + 0x30, kBlock); wr32(kRec + 0x3C, 0x40);
    wr32(kBlock + 4, kBlock + 0x10); wr32(kBlock + 8, kBlock); wr32(kBlock + 0xC, 0x00010039);
    wr32(kBlock + 0x10, 0x00010125); wr32(kBlock + 0x14, kBlock + 0x20); wr32(kBlock + 0x18, kBlock + 0x38);
    wr32(kBlock + 0x20, 0x00010007); wr32(kBlock + 0x24, 0x00050902); wr32(kBlock + 0x28, kBlock + 0x30);
    StdShell s = {};
    for (int k = 0; k < 2; k++) {
        const uint32_t z = kZ[k], n = k ? second_tris : 40;
        wr32(kBlock + 0x30 + 4 * k, z);
        wr32(z, z + 0x50); wr32(z + 4, z + 0x40); wr32(z + 0xC, z + 0x70); wr32(z + 0x1C, 0xF1); wr32(z + 0x20, 0x02000000);
        wr32(z + 0x24, z + 0x30); wr32(z + 0x28, z - 0x40);
        std::vector<int> c; std::vector<uint16_t> ix;
        for (uint32_t i = 0; i < n; i++) { c.push_back(i % 9 ? (int)(i % 3) : 3); for (int j = 0; j < (i % 9 ? 1 : 3); j++) ix.push_back((uint16_t)((i * 7 + j) % 500)); }
        const uint32_t bytes = pack(kIx[k], 9, c, ix) + 1;
        wr32(z + 0x40, n << 16); wr32(z + 0x44, bytes << 16); wr32(z + 0x48, kIx[k]); wr32(z + 0x4C, 0xFFFFFFFF);
        wr32(z + 0x50, kElse + 0x100); wr32(z + 0x54, 0xFFFFFFFF); wr32(z + 0x58, kElse + 0x200); wr32(z + 0x5C, 0xFFFFFFFF);
        for (uint32_t p = 0xC; p <= 0x1C; p += 4) wr32(z + 0x70 + p, kElse + 0x300 + p);
        wr32(z + 0x70 + 0x20, z + 0xA0);
        if (k) s = {(uint16_t)n, (uint16_t)bytes, check_sum(kIx[k], bytes, 0), {{{3, 9}, {20, 21}}, {{10, 12}}}};
    }
    return s;
}

static const char* make(const StdShell& s, int side, uint32_t* tris, Room* room, uint32_t size = 0x4000)
{
    const StdHousing h = {0, 1, (uint8_t)side, 0};
    std::fill(mem.begin() + 0x60000, mem.begin() + 0x70000, (unsigned char)0xCC);
    *room = {0x60000, 0x60000 + size};
    *tris = 0;
    const std::vector<unsigned char> was(mem.begin(), mem.begin() + 0x60000);
    const uint32_t out = room->take(kPartLen);
    const char* const why = housing_part(kP, h, s, out, room, tris);
    CHECK(!memcmp(was.data(), mem.data(), was.size()));                                // the file's own stays as it is
    for (uint32_t a = 0x60000 + size; a < 0x70000; a++) if (mem[a] != 0xCC) { CHECK(!"written behind the room"); break; }
    return why;
}

static void parts_made()
{
    static uint16_t all[kMostTris][3], got[kMostTris][3];
    for (int side = 0; side < 2; side++) {
        const StdShell s = shape(100);
        Room room; uint32_t tris;
        CHECK(!make(s, side, &tris, &room) && tris == (side ? 2u : 7u));
        const uint32_t p = 0x60000, rec = rd32(p + 0x2C), block = rd32(rec + 0x30), entry = rd32(rd32(block + 4) + 4), z = rd32(rd32(entry + 8));
        for (uint32_t i = 0; i < kPartLen; i += 4) if (i != 0x24 && i != 0x2C) CHECK(rd32(p + i) == rd32(kP + i));
        CHECK(rd32(p + 0x24) == (0x02000000 | tris));
        for (uint32_t a : {rec, block, z}) CHECK(!(a & 15) && a > p && a < room.at);
        for (uint32_t i = 0; i < 0x40; i += 4) if (i != 0x30) CHECK(rd32(rec + i) == rd32(kRec + i));
        CHECK(rd32(block + 4) == block + 0x10 && rd32(block + 8) == block && rd32(block + 0x18) == block + 0x38 && rd32(block + 0x10) == 0x00010125);
        CHECK(entry == block + 0x20 && rd32(entry) == 0x00010007 && rd32(entry + 4) == 0x00060901 && rd32(entry + 8) == block + 0x30);
        const uint32_t o = kZ[1];
        CHECK(rd32(z) == z + 0x50 && rd32(z + 4) == z + 0x40 && rd32(z + 0xC) == z + 0x70 && rd32(z + 0x24) == z + 0x30 && rd32(z + 0x28) == o - 0x40);
        CHECK(rd32(z + 0x90) == z + 0xA0 && rd32(z + 0x50) == kElse + 0x100 && rd32(z + 0x7C) == kElse + 0x30C && rd32(z + 0x1C) == 0xF1);
        const uint32_t ix = rd32(z + 0x48), bytes = rd16(z + 0x44);
        CHECK(rd16(z + 0x40) == tris && rd32(z + 0x4C) == 0xFFFFFFFF && ix > p && ix + bytes <= room.at);
        CHECK(list_read(kIx[1], s.bytes, s.tris, all) && list_read(ix, bytes, tris, got));
        uint32_t n = 0;
        for (const auto& r : s.run[side]) for (uint32_t i = r[0]; i < r[1]; i++) CHECK(!memcmp(got[n++], all[i], 6));
        CHECK(n == tris);
    }
    // anything else than what it knows: said, nothing made, nothing of the file touched
    Room room; uint32_t tris;
    StdShell s = shape(100);
    s.sum ^= 1; CHECK(make(s, 0, &tris, &room)); s.sum ^= 1;
    s.tris++; CHECK(make(s, 0, &tris, &room)); s.tris--;
    s.bytes--; CHECK(make(s, 0, &tris, &room)); s.bytes++;
    memset(s.run, 0, sizeof s.run); CHECK(make(s, 0, &tris, &room));
    const uint32_t at[] = {kP + 0x2C, kRec + 0x30, kRec + 0x3C, kBlock + 4, kBlock + 8, kBlock + 0x14, kBlock + 0x28, kBlock + 0x34, kZ[1], kZ[1] + 4,
                           kZ[1] + 0xC, kZ[1] + 0x1C, kZ[1] + 0x40, kZ[1] + 0x44, kZ[1] + 0x48};
    for (uint32_t a : at)
        for (uint32_t v : {0u, 0x100u, 0xFFFFFFF0u, kElse}) {
            if (a == kZ[1] + 0x1C && v == 0x100) continue;                           // a longer piece: fine
            s = shape(100); wr32(a, v); if (!make(s, 0, &tris, &room)) { fails++; printf("FAILED: 0x%X at 0x%X taken\n", v, a); }
        }
    s = shape(100); mem[kBlock + 0x27] = 1; CHECK(make(s, 0, &tris, &room));           // no such piece
    s = shape(2000); CHECK(!make(s, 0, &tris, &room) && tris == 7);
    s.run[0][2][0] = 21; s.run[0][2][1] = 2000;
    CHECK(!make(s, 0, &tris, &room) && tris == 1986);
    CHECK(!strcmp(make(s, 0, &tris, &room, 0x1000), "no room"));
}

// Two glasses' scripts with the check sum `want`: the last four bytes of the second are worked out for it (each bit changes the sum in its own way).
static void glasses_for(uint32_t cabin, uint32_t want)
{
    const uint32_t last = rd32(rd32(cabin + kModels) + kGlasses[1] * kModelLen + 0x18) + 8;
    uint32_t sum = 0, how[32], bits[32];
    wr32(last, 0);
    CHECK(glass_sum(cabin, &sum));
    const uint32_t none = sum;
    for (int b = 0; b < 32; b++) { wr32(last, 1u << b); CHECK(glass_sum(cabin, &sum)); how[b] = sum ^ none; bits[b] = 1u << b; }
    uint32_t left = want ^ none, word = 0;
    for (int b = 0, row = 0; b < 32; b++) {
        int at = row;
        while (at < 32 && !(how[at] >> b & 1)) at++;
        if (at == 32) continue;
        std::swap(how[at], how[row]); std::swap(bits[at], bits[row]);
        for (int k = 0; k < 32; k++) if (k != row && how[k] >> b & 1) { how[k] ^= how[row]; bits[k] ^= bits[row]; }
        if (left >> b & 1) { left ^= how[row]; word ^= bits[row]; }
        row++;
    }
    wr32(last, word);
    CHECK(!left && glass_sum(cabin, &sum) && sum == want);
}

// The four calls: which of them get the other model. As the game has it: the view points at the car as it is drawn, an object without the car's
// name and without the byte that says a player drives it.
static void calls()
{
    const uint32_t drawn = 0x80000, view = 0x82000, model = 0x84000, cabin = 0x90000, models = 0x85000, scripts = 0x86000, glasses = 0x91000;
    auto scene = [&] {
        for (Housed& h : g_housed) { h.table = 0; h.model = 0; }
        for (auto& e : g_left) e = 0;
        std::fill(mem.begin() + 0x80000, mem.begin() + 0xA0000, (unsigned char)0);
        wr32(view + 4, drawn); mem[view + 8] = 1; wr32(drawn + kCabinModel, cabin);
        for (uint32_t i = 0; i < 12; i++) mem[drawn + kNameInCar + i] = (unsigned char)(0xC0 + i);     // where the car has its name: something else
        w16(model + 0x10, 7); w16(model + 0x14, 40); wr32(model + kModels, models); wr32(model + kParts, 0x87000);
        for (int i = 0; i < 7; i++) wr32(models + i * kModelLen + 0x18, scripts + 16 * i);
        w16(cabin + 0x10, 7); wr32(cabin + kModels, glasses);
        for (uint32_t g : kGlasses) { wr32(glasses + g * kModelLen + 0x18, 0x92000 + 64 * g); wr32(glasses + g * kModelLen + 0x1C, 12); memcpy(&mem[0x92000 + 64 * g], "\x3b\x04\0\0\0", 5); }
    };
    // li r4,6 / lwz r6,0xC(r31) and the other way round through r30
    const uint32_t at = 0x9F000;
    auto call = [&](bool other, uint32_t number, uint32_t reg_value, uint32_t word = 0) {
        const uint32_t a[6] = {0x81210400, 0x38800006, 0x80DF000C, 0x7D254B78, 0x80690000, 0x48000001}, b[6] = {0x7B290020, 0x80DE000C, 0x38800006, 0x7D254B78, 0x80690000, 0x48000001};
        for (int i = 0; i < 6; i++) wr32(at + 4 * i, (other ? b : a)[i]);
        if (word) wr32(at + (other ? 4 : 8), word);
        ppu_context c; memset(&c, 0, sizeof c);
        c.lr = at + 24; c.gpr[3] = model; c.gpr[4] = number; c.gpr[other ? 30 : 31] = reg_value;
        CHECK(gt5_pre_model_draw(&c) == 0 && (uint32_t)c.gpr[3] == model);
        return (uint32_t)c.gpr[4];
    };
    // the game's memory as it was, but for the made-up code
    auto same = [&](std::vector<unsigned char> was) { std::copy(mem.begin() + at, mem.begin() + at + 24, was.begin() + at); return std::equal(was.begin(), was.begin() + 0x300000, mem.begin()); };
    g_on = true;
    s_own = 0x300000;
    for (bool other : {false, true}) {
        scene();
        g_housed[3].table = 0x87000;                       // made before
        CHECK(call(other, 6, view) == kSpareModel);
        CHECK(call(other, 0, view) == 0 && call(other, 5, view) == 5);
        CHECK(call(other, 6, 0) == 6 && call(other, 6, view, 0x60000000) == 6);
        mem[view + 8] = 0; CHECK(call(other, 6, view) == 6); mem[view + 8] = 1;        // from outside
        wr32(drawn + kCabinModel, 0); CHECK(call(other, 6, view) == 6); wr32(drawn + kCabinModel, cabin);
        g_on = false; CHECK(call(other, 6, view) == 6); g_on = true;
        CHECK(call(other, 6, view) == kSpareModel);
    }
    // a body without a list of parts isn't one that was made before
    scene();
    wr32(model + kParts, 0);
    CHECK(call(false, 6, view) == 6);
    // another cabin than the list's: nothing is touched, the glass stays, and it is looked at once only
    scene();
    std::vector<unsigned char> was = mem;
    CHECK(call(false, 6, view) == 6 && same(was));
    const uint64_t seen = two_files(cabin, model);
    const auto noted = [] { int n = 0; for (const auto& e : g_left) n += e != 0; return n; };
    CHECK(seen && left_alone(seen) && noted() == 1 && call(true, 6, view) == 6 && same(was) && noted() == 1);
    // a body with a cockpit part of its own (a premium car): the same, even with a cabin of the list
    glasses_for(cabin, kStdMirrors[0].glass);
    mem[scripts + 16 * 6] = 0x3B;
    was = mem;
    CHECK(call(false, 6, view) == 6 && same(was) && left_alone(two_files(cabin, model)) && two_files(cabin, model) != seen);
    // two cars left alone in every picture (split screen): both are remembered
    CHECK(noted() == 2 && left_alone(seen) && call(false, 6, view) == 6 && noted() == 2);
    // a cabin of the list with a body that isn't: no housings, and no glass either; the same files loaded again at the same place: again
    mem[scripts + 16 * 6] = 0;
    for (auto& e : g_left) e = 0;
    for (int again = 0; again < 2; again++) {
        CHECK(call(false, 6, view) == 6 && !mem[0x92000 + 64 * 3] && !mem[0x92000 + 64 * 4]);
        mem[0x92000 + 64 * 3] = mem[0x92000 + 64 * 4] = 0x3B;
        CHECK(same(was) == false && !left_alone(two_files(cabin, model)));
    }
    mem[scripts + 16 * 6] = 0x3B; CHECK(same(was)); mem[scripts + 16 * 6] = 0;
    uint32_t table, tris[2];
    was = mem;
    CHECK(housings_make(model, kStdMirrors[0], 0x320000, &table, tris) != nullptr);
    CHECK(std::equal(mem.begin(), mem.begin() + 0x320000, was.begin()));
    mem[scripts + 16 * 6] = 0x3B; CHECK(!strcmp(housings_make(model, kStdMirrors[0], 0x320000, &table, tris), "a body with a cockpit part of its own"));
    // which cabins were given out lately
    char out[64];
    CHECK(!cabin_swapped(kStdMirrors[5].code));
    char ask[40];
    snprintf(ask, sizeof ask, "car/interior/%s", kStdMirrors[5].code);
    CHECK(gt5_stdcockpit_alias(ask, out, sizeof out) == 1 && cabin_swapped(kStdMirrors[5].code) && !strcmp(g_last_cabin, kStdMirrors[5].code));
    CHECK(gt5_stdcockpit_alias("car/interior/99999999", out, sizeof out) == 0 && !cabin_swapped("99999999") && !strcmp(g_last_cabin, "99999999"));
}

int main()
{
    vm_base = mem.data();
    the_list();
    lists();
    parts_made();
    calls();
    printf("%d cars, %d housings: %s\n", (int)(sizeof kStdMirrors / sizeof kStdMirrors[0]), (int)(sizeof kStdHousings / sizeof kStdHousings[0]), fails ? "FAILED" : "all passed");
    return fails != 0;
}
