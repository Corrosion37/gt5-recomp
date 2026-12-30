// gt5_find.cpp - the searches in the game's executable (see gt5_find.h).
#include "gt5_find.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <algorithm>
#include <mutex>
#include <unordered_map>
#include <vector>

extern "C" unsigned char* vm_base;

namespace {

const uint32_t kImageLo = 0x00010000, kImageHi = 0x02000000;   // every GT5 release's executable fits

uint32_t be(uint32_t raw) { return __builtin_bswap32(raw); }

uint32_t rd(uint32_t ea)
{
    uint32_t v;
    memcpy(&v, vm_base + ea, 4);
    return be(v);
}

int16_t s16(uint32_t w) { return (int16_t)(w & 0xFFFF); }

std::once_flag g_segs_once;
gt5_find_segs g_segs;

// The ELF header and program headers, as the loader left them at 0x10000 (the first segment is loaded from file
// offset 0). Anything that doesn't read as one: the whole image range for both.
void read_segments()
{
    gt5_find_segs s = {kImageLo, kImageHi, kImageLo, kImageHi, 0, 0};
    if (vm_base && rd(kImageLo) == 0x7F454C46u) {               // "\x7FELF"
        s.entry = rd(kImageLo + 0x1C);                           // e_entry, low word (64-bit ELF)
        const uint32_t phoff = rd(kImageLo + 0x24);
        const uint32_t phent = rd(kImageLo + 0x34) & 0xFFFF;     // e_phentsize (u16 at +0x36)
        const uint32_t phnum = rd(kImageLo + 0x38) >> 16;        // e_phnum (u16 at +0x38)
        bool code = false, data = false;
        if (phoff && phoff < 0x1000 && phent >= 0x38 && phent <= 0x80 && phnum && phnum < 32) {
            for (uint32_t i = 0; i < phnum; i++) {
                const uint32_t p = kImageLo + phoff + i * phent;
                const uint32_t type = rd(p), flags = rd(p + 4);
                const uint32_t va = rd(p + 0x14), fsz = rd(p + 0x24), msz = rd(p + 0x2C);
                if (type != 1 || !va || va < kImageLo || va >= kImageHi) continue;
                const uint32_t end = (uint64_t)va + msz > kImageHi ? kImageHi : va + msz;
                if ((flags & 1) && !code) {
                    code = true;
                    s.code_lo = va;
                    s.code_hi = (uint64_t)va + fsz > kImageHi ? kImageHi : va + fsz;
                    s.code_size = fsz;
                } else if (!(flags & 1) && !data && fsz) {
                    data = true;
                    s.data_lo = va;
                    s.data_hi = end;
                }
            }
        }
    }
    g_segs = s;
}

std::once_flag g_rel_once;
int g_rel;

void read_release()
{
    const gt5_find_segs* s = gt5_find_segments();
    struct Id { uint32_t entry, size; int rel; };
    static const Id kIds[] = {
        {0x017F8150u, 0x01772468u, GT5_REL_EU100},   // Europe and Asia 1.00 (told apart below)
        {0x0171E4C8u, 0x0169C268u, GT5_REL_211},
        {0x0171E4C8u, 0x0169E6E8u, GT5_REL_217},
        {0x0198BD40u, 0x0190B2E8u, GT5_REL_AS201},
        {0x0171E4C8u, 0x0169C1E8u, GT5_REL_JP211},
    };
    g_rel = GT5_REL_UNKNOWN;
    for (const Id& id : kIds)
        if (s->entry == id.entry && s->code_size == id.size) g_rel = id.rel;
    if (g_rel == GT5_REL_EU100) {
        // The race parameter's clamped setter starts with `cmplwi r4,32`: 0x003EEC14 in Europe 1.00, 4 bytes on in
        // Asia 1.00 (wip_v0102\detail\race\tools\rc_static_check.txt).
        if (rd(0x003EEC14) == 0x2B840020u) g_rel = GT5_REL_EU100;
        else if (rd(0x003EEC18) == 0x2B840020u) g_rel = GT5_REL_AS100;
        else g_rel = GT5_REL_UNKNOWN;
    }
    // Japan 2.11: the function that enters a car into a race and the one behind the game's malloc() make their frames (stdu r1)
    // where the files that name addresses of it expect them: one in the code that lies further back, one after it.
    if (g_rel == GT5_REL_JP211 && (rd(0x0016FAF8 - GT5_JP211_BACK) != 0xF821FEA1u || rd(0x00ABFE1C) != 0xF821FF71u))
        g_rel = GT5_REL_UNKNOWN;
}

bool name_char(unsigned char c)
{
    return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_';
}

std::once_flag g_toc_once;
std::vector<uint32_t> g_tocs;

void read_tocs()
{
    const gt5_find_segs* s = gt5_find_segments();
    std::unordered_map<uint32_t, int> n;
    for (uint32_t ea = s->data_lo; ea + 8 <= s->data_hi; ea += 4) {
        const uint32_t c = rd(ea), t = rd(ea + 4);
        if (c >= s->code_lo && c < s->code_hi && !(c & 3) && t >= s->data_lo && t < s->data_hi && !(t & 3)) n[t]++;
    }
    for (const auto& kv : n)
        if (kv.second >= 20) g_tocs.push_back(kv.first);
    std::sort(g_tocs.begin(), g_tocs.end());
}

std::mutex g_said_mu;
std::vector<const char*> g_said;

}  // namespace

