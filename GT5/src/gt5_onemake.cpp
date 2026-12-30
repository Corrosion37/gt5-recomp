// One Make Race left off where it cannot work: Arcade > Time Trial / Drift Trial with the One Make Race box ticked
// (a player's report on Europe 2.11 + Master Mod, 8 Dec 2026; Europe 1.00 has the same script code). Research:
// wip_v0102\tt1208 (script disassembly adc211\, tools fix\tools\). Written from the game's code alone: not seen in a
// race yet.
//
// What the game does [V = read in the code, I = inferred]:
//   The Driving Options box "One Make Race" is saved in the player's profile (arcade_onemake_race). When the player
//   presses OK in Driving Options, the arcade's setup_driving_option (2.11 + MM arcade.ad 841-842, 1.00 776-777)
//   sets the event's entry_set.entry_generate.generate_type = ONE_MAKE for EVERY arcade mode [V], though the box is
//   shown for Single Race only (visible_onemake, arcade.ad 758) [V]. A Single Race has its number of cars set before
//   that (createSingleRace: entry_generate.entry_num, GameParameterUtilImpl.ad 3997) [V]. A Time Trial or a Drift
//   Trial never sets it (createTimeAttack 4161-4191, createDriftAttack 4219-4259: one entry, the player) [V], so it
//   is 0 [V: the player's log, Array(-1) with one player]. setupRaceOperator then calls generateEntry (3564:
//   generate_type != NONE), generateEntry_ONE_MAKE asks for Array(entry_num - player_num) = Array(-1) (2539-2540),
//   which on a PS3 throws std::length_error: the script run stops and the game goes back to the menu without
//   starting the event [V, see wip_v0102\tt1208 report]. Since v0.1.193 the array guard (gt5_arrayguard.cpp) turns
//   that into an empty list, and generateEntry then resizes the entries to entry_num = 0 (3015): the race loads with
//   no car at all and a script error ends it ("nil object cannot be used as HObject"), black screen, back to Arcade.
//   With ONE_MAKE, entry_num 0 can never work (one player or more: Array of a negative size; no player:
//   player_cp_list[0] is nil, 2542-2543), so
//   everything below only changes events the PS3 itself cannot start [V for the scripts at hand].
//
// What this does: the build-time wrap of the script accessor of GTGame::EntryGenerate's generate_type
// (src/native/ppu_natives.txt, wrap:onemake_type; one function for reading and writing: the result slot r3, the
// script object r4, the argument count r5 (> 0: a write), the arguments r6) notes the field before a write and, when
// the write stored ONE_MAKE while the same object's entry_num is 0 or less, puts the old value back: the event goes
// on exactly as if the box were not ticked (generate_type NONE for a Time Trial: the game's own player-only path,
// GameParameterUtilImpl.ad 3570-3580, and no removeEntriesByEntryGenerate). Every other read and write is left as
// it was; a Single Race (entry_num set first) keeps its One Make Race. Every script line that writes ONE_MAKE writes
// entry_num before it (arcade.ad 842 after the create; GameParameterUtilImpl.ad 3561, 4004 after 3997, 4119 after
// 4113, parseEventXML 2019 after 2017; concept.ad 377 after createSingleRace) [V: 2.11 + Master Mod scripts, and
// arcade.ad / GameParameterUtilImpl.ad of 1.00]. GT5_ONEMAKE_FIX=0 turns this off.
//
// The native object [V, per release: wip_v0102\tt1208\fix\tools\eg_chain.py]: the accessor gets the C++ object the
// way the game does it: obj = *r4; the native pointer comes from obj's vtable slot (2.11 +0x110, 1.00 +0x108), which
// for a script hAny is a function that reads the holder at obj + 0x14 and calls the holder's own slot (2.11 +0x1C,
// 1.00 +0x18); for ADHOC::AnyDataT<GTGame::EntryGenerate*> that is `lwz r3,0xC(r3); blr`. In GTGame::EntryGenerate,
// entry_num is the word at +0 and generate_type the word at +8 (the two accessors: lwz/stw at those offsets).
// GenerateType: NONE 0, SHUFFLE 1, ONE_MAKE 2, ENEMY_LIST 3, SPEC_DB 4 (ORDER 5 on 2.xx) in all three releases.
// The pointer is followed only when every function on the way is the one named here and the holder's type (its
// vtable's typeinfo name) is AnyDataT<GTGame::EntryGenerate*>, so this reads exactly what the game's own accessor
// reads. Only code addresses are used, no data address: North America 2.11 has the same code at the same addresses
// but some of its read-only data elsewhere.
//
// Log: "[one-make] ..." the first time it puts the old value back, then nothing.
//
// ppu_natives.txt lines (lift text pins with wip_v0102\detail\race\tools\rc_pin.py; the code pin with
// ppu_native_patch.py --elf):
//   000CE608 wrap:onemake_type 276b2c3bf9f49e2d00649da14f61f7ce664dd8e8   Europe 1.00 (GT5\generated)
//   000CC108 wrap:onemake_type 73e251dbbee3db0953081612356737be5be1159c   Europe 2.11 (installer-test generated)
//   000CC108 wrap:onemake_type elf:45:b9eda33e031394773b1617695ba6db0663cbb3f3
//            the same function's first 45 words in Europe 2.11's EBOOT.elf, up to just before its one data address
//            (the error text "HObject"), for North America 2.11: the same code, another lift text
//   Europe 2.17: the same function is at 0x000CC100 (registered with "generate_type" like the others); not pinned,
//   no 2.17 lift was at hand (its code pin would be 000CC100 elf:45:cb01b2386f9358a5e12723ba9a548823415066ff).
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <atomic>

