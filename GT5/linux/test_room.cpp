// test_room.cpp - the players' cards without the game and without a network (src/gt5_room.h, src/gt5_room.cpp): the packets, whole and
// broken, the picture's way from the launcher's file to the one the game opens, the save's reader on a save made here, the copy's own
// thread with another player played by this test, and what the game's questions about that player are answered with (stand-ins for the
// game's functions).
// Build: clang++ -std=c++20 -I../src -I<ps3recomp>/runtime/ppu test_room.cpp ../src/gt5_room.cpp
// Run: test_room; or test_room <GT5.0>: what the card says of that save; or test_room <card.bmp> <out.png>: the picture as the game
// opens it. Exit 0 = all right.
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <chrono>
#include <deque>
#include <filesystem>
#include <mutex>
#include <string>
#include <thread>

#include "gt5_room.h"
#include "ppu_context.h"

using namespace room;

typedef void (*Changed)(const char*, const char*, const char*, void*);
struct Packet { std::vector<uint8_t> b; uint32_t ip; };
static std::mutex s_m;
static std::deque<Packet> s_to_us, s_from_us;
static std::vector<void (*)(void)> s_loaded;
static std::string s_card = "0", s_dir;

static void setenv2(const char* k, const std::string& v)
{
#ifdef _WIN32
    _putenv_s(k, v.c_str());
#else
    setenv(k, v.c_str(), 1);
#endif
}

extern "C" {
unsigned char* vm_base;
void ps3_on_loaded(void (*fn)(void)) { s_loaded.push_back(fn); }
const char* cellGame_get_title_id(void) { return "BCES00569"; }
int gt5_ppu_hook_in_build(const char*, unsigned*, int*) { return 1; }
int gt5_setting_bool(const char* k, int d) { return !strcmp(k, "GT5_ROOM_CARD") ? s_card == "1" : d; }
const char* gt5_settings_path(void) { static std::string p; p = s_dir + "/settings.bat"; return p.c_str(); }
void gt5_settings_on_change(const char*, Changed, void*) {}
int ps3net_side_open(unsigned short) { return 1; }
int ps3net_side_send(const void* p, int len, uint32_t ip)
{
    std::lock_guard<std::mutex> g(s_m);
    s_from_us.push_back({std::vector<uint8_t>((const uint8_t*)p, (const uint8_t*)p + len), ip});
    return 1;
}
int ps3net_side_recv(void* out, int max, uint32_t* ip, int wait_ms)
{
    for (int i = 0; i < 2; i++) {
        {
            std::lock_guard<std::mutex> g(s_m);
            if (!s_to_us.empty()) {
                const Packet p = s_to_us.front();
                s_to_us.pop_front();
                if ((int)p.b.size() > max) return 0;
                memcpy(out, p.b.data(), p.b.size());
                *ip = p.ip;
                return (int)p.b.size();
            }
        }
        if (!i) std::this_thread::sleep_for(std::chrono::milliseconds(wait_ms > 5 ? 5 : wait_ms));
    }
    return 0;
}
int ps3net_title_bound(unsigned short) { return 0; }
uint32_t ps3net_title_connected_to(unsigned short) { return 77; }
int gt5_pre_user_profile_ask(ppu_context*);
void gt5_hook_user_profile_ask(ppu_context*, uint64_t, uint64_t, uint64_t, uint64_t);
int gt5_pre_grim_ready(ppu_context*);
int gt5_pre_http_done(ppu_context*);
int gt5_pre_user_profile_decode(ppu_context*);
int gt5_pre_photo_path(ppu_context*);
}

void gt5_party_run(double, const Here&) {}                                   // test_party_room.cpp
void gt5_party_packet(int, In&, uint32_t, const char*, double) {}
extern "C" int gt5_party_wanted(void) { return 0; }
extern "C" int gt5_party_listens(void) { return 0; }

static int s_bad;
static void ok(bool good, const char* what) { printf("  %s %s\n", good ? "ok   " : "WRONG", what); s_bad += !good; }

// ---- the game's functions, played here ------------------------------------------------------------------------------------

