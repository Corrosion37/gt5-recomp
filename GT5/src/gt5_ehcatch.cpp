// The guest's own script-exception catches, delivered (wants1207 ttcrash, fixes1207 ttcrash2).
//
// What happens [V = read in the code, I = inferred]:
//   The script VM (PDISTD) reports a fatal script error by throwing a C++ exception: the VM error
//   helper (2.11 0x009C3048, called e.g. by "nil object cannot be used as %s." 0x009C2D6C) builds the
//   message and calls __cxa_throw (2.11 0x00BE9C90) with an HException (typeinfo "10HException", which
//   derives from "7HObject"). __cxa_throw builds the exception header and calls the raise function
//   (2.11 0x00BE414C); on a PS3 the raise finds hThread::execute's catch clauses around its interpreter
//   call (2.11 0x009DAC90, .gcc_except_table: catch HObject [selector 4], PDISTD::Exception* [3],
//   std::exception [2], ... [1]; landing pad 0x009DAC9C) and the catch takes the exception out of the
//   header (0x00BE8A64), injects it into the VM (0x009D50DC), ends the catch (0x00BE8964), finalizes
//   the run (0x009D9020) and hands a result code to the caller. In the recompiled build no guest catch
//   can be landed (no unwinder; the same wall as gt5_longjmp.cpp and the Array(-1) guard in
//   gt5_arrayguard.cpp): the raise returns "no handler", __cxa_throw calls terminate
//   (2.11 0x00BE9D08 -> 0x00BBF3BC -> 0x00BBF438 -> abort 0x00BCB9B0) and the game exits with
//   "[exit-chain] code=0x1". The players' traces of 7 Dec 2026 (JohnnyGusta, Arcade Time Trial with the
//   One Make Race box checked, after the array guard) walk exactly this: script thread -> nested script
//   run -> attribute eval (m_attribute_eval.cpp) -> "nil object cannot be used as HObject" -> VM error
//   helper -> raise -> terminate -> abort. [V: the 2.11 disassembly and the three play.err.txt GSTACK
//   walks; the r5=0x0171E6D8 in the dump is the raise caller's third argument, which the 2.11 throw
//   site 0x009C3404 loads from opd 0x0171E6D8.]
//
// What this does -- the narrow guest catch of wants1207\ttcrash\REPORT.md design A:
//   wrap:ehcatch_arm on hThread::execute (the script VM thread's execute, 2.11 0x009DA95C). Its pre hook
//   ARMS the run: it takes a host setjmp in its own frame, records the entry state (every guest register,
//   the entry sp and the hThread object, the runtime's indirect-call counters), and then runs the
//   function itself through the runtime registry (ps3_indirect_call_to) so the whole guest call chain
//   lives inside the armed frame. The re-entered pre hook recognises itself (the top entry is in its body
//   and the sp is the entry sp) and lets the wrapper run the body. When the function returns normally the
//   entry is popped and the hook answers 1 (the wrapper's own call of the body is skipped -- the body
//   already ran). If the registry cannot find the function nothing ran: the entry is popped and the hook
//   answers 0, so the wrapper runs the body unarmed (today's behaviour).
//   wrap:ehcatch_throw on the raise function (__cxa_throw's 0x00BE414C; wrapped there and not at
//   __cxa_throw itself because the header the delivery reads is built by __cxa_throw just before the
//   call, and because a delivery's longjmp discards the __cxa_throw frame, so its terminate fall-through
//   never runs). Its pre hook, on a thread with armed runs, walks them innermost first and for the first
//   one suspended at the caught interpreter call (the saved-lr word below the run's frame == 0x009DAC94)
//   computes the catch selector from the thrown type's name chain (HException -> HObject -> selector 4,
//   the only one this version delivers; the others are logged and left to the game's own path) and
//   performs what the landing pad does, by calling the game's own functions through the registry:
//   get-exc(header) (0x00BE8A64), the VM injection inject(obj, exc, 0) (0x009D50DC), end_catch
//   (0x00BE8964) and the finalize (0x009D9020), then mirrors the landing pad's tail (the output word,
//   the two releases and the waiter-slot exchange, read from the suspended run's register save area) and
//   restores the armed entry's guest state with the injection's result code in r3. A host longjmp then
//   returns into the armed pre hook, which answers 1: hThread::execute "returns" to the script pump with
//   that result exactly as the game's own catch would, and the script VM carries on (the injected
//   exception is on the hThread's list for the VM to handle at its next step, as on a PS3). If the
//   injection is not taken the scan continues to the next outer run -- what the landing pad's rethrow
//   would do. If nothing takes it the hook answers 0 and the game ends as before (what a real PS3 does
//   with no matching catch).
//
//   Only selector 4 (the HObject family -- every script VM fatal error, and the Time Trial one) is
//   delivered in this version; selectors 2/3/1 (std::exception, PDISTD::Exception*, ...) print the game's
//   own "exception caught" message inside the landing pad and inject a different value, which is left to
//   a later iteration. They are logged, not delivered. __cxa_rethrow (the VM error helper's other path)
//   is not wrapped in this version either.
//
//   Guest longjmps (gt5_longjmp.cpp) that jump out of an armed run without popping it are covered by the
//   suspended-call check: a stale entry's saved-lr word will not be the caught interpreter call's.
//   The runtime's indirect-call counters (#59) are kept with the entry and put back before the longjmp.
//
// Log [one line when the first run is armed, then the first deliveries, capped]:
//   [ehcatch] on: ...
//   [ehcatch] delivered: ...
//   [ehcatch] no armed script VM run takes ... / hThread ... did not take the exception ... / ...
//
// ppu_natives.txt lines (SHA-1 = GT5\src\native\gen_ppu_leaf.py's fn_sha1 on the lifts at hand; the
// arrayguard's two pins reproduce with the same method):
//   00B139C0 wrap:ehcatch_arm   9d86a94b883bcdd45a6af9473dbb22cd2b8a7357   Europe 1.00 (GT5\generated)
//   00D1A534 wrap:ehcatch_throw 9e0027b88a5d466b5581653d72fa9aad47b56aa4   Europe 1.00 (raise)
//   009DA95C wrap:ehcatch_arm   d478d818358a253a224b5646bae0f836575f8bee   Europe/US 2.11 (installer-test lift)
//   00BE414C wrap:ehcatch_throw 9ce817b2046100d2740a7c58d57015c772d2f180   Europe/US 2.11 (raise)
//   Europe 2.17: the same functions at 0x009DCAA0 (arm) and 0x00BE628C (raise), shapes matched on the
//   eu217 ELF (.gcc_except_table call site 009DCDD4 -> landing pad 009DCDE0, the same catch list and the
//   same save-trampoline offsets); not pinned -- no 2.17 lift at hand (same as the arrayguard's 2.17 note).
//
// [ehtop] The game's top catch (v0.1.205, JohnnyGusta's v0.1.204 report of 7 Dec 2026). With the delivery
//   working, the Time Trial run went one step further: the inner run's HException was delivered and the script
//   thread went on, then the OUTER script run (the arcade setup script) ended with the error state 3, could not
//   hand the exception on (its own inject at 2.11 0x009DB0BC answered "not taken") and threw it as a plain
//   HObject from hThread::execute itself (0x009DB10C, after the run, not inside the caught interpreter call; the
//   log's "saved lr 0x009DB110"). On a PS3 that HObject goes through cleanup-only frames (execute 0x009DB14C,
//   the pump 0x009DB400, 0x009F19DC, 0x005FCE30, 0x005714A4, read with ehscan.py) to the game's top-level task
//   loop, whose every step runs inside try { step(this) } catch (HObject / PDISTD::Exception* / std::exception
//   / ...) -- 2.11 0x00585F2C calling 0x005854B0 at 0x00585F5C, landing pad 0x00585F64. All four catches do the
//   same: take the exception (get_exc), set the byte this->[0x14] + 0x285 (the root task's "a step threw" flag,
//   which the task runner 0x0050FEAC reads to end its loop) and call 0x0050FE78 (sets byte +0xBC on the first
//   task tree and its children), end the catch, and the loop goes on with its next step. [V: the 2.11, 2.17 and
//   1.00 disassemblies and .gcc_except_tables, wip_v0102\fixes1207\ttcrash3.]
//   wrap:ehcatch_top on the step function arms that step the same way as a script run (self-drive inside the
//   pre hook's frame), only when it is called from the loop's caught call (lr == the call's return address;
//   the step function has one other caller with no catch). A thrown HObject that no armed script run takes and
//   that went through at least one armed script run on its way out (so it is a script error, the case seen) is
//   delivered there: the catch's own calls through the registry, then the step "returns" to the loop. The
//   cleanup pads the unwinder would have run on the way are skipped (reference counts only), except
//   hThread::execute's own when the throw is its own (the case seen): that pad writes the run's output word back
//   and swaps the hThread's waiter slot (+0x1C), and is run here with the thrower's live r24-r27 (2.11's
//   __cxa_throw keeps them until it calls the raise, which it does directly: 0x00BE9CF4).
//   Per release: 2.11 step 0x005854B0, return 0x00585F60, flag +0x285, call 0x0050FE78; 2.17 0x00587084,
//   0x00587B34, +0x285, 0x00511A4C; 1.00 0x00631E14, 0x00632874, +0x27D, 0x005BADCC (1.00 has no self-throw
//   cleanup here: its execute is another compiler's).
//
// GT5_EH_CATCH=0 turns this off (the game then ends as before on any script fatal error).
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <setjmp.h>
#include <atomic>

