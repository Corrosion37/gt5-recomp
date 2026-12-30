// gt5_find.h - the searches GT5\src makes in the game's executable, in one place (overhaul 13, "releases").
//
// Every GT5 release's executable sits in guest memory at its own addresses, so a feature that names a fixed address
// works on one release only. The files here that work on all five releases at hand (Europe 1.00, Asia 1.00, Asia
// 2.01, Europe/US 2.11, Europe 2.17) find what they need instead, and several of them hand-roll the same four
// searches. This is one copy of them, for new code and for conversions; the working features keep their own copies
// (moving them is not worth the risk of changing what they do).
//
//   gt5_find_pattern     instructions with masked bits (a branch's target, an address half) in the code segment
//   gt5_find_string      a NUL-terminated string (a type name, a script native's name)
//   gt5_find_refs        code that makes an address: lis + addi / ori / a D-form access, or a load from a TOC slot
//   gt5_find_vtable      a class's primary vtable by its type name (Itanium ABI: {0, typeinfo, functions...})
//   gt5_find_opd_code    a function descriptor's code ({code, toc}), gt5_find_call_target a bl's target through
//                        a TOC-switching stub
//   gt5_find_expect      the answer a converted feature had as a fixed address on a release: kept on that release
//                        (a mismatch is logged once), so a conversion never changes what a working feature does
//
// The code and data segments are read from the ELF header the loader leaves at 0x10000 (the first segment starts at
// file offset 0). All of it reads guest memory only and may be called from a ps3_on_loaded function on.
// The static twin of these searches is wip_v0102\overhaul\releases\tools\gt5elf.py (inventory.py runs them on the
// five executables).
#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Which release's code is loaded (told by the ELF's entry descriptor and code size; the two 1.00 copies by a word of
// their code). US 2.11 has Europe 2.11's code and reads as GT5_REL_211.
enum {
    GT5_REL_UNKNOWN = 0,
    GT5_REL_EU100 = 1,   // Europe 1.00 (BCES00569): the release every fixed address in GT5\src was first read on
    GT5_REL_AS100 = 2,   // Asia 1.00
    GT5_REL_211 = 3,     // Europe / US 2.11 (also with the Master Mod: it changes data, not this code)
    GT5_REL_217 = 4,     // Europe 2.17
    GT5_REL_AS201 = 5,   // Asia 2.01
    // Japan 2.11 (BCJS30001): Europe 2.11's code and data with one instruction less somewhere between 0x00010230 and
    // 0x000CC108 and one more somewhere between 0x005A0AA4 and 0x00842A00. The code between the two lies GT5_JP211_BACK
    // bytes further back than in Europe 2.11, the rest where it is there (of the read-only data parts are up to 0x80
    // further back). Nobody here has the executable; this is from logs (issue 246). So an address inside one of those two
    // ranges has to be tried at both places.
    GT5_REL_JP211 = 6,
};
#define GT5_JP211_BACK 4u
int gt5_find_release(void);
const char* gt5_find_release_name(void);   // "Europe 1.00", ..., "another release"

typedef struct gt5_find_segs {
    uint32_t code_lo, code_hi;   // the first loaded segment (executable)
    uint32_t data_lo, data_hi;   // the first writable one
    uint32_t entry;              // the entry function descriptor
    uint32_t code_size;          // the first segment's size in the file
} gt5_find_segs;
const gt5_find_segs* gt5_find_segments(void);

uint32_t gt5_find_rd32(uint32_t ea);   // a big-endian word of guest memory (0 outside the image)
int gt5_find_in_code(uint32_t ea);     // aligned and inside the code segment
int gt5_find_in_image(uint32_t ea);    // aligned and inside 0x10000..0x02000000

// The first address >= from where (word[i] & masks[i]) == words[i] for i < n, in the code segment; 0 if none.
uint32_t gt5_find_pattern(const uint32_t* words, const uint32_t* masks, int n, uint32_t from);
// All of them (at most cap in out); returns how many there are (may be more than cap).
int gt5_find_pattern_all(const uint32_t* words, const uint32_t* masks, int n, uint32_t* out, int cap);

// The next address >= from holding the NUL-terminated string s, whose byte before is not a name character
// (letters, digits, '_'); 0 if none. Searches the whole image.
uint32_t gt5_find_string(const char* s, uint32_t from);
// The next aligned word >= from and < hi holding value; 0 if none.
uint32_t gt5_find_word(uint32_t value, uint32_t from, uint32_t hi);

// Code that makes the address target: `lis rX,hi` followed within 8 instructions by addi / ori / a D-form access
// through rX giving target, or a load through r2 from a TOC slot holding target (TOCs: the values the function
// descriptors name, see gt5_find_tocs). out[] gets the instruction that completes the address. Returns how many.
int gt5_find_refs(uint32_t target, uint32_t* out, int cap);
// The TOCs of the executable (data words that function descriptors name 20 times or more), sorted. Returns how many.
int gt5_find_tocs(uint32_t* out, int cap);

// Primary vtables of the class with this type name ("N8GTCamera11InCarCameraE"): the address of the vtable's
// offset-to-top word (0), then the typeinfo, then the function slots. Returns how many.
int gt5_find_vtables(const char* type_name, uint32_t* out, int cap);
uint32_t gt5_find_vtable(const char* type_name);           // exactly one, else 0
uint32_t gt5_find_slot_opd(uint32_t vtable, int slot);    // slot 0 = the first function
uint32_t gt5_find_opd_code(uint32_t opd);                 // 0 unless it is code
uint32_t gt5_find_opd_toc(uint32_t opd);
// The function a `bl` at ea calls, followed through a TOC-switching stub (std r2,40(r1); addis r2; addi r2; b X);
// 0 if ea is not a bl.
uint32_t gt5_find_call_target(uint32_t ea);
// The TOC that function runs with when the code around the bl runs with toc: the stub's own sum, else toc itself.
// Whoever calls the target by its address has to put this into r2: with the caller's TOC it reads other pointers.
uint32_t gt5_find_call_toc(uint32_t ea, uint32_t toc);
// The first `blr` at or after ea (at most max_words on); 0 if none.
uint32_t gt5_find_blr(uint32_t ea, int max_words);

// A converted feature's answer: on Europe 1.00 (eu100 != 0) and on 2.11 (r211 != 0) the old fixed address is
// returned whatever the search found, and a different answer is logged once per name ("[find] ..."); on every other
// release the search's answer. 0 = not known for that release.
uint32_t gt5_find_expect(const char* what, uint32_t found, uint32_t eu100, uint32_t r211);

#ifdef __cplusplus
}
#endif