static void put(uint32_t ea, uint32_t v) { v = __builtin_bswap32(v); memcpy(vm_base + ea, &v, 4); }
static uint32_t get(uint32_t ea) { uint32_t v; memcpy(&v, vm_base + ea, 4); return __builtin_bswap32(v); }
static uint32_t s_heap = 0x20000, s_live, s_toc_bad;
static uint32_t alloc(uint32_t n) { const uint32_t a = s_heap; s_heap += (n + 15u) & ~15u; return a; }
static std::string cstr(uint32_t ea) { return ea ? std::string((const char*)vm_base + ea) : ""; }
struct Map { std::string id, country, comment, nick, photo; int color, head, body, a, b, lic, cl, wins; } s_map;
static std::string str_at(uint32_t p) { const uint32_t n = get(p + 0x14); return std::string((const char*)vm_base + (get(p + 0x18) > 15 ? get(p + 4) : p + 4), n); }
static std::string s_stat;
static bool s_flag_there = true;

extern "C" void ps3_indirect_call_to(ppu_context* c, uint32_t target)
{
    const uint32_t a = (uint32_t)c->gpr[3], b = (uint32_t)c->gpr[4];
    if (c->gpr[2] != 0x017727C8) s_toc_bad++;
    switch (target) {
    case 0x00A3B208: { const uint32_t o = alloc(0x20); put(o + 0x14, b); put(a, o); s_live++; break; }            // a Bool
    case 0x009BE42C: put(a, b); if (b) s_live++; break;                                                         // slot = object
    case 0x009BE4EC: if (get(a)) s_live--; put(a, 0); break;                                                    // let go
    case 0x00A3E8EC: { const uint32_t o = alloc(0x20), slot = alloc(4), m = alloc(0x20); put(slot, m); put(o + 0x18, slot); put(a, o); s_live++; break; }
    case 0x00013794: put(a, get(b)); s_live++; break;
    case 0x00E59218:
        s_map = {str_at(b + 8), str_at(b + 0x4C), str_at(b + 0x68), str_at(b + 0x84), str_at(b + 0xBC), (int)get(b + 0x110), (int)get(b + 0x118),
                 (int)get(b + 0x120), (int)get(b + 0x128), (int)get(b + 0x12C), (int)get(b + 0x130), (int)get(b + 0x138), (int)get(b + 0x188)};
        break;
    case 0x009C0160: { const std::string s = cstr(b); const uint32_t r = alloc(16 + (uint32_t)s.size()); put(r + 8, 0); memcpy(vm_base + r + 12, s.c_str(), s.size() + 1); put(a, r + 12); break; }
    case 0x009E1A54: { const uint32_t o = alloc(0x20), t = get(b); put(t - 4, get(t - 4) + 1); put(o + 0x14, t); put(a, o); s_live++; break; }
    case 0x009BE600: c->gpr[3] = 0x111100; break;
    case 0x009BE710: s_live += 1000; break;                                                                     // freed while the text has it
    case 0x00A6D52C: s_stat = cstr(b); put(a, s_flag_there ? 0 : 2); break;
    default: printf("  WRONG a call to %08X\n", target); s_bad++;
    }
}

static void bl(uint32_t at, uint32_t to) { put(at, 0x48000001u | ((to - at) & 0x03FFFFFCu)); }
static uint32_t text(const char* s) { const uint32_t o = alloc(0x20), t = alloc((uint32_t)strlen(s) + 1); memcpy(vm_base + t, s, strlen(s) + 1); put(o + 0x14, t); return o; }

struct Call { ppu_context c; uint32_t res, args, self; };
static Call* call(uint32_t self, uint32_t arg)
{
    static Call k;
    memset((void*)&k.c, 0, sizeof k.c);
    k.res = alloc(4); k.args = alloc(8); k.self = alloc(4);
    put(k.res, 0); put(k.args, arg); put(k.self, self);
    k.c.gpr[1] = 0x1F0000; k.c.gpr[2] = 0x017727C8; k.c.gpr[3] = k.res; k.c.gpr[4] = k.self; k.c.gpr[5] = arg ? 1 : 0; k.c.gpr[6] = k.args; k.c.lr = 0x1234;
    return &k;
}
static bool kept(const Call* k) { return k->c.gpr[1] == 0x1F0000 && k->c.gpr[3] == k->res && k->c.gpr[6] == k->args && k->c.lr == 0x1234; }

