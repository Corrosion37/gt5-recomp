// gt5_room.h - what the copies of the port in one LAN room or online party tell each other besides the game's own packets: the players'
// cards (GT5_ROOM_CARD) and the party games (GT5_PARTY, gt5_party.h). Here: the packets, the save's and the picture's readers, with
// nothing of the game in them (linux/test_room.cpp). The channel, the thread and the game's side: gt5_room.cpp.
//
// Whatever arrives comes from another PC: every length is checked, a text is cut to clean UTF-8 without control characters, and a
// picture travels as plain 16-bit points; the file the game opens is written here (png), never one that somebody sent.
#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif
int gt5_room_found(void);                                         // the version of the game has the hooks
void gt5_room_wake(void);                                         // the settings changed (gt5_party.cpp)
int gt5_party_wanted(void);                                        // gt5_party.cpp: the game chosen here, or the room owner's; 0 none
int gt5_party_listens(void);                                       // 1: who has chosen nothing plays what the room's owner has chosen
int gt5_room_send(const void* packet, int len, uint32_t ip);      // 0: everyone. Only the room's own thread.
#ifdef __cplusplus
}

#include <math.h>
#include <string.h>

#include <string>
#include <vector>

namespace room {

const unsigned short kPort = 20140;      // UDP, beside the game's 20123 to 20125
const int kNameMax = 16;                 // an online ID
const int kTextMax = 96;                 // the card's line, bytes of UTF-8
const int kPicW = 192, kPicH = 108;      // the card's picture: 16 : 9, as the album's photos
const int kPicBytes = kPicW * kPicH * 2, kPiece = 1024, kPieces = (kPicBytes + kPiece - 1) / kPiece;   // 41
const int kMaxPacket = 1200;

enum Type : uint8_t { HELLO = 1, ASK = 2, PIECE = 3, PLACE = 4, STATE = 5 };

struct Card {
    char name[kNameMax + 1] = {};        // the player's ID in the room
    uint8_t aspec = 0, bspec = 0;        // levels, 0 to 40
    int8_t licence = -1;                 // the highest one complete: 0 B, 1 A, 2 IC, 3 IB, 4 IA, 5 S; -1 none
    uint8_t color = 0;                   // the card's colour in the game's list
    uint8_t head = 1, head_color = 0, body = 1, body_color = 0;
    char flag[3] = {};                   // two small letters, "" none
    uint32_t wins = 0, races = 0;
    uint32_t pic = 0;                    // the picture's number (made from its points), 0 none
    char text[kTextMax + 1] = {};
    bool shown = false;                  // this player shows a card (GT5_ROOM_CARD)
};

// ---- bytes ---------------------------------------------------------------------------------------------------------

struct Out {
    uint8_t b[kMaxPacket];
    int n = 0;
    bool ok = true;
    void u8(uint32_t v) { if (n < kMaxPacket) b[n++] = (uint8_t)v; else ok = false; }
    void u16(uint32_t v) { u8(v); u8(v >> 8); }
    void u32(uint32_t v) { u16(v); u16(v >> 16); }
    void u64(uint64_t v) { u32((uint32_t)v); u32((uint32_t)(v >> 32)); }
    void f32(float v) { uint32_t u; memcpy(&u, &v, 4); u32(u); }
    void raw(const void* p, int len) { if (len >= 0 && n + len <= kMaxPacket) { memcpy(b + n, p, (size_t)len); n += len; } else ok = false; }
    void str(const char* s, int max) { int k = (int)strnlen(s, (size_t)max); u8((uint32_t)k); raw(s, k); }
    void head(Type t) { raw("G5R1", 4); u8(t); }
};

struct In {
    const uint8_t* b;
    int n, at = 0;
    bool ok = true;
    In(const void* p, int len) : b((const uint8_t*)p), n(len) {}
    uint32_t u8() { if (at < n) return b[at++]; ok = false; return 0; }
    uint32_t u16() { const uint32_t a = u8(); return a | u8() << 8; }
    uint32_t u32() { const uint32_t a = u16(); return a | u16() << 16; }
    uint64_t u64() { const uint64_t a = u32(); return a | (uint64_t)u32() << 32; }
    float f32() { const uint32_t u = u32(); float v; memcpy(&v, &u, 4); if (!isfinite(v)) { ok = false; v = 0.0f; } return v; }
    // At most max bytes into out[max + 1]; a longer one is not one of ours.
    void str(char* out, int max)
    {
        const int k = (int)u8();
        out[0] = 0;
        if (k > max || at + k > n) { ok = false; return; }
        memcpy(out, b + at, (size_t)k);
        out[k] = 0;
        at += k;
    }
    int type() { if (n < 5 || memcmp(b, "G5R1", 4)) return 0; at = 5; return b[4]; }
};

// ---- texts from elsewhere --------------------------------------------------------------------------------------------

// An online ID as the PS3 takes it: 3 to 16 of A-Z a-z 0-9 - _ (LAN play's end "-12" with it).
inline bool good_name(const char* s)
{
    const size_t n = strnlen(s, kNameMax + 1);
    if (n < 3 || n > (size_t)kNameMax) return false;
    for (size_t i = 0; i < n; i++) {
        const char c = s[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_')) return false;
    }
    return true;
}

// Whole characters of clean UTF-8, one line, at most max bytes (out has max + 1). '%' goes too: the game's scripts format texts.
inline void clean_text(char* out, const char* s, int max)
{
    int n = 0;
    const unsigned char* p = (const unsigned char*)s;
    while (*p) {
        const int k = *p < 0x80 ? 1 : *p >= 0xC2 && *p < 0xE0 ? 2 : *p >= 0xE0 && *p < 0xF0 ? 3 : 0;   // the game has no letters beyond three bytes
        bool good = k != 0;
        for (int i = 1; i < k && good; i++) good = (p[i] & 0xC0u) == 0x80u;
        if (!good) { p++; continue; }
        if (n + k > max) break;
        if (k > 1 || (*p >= 0x20 && *p != 0x7F && *p != '%')) for (int i = 0; i < k; i++) out[n++] = (char)p[i];
        p += k;
    }
    while (n > 0 && out[n - 1] == ' ') n--;
    out[n] = 0;
}

// The value of a line "key=..." of a small text file, "" without one.
inline std::string line_of(const std::string& text, const char* key)
{
    const std::string k = std::string(key) + "=";
    for (size_t at = 0; at < text.size();) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos) end = text.size();
        const size_t from = !at && text.compare(0, 3, "\xEF\xBB\xBF") == 0 ? 3 : at;
        if (text.compare(from, k.size(), k) == 0) {
            std::string v = text.substr(from + k.size(), end > from + k.size() ? end - from - k.size() : 0);
            while (!v.empty() && (v.back() == '\r' || v.back() == ' ')) v.pop_back();
            return v;
        }
        at = end + 1;
    }
    return "";
}

