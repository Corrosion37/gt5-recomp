// gt5_room.cpp - the copies of a LAN room or an online party talk to each other: for the party games (gt5_party.cpp), and for
// players' cards (GT5_ROOM_CARD): the picture, levels, licence, flag and line of
// text on a player's "Basic Info", which GT5's servers gave and nobody gives any more.
//
// How the game gets them (2.11, the version LAN play runs on) [V: its scripts and code]:
//   The room's member list, "Basic Info" and the room owner's place ask UserProfile2.requestUserProfile(<user id>) and wait for the
//   request (Grim2Util's join, or a function called at its end). Without a login to the servers join answers false at once:
//   Grim2.isInitialize2() is false. With a finished request decodeUserProfile(request) turns the server's answer into a map with
//   aspec_level, license_level, country, photo_id_avatar ... The picture is Photo.getImagePath(photo id), a file.
// What this does: every copy with the setting on tells the others in the room its own card, over a UDP port of the port's own beside
// the game's (ps3net_side_*, sysNet.c; GT5Link carries it as it carries the game's). When the game asks for a player whose card is
// here, isInitialize2 and the request's isDone answer true for that one question, and decodeUserProfile fills the game's own record
// from the card and makes the map with the game's own function. A player without a card stays as before.
//
// The card is made from the player's own save (read only: levels, licences, wins, the driver's helmet and suit) and what the
// launcher's window "Player card" keeps beside settings.bat: player\card.bmp and player\card.txt (UTF-8: "flag=de" or
// "flag=none", without it the PC's country; "text=" the line). A settings.bat can't carry every letter to the game.
//
// Log: "[room] ..." when it starts, when a card or a picture arrives, and the first time the game is answered.
#include "gt5_room.h"

#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <filesystem>
#include <mutex>
#include <thread>

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#else
#include <arpa/inet.h>
#endif

#include "gt5_find.h"
#include "ppu_context.h"

extern "C" {
extern unsigned char* vm_base;
void ps3_indirect_call_to(ppu_context* ctx, uint32_t target);
void ps3_on_loaded(void (*fn)(void));
const char* cellGame_get_title_id(void);
int gt5_setting_bool(const char* key, int if_unset);
const char* gt5_settings_path(void);
void gt5_settings_on_change(const char* key, void (*fn)(const char* key, const char* old_value, const char* new_value, void* user), void* user);
int gt5_ppu_hook_in_build(const char* name, unsigned* addr, int* how);
int ps3net_side_open(unsigned short port);                                   // libs/network/sysNet.c
int ps3net_side_send(const void* p, int len, uint32_t ip);
int ps3net_side_recv(void* out, int max, uint32_t* ip, int wait_ms);
int ps3net_title_bound(unsigned short port);
uint32_t ps3net_title_connected_to(unsigned short port);
}