// ---- a save made here: the fields the card reads, between others it has to pass ---------------------------------------------------

struct Made {
    std::vector<uint8_t> b;
    std::vector<std::string> names;
    void u8(int v) { b.push_back((uint8_t)v); }
    void u32(uint32_t v) { for (int s = 24; s >= 0; s -= 8) u8((int)(v >> s & 255)); }
    void key(const char* n)
    {
        size_t i = 0;
        while (i < names.size() && names[i] != n) i++;
        if (i == names.size()) names.push_back(n);
        u8(7);
        if (i >= 0x80) u8(0x80 | (int)(i >> 8));
        u8((int)(i & 255));
    }
    void map(uint32_t n) { u8(9); u32(n); }
    void list(uint32_t n) { u8(8); u32(n); }
    void i32(int v) { u8(3); u32((uint32_t)v); }
    void blob(const std::vector<uint8_t>& d) { u8(6); u32((uint32_t)d.size()); b.insert(b.end(), d.begin(), d.end()); }
};

static std::vector<uint8_t> a_save(int lv, uint32_t licences, bool driver)
{
    Made m;
    for (int i = 0; i < 200; i++) m.names.push_back("pad" + std::to_string(i));       // numbers of two bytes
    m.u8(0x0E); m.u32(0);
    m.map(2);
    m.key("rtext_time"); m.u8(4); m.u32(0); m.u32(5);
    m.key("user_profile"); m.u8(0x0A); m.map(7);
    m.key("context"); m.map(2); m.key("page"); m.u8(5); m.u32(0); m.key("myhome_color_id"); m.u8(1); m.u8(7);
    m.key("residence"); m.map(1); m.key("players"); m.list(2);
    for (int i = 0; i < 2; i++) {
        std::vector<uint8_t> d(160, 0);
        d[3] = 0x6A;
        if (driver && !i) { d[0x87] = 7; d[0x88] = 2; d[0x8C] = 0x0E; d[0x8D] = 0x38; }
        m.map(2); m.key("version"); m.i32(106); m.key("data"); m.blob(d);
    }
    m.key("game_flags"); m.map(1); m.key("license_category_clear"); m.u8(0x0E); m.u32(licences);
    m.key("aspec_lv"); m.u8(2); m.u8(0); m.u8(lv);
    m.key("bspec_lv"); m.i32(-1);
    m.key("total_aspec_win"); m.i32(321);
    m.key("total_aspec_race_complete"); m.i32(400);
    const uint32_t off = (uint32_t)m.b.size();
    for (int i = 0; i < 4; i++) m.b[1 + (size_t)i] = (uint8_t)(off >> (24 - 8 * i));
    const size_t n = m.names.size();
    m.u8(0x80 | (int)(n >> 8)); m.u8((int)(n & 255));
    for (const std::string& s : m.names) { m.u8((int)s.size()); m.b.insert(m.b.end(), s.begin(), s.end()); }
    std::vector<uint8_t> f(32, 0);
    const uint32_t n1 = (uint32_t)m.b.size();
    for (int i = 0; i < 4; i++) f[8 + (size_t)i] = (uint8_t)(n1 >> (24 - 8 * i));
    f.insert(f.end(), m.b.begin(), m.b.end());
    return f;
}

static std::vector<uint8_t> a_bmp(bool top_down)
{
    std::vector<uint8_t> f(54, 0);
    const auto le = [&](size_t at, uint32_t v) { for (int i = 0; i < 4; i++) f[at + (size_t)i] = (uint8_t)(v >> (8 * i)); };
    f[0] = 'B'; f[1] = 'M';
    le(10, 54); le(14, 40); le(18, kPicW); le(22, top_down ? (uint32_t)-kPicH : (uint32_t)kPicH); f[26] = 1; f[28] = 24;
    for (int r = 0; r < kPicH; r++) {
        const int y = top_down ? r : kPicH - 1 - r;
        for (int x = 0; x < kPicW; x++) { f.push_back((uint8_t)(255 - x)); f.push_back((uint8_t)(2 * y)); f.push_back((uint8_t)x); }
    }
    return f;
}