inline bool good_flag(const char* s) { return s[0] >= 'a' && s[0] <= 'z' && s[1] >= 'a' && s[1] <= 'z' && !s[2]; }

// ---- the packets -----------------------------------------------------------------------------------------------------

// HELLO, every two seconds to everyone: who is here, in whose room (the address of the PC that opened it), and the card.
// party: the game this player has chosen (GT5_PARTY), host: the room is this PC's.
struct Hello { Card card; uint32_t in_room = 0; uint8_t party = 0; bool host = false; };

inline void put_hello(Out& o, const Hello& h)
{
    const Card& c = h.card;
    o.head(HELLO);
    o.str(c.name, kNameMax);
    o.u32(h.in_room); o.u8(h.party); o.u8((h.host ? 1u : 0u) | (c.shown ? 2u : 0u));
    if (!c.shown) return;
    o.u8(c.aspec); o.u8(c.bspec); o.u8((uint8_t)c.licence); o.u8(c.color);
    o.u8(c.head); o.u8(c.head_color); o.u8(c.body); o.u8(c.body_color);
    o.str(c.flag, 2);
    o.u32(c.wins); o.u32(c.races); o.u32(c.pic);
    o.str(c.text, kTextMax);
}

inline bool get_hello(In& in, Hello& h)
{
    Card& c = h.card;
    in.str(c.name, kNameMax);
    h.in_room = in.u32(); h.party = (uint8_t)in.u8();
    const uint32_t f = in.u8();
    h.host = (f & 1u) != 0; c.shown = (f & 2u) != 0;
    if (!in.ok || !good_name(c.name)) return false;
    if (!c.shown) return true;
    c.aspec = (uint8_t)in.u8(); c.bspec = (uint8_t)in.u8(); c.licence = (int8_t)in.u8(); c.color = (uint8_t)in.u8();
    c.head = (uint8_t)in.u8(); c.head_color = (uint8_t)in.u8(); c.body = (uint8_t)in.u8(); c.body_color = (uint8_t)in.u8();
    in.str(c.flag, 2);
    c.wins = in.u32(); c.races = in.u32(); c.pic = in.u32();
    char t[kTextMax + 1];
    in.str(t, kTextMax);
    if (!in.ok) return false;
    clean_text(c.text, t, kTextMax);
    if (c.aspec > 40) c.aspec = 40;
    if (c.bspec > 40) c.bspec = 40;
    if (c.licence < -1 || c.licence > 5) c.licence = -1;
    if (c.color > 23) c.color = 0;                                  // a place in the game's list of 24
    if (c.head > 99) c.head = 1;
    if (c.body > 99) c.body = 1;
    if (c.head_color > 99) c.head_color = 0;
    if (c.body_color > 99) c.body_color = 0;
    if (!good_flag(c.flag)) c.flag[0] = 0;
    return true;
}