#include "gt5_find.h"
#include "ppu_context.h"

extern "C" unsigned char* vm_base;
extern "C" int gt5_splitbots_wanted(void);                        // gt5_splitbots.cpp: the split race's question comes through here
bool gt5_splitbots_answer(uint32_t entry_num, uint32_t* out);

namespace {

// Per release: the generate_type accessor and the addresses of its `lwz r4,8(r3)` (read path) and `stw r3,8(r28)`
// (write path), the entry_num accessor's `lwz r4,0(r3)` and `stw r3,0(r28)`, for knowing the release and the two
// fields; and the chain from the script object to the GTGame::EntryGenerate (see the head comment).
struct Rel {
    const char* name;
    uint32_t acc, acc_load, acc_store, num_load, num_store;
    uint32_t obj_slot, any_get;              // the script object's native-pointer slot; hAny's function there
    uint32_t holder_slot, holder_get;        // the holder's pointer slot; AnyDataT<T*>'s function there
};
const Rel kRel[] = {
    {"1.00", 0x000CE608, 0x000CE638, 0x000CE710, 0x000CE860, 0x000CE938, 0x108, 0x010AFE30, 0x18, 0x00D5ED80},
    {"2.11", 0x000CC108, 0x000CC134, 0x000CC1F0, 0x000CC31C, 0x000CC3D8, 0x110, 0x00F37A54, 0x1C, 0x00C0A1AC},
    {"2.17", 0x000CC100, 0x000CC12C, 0x000CC1E8, 0x000CC314, 0x000CC3D0, 0x110, 0x00F39B84, 0x1C, 0x00C0C2E0},
    // 2.11's a little further back (gt5_find.h).
    {"Japan 2.11", 0x000CC108 - GT5_JP211_BACK, 0x000CC134 - GT5_JP211_BACK, 0x000CC1F0 - GT5_JP211_BACK,
     0x000CC31C - GT5_JP211_BACK, 0x000CC3D8 - GT5_JP211_BACK, 0x110, 0x00F37A54, 0x1C, 0x00C0A1AC},
};

// The holder's type, as its vtable's typeinfo names it (Itanium ABI: typeinfo at vptr - 4, its name at + 4).
const char kHolderType[] = "N5ADHOC8AnyDataTIPN6GTGame13EntryGenerateEEE";

const uint32_t kNone = 0, kOneMake = 2;     // gtengine::GenerateType

int g_on = -1;                       // -1 = not read yet
std::atomic<int> g_rel{-2};          // index into kRel, -1 = none matched, -2 = not looked yet
std::atomic<int> g_said{0};
std::atomic<int> g_said_unknown{0};

// What the read before a write saw (a script call runs on one thread; for a number the accessor runs no script).
thread_local uint32_t t_eg = 0, t_old = 0;

// A guest address worth reading through: aligned, inside the guest's user space (the game's heap is at
// 0x60000000..0x7FFFFFFF in this port; see gt5_arrayguard.cpp).
bool ok(uint32_t ea, uint32_t len)
{
    if (ea & 3u) return false;
    const uint64_t end = (uint64_t)ea + len;
    return ea >= 0x00010000u && end <= 0xF0000000u;
}

uint32_t rd32(uint32_t ea)
{
    uint32_t v;
    memcpy(&v, vm_base + ea, 4);
    return __builtin_bswap32(v);
}

void wr32(uint32_t ea, uint32_t v)
{
    v = __builtin_bswap32(v);
    memcpy(vm_base + ea, &v, 4);
}

uint32_t rd(uint32_t ea) { return ok(ea, 4) ? rd32(ea) : 0; }

bool on()
{
    if (g_on < 0) {
        const char* v = getenv("GT5_ONEMAKE_FIX");
        g_on = (v && v[0] == '0' && v[1] == 0) ? 0 : 1;
    }
    return g_on != 0;
}

// Which release is loaded: the one whose two accessors have their field loads and stores where this table says,
// and whose holder function is `lwz r3,0xC(r3); blr`.
const Rel* rel()
{
    int r = g_rel.load(std::memory_order_relaxed);
    if (r == -2) {
        r = -1;
        for (int i = 0; i < (int)(sizeof kRel / sizeof kRel[0]); i++) {
            const Rel& R = kRel[i];
            if (rd(R.acc) == 0x7C0802A6u && rd(R.acc_load) == 0x80830008u && rd(R.acc_store) == 0x907C0008u &&
                rd(R.num_load) == 0x80830000u && rd(R.num_store) == 0x907C0000u &&
                rd(R.holder_get) == 0x8063000Cu && rd(R.holder_get + 4) == 0x4E800020u) {
                r = i;
                break;
            }
        }
        g_rel.store(r, std::memory_order_relaxed);
    }
    return r >= 0 ? &kRel[r] : nullptr;
}

// Whether a vtable is AnyDataT<GTGame::EntryGenerate*>'s: its typeinfo's name (the one found is kept).
std::atomic<uint32_t> g_holder_vt{0};
bool holder_type_ok(uint32_t vptr)
{
    if (!vptr) return false;
    if (vptr == g_holder_vt.load(std::memory_order_relaxed)) return true;
    const uint32_t name = rd(rd(vptr - 4) + 4);
    if (!name || name < 0x00010000u || (uint64_t)name + sizeof kHolderType > 0xF0000000u) return false;
    if (memcmp(vm_base + name, kHolderType, sizeof kHolderType) != 0) return false;   // with its terminating 0
    g_holder_vt.store(vptr, std::memory_order_relaxed);
    return true;
}

// The GTGame::EntryGenerate behind the accessor's script object (r4 points at the object's slot), followed the way
// the game's own code follows it; 0 when anything on the way is not what the game's accessor would meet for an
// EntryGenerate.
uint32_t entry_generate(uint32_t handle, const Rel& R)
{
    const uint32_t obj = rd(handle);
    if (!ok(obj, 0x18)) return 0;
    const uint32_t vptr = rd(obj);
    if (!vptr || rd(rd(vptr + R.obj_slot)) != R.any_get) return 0;      // not hAny's native-pointer function
    const uint32_t holder = rd(obj + 0x14);
    if (!ok(holder, 0x10)) return 0;
    const uint32_t hv = rd32(holder);
    if (!holder_type_ok(hv)) return 0;                                  // not an AnyDataT<EntryGenerate*>
    if (rd(rd(hv + R.holder_slot)) != R.holder_get) return 0;
    const uint32_t eg = rd32(holder + 0xC);
    return ok(eg, 12) ? eg : 0;
}

}  // namespace