static bool write(const std::string& p, const std::vector<uint8_t>& b)
{
    std::filesystem::create_directories(std::filesystem::path(p).parent_path());
    FILE* f = fopen(p.c_str(), "wb");
    const bool good = f && fwrite(b.data(), 1, b.size(), f) == b.size();
    if (f) fclose(f);
    return good;
}
static std::vector<uint8_t> read(const std::string& p)
{
    std::vector<uint8_t> b;
    if (FILE* f = fopen(p.c_str(), "rb")) { uint8_t t[4096]; size_t n; while ((n = fread(t, 1, sizeof t, f)) > 0) b.insert(b.end(), t, t + n); fclose(f); }
    return b;
}

static bool wait_for(int type, uint32_t ip, Packet* out, int ms = 3000)
{
    for (int i = 0; i < ms / 5; i++) {
        {
            std::lock_guard<std::mutex> g(s_m);
            while (!s_from_us.empty()) {
                const Packet p = s_from_us.front();
                s_from_us.pop_front();
                if (p.b.size() > 5 && p.b[4] == type && p.ip == ip) { *out = p; return true; }
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return false;
}
static void send(const Out& o, uint32_t ip) { std::lock_guard<std::mutex> g(s_m); s_to_us.push_back({std::vector<uint8_t>(o.b, o.b + o.n), ip}); }

int main(int argc, char** argv)
{
    if (argc > 2) {
        std::vector<uint8_t> b;
        return !(read_bmp(read(argv[1]), b) && write(argv[2], make_png(b.data())));
    }
    if (argc > 1) {
        Card c;
        const bool good = card_from_save(read(argv[1]), c);
        printf("%s: A-Spec %d, B-Spec %d, licence %d, wins %u of %u, colour %d, helmet %d/%d, suit %d/%d\n", good ? "read" : "NOT read", c.aspec, c.bspec,
               c.licence, c.wins, c.races, c.color, c.head, c.head_color, c.body, c.body_color);
        return !good;
    }

    printf("packets\n");
    Hello h;
    snprintf(h.card.name, sizeof h.card.name, "Player_One-12345");
    h.card.shown = true; h.card.aspec = 23; h.card.bspec = 40; h.card.licence = 4; h.card.color = 9; h.card.wins = 512; h.card.races = 900; h.card.pic = 0xABCDEF01;
    h.card.head = 3; h.card.head_color = 7; h.card.body = 35; h.card.body_color = 2; h.in_room = 0x0100007F; h.party = 2; h.host = true;
    memcpy(h.card.flag, "de", 3);
    snprintf(h.card.text, sizeof h.card.text, "Gr\xC3\xBC\xC3\x9F" "e aus K\xC3\xB6ln");
    Out o;
    put_hello(o, h);
    Hello g;
    { In in(o.b, o.n); ok(o.ok && in.type() == HELLO && get_hello(in, g) && in.at == o.n, "a card goes and comes"); }
    ok(!memcmp(&g.card, &h.card, offsetof(Card, flag)) && g.card.wins == 512 && g.card.pic == 0xABCDEF01 && !strcmp(g.card.text, h.card.text) && g.host && g.party == 2, "with everything on it");
    int taken = 0;
    for (int n = 0; n < o.n; n++) { Hello x; In in(o.b, n); taken += in.type() == HELLO && get_hello(in, x); }
    ok(taken == 0, "cut short anywhere: not taken");
    srand(5);
    for (int i = 0; i < 200000; i++) {
        Out r = o;
        for (int k = 0; k < 3; k++) r.b[5 + rand() % (r.n - 5)] = (uint8_t)rand();
        Hello x;
        In in(r.b, r.n);
        in.type();
        if (!get_hello(in, x) || !x.card.shown) continue;
        const Card& c = x.card;
        char t[kTextMax + 1];
        clean_text(t, c.text, kTextMax);
        if (c.aspec > 40 || c.licence > 5 || c.licence < -1 || c.color > 23 || !good_name(c.name) || strcmp(t, c.text) || (c.flag[0] && !good_flag(c.flag))) { ok(false, "a broken card is put right"); break; }
    }
    ok(true, "200,000 broken cards read");
    char t[kTextMax + 1];
    clean_text(t, "a%sb\n\x7F\xC3\xC3\xA9\xE2\x82\xAC\xF0\x9F\x98\x80 z  ", kTextMax);
    ok(!strcmp(t, "asb\xC3\xA9\xE2\x82\xAC z"), "a text loses %, line ends, broken and four-byte characters");
    clean_text(t, std::string(95, 'x').append("\xC3\xA9").c_str(), kTextMax);
    ok(strlen(t) == 95, "and no character is cut in half");
    ok(!good_name("ab") && !good_name("has space") && !good_name("12345678901234567") && good_name("abc-12"), "names");

    ok(line_of("a=1\ntext=x = y \r\nflag=de", "text") == "x = y" && line_of("a=1\nflag=de", "flag") == "de" && line_of("xflag=de", "flag").empty(), "the launcher's lines");

    printf("the save\n");
    Card c;
    ok(card_from_save(a_save(23, 0x1F, true), c) && c.aspec == 23 && c.bspec == 0 && c.licence == 4 && c.wins == 321 && c.races == 400 && c.color == 7, "levels, licence, wins, colour");
    ok(c.head == 3 && c.head_color == 7 && c.body == 35 && c.body_color == 2, "the driver's helmet and suit");
    ok(card_from_save(a_save(0, 0, false), c) && c.licence == -1 && c.aspec == 0, "a new save: no licence");
    std::vector<uint8_t> sv = a_save(23, 0x1F, true);
    int read_ok = 0;
    for (size_t n = 0; n < sv.size(); n++) { Card x; read_ok += card_from_save(std::vector<uint8_t>(sv.begin(), sv.begin() + (ptrdiff_t)n), x); }
    ok(read_ok == 0, "cut short: not read");
    for (int i = 0; i < 60000; i++) { std::vector<uint8_t> x = sv; for (int k = 0; k < 4; k++) x[32 + (size_t)rand() % (x.size() - 32)] = (uint8_t)rand(); Card y; card_from_save(x, y); }
    ok(true, "60,000 broken saves read without harm");

    printf("the picture\n");
    std::vector<uint8_t> a, b;
    ok(read_bmp(a_bmp(false), a) && read_bmp(a_bmp(true), b) && a == b && (int)a.size() == kPicBytes, "the launcher's file, either way up");
    ok((a[(size_t)(10 * kPicW + 100) * 2 + 1] << 8 | a[(size_t)(10 * kPicW + 100) * 2]) == ((100 >> 3) << 11 | (20 >> 2) << 5 | (155 >> 3)), "its points");
    std::vector<uint8_t> cut = a_bmp(false);
    cut.resize(cut.size() - 1);
    ok(!read_bmp(cut, b) && !read_bmp({}, b), "a short one is none");
    const uint32_t num = pic_number(a.data(), kPicBytes);
    Arriving in_;
    in_.start(num);
    int last = 0, early = 0;
    for (int i = kPieces - 1; i >= 0; i--) {
        Out p;
        put_piece(p, num, i, a.data());
        In q(p.b, p.n);
        q.type();
        const uint32_t pn = q.u32(), ix = q.u8(), ln = q.u16();
        if (in_.take(pn, ix, p.b + q.at, (int)ln - 1) || in_.take(pn + 1, ix, p.b + q.at, (int)ln)) early++;
        last = in_.take(pn, ix, p.b + q.at, (int)ln);
        early += last && i;
    }
    ok(last == 1 && !early && in_.b == a, "in pieces, backwards, with wrong ones between");
    in_.start(num + 1);
    for (int i = 0; i < kPieces; i++) last = in_.take(num + 1, (uint32_t)i, &a[(size_t)i * kPiece], i == kPieces - 1 ? kPicBytes - i * kPiece : kPiece);
    ok(last == -1 && in_.missing == (1ull << kPieces) - 1, "one that isn't what its number says starts again");

    printf("two players\n");
    s_dir = (std::filesystem::temp_directory_path() / ("gt5_test_room" + std::to_string((unsigned)std::chrono::steady_clock::now().time_since_epoch().count()))).string();
    const std::string usr = s_dir + "/hdd0/game/BCES00569/USRDIR", save = s_dir + "/gamedata/dev_hdd0/home/00000001/savedata/BCES00569-GAME/GT5.0";
    std::filesystem::create_directories(usr);
    write(save, sv);
    write(s_dir + "/player/card.bmp", a_bmp(false));
    const std::string txt = "\xEF\xBB\xBF" "flag=fr\r\ntext=Bonjour %s \xC3\xA9\x01!\r\n";
    write(s_dir + "/player/card.txt", std::vector<uint8_t>(txt.begin(), txt.end()));
    setenv2("PS3_HDD0_ROOT", s_dir + "/hdd0");
    setenv2("PS3_GAMEDATA_ROOT", s_dir + "/gamedata");
    setenv2("PS3_NP_ONLINE_ID", "Me_Myself");
    setenv2("PS3_NET_BIND_IP", "127.0.0.2");
    setenv2("GT5_LAN", "1");
    vm_base = (unsigned char*)calloc(1, 0x01800000);
    bl(0x006CCBE4, 0x00A3E8EC); bl(0x006CCBF8, 0x00013794); bl(0x006CCC34, 0x00E59218); bl(0x006CCC88, 0x009BE42C); bl(0x006CCC90, 0x009BE4EC);
    bl(0x00700B2C, 0x00A3B208); bl(0x006BDFB0, 0x009C0160); bl(0x006BE090, 0x009E1A54); bl(0x006BE028, 0x009BE600); bl(0x006BE05C, 0x009BE710); bl(0x009A3424, 0x00A6D52C);
    for (auto f : s_loaded) f();
    std::this_thread::sleep_for(std::chrono::milliseconds(50));
    ok(s_from_us.empty(), "off: nothing is sent");
    { Call* k = call(0, text("Other-1")); ok(!gt5_pre_user_profile_ask(&k->c) && !gt5_pre_grim_ready(&k->c) && !gt5_pre_http_done(&k->c) && !gt5_pre_user_profile_decode(&k->c) && !gt5_pre_photo_path(&k->c), "off: the game's functions go their way"); }
    s_card = "1";
    gt5_room_wake();
    Packet p;
    ok(wait_for(HELLO, 0, &p), "on: our card goes to everyone");
    Hello mine;
    { In in(p.b.data(), (int)p.b.size()); in.type(); get_hello(in, mine); }
    ok(!strcmp(mine.card.name, "Me_Myself") && mine.card.aspec == 23 && !strcmp(mine.card.flag, "fr") && !strcmp(mine.card.text, "Bonjour s \xC3\xA9!") && mine.card.pic == num && mine.in_room == 77, "with the save's levels, the flag, the text and the picture");
    std::vector<uint8_t> theirs = a;
    for (size_t i = 0; i < theirs.size(); i += 3) theirs[i] ^= 0x55;
    const uint32_t their_pic = pic_number(theirs.data(), kPicBytes);
    snprintf(h.card.name, sizeof h.card.name, "Other-1");
    h.card.pic = their_pic;
    const uint32_t ip = 0x0300007F;
    Out hello;
    put_hello(hello, h);
    send(hello, ip);
    ok(wait_for(HELLO, ip, &p), "a newcomer gets ours at once");
    ok(wait_for(ASK, ip, &p), "and is asked for the picture");
    int asks = 0;
    for (;;) {                                                                        // served as took_ask does, every third piece lost once
        In in(p.b.data(), (int)p.b.size());
        in.type();
        const uint32_t pic = in.u32();
        uint64_t miss = in.u64();
        ok(pic == their_pic, "the right one");
        for (int i = 0, n = 0; i < kPieces && n < 20; i++) if (miss >> i & 1) { n++; if (asks || i % 3) { Out x; put_piece(x, pic, i, theirs.data()); send(x, ip); } }
        if (++asks > 6 || !wait_for(ASK, ip, &p, 800)) break;
    }
    const std::string png = usr + "/gt5room/" + [&] { char n[24]; snprintf(n, sizeof n, "%08x.png", their_pic); return std::string(n); }();
    for (int i = 0; i < 100 && read(png).empty(); i++) std::this_thread::sleep_for(std::chrono::milliseconds(10));
    ok(read(png) == make_png(theirs.data()), "it arrives and is written for the game");
    { Out x; put_ask(x, num, (1ull << kPieces) - 1); send(x, ip); }
    Arriving ours;
    ours.start(num);
    int got = 0;
    while (got < 200) {
        if (!wait_for(PIECE, ip, &p, 300)) { if (!ours.missing) break; Out x; put_ask(x, num, ours.missing); send(x, ip); got++; continue; }
        In in(p.b.data(), (int)p.b.size());
        in.type();
        const uint32_t pic = in.u32(), ix = in.u8(), ln = in.u16();
        if (ours.take(pic, ix, p.b.data() + in.at, (int)ln) == 1) break;
        got++;
    }
    ok(ours.b == a && !ours.missing, "ours goes out when it is asked for");

    printf("the game asks\n");
    const uint32_t request = alloc(0x20), other = alloc(0x20);
    const auto ask = [&](const char* who, uint32_t made) {
        Call* k = call(0, text(who));
        const bool own = !gt5_pre_user_profile_ask(&k->c);
        put(k->res, made);
        gt5_hook_user_profile_ask(&k->c, k->res, k->self, 1, k->args);
        return own;
    };
    s_live = 0;
    ok(ask("Nobody-9", other), "about somebody without a card: the game's own request");
    { Call* k = call(other, 0); ok(!gt5_pre_grim_ready(&k->c) && !gt5_pre_http_done(&k->c), "and its own answer"); }
    ask("Other-1", request);
    { Call* k = call(other, 0); ok(!gt5_pre_http_done(&k->c), "another request: its own answer"); }
    { Call* k = call(0, 0); ok(gt5_pre_grim_ready(&k->c) == 1 && kept(k) && get(get(k->res) + 0x14) == 1, "about the player: the servers are there"); }
    { Call* k = call(0, 0); ok(!gt5_pre_grim_ready(&k->c), "once"); }
    { Call* k = call(request, 0); ok(gt5_pre_http_done(&k->c) == 1 && kept(k) && get(get(k->res) + 0x14) == 1, "the request is done"); }
    uint32_t photo = 0;
    { Call* k = call(0, request); const uint32_t was = s_live; ok(gt5_pre_user_profile_decode(&k->c) == 1 && kept(k) && get(k->res) != 0 && s_live == was + 1, "the answer is a map, and nothing else is left behind"); }
    char want[24];
    snprintf(want, sizeof want, "gt5p%08x", their_pic);
    ok(s_map.id == "Other-1" && s_map.nick == "Other-1" && s_map.country == "de" && s_map.comment == h.card.text && s_map.a == 23 && s_map.b == 40 && s_map.lic == 4 && s_map.color == 9 &&
       s_map.head == 3 && s_map.body == 35 && s_map.wins == 512 && s_map.cl == 0 && s_map.photo == want && s_stat == "piece/flag_ranking/de.img", "with the card's data");
    { Call* k = call(0, request); ok(!gt5_pre_user_profile_decode(&k->c), "a second time: the game's own"); }
    photo = text(s_map.photo.c_str());
    { Call* k = call(0, photo); const uint32_t was = s_live;
      ok(gt5_pre_photo_path(&k->c) == 1 && kept(k) && cstr(get(get(k->res) + 0x14)) == "/APP_DATA_RAW/gt5room/" + std::string(want + 4) + ".png" && s_live == was + 1 && get(get(get(k->res) + 0x14) - 4) == 0, "the picture's path"); }
    { Call* k = call(0, text("12345678")); ok(!gt5_pre_photo_path(&k->c), "a photo of the game's: its own path"); }
    s_flag_there = false;
    ask("", request);
    { Call* k = call(0, request); gt5_pre_user_profile_decode(&k->c); ok(s_map.id == "Me_Myself" && s_map.country.empty() && s_map.wins == 321, "about ourselves; a flag the game hasn't"); }
    ok(!s_toc_bad, "each call with the game's own table");

    s_card = "0";
    gt5_room_wake();
    std::error_code ec;
    std::this_thread::sleep_for(std::chrono::milliseconds(60));
    std::filesystem::remove_all(s_dir, ec);
    printf(s_bad ? "%d WRONG\n" : "all right\n", s_bad);
    fflush(stdout);
    _Exit(s_bad != 0);                                                                // the room's thread runs on
}