namespace {

using room::Card;

const unsigned short kRoomPort = 20000;          // the game's own (TCP): everyone in LAN Battle listens here, a guest is connected to the owner's
const unsigned short kInRoomPort = 20123;        // the game's own (UDP): open while this player is in a room (seen in players' logs)
const double kHello = 4.0, kGone = 30.0;
const int kMaxSeats = 32;

double now_s()
{
    using namespace std::chrono;
    return duration<double>(steady_clock::now().time_since_epoch()).count();
}

struct Seat {                                    // another player's copy
    uint32_t ip = 0;
    room::Hello h;
    double seen = 0.0, answered = 0.0, asked = 0.0, sent_from = 0.0;
    int sent = 0;
    bool pic_ready = false;
    room::Arriving arriving;
};

std::mutex s_lock;                               // s_seats' cards, s_mine
std::vector<Seat> s_seats;
Card s_mine;
std::vector<uint8_t> s_pic;                      // our picture's points
std::atomic<bool> s_card_on{false}, s_reread{true}, s_started{false};
constexpr int kMaxPics = 200;                    // written in one session (some 60 KB each), whoever sends them
int s_pics_kept = 0;                             // under s_lock
std::string s_dir;                               // the game's data folder's gt5room, "" none
std::string s_title;

bool lan_on() { const char* v = getenv("GT5_LAN"); return v && atoi(v) != 0; }

std::vector<uint8_t> slurp(const std::string& path, size_t max)
{
    std::vector<uint8_t> f;
    FILE* fp = fopen(path.c_str(), "rb");
    if (!fp) return f;
    if (fseek(fp, 0, SEEK_END) == 0) {
        const long n = ftell(fp);
        if (n > 0 && (size_t)n <= max && fseek(fp, 0, SEEK_SET) == 0) {
            f.resize((size_t)n);
            if (fread(f.data(), 1, f.size(), fp) != f.size()) f.clear();
        }
    }
    fclose(fp);
    return f;
}

// ---- our own card ----------------------------------------------------------------------------------------------------

std::string beside_settings(const char* what)
{
    std::string d = gt5_settings_path();
    const size_t s = d.find_last_of("\\/");
    return (s == std::string::npos ? std::string("./") : d.substr(0, s + 1)) + what;
}

// The country this PC is set to, two small letters; "" when it doesn't say.
std::string pc_country()
{
    char c[16] = {};
#ifdef _WIN32
    wchar_t w[16] = {};
    typedef int (WINAPI* Geo)(wchar_t*, int);
    const Geo geo = (Geo)(void*)GetProcAddress(GetModuleHandleW(L"kernel32.dll"), "GetUserDefaultGeoName");
    if (!(geo && geo(w, 16) > 0)) GetLocaleInfoEx(LOCALE_NAME_USER_DEFAULT, LOCALE_SISO3166CTRYNAME, w, 16);
    for (int i = 0; i < 15 && w[i]; i++) c[i] = w[i] < 0x80 ? (char)w[i] : '?';
#else
    const char* l = getenv("LC_ALL");
    if (!l || !*l) l = getenv("LANG");
    const char* u = l ? strchr(l, '_') : nullptr;
    if (u && u[1] && u[2]) { c[0] = u[1]; c[1] = u[2]; }
#endif
    for (char* p = c; *p; p++) if (*p >= 'A' && *p <= 'Z') *p = (char)(*p + 32);
    return room::good_flag(c) ? c : "";
}

std::string save_path()
{
    const char* root = getenv("PS3_GAMEDATA_ROOT");
    return std::string(root && *root ? root : "./gamedata") + "/dev_hdd0/home/00000001/savedata/" + s_title + "-GAME/GT5.0";
}

long long file_time(const std::string& p)
{
    struct stat st;
    return stat(p.c_str(), &st) == 0 ? (long long)st.st_mtime : 0;
}

void read_mine()
{
    Card c;
    {
        std::lock_guard<std::mutex> g(s_lock);
        c = s_mine;
    }
    const char* id = getenv("PS3_NP_ONLINE_ID");
    snprintf(c.name, sizeof c.name, "%s", id ? id : "");
    c.shown = s_card_on.load();
    const std::vector<uint8_t> f = slurp(save_path(), 64u << 20);
    if (!f.empty() && !room::card_from_save(f, c)) {      // being written right now, or not one this reads: what was known stays
        static bool said;
        if (!said) fprintf(stderr, "[room] the save's levels can't be read (yet)\n");
        said = true;
    }
    const std::vector<uint8_t> t = slurp(beside_settings("player/card.txt"), 4096);
    const std::string text(t.begin(), t.end()), flag = room::line_of(text, "flag");
    room::clean_text(c.text, room::line_of(text, "text").c_str(), room::kTextMax);
    snprintf(c.flag, sizeof c.flag, "%s", flag == "none" ? "" : room::good_flag(flag.c_str()) ? flag.c_str() : pc_country().c_str());
    std::vector<uint8_t> pic;
    if (!room::read_bmp(slurp(beside_settings("player/card.bmp"), 1u << 20), pic)) pic.clear();
    c.pic = pic.empty() ? 0 : room::pic_number(pic.data(), (int)pic.size());
    std::lock_guard<std::mutex> g(s_lock);
    s_mine = c;
    s_pic.swap(pic);
}

// ---- pictures as files the game can open ---------------------------------------------------------------------------------

std::string pic_name(uint32_t pic) { char b[24]; snprintf(b, sizeof b, "%08x.png", pic); return b; }

void find_dir()
{
    namespace fs = std::filesystem;
    std::error_code ec;
    const char* h = getenv("PS3_HDD0_ROOT");
    const fs::path usr = fs::path(h && *h ? h : "hdd0") / "game" / s_title / "USRDIR";
    if (!fs::is_directory(usr, ec)) { fprintf(stderr, "[room] the game's data folder isn't there: cards without pictures\n"); return; }
    const fs::path d = usr / "gt5room";
    fs::create_directories(d, ec);
    // what other evenings left
    const auto old = fs::file_time_type::clock::now() - std::chrono::hours(24);
    for (fs::directory_iterator it(d, ec), end; !ec && it != end; it.increment(ec)) {
        std::error_code e2;
        if (it->path().extension() == ".png" && fs::last_write_time(it->path(), e2) < old && !e2) fs::remove(it->path(), e2);
    }
    if (!fs::is_directory(d, ec)) return;
    std::lock_guard<std::mutex> g(s_lock);
    s_dir = d.string();
}

bool write_pic(uint32_t pic, const uint8_t* points)
{
    if (s_dir.empty()) return false;
    const std::string to = s_dir + "/" + pic_name(pic), part = to + ".part";
    const std::vector<uint8_t> png = room::make_png(points);
    FILE* f = fopen(part.c_str(), "wb");
    if (!f) return false;
    const bool ok = fwrite(png.data(), 1, png.size(), f) == png.size();
    fclose(f);
    remove(to.c_str());
    return ok && rename(part.c_str(), to.c_str()) == 0;
}

// ---- the others ----------------------------------------------------------------------------------------------------------

Seat* seat(uint32_t ip)
{
    for (Seat& s : s_seats) if (s.ip == ip) return &s;
    return nullptr;
}

uint32_t own_ip()
{
    const char* b = getenv("PS3_NET_BIND_IP");
    struct in_addr a;
    return b && inet_pton(AF_INET, b, &a) == 1 ? a.s_addr : 0;
}

// Whose room this player is in: an address, 0 none or not known; own: it is their own. In a room without a line to anybody it is
// their own, unless one other player had a room when they went in: then it is that player's (a copy that keeps no line to the owner).
uint32_t room_here(bool* own)
{
    static uint32_t s_theirs;                    // both under s_lock
    static bool s_in;
    const uint32_t at = ps3net_title_connected_to(kRoomPort);
    const bool in = ps3net_title_bound(kInRoomPort) != 0;
    std::lock_guard<std::mutex> g(s_lock);
    if (!in || at) s_theirs = 0;
    else {
        uint32_t host = 0;
        int hosts = 0;
        bool still = false;
        for (const Seat& s : s_seats) if (s.h.host) { hosts++; host = s.ip; still = still || s.ip == s_theirs; }
        if (!s_in) s_theirs = hosts == 1 ? host : 0;
        else if (!still) s_theirs = 0;
    }
    s_in = in;
    *own = in && !at && !s_theirs;
    return *own ? own_ip() : at ? at : s_theirs;
}

bool talks() { return s_card_on.load() || gt5_party_wanted() != 0; }

void say_hello(uint32_t ip)
{
    room::Hello h;
    {
        std::lock_guard<std::mutex> g(s_lock);
        h.card = s_mine;
    }
    if (!room::good_name(h.card.name)) return;
    h.in_room = room_here(&h.host);
    h.party = (uint8_t)gt5_party_wanted();
    room::Out o;
    room::put_hello(o, h);
    if (o.ok) gt5_room_send(o.b, o.n, ip);
}

void took_hello(const room::Hello& h, uint32_t ip, double t)
{
    bool fresh = false, told = false;
    {
        std::lock_guard<std::mutex> g(s_lock);
        Seat* s = seat(ip);
        if (!s) {
            if ((int)s_seats.size() >= kMaxSeats) return;
            s_seats.emplace_back();
            s = &s_seats.back();
            s->ip = ip;
            fresh = true;
        }
        const bool new_pic = h.card.pic != s->h.card.pic;
        told = h.card.shown && !s->h.card.shown;
        s->h = h;
        s->seen = t;
        if (new_pic) {
            s->pic_ready = false;
            s->asked = 0.0;
            s->arriving = room::Arriving();
            if (h.card.pic && s_card_on.load() && s_pics_kept < kMaxPics) s->arriving.start(h.card.pic);
        }
        if (fresh) s->answered = t;
    }
    if (fresh && talks()) say_hello(ip);                          // so that the newcomer need not wait for ours
    if (told) fprintf(stderr, "[room] a player's card arrived\n");
}

// Pieces the other side still needs, a few for each time it asks.
void took_ask(uint32_t pic, uint64_t missing, uint32_t ip, double t)
{
    std::vector<uint8_t> all;
    int may = 8;
    {
        std::lock_guard<std::mutex> g(s_lock);
        Seat* s = seat(ip);
        if (!s || !s_mine.shown || pic != s_mine.pic || s_pic.size() != (size_t)room::kPicBytes) return;
        if (t - s->sent_from > 1.0) { s->sent_from = t; s->sent = 0; }
        may = std::min(may, 48 - s->sent);             // not more than a picture a second to one PC
        if (may <= 0) return;
        s->sent += may;
        all = s_pic;
    }
    for (int i = 0; i < room::kPieces && may > 0; i++)
        if (missing >> i & 1u) {
            room::Out o;
            room::put_piece(o, pic, i, all.data());
            if (o.ok) gt5_room_send(o.b, o.n, ip);
            may--;
        }
}

void took_piece(uint32_t pic, uint32_t index, const uint8_t* p, int n, uint32_t ip)
{
    std::vector<uint8_t> done;
    {
        std::lock_guard<std::mutex> g(s_lock);
        Seat* s = seat(ip);
        if (!s || s->pic_ready || s->arriving.take(pic, index, p, n) != 1) return;
        done = s->arriving.b;
    }
    const bool ok = write_pic(pic, done.data());
    std::lock_guard<std::mutex> g(s_lock);
    s_pics_kept++;
    if (Seat* s = seat(ip)) if (s->h.card.pic == pic) { s->pic_ready = ok; s->arriving = room::Arriving(); }
    fprintf(stderr, "[room] a player's picture arrived%s\n", ok ? "" : ", but it can't be written");
}

// Asks for what is missing of the pictures. One that doesn't come is asked for less and less often.
void ask_for_pictures(double t)
{
    struct { uint32_t ip, pic; uint64_t missing; } want[kMaxSeats];
    int n = 0;
    {
        std::lock_guard<std::mutex> g(s_lock);
        for (Seat& s : s_seats) {
            if (!s_card_on.load() || s_dir.empty() || !s.h.card.shown || !s.arriving.pic || s.pic_ready || t - s.asked < 0.25) continue;
            s.asked = t;
            want[n++] = {s.ip, s.arriving.pic, s.arriving.missing};
        }
    }
    for (int i = 0; i < n; i++) {
        room::Out o;
        room::put_ask(o, want[i].pic, want[i].missing);
        gt5_room_send(o.b, o.n, want[i].ip);
    }
}

void took(const uint8_t* b, int n, uint32_t ip, double t)
{
    room::In in(b, n);
    switch (in.type()) {
    case room::HELLO: {
        room::Hello h;
        if (room::get_hello(in, h)) took_hello(h, ip, t);
        break;
    }
    case room::ASK: {
        const uint32_t pic = in.u32();
        const uint64_t missing = in.u64();
        if (in.ok) took_ask(pic, missing, ip, t);
        break;
    }
    case room::PIECE: {
        const uint32_t pic = in.u32(), index = in.u8(), len = in.u16();
        if (in.ok && in.at + (int)len == n) took_piece(pic, index, b + in.at, (int)len, ip);
        break;
    }
    case room::PLACE: case room::STATE: {
        std::string me;
        {
            std::lock_guard<std::mutex> g(s_lock);
            me = s_mine.name;
        }
        gt5_party_packet(b[4], in, ip, me.c_str(), t);
        break;
    }
    default: break;
    }
}

bool wanted() { return talks() || gt5_party_listens() != 0; }      // nothing chosen: only listens whether the room's owner has a game

void party(double t)
{
    static room::Here h;
    static double looked;
    static int was;
    const int now = gt5_party_wanted() != 0 || gt5_party_listens() != 0;
    if (!now && !was) return;
    was = now;
    if (t - looked > 0.5 || t < looked) {
        looked = t;
        h.me = own_ip();
        h.in_room = room_here(&h.host);
        h.others.clear();
        std::lock_guard<std::mutex> g(s_lock);
        h.name = s_mine.name;
        for (const Seat& s : s_seats) h.others.push_back({s.ip, s.h.in_room, s.h.party, s.h.host, s.h.card.name});
    }
    gt5_party_run(t, h);
}

void loop()
{
    for (int i = 0; i < 600 && s_title.empty(); i++) {           // PARAM.SFO is read a moment after the start
        const char* t = cellGame_get_title_id();
        if (t && *t && strcmp(t, "BLES00000") != 0 && strlen(t) <= 16) s_title = t;
        else std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    if (s_title.empty()) return;
    find_dir();
    bool open = false;
    double next_try = 0.0, hello = 0.0, look = 0.0;
    long long were = -1;
    uint8_t b[room::kMaxPacket + 64];
    for (;;) {
        const double t = now_s();
        if (!wanted()) { party(t); std::this_thread::sleep_for(std::chrono::milliseconds(500)); continue; }
        if (!open) {
            if (t < next_try) { std::this_thread::sleep_for(std::chrono::milliseconds(500)); continue; }
            open = ps3net_side_open(room::kPort) != 0;
            next_try = t + 10.0;
            static bool said;
            if (open || !said) fprintf(stderr, open ? "[room] on, UDP %u\n" : "[room] UDP %u can't be opened\n", room::kPort);
            said = true;
            if (!open) continue;
        }
        if (t > look || s_reread.load()) {                        // our own card: again when the save or the launcher's files were written
            look = t + 5.0;
            const long long at = file_time(save_path()) * 7 + file_time(beside_settings("player/card.txt")) * 3 + file_time(beside_settings("player/card.bmp"));
            if (s_reread.exchange(false) || at != were) { were = at; read_mine(); }
        }
        if (t > hello) {
            hello = t + kHello;
            if (talks()) say_hello(0);
            std::lock_guard<std::mutex> g(s_lock);
            for (size_t i = s_seats.size(); i-- > 0;) if (t - s_seats[i].seen > kGone) s_seats.erase(s_seats.begin() + (ptrdiff_t)i);
        }
        ask_for_pictures(t);
        uint32_t ip = 0;
        const int n = ps3net_side_recv(b, sizeof b, &ip, 30);
        if (n > 0) took(b, n, ip, now_s());
        party(now_s());
    }
}

// ---- the game's side ---------------------------------------------------------------------------------------------------------

bool ok(uint32_t ea, uint32_t len) { return !(ea & 3u) && ea >= 0x00010000u && (uint64_t)ea + len <= 0xF0000000u; }

uint32_t rd(uint32_t ea)
{
    if (!ok(ea, 4)) return 0;
    uint32_t v;
    memcpy(&v, vm_base + ea, 4);
    return __builtin_bswap32(v);
}

void wr(uint32_t ea, uint32_t v)
{
    v = __builtin_bswap32(v);
    memcpy(vm_base + ea, &v, 4);
}

// A script text: the characters' address is at +0x14 of its object. Up to max characters, "" when it isn't one.
std::string script_text(uint32_t obj, int max)
{
    std::string r;
    if (!ok(obj, 0x18)) return r;
    const uint32_t p = rd(obj + 0x14);
    if (p < 0x00010000u || (uint64_t)p + (uint32_t)max + 1 > 0xF0000000u) return r;
    for (int i = 0; i <= max; i++) {
        const char c = (char)vm_base[p + (uint32_t)i];
        if (!c) return r;
        r += c;
    }
    return "";
}

// The game's own functions these use, 2.11 (Europe and North America share the code).
const uint32_t kNewMap = 0x00A3E8EC, kCopySlot = 0x00013794, kProfileMap = 0x00E59218, kAssign = 0x009BE42C, kRelease = 0x009BE4EC,
               kBool = 0x00A3B208, kCow = 0x009C0160, kText = 0x009E1A54, kCowEmpty = 0x009BE600, kCowFree = 0x009BE710, kStat = 0x00A6D52C;

bool calls_there()
{
    static std::atomic<int> v{-1};
    int r = v.load(std::memory_order_relaxed);
    if (r < 0) {
        // each is reached from the wrapped functions themselves, whose first words the build checked: their calls are read here
        const auto bl = [](uint32_t at, uint32_t to) {
            const uint32_t w = rd(at);
            return (w & 0xFC000003u) == 0x48000001u && at + (uint32_t)(((int32_t)(w << 6) >> 6) & ~3) == to;
        };
        r = bl(0x006CCBE4, kNewMap) && bl(0x006CCBF8, kCopySlot) && bl(0x006CCC34, kProfileMap) && bl(0x006CCC88, kAssign) &&
            bl(0x006CCC90, kRelease) && bl(0x00700B2C, kBool) && bl(0x006BDFB0, kCow) && bl(0x006BE090, kText) &&
            bl(0x006BE028, kCowEmpty) && bl(0x006BE05C, kCowFree) && bl(0x009A3424, kStat);
        v.store(r, std::memory_order_relaxed);
        if (!r) fprintf(stderr, "[room] the game's calls aren't where they should be: no cards on its pages\n");
    }
    return r != 0;
}

// A frame of our own under the caller's, as any function makes, for the game's functions called from a hook; everything
// is as it was when it goes.
struct Frame {
    ppu_context* c;
    uint64_t r[13], lr;
    uint32_t sp;
    bool good;
    Frame(ppu_context* ctx, uint32_t size) : c(ctx), lr(ctx->lr)
    {
        for (int i = 0; i < 13; i++) r[i] = c->gpr[i];
        sp = (uint32_t)r[1] - size;
        good = ok(sp, size) && !(sp & 15u);
        if (!good) return;
        memset(vm_base + sp, 0, size);
        wr(sp, (uint32_t)(r[1] >> 32));
        wr(sp + 4, (uint32_t)r[1]);
        c->gpr[1] = sp;
    }
    ~Frame() { for (int i = 0; i < 13; i++) c->gpr[i] = r[i]; c->lr = lr; }
    uint32_t call(uint32_t fn, uint32_t a3 = 0, uint32_t a4 = 0, uint32_t a5 = 0)
    {
        c->gpr[2] = r[2]; c->gpr[3] = a3; c->gpr[4] = a4; c->gpr[5] = a5;
        ps3_indirect_call_to(c, fn);
        return (uint32_t)c->gpr[3];
    }
};

struct Ask { uint32_t obj = 0; double at = 0.0; bool joined = false; Card card; };   // the card as it was: the answer stands whatever happens
std::mutex s_ask_lock;
Ask s_asks[8];                                   // questions of the game's we answer
std::atomic<int> s_open{0};                      // how many of them

thread_local Card t_asked;                       // between the two sides of requestUserProfile
thread_local bool t_ours;

bool answers()
{
    static std::atomic<int> built{-1};
    int b = built.load(std::memory_order_relaxed);
    if (b < 0) {
        b = 1;
        for (const char* n : {"user_profile_ask", "grim_ready", "http_done", "user_profile_decode", "photo_path"}) {
            unsigned a = 0;
            int how = 0;
            if (!gt5_ppu_hook_in_build(n, &a, &how)) b = 0;
        }
        built.store(b, std::memory_order_relaxed);
    }
    return b && s_card_on.load(std::memory_order_relaxed) && calls_there();
}

// The card of this player, ours too; the picture's file is there when pic isn't 0.
bool card_of(const char* name, Card* out)
{
    std::lock_guard<std::mutex> g(s_lock);
    if (!*name || (s_mine.shown && !strcmp(name, s_mine.name))) {
        if (!s_mine.shown) return false;
        *out = s_mine;
        if (s_dir.empty() || s_pic.size() != (size_t)room::kPicBytes) out->pic = 0;
        return true;
    }
    for (const Seat& s : s_seats)
        if (s.h.card.shown && !strcmp(name, s.h.card.name)) {
            *out = s.h.card;
            if (!s.pic_ready) out->pic = 0;
            return true;
        }
    return false;
}

void put_text(uint32_t at, uint32_t chars, const char* s)      // the game's std::string at at; a long one's characters at chars
{
    const uint32_t n = (uint32_t)strlen(s);
    if (n <= 15) memcpy(vm_base + at + 4, s, n + 1);
    else { memcpy(vm_base + chars, s, n + 1); wr(at + 4, chars); }
    wr(at + 0x14, n);
    wr(at + 0x18, n <= 15 ? 15 : n);
}

// A script text of s into the slot at to.
void give_text(Frame& f, uint32_t to, uint32_t scratch, const char* s)
{
    const uint32_t cow = scratch, str = scratch + 4, spare = scratch + 8, chars = scratch + 16;
    memcpy(vm_base + chars, s, strlen(s) + 1);
    f.call(kCow, cow, chars, spare);
    f.call(kText, str, cow);
    f.call(kAssign, to, rd(str));
    f.call(kRelease, str);
    // the characters' own count, as the compiled code gives it back
    const uint32_t rep = rd(cow) - 12u;
    if (ok(rep, 12) && rep != f.call(kCowEmpty)) {
        uint32_t* const n = (uint32_t*)(void*)(vm_base + rep + 8);
        uint32_t was = __atomic_load_n(n, __ATOMIC_RELAXED);
        while (!__atomic_compare_exchange_n(n, &was, __builtin_bswap32(__builtin_bswap32(was) - 1u), true, __ATOMIC_ACQ_REL, __ATOMIC_RELAXED)) {}
        if ((int32_t)__builtin_bswap32(was) <= 0) f.call(kCowFree, rep, spare);
    }
}

void changed(const char*, const char*, const char*, void*) { gt5_room_wake(); }

void loaded()
{
    const char* c = getenv("GT5_COLLECT");
    if ((c && atoi(c) != 0) || !lan_on()) return;
    gt5_settings_on_change("GT5_ROOM_CARD", changed, nullptr);
    gt5_room_wake();
}

const int s_registered = (ps3_on_loaded(loaded), 0);

}  // namespace

// For the in-game menu: this version of the game can show cards.
extern "C" int gt5_room_found(void)
{
    unsigned a = 0;
    int how = 0;
    return gt5_ppu_hook_in_build("user_profile_decode", &a, &how) ? 1 : 0;
}

extern "C" int gt5_room_send(const void* p, int len, uint32_t ip) { return ps3net_side_send(p, len, ip); }

extern "C" void gt5_room_wake(void)
{
    s_card_on.store(gt5_setting_bool("GT5_ROOM_CARD", 0) != 0);
    s_reread.store(true);
    if (wanted() && !s_started.exchange(true)) std::thread(loop).detach();
}

// ---- the hooks (src/native/ppu_natives.txt). A script's native: r3 the result's slot, r4 the object's slot, r5 how many
// arguments, r6 their slots. ------------------------------------------------------------------------------------------------------

// UserProfile2.requestUserProfile(<user id>, ...): the game's own request goes its way (to nowhere); which one it is, is noted.
extern "C" int gt5_pre_user_profile_ask(ppu_context* ctx)
{
    t_ours = false;
    if ((int32_t)(uint32_t)ctx->gpr[5] < 1 || !answers()) return 0;
    const std::string id = script_text(rd((uint32_t)ctx->gpr[6]), room::kNameMax);
    t_ours = card_of(id.c_str(), &t_asked);
    return 0;
}

extern "C" void gt5_hook_user_profile_ask(ppu_context*, uint64_t r3, uint64_t, uint64_t, uint64_t)
{
    const uint32_t obj = t_ours ? rd((uint32_t)r3) : 0;
    if (!obj) return;
    std::lock_guard<std::mutex> g(s_ask_lock);
    Ask* a = &s_asks[0];
    for (Ask& x : s_asks) { if (x.obj == obj) { a = &x; break; } if (x.at < a->at) a = &x; }
    a->obj = obj;
    a->at = now_s();
    a->joined = false;
    a->card = t_asked;
    t_ours = false;
    int n = 0;
    for (const Ask& x : s_asks) n += x.obj != 0;
    s_open.store(n);
}

// Grim2.isInitialize2(): only the wait for a request asks it, right after the request was made.
extern "C" int gt5_pre_grim_ready(ppu_context* ctx)
{
    if (!s_open.load(std::memory_order_relaxed)) return 0;
    {
        std::lock_guard<std::mutex> g(s_ask_lock);
        const double t = now_s();
        bool ours = false;
        for (Ask& a : s_asks) if (a.obj && !a.joined && t - a.at < 2.0) { a.joined = ours = true; break; }
        if (!ours) return 0;
    }
    Frame f(ctx, 0x100);
    if (!f.good) return 0;
    const uint32_t slot = f.sp + 0x70, to = (uint32_t)f.r[3];
    f.call(kBool, slot, 1);
    f.call(kAssign, to, rd(slot));
    f.call(kRelease, slot);
    return 1;
}
extern "C" void gt5_hook_grim_ready(ppu_context*, uint64_t, uint64_t, uint64_t, uint64_t) {}

// A request's isDone().
extern "C" int gt5_pre_http_done(ppu_context* ctx)
{
    if (!s_open.load(std::memory_order_relaxed)) return 0;
    {
        const uint32_t obj = rd((uint32_t)ctx->gpr[4]);
        std::lock_guard<std::mutex> g(s_ask_lock);
        bool ours = false;
        for (const Ask& a : s_asks) if (a.obj && a.obj == obj && now_s() - a.at < 60.0) ours = true;
        if (!ours) return 0;
    }
    Frame f(ctx, 0x100);
    if (!f.good) return 0;
    const uint32_t slot = f.sp + 0x70, to = (uint32_t)f.r[3];
    f.call(kBool, slot, 1);
    f.call(kAssign, to, rd(slot));
    f.call(kRelease, slot);
    return 1;
}
extern "C" void gt5_hook_http_done(ppu_context*, uint64_t, uint64_t, uint64_t, uint64_t) {}

// UserProfile2.decodeUserProfile(request): the map from the card instead of from the server's answer.
extern "C" int gt5_pre_user_profile_decode(ppu_context* ctx)
{
    if (!s_open.load(std::memory_order_relaxed) || (int32_t)(uint32_t)ctx->gpr[5] < 1) return 0;
    const uint32_t obj = rd((uint32_t)ctx->gpr[6]);
    Card c;
    bool ours = false;
    {
        std::lock_guard<std::mutex> g(s_ask_lock);
        int n = 0;
        for (Ask& a : s_asks) {
            if (a.obj && a.obj == obj) { c = a.card; ours = true; a = Ask(); }
            n += a.obj != 0;
        }
        s_open.store(n);
    }
    if (!ours) return 0;
    Frame f(ctx, 0x500);
    if (!f.good) return 0;
    const uint32_t to = (uint32_t)f.r[3], map = f.sp + 0x70, map2 = f.sp + 0x74, st = f.sp + 0x80, chars = f.sp + 0x100, p = f.sp + 0x200;

    // the flag's picture, where the game has one for the country
    if (c.flag[0]) {
        char img[64];
        snprintf(img, sizeof img, "piece/flag_ranking/%s.img", c.flag);
        memcpy(vm_base + chars, img, strlen(img) + 1);
        wr(st, 0xFFFFFFFFu);
        f.call(kStat, st, chars);
        if (rd(st) != 0) c.flag[0] = 0;
    }
    memset(vm_base + chars, 0, 0x100);

    // The game's own record of a profile, as its reader of the server's answer fills it [V: 0xE59218 reads it]
    put_text(p + 0x08, chars, c.name);                             // user_id, no longer than 16
    put_text(p + 0x4C, 0, c.flag);                                 // country
    put_text(p + 0x68, chars + 0x20, c.text);                      // comment
    put_text(p + 0x84, chars, c.name);                             // nickname
    put_text(p + 0xA0, 0, "");                                     // gt_friend_list
    char id[24] = "";
    if (c.pic) snprintf(id, sizeof id, "gt5p%08x", c.pic);         // photo_id_avatar: photo_path below knows it
    put_text(p + 0xBC, 0, id);
    put_text(p + 0xF4, 0, "");                                     // stats
    put_text(p + 0x140, 0, "");                                    // playtime
    put_text(p + 0x15C, 0, "");                                    // welcomemessage
    wr(p + 0x110, c.color);
    wr(p + 0x118, c.head); wr(p + 0x11C, c.head_color); wr(p + 0x120, c.body); wr(p + 0x124, c.body_color);
    wr(p + 0x128, c.aspec); wr(p + 0x12C, c.bspec);
    wr(p + 0x130, (uint32_t)(int32_t)c.licence);
    wr(p + 0x134, 2);                                              // profile_level: the pages that need the servers stay closed
    wr(p + 0x138, c.text[0] ? 0 : 2);                              // comment_level: 0 shown
    wr(p + 0x13C, 2);                                              // playtime_level
    wr(p + 0x188, c.wins);

    f.call(kNewMap, map);
    f.call(kCopySlot, map2, map);
    f.call(kProfileMap, map2, p);
    const uint32_t made = rd(rd(map) + 0x18);
    if (made) f.call(kAssign, to, rd(made));
    f.call(kRelease, map2);
    f.call(kRelease, map);
    static bool said;
    if (!said) fprintf(stderr, "[room] the game's page about a player is filled from the player's card\n");
    said = true;
    return made ? 1 : 0;
}
extern "C" void gt5_hook_user_profile_decode(ppu_context*, uint64_t, uint64_t, uint64_t, uint64_t) {}

// Photo.getImagePath(<photo id>): a card's picture is a file of ours.
extern "C" int gt5_pre_photo_path(ppu_context* ctx)
{
    if (!s_started.load(std::memory_order_relaxed) || (int32_t)(uint32_t)ctx->gpr[5] < 1) return 0;
    const std::string id = script_text(rd((uint32_t)ctx->gpr[6]), 40);
    if (id.size() != 12 || id.compare(0, 4, "gt5p") != 0) return 0;
    const std::string path = "/APP_DATA_RAW/gt5room/" + id.substr(4) + ".png";
    Frame f(ctx, 0x180);
    if (!f.good) return 0;
    give_text(f, (uint32_t)f.r[3], f.sp + 0x80, path.c_str());
    return 1;
}
extern "C" void gt5_hook_photo_path(ppu_context*, uint64_t, uint64_t, uint64_t, uint64_t) {}
