// gt5_specdb_rows.h: one row of a car database table (a SpecDB .dbt file, as gt5_volread.cpp hands it over),
// decoded the way the game decodes it. gt5_carstats.cpp uses it for rows the game has not asked for yet: an engine
// swap's donor engine and the car list with figures (mods\car_specs.txt) the launcher's Engine swap window reads.
//
// Written from the game's own code (Europe 1.00; 2.11 decodes the same way, wip_v0102\mods5\carstats\REPORT.txt
// section 7): row by ID 0x536F60, decode 0x536C54 = 0x536A30 (Huffman symbols) + 0x536B08 (rebuild), one symbol
// 0x5369D0 / 0x536900. The same as wip_v0102\mods5\carstats\specdb.py, which has the format in its docstring:
//   +0 "GTDB", +4 u16 flags (bit 0: rows compressed), +8 u32 row count, +12 u32 row length,
//   +16 count x (u32 row ID, u32 offset), sorted by ID; compressed tables then have the code tables and the template
//   rows; a row is u8 n and n Huffman symbols (LSB-first bit stream), the first symbol's top 2 bits: template row /
//   raw bytes / template + changed bytes / nothing written.
// Everything is checked against the file's size: a broken file gives no row, never a read past its end.
#pragma once
#include <stdint.h>
#include <string.h>

#include <map>
#include <utility>
#include <vector>

namespace gt5specdb {

inline uint32_t be32(const uint8_t* p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }

struct Dbt {
    std::vector<uint8_t> d;
    uint32_t count = 0, len = 0;
    bool comp = false;
    uint64_t templ_base = 0, row_base = 0;
    uint8_t fast_sym[256] = {}, fast_len[256] = {};
    std::map<std::pair<uint8_t, uint32_t>, uint8_t> lng;   // (code length, code) -> symbol, codes of 9..32 bits

    // Takes a copy of the file. false: not a table this can read.
    bool open(const uint8_t* p, uint64_t size)
    {
        d.assign(p, p + size);
        if (size < 16 || be32(p) != 0x47544442u) return false;   // "GTDB"
        const uint16_t flags = (uint16_t)(p[4] << 8 | p[5]);
        count = be32(p + 8);
        len = be32(p + 12);
        if (!len || len > 4096 || 16ull + 8ull * count > size) return false;
        const uint64_t h = 16ull + 8ull * count;
        comp = (flags & 1) && size >= h + 0x208;   // an empty table has no code tables
        if (comp) {
            for (int i = 0; i < 256; i++) { fast_sym[i] = p[h + 8 + 2 * i]; fast_len[i] = p[h + 9 + 2 * i]; }
            const uint32_t nlong = be32(p + h + 4);
            if (h + 0x208 + 8ull * nlong > size) return false;
            for (uint32_t i = 0; i < nlong; i++) {
                const uint64_t e = h + 0x208 + 8ull * i;
                lng[{p[e], be32(p + e + 4)}] = p[e + 1];
            }
            const uint64_t b = h + be32(p + h);
            if (b + 8 > size) return false;
            templ_base = b + 8;
            row_base = b + be32(p + b);
            if (row_base > size || row_base < templ_base) return false;
        } else {
            row_base = h;
        }
        return true;
    }

    uint32_t id_at(uint32_t i) const { return be32(&d[16 + 8ull * i]); }

    // The index of a row ID (the IDs are sorted, as the game's binary search needs), -1 none.
    int64_t index_of(uint32_t id) const
    {
        uint32_t lo = 0, hi = count;
        while (lo < hi) {
            const uint32_t m = lo + (hi - lo) / 2;
            const uint32_t v = id_at(m);
            if (v == id) return m;
            if (v < id) lo = m + 1; else hi = m;
        }
        return -1;
    }

    // One symbol from the low bits of v (0x5369D0 / 0x536900): the symbol and how many bits it used.
    void symbol(uint32_t v, uint8_t* sym, uint32_t* used) const
    {
        if (fast_len[v & 0xFF]) { *sym = fast_sym[v & 0xFF]; *used = fast_len[v & 0xFF]; return; }
        for (uint32_t n = 9; n <= 32; n++) {
            const uint32_t mask = n == 32 ? 0xFFFFFFFFu : (1u << n) - 1;
            auto it = lng.find({(uint8_t)n, v & mask});
            if (it != lng.end()) { *sym = it->second; *used = n; return; }
        }
        *sym = 0; *used = 0;   // the game: the symbol stays as it was, 0 bits (not in the game's files)
    }

    // Row number i into out (len bytes). false: the row writes nothing (its first symbol says so) or is broken.
    bool row_at(uint32_t i, std::vector<uint8_t>* out) const
    {
        if (i >= count) return false;
        const uint64_t size = d.size();
        const uint64_t src = row_base + be32(&d[20 + 8ull * i]);
        out->assign(len, 0);
        if (!comp) {
            if (src + len > size) return false;
            memcpy(out->data(), &d[src], len);
            return true;
        }
        if (src >= size) return false;
        const uint32_t n = d[src];
        std::vector<uint8_t> s;
        s.reserve(n + len + 2);
        uint64_t bit = 0;
        for (uint32_t k = 0; k < n; k++) {
            const uint64_t o = src + 1 + (bit >> 3);
            uint32_t v = 0;
            for (int b = 0; b < 4; b++)   // little-endian, as the game reads its 4 bytes; past the end: zeros
                v |= (uint32_t)(o + b < size ? d[o + b] : 0) << (8 * b);
            v >>= (bit & 7);
            uint8_t sym;
            uint32_t used;
            symbol(v, &sym, &used);
            s.push_back(sym);
            bit += used;
        }
        s.resize(s.size() + len + 2, 0);
        const uint32_t mode = s[0] >> 6, idx = s[0] & 63;
        auto templ = [&](void) -> bool {
            const uint64_t t = templ_base + (uint64_t)len * idx;
            if (t + len > row_base) return false;
            memcpy(out->data(), &d[t], len);
            return true;
        };
        if (mode == 0) return templ();
        if (mode == 1) {
            memcpy(out->data(), &s[1], len);
            return true;
        }
        if (mode == 2) {
            if (!templ()) return false;
            uint64_t q = 1 + (len + 7) / 8;
            for (uint32_t k = 0; k < len; k++)
                if (s[1 + (k >> 3)] >> (k & 7) & 1) {
                    if (q >= s.size()) return false;
                    (*out)[k] = s[q++];
                }
            return true;
        }
        return false;   // mode 3: the game leaves the caller's buffer as it was
    }

    bool row(uint32_t id, std::vector<uint8_t>* out) const
    {
        const int64_t i = index_of(id);
        return i >= 0 && row_at((uint32_t)i, out);
    }
};

}  // namespace gt5specdb
