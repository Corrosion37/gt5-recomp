// A car for the lobby when the save has no current car (LAN play and online parties; two players' crashes,
// 3 and 16 Dec 2026, on Europe and North America 2.11 + Master Mod).
//
// What the game does [V = read in the code]:
//   The lobby's script makes an empty car (sRidingCar = MCarParameter()) and, when the room is loaded, copies the
//   player's current GT Mode car into it: sRidingCar.deepCopy(garage.getRidingCar()) (race_online_room.ad 44 and
//   106) [V]. With no current car in the garage (riding_id < 0: a new save, or the car was sold) getRidingCar()
//   answers nil [V: main_loop.ad 840-855], and deepCopy(nil) is the script error "nil object cannot be used as
//   MCarParameter." [V: the players' traces]. The room cannot load: the game ends.
//   A lobby needs no car of one's own: the player can take any rental car there [V: 464-474], and right after the
//   room is entered the script calls changeCurrentCar, which gives a rental car its parts (ownArcadePartsAll)
//   and the tyres for the track [V: 1837-1840, 1667-1676].
//
// What this does: the build-time wrap of MCarParameter's script method deepCopy (src/native/ppu_natives.txt,
// wrap:car_copy; result slot r3, object r4, argument count r5, arguments r6). Only when LAN play is on, the argument
// is nil and the object is still an empty car (no car code), it puts a rental car in: the native set-car-by-label
// the script's own setCarCode uses, the same steps as MCarParameter(<car code>) [V]. An empty car's "rentacar" bit
// is set from the start (its clear writes 0xFFFFFFFF there), and setting the code leaves it [V]. Every other call
// goes to the game's own function. If no car can be set, the game's function runs as before.
// GT5_LOBBY_CAR=0 turns this off.
//
// The native object: the game's own steps in deepCopy, called through the registry: to-object (r3 = slot, r4 =
// script object) -> a counted handle in the slot, handle -> native pointer, and the handle's release.
// The native car's word 0 is its data block: the 64-bit car code at +0x88 (-1 = none), the rental bit at +0x28.
//
// Log: "[lobby-car] ..." when it acts.
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <atomic>

#include "gt5_find.h"
#include "ppu_context.h"

extern "C" unsigned char* vm_base;
extern "C" void ps3_indirect_call_to(ppu_context* ctx, uint32_t target);

namespace {

struct Rel {
    const char* name;
    uint32_t copy;                      // the script method deepCopy (the wrapped function)
    uint32_t to_obj, native, release;   // its own calls at words 9, 21 and 24
    uint32_t set_label;                 // native set-car-by-label (r3 = native car, r4 = label); 1 = set
};
const Rel kRel[] = {
    {"2.11", 0x00143D70, 0x0013BFF8, 0x000510B8, 0x009BE4EC, 0x002B51B8},
    {"2.17", 0x0014457C, 0x0013BFF0, 0x000510B0, 0x009C0630, 0x002B5038},
    // 2.11's a little further back (gt5_find.h); where `native` is isn't known: it is the one deepCopy calls.
    {"Japan 2.11", 0x00143D70 - GT5_JP211_BACK, 0x0013BFF8 - GT5_JP211_BACK, 0x000510B8 - GT5_JP211_BACK, 0x009BE4EC, 0x002B51B8 - GT5_JP211_BACK},
    {"Japan 2.11", 0x00143D70 - GT5_JP211_BACK, 0x0013BFF8 - GT5_JP211_BACK, 0x000510B8, 0x009BE4EC, 0x002B51B8 - GT5_JP211_BACK},
};

// Cars every copy of the game has, the first that can be set is used (labels as in mods\car_labels.txt).
const char* const kCars[] = {"gtr_07", "golf_gti_05", "elise_111r_04", "az1_92"};

bool ok(uint32_t ea, uint32_t len)
{
    return !(ea & 3u) && ea >= 0x00010000u && (uint64_t)ea + len <= 0xF0000000u;
}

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

bool bl_to(uint32_t at, uint32_t target)
{
    const uint32_t w = rd(at);
    if ((w & 0xFC000003u) != 0x48000001u) return false;
    const int32_t d = (int32_t)(w << 6) >> 6;
    return at + (uint32_t)(d & ~3) == target;
}

const Rel* rel()
{
    static std::atomic<int> found{-2};
    int r = found.load(std::memory_order_relaxed);
    if (r == -2) {
        r = -1;
        for (int i = 0; i < (int)(sizeof kRel / sizeof kRel[0]); i++) {
            const Rel& R = kRel[i];
            // the calls in deepCopy itself, and the first words of set-car-by-label (its frame, the kept r3, r4 -> r3)
            if (bl_to(R.copy + 4 * 9, R.to_obj) && bl_to(R.copy + 4 * 21, R.native) && bl_to(R.copy + 4 * 24, R.release) &&
                rd(R.set_label) == 0xF821FF71u && rd(R.set_label + 12) == 0x7C7D1B78u && rd(R.set_label + 16) == 0x7C832378u) {
                r = i;
                break;
            }
        }
        found.store(r, std::memory_order_relaxed);
    }
    return r >= 0 ? &kRel[r] : nullptr;
}

bool on()
{
    static int v = -1;
    if (v < 0) {
        const char* off = getenv("GT5_LOBBY_CAR");
        const char* lan = getenv("GT5_LAN");
        v = !(off && off[0] == '0' && off[1] == 0) && lan && atoi(lan) != 0;
    }
    return v != 0;
}

uint64_t gcall(ppu_context* ctx, uint32_t target, uint64_t a3, uint64_t a4)
{
    ctx->gpr[3] = a3;
    ctx->gpr[4] = a4;
    ps3_indirect_call_to(ctx, target);
    return ctx->gpr[3];
}

bool empty_car(uint32_t car)            // no car code yet
{
    const uint32_t d = rd(car);
    return ok(d, 0x90) && rd(d + 0x88) == 0xFFFFFFFFu && rd(d + 0x8C) == 0xFFFFFFFFu;
}

}  // namespace