// ---- a picture, piece by piece -----------------------------------------------------------------------------------------

inline uint32_t pic_number(const uint8_t* p, int n)
{
    uint32_t h = 2166136261u;
    for (int i = 0; i < n; i++) h = (h ^ p[i]) * 16777619u;
    return h ? h : 1u;
}

// One that is on its way: the pieces still missing are asked for, a few at a time, by the PC that wants it.
struct Arriving {
    uint32_t pic = 0;
    uint64_t missing = 0;
    std::vector<uint8_t> b;
    void start(uint32_t number) { pic = number; missing = (1ull << kPieces) - 1ull; b.assign((size_t)kPicBytes, 0); }
    // 1: that was the last piece and the picture is what its number says; -1: it isn't (all of it again)
    int take(uint32_t number, uint32_t index, const uint8_t* p, int n)
    {
        if (!pic || number != pic || index >= (uint32_t)kPieces || !(missing >> index & 1u)) return 0;
        const int at = (int)index * kPiece, want = at + kPiece > kPicBytes ? kPicBytes - at : kPiece;
        if (n != want) return 0;
        memcpy(&b[(size_t)at], p, (size_t)n);
        missing &= ~(1ull << index);
        if (missing) return 0;
        if (pic_number(b.data(), kPicBytes) == pic) return 1;
        start(number);
        return -1;
    }
};

inline void put_ask(Out& o, uint32_t pic, uint64_t missing) { o.head(ASK); o.u32(pic); o.u64(missing); }
inline void put_piece(Out& o, uint32_t pic, int index, const uint8_t* all)
{
    const int at = index * kPiece, n = at + kPiece > kPicBytes ? kPicBytes - at : kPiece;
    o.head(PIECE); o.u32(pic); o.u8((uint32_t)index); o.u16((uint32_t)n); o.raw(all + at, n);
}

// The player's picture as the launcher left it (player\card.bmp: 24-bit, 192 x 108): its points, 5-6-5. False: not such a file.
inline bool read_bmp(const std::vector<uint8_t>& f, std::vector<uint8_t>& out)
{
    const auto le = [&](size_t at) { return (uint32_t)f[at] | (uint32_t)f[at + 1] << 8 | (uint32_t)f[at + 2] << 16 | (uint32_t)f[at + 3] << 24; };
    if (f.size() < 54 || f[0] != 'B' || f[1] != 'M') return false;
    const uint32_t at = le(10), h = le(22);
    const uint32_t row = (uint32_t)(kPicW * 3 + 3) & ~3u;
    if (le(14) < 40 || le(18) != (uint32_t)kPicW || (h != (uint32_t)kPicH && h != (uint32_t)-kPicH) || f[28] != 24 || f[29] || le(30) != 0) return false;
    if (at < 54 || at > f.size() || f.size() - at < (size_t)row * kPicH) return false;
    out.resize((size_t)kPicBytes);
    for (int y = 0; y < kPicH; y++) {
        const uint8_t* p = &f[at + (size_t)row * (size_t)(h == (uint32_t)kPicH ? kPicH - 1 - y : y)];
        for (int x = 0; x < kPicW; x++, p += 3) {
            const uint32_t v = (uint32_t)(p[2] >> 3) << 11 | (uint32_t)(p[1] >> 2) << 5 | (uint32_t)(p[0] >> 3);
            out[(size_t)(y * kPicW + x) * 2] = (uint8_t)v;
            out[(size_t)(y * kPicW + x) * 2 + 1] = (uint8_t)(v >> 8);
        }
    }
    return true;
}