extern "C" const gt5_find_segs* gt5_find_segments(void)
{
    std::call_once(g_segs_once, read_segments);
    return &g_segs;
}

extern "C" int gt5_find_release(void)
{
    std::call_once(g_rel_once, read_release);
    return g_rel;
}

extern "C" const char* gt5_find_release_name(void)
{
    switch (gt5_find_release()) {
    case GT5_REL_EU100: return "Europe 1.00";
    case GT5_REL_AS100: return "Asia 1.00";
    case GT5_REL_211: return "2.11";
    case GT5_REL_217: return "2.17";
    case GT5_REL_AS201: return "Asia 2.01";
    case GT5_REL_JP211: return "Japan 2.11";
    default: return "another release";
    }
}

extern "C" uint32_t gt5_find_rd32(uint32_t ea)
{
    return gt5_find_in_image(ea) ? rd(ea) : 0;
}

extern "C" int gt5_find_in_code(uint32_t ea)
{
    const gt5_find_segs* s = gt5_find_segments();
    return ea >= s->code_lo && ea < s->code_hi && !(ea & 3);
}

extern "C" int gt5_find_in_image(uint32_t ea)
{
    return ea >= kImageLo && ea + 4 <= kImageHi && !(ea & 3);
}

extern "C" int gt5_find_pattern_all(const uint32_t* words, const uint32_t* masks, int n, uint32_t* out, int cap)
{
    const gt5_find_segs* s = gt5_find_segments();
    if (!vm_base || n <= 0 || s->code_hi - s->code_lo < 4u * (uint32_t)n) return 0;
    // the words as they lie in memory, so each compare is one load and an and
    std::vector<uint32_t> w((size_t)n), m((size_t)n);
    int anchor = 0;
    for (int i = 0; i < n; i++) {
        m[(size_t)i] = be(masks[i]);
        w[(size_t)i] = be(words[i] & masks[i]);
        if (masks[i] == 0xFFFFFFFFu && masks[anchor] != 0xFFFFFFFFu) anchor = i;
    }
    int found = 0;
    const uint32_t last = s->code_hi - 4u * (uint32_t)n;
    for (uint32_t ea = s->code_lo; ea <= last; ea += 4) {
        uint32_t v;
        memcpy(&v, vm_base + ea + 4u * (uint32_t)anchor, 4);
        if ((v & m[(size_t)anchor]) != w[(size_t)anchor]) continue;
        int i = 0;
        for (; i < n; i++) {
            memcpy(&v, vm_base + ea + 4u * (uint32_t)i, 4);
            if ((v & m[(size_t)i]) != w[(size_t)i]) break;
        }
        if (i < n) continue;
        if (found < cap && out) out[found] = ea;
        found++;
    }
    return found;
}

extern "C" uint32_t gt5_find_pattern(const uint32_t* words, const uint32_t* masks, int n, uint32_t from)
{
    const gt5_find_segs* s = gt5_find_segments();
    if (!vm_base || n <= 0) return 0;
    for (uint32_t ea = std::max((from + 3) & ~3u, s->code_lo); ea + 4u * (uint32_t)n <= s->code_hi; ea += 4) {
        int i = 0;
        while (i < n && (rd(ea + 4u * (uint32_t)i) & masks[i]) == (words[i] & masks[i])) i++;
        if (i == n) return ea;
    }
    return 0;
}