// Before the accessor runs: for a write, note the field as it is.
extern "C" int gt5_pre_onemake_type(ppu_context* ctx)
{
    t_eg = 0;
    if ((!on() && !gt5_splitbots_wanted()) || (int32_t)(uint32_t)ctx->gpr[5] <= 0) return 0;     // a read: nothing to do
    const Rel* R = rel();
    if (!R) {
        if (!g_said_unknown.exchange(1, std::memory_order_relaxed))
            fprintf(stderr, "[one-make] game release not recognised: One Make Race left as the game has it\n");
        return 0;
    }
    const uint32_t eg = entry_generate((uint32_t)ctx->gpr[4], *R);
    if (!eg) return 0;
    t_eg = eg;
    t_old = rd32(eg + 8);
    return 0;                                                       // the game's accessor always runs
}

// After it ran: a ONE_MAKE written into an entry list with no number of cars goes back to what it was.
extern "C" void gt5_hook_onemake_type(ppu_context*, uint64_t, uint64_t r4, uint64_t r5, uint64_t)
{
    const uint32_t eg = t_eg;
    t_eg = 0;
    if (!eg || (int32_t)(uint32_t)r5 <= 0) return;
    const Rel* R = rel();
    if (!R || entry_generate((uint32_t)r4, *R) != eg) return;       // not the object the write before saw
    uint32_t answer;
    if (rd32(eg + 8) == kNone && gt5_splitbots_answer(rd32(eg), &answer)) { wr32(eg, answer); return; }
    if (!on() || rd32(eg + 8) != kOneMake) return;                  // the write was not ONE_MAKE
    const int32_t entry_num = (int32_t)rd32(eg);
    if (entry_num > 0) return;                                      // a field to fill: One Make Race works
    const uint32_t back = t_old == kOneMake ? kNone : t_old;
    wr32(eg + 8, back);
    if (!g_said.exchange(1, std::memory_order_relaxed))
        fprintf(stderr, "[one-make] One Make Race is ticked, but this event has no other cars to choose (a Time Trial "
                        "or Drift Trial): left off for this event, as if unticked (GT5_ONEMAKE_FIX=0 turns this off). "
                        "Entry list 0x%08X, number of cars %d, game %s\n", eg, entry_num, R->name);
}