// A .png of those points, for the game to open (stored, not packed: 62 KB).
inline std::vector<uint8_t> make_png(const uint8_t* p565)
{
    std::vector<uint8_t> f;
    const auto be = [](std::vector<uint8_t>& o, uint32_t v) { for (int s = 24; s >= 0; s -= 8) o.push_back((uint8_t)(v >> s)); };
    const auto chunk = [&](const char* kind, const std::vector<uint8_t>& d) {
        be(f, (uint32_t)d.size());
        const size_t from = f.size();
        f.insert(f.end(), kind, kind + 4);
        f.insert(f.end(), d.begin(), d.end());
        uint32_t c = 0xFFFFFFFFu;
        for (size_t i = from; i < f.size(); i++) { c ^= f[i]; for (int k = 0; k < 8; k++) c = c & 1u ? c >> 1 ^ 0xEDB88320u : c >> 1; }
        be(f, ~c);
    };
    static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', 13, 10, 26, 10};
    f.assign(sig, sig + 8);
    std::vector<uint8_t> d;
    be(d, (uint32_t)kPicW); be(d, (uint32_t)kPicH);
    for (uint8_t v : {8, 2, 0, 0, 0}) d.push_back(v);              // 8 bits, red green blue
    chunk("IHDR", d);
    std::vector<uint8_t> raw;
    raw.reserve((size_t)(kPicH * (kPicW * 3 + 1)));
    for (int y = 0; y < kPicH; y++) {
        raw.push_back(0);
        for (int x = 0; x < kPicW; x++, p565 += 2) {
            const uint32_t v = (uint32_t)p565[0] | (uint32_t)p565[1] << 8, r = v >> 11, g = v >> 5 & 63u, b = v & 31u;
            raw.push_back((uint8_t)(r << 3 | r >> 2)); raw.push_back((uint8_t)(g << 2 | g >> 4)); raw.push_back((uint8_t)(b << 3 | b >> 2));
        }
    }
    d.assign({0x78, 0x01});
    uint32_t a = 1, b = 0;
    for (size_t at = 0; at < raw.size();) {
        const size_t n = raw.size() - at > 65535 ? 65535 : raw.size() - at;
        d.push_back(at + n == raw.size() ? 1 : 0);
        d.push_back((uint8_t)n); d.push_back((uint8_t)(n >> 8)); d.push_back((uint8_t)~n); d.push_back((uint8_t)(~n >> 8));
        d.insert(d.end(), raw.begin() + (ptrdiff_t)at, raw.begin() + (ptrdiff_t)(at + n));
        at += n;
    }
    for (uint8_t v : raw) { a = (a + v) % 65521u; b = (b + a) % 65521u; }
    be(d, b << 16 | a);
    chunk("IDAT", d);
    chunk("IEND", {});
    return f;
}

// ---- the save (scripts/save_edit.py tells how it is laid out) -------------------------------------------------------------

// The first block of a GT5.0: values with a kind byte; maps are pairs of a name and a value. Only what the card shows is looked at.
struct Save {
    const uint8_t* b = nullptr;
    size_t n = 0;
    std::vector<std::string> names;