extern "C" uint32_t gt5_find_string(const char* str, uint32_t from)
{
    if (!vm_base || !str || !*str) return 0;
    const size_t len = strlen(str) + 1;   // with its terminating zero
    const unsigned char* lo = vm_base + std::max(from, kImageLo + 1);
    const unsigned char* hi = vm_base + kImageHi;
    for (const unsigned char* p = lo; p + len <= hi; p++) {
        p = (const unsigned char*)memchr(p, (unsigned char)str[0], (size_t)(hi - p));
        if (!p || p + len > hi) break;
        if (memcmp(p, str, len) == 0 && !name_char(p[-1])) return (uint32_t)(p - vm_base);
    }
    return 0;
}

extern "C" uint32_t gt5_find_word(uint32_t value, uint32_t from, uint32_t hi)
{
    if (!vm_base) return 0;
    if (hi > kImageHi) hi = kImageHi;
    const uint32_t want = be(value);
    for (uint32_t ea = std::max((from + 3) & ~3u, kImageLo); ea + 4 <= hi; ea += 4) {
        uint32_t v;
        memcpy(&v, vm_base + ea, 4);
        if (v == want) return ea;
    }
    return 0;
}

extern "C" int gt5_find_tocs(uint32_t* out, int cap)
{
    std::call_once(g_toc_once, read_tocs);
    const int n = (int)g_tocs.size();
    for (int i = 0; i < n && i < cap && out; i++) out[i] = g_tocs[(size_t)i];
    return n;
}

extern "C" int gt5_find_refs(uint32_t target, uint32_t* out, int cap)
{
    const gt5_find_segs* s = gt5_find_segments();
    if (!vm_base) return 0;
    int found = 0;
    auto add = [&](uint32_t ea) {
        if (found < cap && out) out[found] = ea;
        found++;
    };
    const uint32_t ha = ((target + 0x8000u) >> 16) & 0xFFFF, hi16 = target >> 16, lo = target & 0xFFFF;
    // the displacements of the TOC slots that hold target, from every TOC they are within reach of
    std::vector<int32_t> disp;
    {
        uint32_t tocs[256];
        const int nt = std::min(gt5_find_tocs(tocs, 256), 256);
        for (uint32_t slot = gt5_find_word(target, s->data_lo, s->data_hi); slot;
             slot = gt5_find_word(target, slot + 4, s->data_hi))
            for (int t = 0; t < nt; t++) {
                const int64_t d = (int64_t)slot - (int64_t)tocs[t];
                if (d >= -0x8000 && d < 0x8000) disp.push_back((int32_t)d);
            }
    }
    for (uint32_t ea = s->code_lo; ea + 4 <= s->code_hi; ea += 4) {
        const uint32_t w = rd(ea), op = w >> 26, rt = (w >> 21) & 31, ra = (w >> 16) & 31;
        if (op == 32 && ra == 2) {                                // lwz rT,d(r2): a TOC slot
            for (int32_t d : disp)
                if (s16(w) == d) { add(ea); break; }
            continue;
        }
        if (op != 15 || ra != 0 || ((w & 0xFFFF) != ha && (w & 0xFFFF) != hi16)) continue;   // lis rT,hi
        const uint32_t hw = w & 0xFFFF;
        for (uint32_t k = 1; k <= 8 && ea + 4 * k + 4 <= s->code_hi; k++) {
            const uint32_t x = rd(ea + 4 * k), xo = x >> 26, xs = (x >> 21) & 31, xa = (x >> 16) & 31;
            if (xo == 18 || xo == 16 || xo == 19) break;          // a branch: stop
            if (hw == ha && xa == rt && (xo == 14 || (xo >= 32 && xo <= 55)) && (x & 0xFFFF) == lo) { add(ea + 4 * k); break; }
            if (hw == hi16 && xo == 24 && xs == rt && (x & 0xFFFF) == lo) { add(ea + 4 * k); break; }   // ori rA,rT,lo
            // rT written by something else: stop (the common integer forms)
            if ((xo == 14 || xo == 15 || (xo >= 32 && xo <= 35) || (xo >= 40 && xo <= 43)) && xs == rt) break;
        }
    }
    return found;
}