#include "gt5_find.h"
#include "ppu_context.h"

extern "C" unsigned char* vm_base;
/* The runtime's registry dispatch (runtime/ppu/ppu_loader.cpp): an explicit guest target, CTR untouched;
 * the dispatch handles the thread's indirect-call count and drains the trampolines itself. */
extern "C" void ps3_indirect_call_to(ppu_context* ctx, uint32_t target);
/* The runtime's indirect-call count and vcall stack of this thread (#59): a host longjmp skips the
 * returns that would decrement them, so an armed run keeps them and puts them back. */
extern "C" int* ps3_ppu_dispatch_depth_slot(void);
extern "C" int* ps3_ppu_vcall_sp_slot(void);

namespace {

// Per release, all read in the ELF and the .gcc_except_table (wants1207\ttcrash\ehscan.py and the
// disassemblies in fixes1207\ttcrash2\dis):
//   arm_fn     hThread::execute, the script VM thread's execute (the wrapped function)
//   w_prologue the word at arm_fn+4: mflr; bl <register-save trampoline> -- the release check
//   raise_fn   the raise __cxa_throw calls after building the header (the wrapped function)
//   frame      hThread::execute's frame size (its prologue's stdu)
//   susp_ip    the return address of the caught interpreter call: the saved-lr word below a suspended run
//   w_interp   the word at susp_ip-4: bl <interpreter> -- the second release check
//   lp_off     the landing pad's "cmpdi cr7,r4,4" (kLandingWord) is at susp_ip+lp_off: +8 in 2.11/2.17
//              (stw, b, then the pad), +0x14 in 1.00 (its normal path is three instructions long)
//   get_exc/inject/end_catch/finalize/rel_a/rel_b  the landing pad's own functions:
//     get_exc(header) -> the exception object (it also puts the header in the thread's current-exception
//     slot, as on a PS3); inject(obj, exc, 0) -> the VM injection (result byte 3 == 0 = taken);
//     end_catch() reads that slot; finalize(obj) sets the run's state; rel_a/rel_b the two release
//     functions of the landing pad's tail.
//   result_off [obj+result_off] = the result code the landing pad's tail hands back (r31 <- that word)
//   tail       0 = 2.11/2.17 tail ([r24]=r25; rel_a(r27); exchange [r26+0x1C]<-r27; rel_b(old)),
//              1 = 1.00 tail ([r25]=r29; rel_a(r31); exchange [r24]<-r31; rel_b(old))
//   own_ret    [ehtop] the return address of execute's own throw of the run's exception (after the run:
//              "throw HObject(state 3 exception)"), 0 = not mapped; own_pad its cleanup landing pad
struct Rel {
    const char* name;
    uint32_t arm_fn, w_prologue, raise_fn, susp_ip, w_interp, frame, lp_off;
    uint32_t get_exc, inject, end_catch, finalize, rel_a, rel_b, result_off;
    int tail;
    uint32_t own_ret, own_pad;
};
const Rel kRel[] = {
    // Europe 1.00 (BCES00569, GT5\generated): another compiler; the VM object's fields sit 4 higher
    // (result +0x4C, state +0x50), the frame is 0x130, the tail uses r25/r29/r31 and the normal path
    // after the interpreter call is three instructions long.
    {"1.00", 0x00B139C0, 0x48226339u, 0x00D1A534, 0x00B13D44, 0x4BFFF659u, 0x130, 0x14,
     0x00D1EED4, 0x00B0E84C, 0x00D1EDD4, 0x00B12DBC, 0x00AFEF0C, 0x00AFEF3C, 0x4C, 1, 0, 0},
    // Europe 2.11 (also US 2.11: the same code at the same addresses; installer-test lift).
    {"2.11", 0x009DA95C, 0x4822063Du, 0x00BE414C, 0x009DAC94, 0x4BFFF7CDu, 0x100, 0x8,
     0x00BE8A64, 0x009D50DC, 0x00BE8964, 0x009D9020, 0x009BE3E8, 0x009BE304, 0x48, 0, 0x009DB110, 0x009DB14C},
    // Europe 2.17 (shapes matched on the eu217 ELF; no 2.17 lift at hand to pin -- the wrap lines are
    // for the report, not for ppu_natives.txt yet).
    {"2.17", 0x009DCAA0, 0x48220639u, 0x00BE628C, 0x009DCDD8, 0x4BFFF7CDu, 0x100, 0x8,
     0x00BEABA4, 0x009D7220, 0x00BEAAA4, 0x009DB164, 0x009C052C, 0x009C0448, 0x48, 0, 0x009DD254, 0x009DD290},
};

// [ehtop] The game's top-level task loop's catch, per release in kRel's order, then Japan 2.11's (see top()):
//   step_fn  the step the loop calls inside its try (the wrapped function)
//   ret_ip   the return address of that call (the arm only arms a call made from there)
//   stb_ip   the catch body's "stb r0, flag(r9)" (selector 4's copy), followed by "bl stop_fn"
struct TopRel {
    uint32_t step_fn, ret_ip, stb_ip, flag_off, stop_fn;
};
const TopRel kTop[] = {
    {0x00631E14, 0x00632874, 0x006328AC, 0x27D, 0x005BADCC},   // 1.00
    {0x005854B0, 0x00585F60, 0x00585F94, 0x285, 0x0050FE78},   // 2.11
    {0x00587084, 0x00587B34, 0x00587B68, 0x285, 0x00511A4C},   // 2.17
    {0x005854B0 - GT5_JP211_BACK, 0x00585F60 - GT5_JP211_BACK, 0x00585F94 - GT5_JP211_BACK, 0x285, 0x0050FE78 - GT5_JP211_BACK},   // Japan 2.11
};
// Japan 2.11 has 2.11's script VM where kRel's 2.11 has it, but this loop a little further back (gt5_find.h).
const TopRel& top(int ri) { return kTop[gt5_find_release() == GT5_REL_JP211 ? 3 : ri]; }

// "cmpdi cr7, r4, 4": the landing pad's selector dispatch, at susp_ip+lp_off in all three releases.
const uint32_t kLandingWord = 0x2FA40004u;

int g_on = -1;                       // -1 = not read yet
std::atomic<int> g_rel{-2};          // index into kRel, -1 = none matched, -2 = not looked yet

bool on()
{
    if (g_on < 0) {
        const char* v = getenv("GT5_EH_CATCH");
        g_on = (v && v[0] == '0' && v[1] == 0) ? 0 : 1;
    }
    return g_on != 0;
}

// A guest address worth reading through, the same bound as gt5_arrayguard.cpp: the game's heap is
// 0x60000000-0x7FFFFFFF, the guest stacks 0xD0000000+; 0x00010000..0xF0000000 covers both.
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

uint32_t rd32_ok(uint32_t ea) { return ok(ea, 4) ? rd32(ea) : 0; }

void wr32_ok(uint32_t ea, uint32_t v)
{
    if (!ok(ea, 4)) return;
    const uint32_t b = __builtin_bswap32(v);
    memcpy(vm_base + ea, &b, 4);
}

// A guest C string (printable ASCII only), at most cap-1 chars; empty on anything else.
void cstr(uint32_t ea, char* out, uint32_t cap)
{
    uint32_t k = 0;
    out[0] = 0;
    if (!ea || ea < 0x00010000u || (uint64_t)ea + cap > 0xF0000000u) return;
    for (uint32_t i = 0; i + 1 < cap; i++) {
        const unsigned char c = vm_base[ea + i];
        if (!c) break;
        if (c < 32 || c > 126) return;
        out[k++] = (char)c;
    }
    out[k] = 0;
}

// Which release is loaded: the one whose hThread::execute prologue, caught interpreter call and landing
// pad dispatch all carry their words (the same idea as gt5_arrayguard.cpp's rel()).
int rel()
{
    int r = g_rel.load(std::memory_order_relaxed);
    if (r != -2) return r;
    r = -1;
    for (int i = 0; i < (int)(sizeof kRel / sizeof kRel[0]); i++) {
        const Rel& R = kRel[i];
        if (ok(R.arm_fn + 4, 4) && rd32(R.arm_fn + 4) == R.w_prologue
                && ok(R.susp_ip - 4, 4) && rd32(R.susp_ip - 4) == R.w_interp
                && ok(R.susp_ip + R.lp_off, 4) && rd32(R.susp_ip + R.lp_off) == kLandingWord) { r = i; break; }
    }
    g_rel.store(r, std::memory_order_relaxed);
    return r;
}

// The target of a "bl" at ea, 0 if the word there is not one.
uint32_t bl_target(uint32_t ea)
{
    if (!ok(ea, 4)) return 0;
    const uint32_t w = rd32(ea);
    if ((w & 0xFC000003u) != 0x48000001u) return 0;
    int32_t d = (int32_t)(w & 0x03FFFFFCu);
    if (d & 0x02000000) d -= 0x04000000;
    return ea + (uint32_t)d;
}

// [ehtop] The top catch's words in this release: the loop's call of the step, its landing pad's selector
// dispatch, and the catch body's flag store and call. -1 not looked yet, 0 no, 1 yes.
std::atomic<int> g_top{-1};

bool top_ok(int ri)
{
    int v = g_top.load(std::memory_order_relaxed);
    if (v < 0) {
        const TopRel& T = top(ri);
        v = bl_target(T.ret_ip - 4) == T.step_fn && ok(T.ret_ip + 4, 4) && rd32(T.ret_ip + 4) == kLandingWord
            && ok(T.stb_ip, 4) && rd32(T.stb_ip) == (0x98090000u | T.flag_off) && bl_target(T.stb_ip + 4) == T.stop_fn;
        g_top.store(v, std::memory_order_relaxed);
        if (!v)
            fprintf(stderr, "[ehcatch] the game's top-level catch was not recognised in this release (%s); only script "
                            "runs are caught\n", kRel[ri].name);
    }
    return v != 0;
}

// [ehtop] execute's own throw site and its cleanup pad in this release: "bl __cxa_throw" before own_ret, and the
// pad's "cmpwi cr7,r27,0; stw r25,0(r24)".
bool own_ok(const Rel& R)
{
    return R.own_ret && bl_target(R.own_ret - 4) != 0 && ok(R.own_pad + 8, 4) && rd32(R.own_pad + 4) == 0x2F9B0000u
        && rd32(R.own_pad + 8) == 0x93380000u;
}

// One armed script VM run of this thread. The host frame that holds it: the pre hook of the wrapped
// hThread::execute, which runs the body itself (through the registry) inside that frame, so a delivery
// longjmp has a live frame to land in.
enum { kArmRun = 0, kArmTop = 1 };   // a script VM run (hThread::execute) / [ehtop] the top loop's step

struct EhArm {
    jmp_buf  host;
    int      kind;                  // kArmRun / kArmTop
    uint32_t fn;                    // the armed function
    uint32_t entry_sp;              // ctx->gpr[1] at the entry (the caller's sp)
    uint32_t obj;                   // ctx->gpr[3] at the entry: the hThread object (= the landing pad's r29), or
                                    // the top loop's object (its r31, which its catch reads)
    uint64_t gpr[32];
    // The non-volatile float and vector registers (f14-f31, v20-v31) at the entry. A normal return hands
    // them back as the caller had them (each frame restores what it saved, and on a PS3 the unwinder does the
    // same for the frames a catch abandons); a delivery's longjmp skips those frames, so it puts them back
    // from here. (Added 7 Dec 2026 in the v0.1.202 review: only the integer registers were put back.)
    double   fpr_nv[18];
    alignas(16) unsigned char vr_nv[12 * 16];
    uint64_t lr;
    uint32_t cr, xer;
    uint64_t reserve_addr, reserve_value;
    int      reserve_valid;
    int      dispatch_depth, vcall_sp;   // the runtime's counters when armed (#59)
    int      in_body;               // set while the body runs inside this frame (the re-entry marker)
};
static_assert(sizeof(ppu_context::vr[0]) == 16 && sizeof(ppu_context::fpr[0]) == 8, "the saved register sizes");

const int kMaxArm = 64;
PPU_THREAD_LOCAL EhArm   g_arm[kMaxArm];
PPU_THREAD_LOCAL int     g_arm_n;
PPU_THREAD_LOCAL int     g_reentry_seen;
PPU_THREAD_LOCAL int     g_delivering;

// Call one of the game's own functions through the registry with r3-r5 set; its result in r3. The guest
// keeps its callee-saved registers and sp across the call by its own save trampolines.
uint64_t gcall(ppu_context* ctx, uint32_t target, uint64_t a3, uint64_t a4, uint64_t a5)
{
    ctx->gpr[3] = a3;
    ctx->gpr[4] = a4;
    ctx->gpr[5] = a5;
    ps3_indirect_call_to(ctx, target);
    return ctx->gpr[3];
}

// The landing pad's tail after the finalize, the guest's own words below: the output store, the two
// releases and the waiter-slot exchange. The suspended run's registers are read from the interpreter's
// entry save area below the run's frame (the save-trampoline family: r24 at spF-0x40 ... r31 at spF-0x8;
// 2.11/2.17's 0x00BFAFA8 / 0x00BFD0E8 and 1.00's 0x00D39D00 variants all use these offsets). The
// exchange is a plain read+write: on x86-64 a 32-bit store is single-copy atomic, the only thing the
// guest's lwarx/stwcx pair guarantees here.
// The saves are 64-bit (std): the big-endian low word, the one that holds a guest address, is at +4.
// (v0.1.202 read +0, the high word, which is always 0: v0.1.204.)
uint32_t saved_lo(uint32_t ea) { return rd32_ok(ea + 4); }

// The 2.11/2.17 tail with the run's r24-r27 given: [r24] = r25; rel_a(r27); exchange [r26+0x1C] <- r27; rel_b(old).
// Also execute's own cleanup pad ([ehtop], 2.11 0x009DB14C), which does the same before it resumes the unwind.
void tail0_regs(ppu_context* ctx, const Rel& R, uint32_t r24, uint32_t r25, uint32_t r26, uint32_t r27)
{
    if (r24) wr32_ok(r24, r25);
    if (r27) gcall(ctx, R.rel_a, r27, 0, 0);
    const uint32_t slot = r26 ? r26 + 0x1C : 0;
    uint32_t old = 0;
    if (slot) { old = rd32_ok(slot); wr32_ok(slot, r27); }
    if (old) gcall(ctx, R.rel_b, old, 0, 0);
}

void tail_emulate(ppu_context* ctx, uint32_t spF, const Rel& R)
{
    const uint32_t r24 = saved_lo(spF - 0x40);
    const uint32_t r25 = saved_lo(spF - 0x38);
    if (R.tail == 0) {   // 2.11/2.17
        tail0_regs(ctx, R, r24, r25, saved_lo(spF - 0x30), saved_lo(spF - 0x28));
    } else {             // 1.00
        const uint32_t r29 = saved_lo(spF - 0x18);
        const uint32_t r31 = saved_lo(spF - 0x8);
        if (r25) wr32_ok(r25, r29);
        if (r31) gcall(ctx, R.rel_a, r31, 0, 0);
        uint32_t old = 0;
        if (r24) { old = rd32_ok(r24); wr32_ok(r24, r31); }
        if (old) gcall(ctx, R.rel_b, old, 0, 0);
    }
}

// The capped log lines.
std::atomic<int> g_said_on{0}, g_n_delivery{0}, g_n_refused{0}, g_n_notat{0}, g_n_giveup{0},
                 g_n_selfdrive{0}, g_n_overflow{0}, g_n_indeliver{0}, g_n_noarm{0}, g_n_popmismatch{0},
                 g_said_rel{0}, g_n_stale{0}, g_n_top{0};

void note_on()
{
    if (!g_said_on.exchange(1))
        fprintf(stderr, "[ehcatch] on: script VM runs and the game's top-level step are armed; a script exception "
                        "(HException / HObject) is handed to the game's own catches instead of ending the game "
                        "(GT5_EH_CATCH=0 turns this off)\n");
}

void note_rel_missing()
{
    if (!g_said_rel.exchange(1))
        fprintf(stderr, "[ehcatch] the release was not recognised (the hThread::execute / caught-call / "
                        "landing-pad words are not any of the known ones); script exception catching is off\n");
}

// Arms one call of fn (kind kArmRun: hThread::execute; kArmTop: the top loop's step) in the caller's host frame:
// takes a host setjmp here, records the entry state, and runs the function itself through the runtime registry
// (ps3_indirect_call_to) so the whole guest call chain lives inside this frame. The re-entered pre hook recognises
// itself (the top entry is this one, in its body, at the same sp) and lets the wrapper run the body. Answers 1 when
// the body ran here (normally, or a delivery landed: the wrapper's own call of the body is skipped), 0 when nothing
// ran (the wrapper then runs the body unarmed, as before). want_lr != 0: only a call whose return address is
// want_lr is armed (the top step: its other caller has no catch).
int arm_run(ppu_context* ctx, uint32_t fn, int kind, uint32_t want_lr)
{
    // The re-entry of our own registry call: let the wrapper run the body here, inside the armed frame.
    if (g_arm_n > 0 && g_arm[g_arm_n - 1].in_body && g_arm[g_arm_n - 1].kind == kind && g_arm[g_arm_n - 1].fn == fn
            && (uint32_t)ctx->gpr[1] == g_arm[g_arm_n - 1].entry_sp) {
        g_reentry_seen = 1;
        return 0;
    }
    if (want_lr && (uint32_t)ctx->lr != want_lr) return 0;
    // An entry whose run is not a caller of this one (its sp at or under ours) was left without its pop (a host
    // longjmp across its frame): its frame is gone, drop it.
    while (g_arm_n > 0 && g_arm[g_arm_n - 1].entry_sp <= (uint32_t)ctx->gpr[1]) {
        g_arm_n--;
        if (g_n_stale.fetch_add(1) < 3)
            fprintf(stderr, "[ehcatch] an armed call that had already ended was still listed (entry %d); dropped\n",
                    g_arm_n);
    }
    if (g_arm_n >= kMaxArm) {
        if (g_n_overflow.fetch_add(1) < 3)
            fprintf(stderr, "[ehcatch] %d armed script runs deep already; this run is not caught\n", kMaxArm);
        return 0;
    }
    EhArm* e = &g_arm[g_arm_n];
    const int idx = (int)(e - g_arm);
    e->kind = kind;
    e->fn = fn;
    e->entry_sp = (uint32_t)ctx->gpr[1];
    e->obj = (uint32_t)ctx->gpr[3];
    memcpy(e->gpr, ctx->gpr, sizeof e->gpr);
    memcpy(e->fpr_nv, &ctx->fpr[14], sizeof e->fpr_nv);
    memcpy(e->vr_nv, &ctx->vr[20], sizeof e->vr_nv);
    e->lr = ctx->lr;
    e->cr = ctx->cr;
    e->xer = ctx->xer;
    e->reserve_addr = ctx->reserve_addr;
    e->reserve_value = ctx->reserve_value;
    e->reserve_valid = ctx->reserve_valid;
    e->dispatch_depth = *ps3_ppu_dispatch_depth_slot();
    e->vcall_sp = *ps3_ppu_vcall_sp_slot();
    const int rc = setjmp(e->host);
    if (rc) {
        // A delivery landed here: the throw hook restored the guest state (r3 = its result), popped
        // everything above this entry and left this one on top. The function "returns" with that state;
        // the wrapper skips the body.
        if (g_arm_n > 0) g_arm_n--;
        return 1;
    }
    note_on();
    e->in_body = 1;
    g_arm_n = idx + 1;
    g_reentry_seen = 0;
    ps3_indirect_call_to(ctx, fn);   // the whole guest call chain runs inside this frame
    const int seen = g_reentry_seen;
    e->in_body = 0;
    if (g_arm_n != idx + 1) {
        if (g_n_popmismatch.fetch_add(1) < 3)
            fprintf(stderr, "[ehcatch] the arm stack was not in step after an armed call (was %d, entry %d); "
                            "forced the pop\n", g_arm_n, idx);
    }
    g_arm_n = idx;
    if (!seen) {
        if (g_n_selfdrive.fetch_add(1) < 3)
            fprintf(stderr, "[ehcatch] the function 0x%08X could not be armed by re-entry (the registry did not "
                            "call back); running this call unarmed\n", fn);
        return 0;   // nothing ran: let the wrapper run the body (unarmed, as before)
    }
    return 1;
}

}  // namespace