    bool open(const std::vector<uint8_t>& f)
    {
        if (f.size() < 48) return false;
        const uint64_t n1 = be(&f[8]), n2 = be(&f[12]);
        if (n1 < 16 || 32 + n1 + n2 != f.size()) return false;
        b = &f[32];
        n = (size_t)n1;
        const size_t off = be(b + 1);
        if (b[0] != 0x0E || off <= 5 || off >= n) return false;
        size_t p = off, count = 0, len = 0;
        if (!index(p, count) || count > 20000) return false;
        names.clear();
        for (size_t i = 0; i < count; i++) {
            if (!index(p, len) || len > n - p) return false;
            names.emplace_back((const char*)b + p, len);
            p += len;
        }
        return true;
    }
    // Where the value of path ("user_profile/aspec_lv"; a list's items by number) starts, 0 when there is none.
    size_t find(const char* path) const { size_t p = 5; int guard = 0; return walk(p, path, guard) ? p : 0; }
    bool number(const char* path, long long* v) const
    {
        const size_t p = find(path);
        if (!p) return false;
        const int t = b[p], w = width(t);
        if (!w || p + 1 + (size_t)w > n) return false;
        unsigned long long u = 0;
        for (int i = 0; i < w; i++) u = u << 8 | b[p + 1 + (size_t)i];
        if (t <= 4 && w < 8 && u >> (8 * w - 1)) u |= ~0ull << 8 * w;
        *v = (long long)u;
        return true;
    }
    const uint8_t* blob(const char* path, size_t* len) const
    {
        const size_t p = find(path);
        if (!p || b[p] != 6 || p + 5 > n) return nullptr;
        *len = be(b + p + 1);
        return *len <= n - p - 5 ? b + p + 5 : nullptr;
    }

private:
    static uint32_t be(const uint8_t* p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
    static int width(int t) { return t == 1 || t == 0x0C ? 1 : t == 2 || t == 0x0D ? 2 : t == 3 || t == 0x0E ? 4 : t == 4 || t == 0x0F ? 8 : 0; }
    bool index(size_t& p, size_t& v) const
    {
        if (p >= n) return false;
        v = b[p++];
        if (v < 0x80) return true;
        if (v >= 0xC0 || p >= n) return false;
        v = (v & 0x3Fu) << 8 | b[p++];
        return true;
    }
    bool skip(size_t& p, int& guard) const                          // past one value
    {
        if (p >= n || ++guard > 2000000) return false;
        const int t = b[p++];
        size_t k = 0;
        if (const int w = width(t)) { p += (size_t)w; return p <= n; }
        switch (t) {
        case 0: return true;
        case 5: p += 4; return p <= n;
        case 6: if (p + 4 > n) return false; k = be(b + p); if (k > n - p - 4) return false; p += 4 + k; return true;
        case 7: return index(p, k);
        case 0x0A: return skip(p, guard);
        case 8: case 9:
            if (p + 4 > n) return false;
            k = be(b + p); p += 4;
            if (t == 9) k *= 2;
            while (k--) if (!skip(p, guard)) return false;
            return true;
        default: return false;
        }
    }
    bool walk(size_t& p, const char* path, int& guard) const        // p: at a value; to the one path leads to
    {
        while (p < n && b[p] == 0x0A) p++;
        if (!*path) return p < n;
        if (p + 5 > n) return false;
        const char* end = strchr(path, '/');
        const std::string want(path, end ? (size_t)(end - path) : strlen(path));
        const int t = b[p];
        size_t k = be(b + p + 1);
        p += 5;
        if (t == 8) {
            size_t i = 0;
            for (char c : want) { if (c < '0' || c > '9') return false; i = i * 10 + (size_t)(c - '0'); }
            if (i >= k) return false;
            while (i--) if (!skip(p, guard)) return false;
            return walk(p, end ? end + 1 : "", guard);
        }
        if (t != 9) return false;
        while (k--) {
            size_t name = 0;
            if (p >= n) return false;
            const bool text = b[p] == 7;
            if (text) { p++; if (!index(p, name) || name >= names.size()) return false; } else if (!skip(p, guard)) return false;
            if (text && names[name] == want) return walk(p, end ? end + 1 : "", guard);
            if (!skip(p, guard)) return false;
        }
        return false;
    }
};

// What the player has done, from the save. False: not a save this reads (the card then shows the rest).
inline bool card_from_save(const std::vector<uint8_t>& f, Card& c)
{
    Save s;
    long long v = 0;
    if (!s.open(f) || !s.number("user_profile/aspec_lv", &v)) return false;
    const auto level = [](long long x) { return (uint8_t)(x < 0 ? 0 : x > 40 ? 40 : x); };
    c.aspec = level(v);
    c.bspec = s.number("user_profile/bspec_lv", &v) ? level(v) : 0;
    c.licence = -1;
    if (s.number("user_profile/game_flags/license_category_clear", &v))   // a bit for each licence whose ten tests are passed
        for (int i = 0; i < 6; i++) if (v >> i & 1) c.licence = (int8_t)i;
    c.wins = s.number("user_profile/total_aspec_win", &v) && v > 0 ? (uint32_t)v : 0;
    c.races = s.number("user_profile/total_aspec_race_complete", &v) && v > 0 ? (uint32_t)v : 0;
    c.color = s.number("user_profile/context/myhome_color_id", &v) && v >= 0 && v < 24 ? (uint8_t)v : 0;
    // The player's own driver, 2.11's layout [V: the setters of head_code, body_code and their colours, and two saves]
    size_t n = 0;
    const uint8_t* d = s.blob("user_profile/residence/players/0/data", &n);
    if (d && n == 160 && d[3] == 0x6A) {
        const uint32_t w = (uint32_t)d[0x8C] << 24 | (uint32_t)d[0x8D] << 16 | (uint32_t)d[0x8E] << 8 | d[0x8F];
        if (w >> 26) { c.head = (uint8_t)(w >> 26); c.head_color = d[0x87]; }
        if (w >> 20 & 63u) { c.body = (uint8_t)(w >> 20 & 63u); c.body_color = d[0x88]; }
    }
    return true;
}

// ---- for the party games (gt5_party.cpp), from the room's own thread -----------------------------------------------------------

struct Other { uint32_t ip = 0, in_room = 0; uint8_t party = 0; bool host = false; std::string name; };
struct Here { uint32_t me = 0, in_room = 0; bool host = false; std::string name; std::vector<Other> others; };

}  // namespace room

void gt5_party_run(double t, const room::Here& here);
void gt5_party_packet(int type, room::In& in, uint32_t ip, const char* me, double t);
#endif