extern "C" int gt5_find_vtables(const char* type_name, uint32_t* out, int cap)
{
    if (!vm_base) return 0;
    int found = 0;
    for (uint32_t name = gt5_find_string(type_name, kImageLo + 1); name; name = gt5_find_string(type_name, name + 1))
        for (uint32_t h = gt5_find_word(name, kImageLo, kImageHi); h; h = gt5_find_word(name, h + 4, kImageHi)) {
            const uint32_t ti = h - 4;                            // typeinfo {its own vtable, name, ...}
            if (!rd(ti)) continue;
            for (uint32_t v = gt5_find_word(ti, kImageLo, kImageHi); v; v = gt5_find_word(ti, v + 4, kImageHi))
                if (rd(v - 4) == 0) {                             // {offset to top 0, typeinfo, slots...}
                    if (found < cap && out) out[found] = v - 4;
                    found++;
                }
        }
    return found;
}

extern "C" uint32_t gt5_find_vtable(const char* type_name)
{
    uint32_t v[2];
    return gt5_find_vtables(type_name, v, 2) == 1 ? v[0] : 0;
}

extern "C" uint32_t gt5_find_slot_opd(uint32_t vtable, int slot)
{
    if (!vtable || slot < 0) return 0;
    const uint32_t opd = gt5_find_rd32(vtable + 8 + 4u * (uint32_t)slot);
    return gt5_find_in_image(opd) ? opd : 0;
}

extern "C" uint32_t gt5_find_opd_code(uint32_t opd)
{
    if (!gt5_find_in_image(opd)) return 0;
    const uint32_t c = rd(opd);
    return gt5_find_in_code(c) ? c : 0;
}

extern "C" uint32_t gt5_find_opd_toc(uint32_t opd)
{
    return gt5_find_in_image(opd) ? rd(opd + 4) : 0;
}

extern "C" uint32_t gt5_find_call_target(uint32_t ea)
{
    if (!gt5_find_in_code(ea)) return 0;
    const uint32_t w = rd(ea);
    if ((w & 0xFC000003u) != 0x48000001u) return 0;
    int32_t off = (int32_t)(w & 0x03FFFFFCu);
    if (off & 0x02000000) off -= 0x04000000;
    uint32_t t = ea + (uint32_t)off;
    if (gt5_find_in_code(t) && rd(t) == 0xF8410028u && (rd(t + 4) >> 16) == 0x3C42u) {   // std r2,40(r1); addis r2,r2
        const uint32_t b = rd(t + 12);
        if ((b & 0xFC000003u) == 0x48000000u) {
            int32_t o2 = (int32_t)(b & 0x03FFFFFCu);
            if (o2 & 0x02000000) o2 -= 0x04000000;
            t = t + 12 + (uint32_t)o2;
        }
    }
    return t;
}

extern "C" uint32_t gt5_find_call_toc(uint32_t ea, uint32_t toc)
{
    if (!gt5_find_in_code(ea)) return 0;
    const uint32_t w = rd(ea);
    if ((w & 0xFC000003u) != 0x48000001u) return 0;
    int32_t off = (int32_t)(w & 0x03FFFFFCu);
    if (off & 0x02000000) off -= 0x04000000;
    const uint32_t t = ea + (uint32_t)off;
    if (!gt5_find_in_code(t) || rd(t) != 0xF8410028u || (rd(t + 4) >> 16) != 0x3C42u || (rd(t + 12) & 0xFC000003u) != 0x48000000u) return toc;
    const uint32_t lo = (rd(t + 8) >> 16) == 0x3842u ? (uint32_t)(int32_t)(int16_t)(rd(t + 8) & 0xFFFFu) : 0;   // addi r2,r2
    return toc + (rd(t + 4) << 16) + lo;
}

extern "C" uint32_t gt5_find_blr(uint32_t ea, int max_words)
{
    for (int i = 0; i < max_words && gt5_find_in_code(ea); i++, ea += 4)
        if (rd(ea) == 0x4E800020u) return ea;
    return 0;
}

extern "C" uint32_t gt5_find_expect(const char* what, uint32_t found, uint32_t eu100, uint32_t r211)
{
    const int rel = gt5_find_release();
    const uint32_t known = rel == GT5_REL_EU100 ? eu100 : rel == GT5_REL_211 ? r211 : 0;
    if (!known) return found;
    if (found != known) {
        std::lock_guard<std::mutex> lk(g_said_mu);
        if (std::find(g_said.begin(), g_said.end(), what) == g_said.end()) {
            g_said.push_back(what);
            fprintf(stderr, "[find] %s: the search found 0x%08X, %s has it at 0x%08X: the known place is used\n", what,
                    found, gt5_find_release_name(), known);
        }
    }
    return known;
}