// The arm: the wrapped hThread::execute's pre hook.
extern "C" int gt5_pre_ehcatch_arm(ppu_context* ctx)
{
    if (!on()) return 0;
    const int ri = rel();
    if (ri < 0) { note_rel_missing(); return 0; }
    return arm_run(ctx, kRel[ri].arm_fn, kArmRun, 0);
}

// [ehtop] The wrapped top-loop step's pre hook: arms the step when the loop's caught call makes it.
extern "C" int gt5_pre_ehcatch_top(ppu_context* ctx)
{
    if (!on()) return 0;
    const int ri = rel();
    if (ri < 0) { note_rel_missing(); return 0; }
    if (!top_ok(ri)) return 0;
    return arm_run(ctx, top(ri).step_fn, kArmTop, top(ri).ret_ip);
}

// The delivery: the wrapped raise's pre hook (__cxa_throw calls it after building the header; the header
// is what the game's own exception getter reads).
extern "C" int gt5_pre_ehcatch_throw(ppu_context* ctx)
{
    if (!on()) return 0;
    if (g_delivering) {
        if (g_n_indeliver.fetch_add(1) < 3)
            fprintf(stderr, "[ehcatch] a C++ exception was thrown inside a delivery; the game ends as before\n");
        return 0;
    }
    const int ri = rel();
    if (ri < 0) { note_rel_missing(); return 0; }
    const Rel& R = kRel[ri];
    if (g_arm_n <= 0) {
        if (g_n_noarm.fetch_add(1) < 3)
            fprintf(stderr, "[ehcatch] a C++ exception was thrown on a thread with no armed script VM run; "
                            "the game ends as before\n");
        return 0;
    }
    const uint32_t cur_sp = (uint32_t)ctx->gpr[1];
    const uint32_t header = (uint32_t)ctx->gpr[3];       // the exception header (obj-0x20, the magic word)
    if (!ok(header, 4) || !ok(header - 0x30, 4)) return 0;
    // The delivery's guest calls set r3-r5; if none of them takes the exception the raise runs after
    // us and must find its arguments as they were.
    const uint64_t s3 = ctx->gpr[3], s4 = ctx->gpr[4], s5 = ctx->gpr[5];
    const uint32_t ti = rd32(header - 0x30);             // the thrown type's typeinfo (__cxa_throw's r4)
    // The type's name chain: typeinfo+4 = mangled name, typeinfo+8 = the super's typeinfo (class types).
    char chain[8][72];
    int nchain = 0;
    {
        uint32_t node = ti;
        for (int d = 0; d < 8 && node && ok(node, 12); d++) {
            const uint32_t np = rd32(node + 4);
            if (!np) break;
            cstr(np, chain[nchain], 72);
            if (!chain[nchain][0]) break;
            nchain++;
            node = rd32(node + 8);
        }
    }
    int sel = 1;   // catch(...)
    for (int k = 0; k < nchain; k++)
        if (!strcmp(chain[k], "7HObject")) { sel = 4; break; }
    if (sel == 1)
        for (int k = 0; k < nchain; k++)
            if (!strcmp(chain[k], "PN6PDISTD9ExceptionE")) { sel = 3; break; }
    if (sel == 1)
        for (int k = 0; k < nchain; k++)
            if (!strcmp(chain[k], "St9exception")) { sel = 2; break; }
    char tname[72];
    tname[0] = 0;
    if (nchain > 0) { strncpy(tname, chain[0], sizeof tname - 1); tname[sizeof tname - 1] = 0; }

    // [ehtop] The thrower's r24-r27 as they are now: 2.11/2.17's __cxa_throw saves and uses only r29 (and the
    // volatile registers) before it calls the raise directly, so when the throw is hThread::execute's own (after
    // its run) these are execute's, which its cleanup pad needs.
    const uint32_t live24 = (uint32_t)ctx->gpr[24], live25 = (uint32_t)ctx->gpr[25];
    const uint32_t live26 = (uint32_t)ctx->gpr[26], live27 = (uint32_t)ctx->gpr[27];
    int passed_runs = 0;       // armed script runs the exception went out of (or would, unless one takes it)
    int own_pad = -1;          // the arm whose execute threw it itself: its cleanup pad's work is owed

    for (int i = g_arm_n - 1; i >= 0; i--) {
        EhArm* e = &g_arm[i];
        if (e->entry_sp <= cur_sp) continue;             // not a caller of the throw point: stale, skip

        if (e->kind == kArmTop) {
            // [ehtop] The game's top-level task loop catches everything thrown out of its step. Delivered here for
            // a script error (HObject) that came out of a script run only; anything else is left to the game's
            // own path (it ends as before), since an unknown throw may have a catch on the way this side can't see.
            if (sel != 4 || !passed_runs) {
                if (g_n_top.fetch_add(1) < 3)
                    fprintf(stderr, "[ehcatch] %s (selector %d) reached the game's top-level step without passing a "
                                    "script run; not delivered there, the game ends as before\n",
                            tname[0] ? tname : "?", sel);
                break;
            }
            const TopRel& T = top(ri);
            if (!top_ok(ri)) break;
            g_delivering = 1;
            if (own_pad >= 0)
                tail0_regs(ctx, R, live24, live25, live26, live27);   // execute's own cleanup pad, as the unwind runs it
            gcall(ctx, R.get_exc, header, 0, 0);
            const uint32_t mgr = rd32_ok(e->obj + 0x14);   // the loop's this->[0x14], as its catch reads it
            const bool stopped = ok(mgr, 0x400);
            if (stopped) {
                vm_base[mgr + T.flag_off] = 1;
                gcall(ctx, T.stop_fn, mgr, 0, 0);
            }
            gcall(ctx, R.end_catch, 0, 0, 0);
            *ps3_ppu_dispatch_depth_slot() = e->dispatch_depth;
            *ps3_ppu_vcall_sp_slot() = e->vcall_sp;
            memcpy(ctx->gpr, e->gpr, sizeof e->gpr);
            memcpy(&ctx->fpr[14], e->fpr_nv, sizeof e->fpr_nv);
            memcpy(&ctx->vr[20], e->vr_nv, sizeof e->vr_nv);
            ctx->lr = e->lr;
            ctx->cr = e->cr;
            ctx->xer = e->xer;
            ctx->reserve_addr = e->reserve_addr;
            ctx->reserve_value = e->reserve_value;
            ctx->reserve_valid = e->reserve_valid;
            ctx->gpr[3] = 0;
            if (g_n_top.fetch_add(1) < 4)
                fprintf(stderr, "[ehcatch] the game's top-level catch took %s (selector 4, HObject): %s; the step "
                                "returns to the game's loop as on a PS3%s\n",
                        tname[0] ? tname : "?",
                        stopped ? "the step's task tree is stopped (the game's own handling of an uncaught script "
                                  "error)" : "its task manager was not readable, nothing stopped",
                        own_pad >= 0 ? " (the throwing script run's own cleanup was run first)" : "");
            g_arm_n = i + 1;
            g_delivering = 0;
            longjmp(e->host, 1);
        }

        // A script VM run (hThread::execute).
        const uint32_t spF = e->entry_sp - R.frame;     // the run's frame
        if (!ok(spF + 0x14, 4)) continue;
        // The saved lr of the call the run is suspended at: the callee's "std r0,0x10(r1)" is 64-bit, so the
        // address is the low word at +0x14 (v0.1.202 read +0x10, the high word, always 0: nothing was delivered).
        const uint32_t saved = rd32(spF + 0x14);
        if (saved != R.susp_ip) {
            passed_runs++;
            if (saved == R.own_ret && own_pad < 0 && live26 == e->obj && own_ok(R)) {
                // [ehtop] execute threw the run's exception itself, after the run (state 3, not taken by its inject).
                own_pad = i;
                if (g_n_notat.fetch_add(1) < 3)
                    fprintf(stderr, "[ehcatch] hThread::execute (obj 0x%08X) threw its run's %s itself, after the run "
                                    "(its own hand-on was not taken); looking further out\n", e->obj,
                            tname[0] ? tname : "?");
            } else if (g_n_notat.fetch_add(1) < 3) {
                fprintf(stderr, "[ehcatch] hThread::execute (obj 0x%08X) was not at its caught interpreter "
                                "call (saved lr 0x%08X, wanted 0x%08X); looking further out\n",
                        e->obj, saved, R.susp_ip);
            }
            continue;
        }
        if (sel != 4) {
            // The run's own catch takes it on a PS3 with another selector (it prints "hThread::execute exception
            // caught" and injects a message): not delivered in this version.
            if (g_n_giveup.fetch_add(1) < 3)
                fprintf(stderr, "[ehcatch] %s (selector %d) was thrown inside an armed script run; this version "
                                "delivers the HObject catch only, the game ends as before\n",
                        tname[0] ? tname : "?", sel);
            break;
        }
        // Deliver: the landing pad's own functions, through the registry.
        const uint32_t obj = (uint32_t)e->obj;
        if (!ok(obj, 8)) continue;                       // the run's object is not readable: not ours to fix
        g_delivering = 1;
        const uint64_t exc = gcall(ctx, R.get_exc, header, 0, 0);
        const uint64_t res = gcall(ctx, R.inject, obj, (uint32_t)exc, 0);
        // Taken when the result's low byte is 0: the landing pad's "clrlwi r3,r3,24; cmpwi r3,0" (2.11 0x009DACD4).
        // (v0.1.202-204 tested bits 24-31, always 0 for the bool the injection answers: every injection counted
        // as taken.)
        const int handled = (res & 0xFFu) == 0u;
        if (!handled) {
            // The landing pad would throw it on as an HObject: the next outer run gets its turn. On the way out the
            // pad's unwind runs the run's tail (the output word, the releases, the waiter slot; 2.11 0x009DACFC ->
            // 0x009DB088 -> 0x009DB150). Its end of the catch is left out here: it would free the exception the
            // outer catches still read (a leak instead, on this rare path).
            tail_emulate(ctx, spF, R);
            g_delivering = 0;
            passed_runs++;
            if (g_n_refused.fetch_add(1) < 3)
                fprintf(stderr, "[ehcatch] hThread 0x%08X did not take the %s exception (inject returned "
                                "0x%llX); the game's landing pad throws it further out\n", obj, tname,
                        (unsigned long long)res);
            ctx->gpr[3] = s3; ctx->gpr[4] = s4; ctx->gpr[5] = s5;
            continue;
        }
        gcall(ctx, R.end_catch, header, 0, 0);
        gcall(ctx, R.finalize, obj, 0, 0);
        const uint32_t result = rd32_ok(obj + R.result_off);
        tail_emulate(ctx, spF, R);
        // The armed state back, with the result the landing pad's tail would have returned.
        *ps3_ppu_dispatch_depth_slot() = e->dispatch_depth;
        *ps3_ppu_vcall_sp_slot() = e->vcall_sp;
        memcpy(ctx->gpr, e->gpr, sizeof e->gpr);
        memcpy(&ctx->fpr[14], e->fpr_nv, sizeof e->fpr_nv);
        memcpy(&ctx->vr[20], e->vr_nv, sizeof e->vr_nv);
        ctx->lr = e->lr;
        ctx->cr = e->cr;
        ctx->xer = e->xer;
        ctx->reserve_addr = e->reserve_addr;
        ctx->reserve_value = e->reserve_value;
        ctx->reserve_valid = e->reserve_valid;
        ctx->gpr[3] = result;
        const int n = g_n_delivery.fetch_add(1);
        if (n < 4)
            fprintf(stderr, "[ehcatch] delivered: %s (selector 4, HObject), exception object 0x%08X, inside "
                            "the script run hThread::execute obj 0x%08X (sp 0x%08X): injected (0x%llX), finalized, "
                            "result %d; the script thread goes on as on a PS3\n",
                    tname[0] ? tname : "?", header + 0x20, obj, e->entry_sp, (unsigned long long)res,
                    (int32_t)result);
        else if (n == 4)
            fprintf(stderr, "[ehcatch] more exceptions delivered; not logged any more\n");
        g_arm_n = i + 1;      // the delivered entry and everything above it: their frames are gone
        g_delivering = 0;
        longjmp(e->host, 1);
    }
    if (g_n_giveup.fetch_add(1) < 3)
        fprintf(stderr, "[ehcatch] nothing armed takes the %s exception; the game ends as before, "
                        "like a real PS3 with no matching catch\n", tname[0] ? tname : "?");
    ctx->gpr[3] = s3; ctx->gpr[4] = s4; ctx->gpr[5] = s5;   // the raise runs after us: its arguments as they were
    return 0;
}