// Answers 1 when the empty car got a rental car (the game's deepCopy, which would throw, is left out: it hands back
// no value of its own), 0 for every other call.
extern "C" int gt5_pre_car_copy(ppu_context* ctx)
{
    if ((int32_t)(uint32_t)ctx->gpr[5] < 1 || !on()) return 0;
    const uint32_t arg = (uint32_t)ctx->gpr[6];
    if (!ok(arg, 4) || rd(arg) != 0) return 0;                       // a car to copy: the game's own business
    const Rel* R = rel();
    if (!R) return 0;

    const uint64_t s1 = ctx->gpr[1], s3 = ctx->gpr[3], s4 = ctx->gpr[4], s5 = ctx->gpr[5], s6 = ctx->gpr[6], lr = ctx->lr;
    // A frame of our own under the caller's, as any function makes: the back chain, the handle's slot, the label.
    const uint32_t sp = (uint32_t)s1 - 0x100u;
    const uint32_t slot = sp + 0x70, label = sp + 0x80;
    if (!ok(sp, 0x100)) return 0;
    wr(sp, (uint32_t)(s1 >> 32));
    wr(sp + 4, (uint32_t)s1);
    wr(slot, 0);
    ctx->gpr[1] = sp;

    const char* set = nullptr;
    gcall(ctx, R->to_obj, slot, (uint32_t)s4);
    const uint32_t handle = rd(slot);
    if (handle) {
        const uint32_t car = (uint32_t)gcall(ctx, R->native, handle, 0);
        if (ok(car, 4) && empty_car(car)) {
            for (const char* c : kCars) {
                memset(vm_base + label, 0, 0x40);
                memcpy(vm_base + label, c, strlen(c));
                if ((gcall(ctx, R->set_label, car, label) & 0xFF) != 0 && !empty_car(car)) { set = c; break; }
            }
            const uint32_t d = rd(car);
            if (set)
                fprintf(stderr, "[lobby-car] the save has no current car in GT Mode: the lobby starts with a rental "
                                "car (%s%s); any other can be picked in the lobby\n",
                        set, (rd(d + 0x28) >> 31) ? "" : ", not marked as a rental");
            else
                fprintf(stderr, "[lobby-car] the save has no current car in GT Mode and no rental car could be set\n");
        }
        gcall(ctx, R->release, slot, 0);
    }

    ctx->gpr[1] = s1; ctx->gpr[3] = s3; ctx->gpr[4] = s4; ctx->gpr[5] = s5; ctx->gpr[6] = s6;
    ctx->lr = lr;
    return set ? 1 : 0;
}

extern "C" void gt5_hook_car_copy(ppu_context*, uint64_t, uint64_t, uint64_t, uint64_t) {}