// The wrapper always references the post hooks; neither has anything to do.
extern "C" void gt5_hook_ehcatch_arm(ppu_context*, uint64_t, uint64_t, uint64_t, uint64_t) {}
extern "C" void gt5_hook_ehcatch_throw(ppu_context*, uint64_t, uint64_t, uint64_t, uint64_t) {}
extern "C" void gt5_hook_ehcatch_top(ppu_context*, uint64_t, uint64_t, uint64_t, uint64_t) {}

// For the in-game menu / logs: whether catching is on.
extern "C" int gt5_eh_catch_on(void) { return on() ? 1 : 0; }

// [script-error] The game's script error helper (2.11 0x009C3048, 2.17 0x009C518C: kind r3 "FatalError" /
// "TypeError", source file r4, line r5, format r6, message r7), which builds the exception and throws it. Logged here,
// before the throw, so a report says which error it was ("nil object cannot be used as MCarParameter.") and not only
// that one was thrown. Every call of it in 2.11 and 2.17 (1114 each; check1218\gh170\tools\helpsites.py) passes the
// message as the game's string object, whose first word points at the text, with an empty format (one passes a
// function's name there, f_ErrorAbort's): until #170 the line printed that empty format, "[script-error]  (h_object.cpp,
// line 833)". A "%s" format with a C string in r7 is still read as before. The helper always runs.
// wrap:script_error in ppu_natives.txt.
extern "C" int gt5_pre_script_error(ppu_context* ctx)
{
    static std::atomic<int> said{0};
    const int n = said.fetch_add(1);
    if (n >= 20) return 0;
    auto text = [](uint64_t ea64, char* out, size_t cap) {
        const uint32_t ea = (uint32_t)ea64;
        size_t i = 0;
        if (ea >= 0x00010000u && (uint64_t)ea + cap <= 0xF0000000u)
            for (; i + 1 < cap; i++) {
                const unsigned char c = vm_base[ea + i];
                if (!c) break;
                out[i] = c < 0x20 || c > 0x7E ? ' ' : (char)c;
            }
        out[i] = 0;
    };
    char file[64], fmt[160], arg[400];
    text(ctx->gpr[4], file, sizeof file);
    text(ctx->gpr[6], fmt, sizeof fmt);
    arg[0] = 0;
    if (strstr(fmt, "%s")) text(ctx->gpr[7], arg, 200);
    else {
        // The message object: its first word is the text's address (ok(): aligned and inside the guest range).
        const uint32_t obj = (uint32_t)ctx->gpr[7];
        char m[240];
        m[0] = 0;
        if (ok(obj, 4)) text(rd32(obj), m, sizeof m);
        if (m[0]) snprintf(arg, sizeof arg, "%s%s%s", fmt, fmt[0] ? ": " : "", m);
    }
    fprintf(stderr, "[script-error] %s (%s, line %d)%s\n", arg[0] ? arg : fmt, file, (int)(uint32_t)ctx->gpr[5],
            n == 19 ? "; more are not logged" : "");
    return 0;
}

extern "C" void gt5_hook_script_error(ppu_context*, uint64_t, uint64_t, uint64_t, uint64_t) {}
