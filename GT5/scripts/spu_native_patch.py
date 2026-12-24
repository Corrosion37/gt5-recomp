#!/usr/bin/env python3
"""Switch hand-written native functions in for lifted SPU functions, and take a lifted job image's
branches to its own entries directly, at build time (no re-lift).

    spu_native_patch.py <lifted spu_recomp.c> <patched copy> <image> [<natives list>...] [--direct-bi <spu_jobs.c>] [--dead-stores]
                        [--return-stores <spu_jumps.txt> <folder with the programs> [--poison]]

GT5/src/native/natives.txt lists the replacements, one a line:

    <image> <address> <native symbol or -> <source file> [pure] [hooked]

For each line of this image the lifted definition `SPU_SV void gt5_<image>_spu_func_<ADDR>_sv(...)`
is renamed to `gt5_<image>_lifted_<ADDR>_sv`, and a function with the old name is added that picks
one at run time (GT5_SPU_NATIVE: 1 = native, the default; 0 = lifted; 2 = run both and compare,
only for lines marked `pure`: functions that touch nothing but their context and local store).
Every caller, the thunk and the function table keep using the old name, so nothing else changes.
A line marked `hooked` only renames the lifted definition to `..._orig_sv`: its source file defines
the old name itself (built with NATIVE_HOOKED) and has its own switch.
A line whose function is not in this lift is an error: a native function must never be linked in
for code it was not written against.
Further lists (the build passes GT5/src/native/natives_prof.txt only when its option is on) are read
the same way, after natives.txt. With no list (--direct-bi alone) the image only gets the direct branches.

--direct-bi <spu_jobs.c> (the build passes it for every job image) rewrites the image's returns to the
dispatcher (`ctx->pc = spu_w0(rN); g_spu_trampoline_fn = spu_indirect_branch; return;` -- a `bi`, `biz`,
`binz`, `bie`/`bid` to a register: loop back edges chosen with selb, interrupt toggles to the next
instruction) and its calls through a register (`ctx->pc = _tg; ctx->host_depth++; spu_indirect_branch(ctx);`
-- a `bisl`: the opcode handlers of a job's program, function pointers) so that, when the register holds
one of the image's entries and the dispatcher would choose that entry's function and nothing else
(gt5_dbi_ready, src/native/gt5_direct_bi.h / .c, with the reasons), the function is called directly; in
every other case the code is the lift's own (the dispatcher). The entries: the image's function table
(`{ 0x<ADDR>u, gt5_<image>_spu_func_<ADDR>, ...}`), less the return points (`spu_link(0x...)`,
`spu_drain_call(ctx, 0x...)`: where a waiting host frame must see the branch), the runtime's service
addresses (LS 0, 0x9C0, 0x9D0, 0xA00, 0xA2C, 0xA70, 0x3FEC0, 0x3FF00), and, for a WWS job's code, anything
outside the span it is registered with. Which images: the WWS jobs' code, registered in spu_jobs.c as
resident regions (spu_overlay_register_verified_region), and every image registered as a job binary
(spu_workload_register_img: the WWS job manager entered at 0xA00, the SPURS job binaries entered at LS 0;
n_static, 22 Nov 2026, before only the job manager): those run as the context's own image (spurs_job.c /
spu_workload.c set ctx->image_id to it), which is what gt5_dbi_confirm's kind 0 checks -- no resident code
slot over the target, the context's image, no overlay, no task -- so a branch goes direct only where the
dispatcher resolves the same function. A waiting host frame inside such an image is at one of its own
return points (spu_link / spu_drain_call: never in a switch) or at a service address (the job return
0x3FF00, LS 0: never in a switch). Other lifts (not in spu_jobs.c) are copied unchanged.
n_jobmgr, 22 Nov 2026: a target outside the image's own entries goes on to the switch of the image the
dispatcher would resolve it in (gt5_dbi_route: a WWS job's calls of the job manager's API, the manager's call of
a job), and the policy module's call of its interrupt handler's register stub (0x3FEC0) runs the stub natively
(spu_wws_irq_stub_direct) where the dispatcher's checks before it could not act. GT5_DIRECT_BI_XIMAGE=0 at run
time: own entries only.
static2_spu 4b: each switch takes ctx->pc masked to the local store, as the dispatcher does first (a register
may carry more than the address: w018CAD00's threaded cull handlers); the raw value is back wherever the
dispatcher still takes the branch.
static2_spu, 24 Nov 2026: (1) a call through a register goes direct without the drain loop's conditions
(gt5_dbi_ready_call: the dispatcher a lifted `bisl` calls takes no interrupt and counts no step); (2) every
image's resolved `bie` to a known target (`ctx->int_enable = 1; ctx->pc = K; if (ctx->irq_saved) {` -> the
dispatcher) goes to the dispatcher only where it acts: K the interrupted point (the interrupt's return), interrupts
on; while a handler runs (or after one left without its iret, the WWS job manager's redirect) the rest is the
target itself, as the dispatcher would run it. GT5_DIRECT_BI=0 at run time: as before (g_gt5_direct_bi).
Lift text this depends on (a re-lift that changes it leaves those branches with the dispatcher: the
counts printed show it): the statements above, the table entry form, `spu_link(0x...)`,
`spu_drain_call(ctx, 0x...)`, `#include "spu_recomp.h"`, and `SPU_SV void gt5_<image>_spu_func_<ADDR>_sv(`
(each table entry's code, called by that name).

Loops whose lifted code does far more than their result needs, found by their text wherever they stand (an image of any
game version), done in a short way and left to the lifted code for the last pass or where something is not as expected:
filling memory a word at a time (transform_fill_loops), 64-bit divisions a bit at a time (transform_divisions), a run of
4-byte PUTs one by one (transform_put_words), words written into quadwords (transform_word_loops). A loop that is not
found stays as it is; the line printed for the image says how many were. And most labels lose their test for a pending
interrupt (transform_irq_tests): every loop still has one.

--dead-stores (GT5_SPU_DEAD_STORES, on in the build) leaves out register stores nothing reads. Lifted code keeps
registers in C locals and stores every changed one to ctx->gpr[] wherever it leaves a function: a jump to the next
piece of code, a call, a channel operation. Much of that is overwritten before anything loads it. transform_dead_stores
follows the statements of the whole image backwards and keeps a store unless, on every way on from it, the register is
stored again before it is read. Where the way on is not known, every register counts as read: a return (its caller may
be anybody), a branch or call through a register, a stop, a function the text does not hold (another image, a hooked
native), a statement or function it does not understand. A call needs what the callee reads and, of what the callee
leaves alone, what the caller reads afterwards. r0 and r1 are always stored (SPU_RET and an interrupt handler read
them), and so are the stores where a pending interrupt is taken (its handler puts all registers on its stack, where a
recording shows them) and everything in a native's lifted fallback (..._orig_sv, ..._lifted_...: the compare modes look at every
register). Only registers nothing can read differ: a developer's register dump or SPU_LOCKSTEP may show old values.

--return-stores <spu_jumps.txt> <folder with the programs> (GT5_SPU_RETURN_STORES, on in the build) goes on where that
stops, for the few biggest programs src/native/spu_jumps.txt lists: with the targets of their jumps through registers
known, what is read after a function's return is what its callers read there (transform_return_stores). Nothing is left
out when the program or the set of its lifted functions is another than the list was made for. --poison: a test build
that stores 0xDEAD00NN where a store of register NN was left out.
"""
import re
import sys

SERVICE = {0x0, 0x9C0, 0x9D0, 0xA00, 0xA2C, 0xA70, 0x3FEC0, 0x3FF00}


def image_info(jobs_c, image):
    """(image id, kind, lsa, size, policy module) from src/gen/spu_jobs.c, or None when the image gets no direct
    branches. The policy module is the image registered with its entry at 0xA00 (the WWS job manager)."""
    t = open(jobs_c, encoding="utf-8", errors="replace").read()
    m = re.search(r"spu_begin_image\((\d+)\);\s*gt5_%s_spu_recomp_register\(\);(.*?)(?=spu_begin_image|\Z)" % image, t, re.S)
    if not m:
        return None
    iid, rest = int(m.group(1)), m.group(2)
    r = re.search(r"spu_overlay_register_verified_region\(0x[0-9A-Fa-f]+u, 0x([0-9A-Fa-f]+)u, 0x([0-9A-Fa-f]+)u, (\d+)", rest)
    if r and int(r.group(3)) == iid:
        return iid, 1, int(r.group(1), 16), int(r.group(2), 16), False
    r = re.search(r"spu_workload_register_img\([^,]+, gt5_%s_spu_func_([0-9A-F]{8}), %d," % (image, iid), rest)
    if r:
        return iid, 0, 0, 0x40000, int(r.group(1), 16) == 0xA00
    return None


IRQ_FALLBACK = re.compile(r"ctx->pc = (0x[0-9A-F]+); if \(ctx->irq_saved\) \{")


def transform_irq_fallback(text):
    """static2_spu: the lift's resolved branches that go to the dispatcher whenever an interrupt's registers are saved
    (`ctx->pc = K; if (ctx->irq_saved) {`) do so only where the dispatcher's interrupt-return check acts: K the saved
    resume point with interrupts on. (g_gt5_direct_bi == 0: always, as before.)"""
    text, n = IRQ_FALLBACK.subn(
        lambda m: (f"ctx->pc = {m.group(1)}; if (ctx->irq_saved && (g_gt5_direct_bi == 0 || (ctx->int_enable && "
                   f"(ctx->irq_resume_pc & SPU_LS_MASK) == {m.group(1)}u))) {{"), text)
    if n:
        first = text.find('#include "spu_recomp.h"')
        if first < 0:
            return text, 0
        eol = text.find("\n", first)
        text = (text[:eol + 1] + "extern int g_gt5_direct_bi;   /* src/native/gt5_direct_bi.c (spu_native_patch.py: interrupt fallbacks) */"
                + ("\r\n" if text[eol - 1:eol] == "\r" else "\n") + text[eol + 1:])
    return text, n


# A loop that writes one word over and over: load the quadword, insert, store back, 4 bytes on, until the index is the end.
FILL_LOOP = re.compile(
    r"(?P<head>\nloc_(?P<at>[0-9A-F]{8}):\r?\n(?:        _fa = 1u;\r?\n)?(?:        if \(SPU_IRQ_PENDING\(ctx\)\) \{[^\n]*\}\r?\n)?)"
    r"(?P<body>        (?P<q>r\d+) = spu_ls_lq(?:_fwd)?\(ctx, _ls, _rd, spu_w0\((?P<i>r\d+)\) \+ spu_w0\((?P<b>r\d+)\)(?:, _fa, _fv)?\);\r?\n"
    r"        (?P<ia>_ia\d+) = spu_w0\((?P=i)\) \+ spu_w0\((?P=b)\); (?P<m>r\d+) = spu_cwx\((?P=i), (?P=b)\);\r?\n"
    r"        (?P<t>r\d+) = spu_insw\((?P=q), (?P<v>r\d+), (?P=ia)\);\r?\n"
    r"        spu_ls_sq\(ctx, _ls, _wd, spu_w0\((?P=i)\) \+ spu_w0\((?P=b)\), (?P=t)\);[^\n]*\n"
    r"        (?P=i) = spu_ai\((?P=i), 4\);\r?\n"
    r"        (?P<c>r\d+) = spu_ceq\((?P=i), (?P<e>r\d+)\);\r?\n"
    r"        if \(spu_w0\((?P=c)\) == 0\) \{ goto loc_(?P=at); \}\r?\n)")
# A loop that writes one word over and over at a place whose address lies in the local store itself: load the address, write,
# store the address 4 on, until a count is reached.
_LQ = r"spu_ls_lq(?:_fwd)?\(ctx, _ls, _rd, "
_N = r"\r?\n"
PAD_LOOP = re.compile(
    r"(?P<head>\nloc_(?P<at>[0-9A-F]{8}):" + _N + r"(?:        _fa = 1u;" + _N + r")?(?:        if \(SPU_IRQ_PENDING\(ctx\)\) \{[^\n]*\}" + _N + r")?)"
    r"(?P<body>        (?P<q0>r\d+) = spu_ls_lq\(ctx, _ls, _rd, (?P<cell>0x[0-9A-F]+)\);" + _N +
    r"(?:        /\* branch hint \(ignored\) \*/;" + _N + r")?"
    r"        (?P<a>r\d+) = spu_rotqbyi\((?P=q0), 8\);" + _N +
    r"        (?P<a4>r\d+) = spu_ai\((?P=a), 4\);" + _N +
    r"        (?P<q1>r\d+) = " + _LQ + r"spu_w0\((?P=a)\) \+ 0x0(?:, _fa, _fv)?\);" + _N +
    r"        (?P<ia>_ia\d+) = spu_w0\((?P=a)\) \+ \(uint32_t\)\(0\); (?P<m>r\d+) = spu_cwd\((?P=a), 0\);" + _N +
    r"        (?P<t>r\d+) = spu_insw\((?P=q1), (?P<v>r\d+), (?P=ia)\);" + _N +
    r"        spu_ls_sq\(ctx, _ls, _wd, spu_w0\((?P=a)\) \+ 0x0, (?P=t)\);[^\n]*\n"
    r"        (?P<q2>r\d+) = " + _LQ + r"spu_w0\((?P<p>r\d+)\) \+ 0x0(?:, _fa, _fv)?\);" + _N +
    r"        (?P<u>r\d+) = spu_shufb\((?P=a4), (?P=q2), (?P<k>r\d+)\);" + _N +
    r"        spu_ls_sq\(ctx, _ls, _wd, spu_w0\((?P=p)\) \+ 0x0, (?P=u)\);[^\n]*\n"
    r"(?:        (?:ctx->gpr\[\d+\] = r\d+; ?)+" + _N + r")?"
    r"loc_[0-9A-F]{8}:" + _N + r"(?:        _fa = 1u;" + _N + r")?(?:        if \(SPU_IRQ_PENDING\(ctx\)\) \{[^\n]*\}" + _N + r")?"
    r"        (?P<c>r\d+) = spu_clgt\((?P<e>r\d+), (?P<i>r\d+)\);" + _N +
    r"        (?:r1 = ctx->gpr\[1\]; )?(?:_ia\d+ = spu_w0\(r1\) \+ \(uint32_t\)\(8\); )?(?P=k) = spu_cwd\(r1, 8\);" + _N +
    r"        (?P=i) = spu_ai\((?P=i), 4\);" + _N +
    r"        if \(spu_w0\((?P=c)\) != 0\) \{ (?:r\d+ = ctx->gpr\[\d+\]; )*goto loc_(?P=at); \}" + _N + r")")
FILL_HELPER = """/* spu_native_patch.py: every pass but the last of a loop that writes the word v from i + b on, 4 bytes a pass, until i is
 * e. The index comes back as it is before the last pass, which the loop does itself: it sets every register the loop leaves. */
static inline u128 gt5_fill_words(uint8_t* ls, u128 i, u128 b, u128 v, u128 e)
{
    const uint32_t d = spu_w0(e) - spu_w0(i), a = spu_w0(i) + spu_w0(b);
    if (d < 32u || (d & 3u) || (a & 3u) || a >= SPU_LS_SIZE || d > SPU_LS_SIZE - a || (g_spu_ls_rdiag | g_spu_ls_wdiag)) return i;
    uint32_t w = spu_w0(v);
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
    w = __builtin_bswap32(w);
#endif
    for (uint32_t k = 0; k < d - 4u; k += 4u) memcpy(ls + a + k, &w, 4);
    return spu_ai(i, (int)(d - 4u));
}
/* ... and of a loop that writes the word v where the third word of the quadword at `cell` points, moves that pointer 4 on,
 * and goes round again while e is above i (which is one pass ahead). p, k: the loop's own way to that word. */
static inline u128 gt5_fill_pad(uint8_t* ls, uint32_t cell, u128 i, u128 e, u128 v, u128 p, u128 k)
{
    const uint32_t n = spu_w0(e) > spu_w0(i) ? (spu_w0(e) - spu_w0(i) + 3u) & ~3u : 0;
    if (n < 12u || n >= SPU_LS_SIZE || ((spu_w0(p) ^ cell) & (SPU_LS_MASK & ~15u)) || (g_spu_ls_rdiag | g_spu_ls_wdiag)) return i;
    if (k._u32[0] != 0x10111213u || k._u32[1] != 0x14151617u || k._u32[2] != 0x00010203u || k._u32[3] != 0x1C1D1E1Fu) return i;
    uint8_t* const at = ls + (cell & (SPU_LS_MASK & ~15u)) + 8;
    uint32_t a, w = spu_w0(v);
    memcpy(&a, at, 4);
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
    a = __builtin_bswap32(a); w = __builtin_bswap32(w);
#endif
    cell &= SPU_LS_MASK & ~15u;
    if ((a & 3u) || a >= SPU_LS_SIZE || n > SPU_LS_SIZE - a || (a < cell + 16u && cell < a + n)) return i;
    for (uint32_t j = 0; j < n; j += 4u) memcpy(ls + a + j, &w, 4);
    a += n;
#if __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
    a = __builtin_bswap32(a);
#endif
    memcpy(at, &a, 4);
    return spu_ai(i, (int)n);
}
"""


def transform_fill_loops(text):
    """The car job w018CAD00 clears its block of 1280 bytes a word at a time, each pass waiting for the quadword the pass
    before stored: 4 % of a job. All passes but the last are done at once (gt5_fill_words); the interrupt check stays in
    front of them. Every register but the index is set anew by each pass, so the last one leaves them all as they were.
    The model job w01695680 (and its other versions) fills its command list up to the next 128 bytes in front of each part
    the same way, reading and writing back the list's end for every word: 4.5 % of a job (gt5_fill_pad)."""
    def go(m):
        g = m.groupdict()
        if len({g["q"], g["m"], g["t"], g["c"], g["i"]}) != 5 or {g["b"], g["v"], g["e"]} & {g["q"], g["m"], g["t"], g["c"], g["i"]}:
            return m.group(0)                                    # what the loop needs again must not be what it writes
        nl = "\r\n" if "\r\n" in g["head"] else "\n"
        return f"{g['head']}        {g['i']} = gt5_fill_words(_ls, {g['i']}, {g['b']}, {g['v']}, {g['e']});{nl}{g['body']}"
    def pad(m):
        g = m.groupdict()
        made = [g[x] for x in ("q0", "a", "a4", "q1", "m", "t", "q2", "u", "c", "k", "i")]
        if len(set(made)) != len(made) or {g["v"], g["p"], g["e"], "r1"} & set(made):
            return m.group(0)
        nl = "\r\n" if "\r\n" in g["head"] else "\n"
        return (f"{g['head']}        {g['i']} = gt5_fill_pad(_ls, {g['cell']}u, {g['i']}, {g['e']}, {g['v']}, {g['p']}, {g['k']});{nl}"
                f"{g['body']}")
    new = PAD_LOOP.sub(pad, FILL_LOOP.sub(go, text))
    n = new.count(" = gt5_fill_words(_ls, ") + new.count(" = gt5_fill_pad(_ls, ")
    first = re.search(r"^SPU_SV void gt5_", new, re.M)          # behind the includes
    if not n or not first:
        return text, 0
    helper = "#include <string.h>\n" + FILL_HELPER
    return new[:first.start()] + (helper.replace("\n", "\r\n") if "\r\n" in new else helper) + new[first.start():], n


# A line of a loop: the lift's comments for nop and branch hints may stand between any two.
_J = r"(?:        /\* [^*\n]* \*/;\r?\n)*"
_DEAD = r"(?:r\d+ = ctx->gpr\[\d+\]; (?:_u\d+ = r\d+; )?)?"        # a register loaded that the statement behind it sets
_U = r"(?: _u\d+ = [^;\n]*;)?"                                       # the lift's second copy of a float register
_IRQ = r"(?:        if \(SPU_IRQ_PENDING\(ctx\)\) \{[^\n]*\}\r?\n)?"


def _loop(at, *lines):
    """the pattern of a label (its address as the group `at`) and the lines behind it; `lines[0]` gets the group `body`"""
    return re.compile(r"(?P<head>\nloc_(?P<at>[0-9A-F]{8}):" + _N + r"(?:        _fa = 1u;" + _N + ")?" + _IRQ + r")(?P<body>" + _J
                      + "".join(x if x.startswith(r"loc_") else "        " + x + _N + _J for x in lines) + ")")


def _add_helper(text, helper):
    """the C text in front of the image's first function (behind the includes), or None"""
    first = re.search(r"^SPU_SV void gt5_", text, re.M)
    if not first:
        return None
    return text[:first.start()] + (helper.replace("\n", "\r\n") if "\r\n" in text else helper) + text[first.start():]


# GCC's 64-bit unsigned division (__udivdi3): a bit of the quotient a pass, 61 passes for a small divisor and quotient.
DIV_LOOP = _loop(
    "at",
    r"(?P<gt>r\d+) = spu_clgt\((?P<d>r\d+), (?P<n>r\d+)\);",
    r"(?P<eq>r\d+) = spu_ceq\((?P=d), (?P=n)\);",
    r"(?P<sx>r\d+) = spu_xswd\((?P=gt)\);",
    r"(?P<c>r\d+) = spu_selb\((?P=gt), (?P=sx), (?P=eq)\);(?:" + _N + _J + r"        (?:ctx->gpr\[\d+\] = r\d+; ?)+)?",
    r"loc_[0-9A-F]{8}:" + _N + r"(?:        _fa = 1u;" + _N + ")?" + _IRQ + _J,
    r"(?P<bg>r\d+) = spu_bg\((?P=d), (?P=n)\);",
    r"(?P<mk>r\d+) = spu_ls_lq\(ctx, _ls, _rd, (?P<at2>0x[0-9A-F]+)\);",
    r"(?P<z>r\d+) = spu_ceqi\((?P=c), 0\);",
    r"(?P<k>r\d+) = spu_ai\((?P=k), 1\);" + _U,
    _DEAD + r"(?P<or>r\d+) = spu_or\((?P<q>r\d+), (?P<b>r\d+)\);" + _U,
    r"(?P<m>r\d+) = spu_fsm\((?P=z)\);",
    r"(?P<end>r\d+) = spu_ceqi\((?P=k), 61\);",
    r"(?P=b) = spu_rotqmbii\((?P=b), -1\);" + _U,
    _DEAD + r"(?P<sh>r\d+) = spu_shufb\((?P=bg), (?P=bg), (?P=mk)\);" + _U,
    r"(?P=q) = spu_selb\((?P=q), (?P=or), (?P=m)\);" + _U,
    r"(?P=sh) = spu_sfx\((?P=d), (?P=n), (?P=sh)\);" + _U,
    _DEAD + r"(?P<r>r\d+) = spu_selb\((?P=n), (?P=sh), (?P=m)\);" + _U,
    r"(?P<sw>r\d+) = spu_rotqbyi\((?P=r), 8\);" + _U,
    r"(?P<hi>r\d+) = spu_shlqbyi\((?P=sw), 8\);" + _U,
    r"(?P=n) = spu_shlqbii\((?P=hi), 1\);" + _U,
    r"if \(spu_w0\((?P=end)\) == 0\) \{ (?:r\d+ = ctx->gpr\[\d+\]; )*goto loc_(?P=at); \}")
DIV_HELPER = """/* spu_native_patch.py: all passes but the last two of a 64-bit division a bit at a time: the remainder's part in *n, the pass in
 * *k, the quotient's bit in *b and the quotient in *q as they are before the 60th pass. The loop does two itself: a pass leaves
 * registers of the one before it in the context. borrow: the loop's own constant for the borrow of the low word. */
static inline __attribute__((always_inline)) void gt5_div_passes(u128 d, u128* n, u128* k, u128* b, u128* q, u128 borrow)
{
    const uint32_t did = spu_w0(*k);
    if (did >= 57u || borrow._u32[0] != 0x04050607u || borrow._u32[1] != 0xC0C0C0C0u) return;
    const uint64_t dv = ((uint64_t)d._u32[0] << 32) | d._u32[1];
    uint64_t r = ((uint64_t)n->_u32[0] << 32) | n->_u32[1], q0 = 0, q1 = 0;
    uint64_t b0 = ((uint64_t)b->_u32[0] << 32) | b->_u32[1], b1 = ((uint64_t)b->_u32[2] << 32) | b->_u32[3];
    for (uint32_t i = did; i < 59u; i++) {
        const uint64_t m = 0u - (uint64_t)(r >= dv);
        q0 |= b0 & m; q1 |= b1 & m;
        r = (r - (dv & m)) << 1;
        b1 = (b1 >> 1) | (b0 << 63); b0 >>= 1;
    }
    n->_u32[0] = (uint32_t)(r >> 32); n->_u32[1] = (uint32_t)r; n->_u32[2] = 0; n->_u32[3] = 0;
    b->_u32[0] = (uint32_t)(b0 >> 32); b->_u32[1] = (uint32_t)b0; b->_u32[2] = (uint32_t)(b1 >> 32); b->_u32[3] = (uint32_t)b1;
    q->_u32[0] |= (uint32_t)(q0 >> 32); q->_u32[1] |= (uint32_t)q0; q->_u32[2] |= (uint32_t)(q1 >> 32); q->_u32[3] |= (uint32_t)q1;
    *k = spu_ai(*k, (int)(59u - did));
}
"""


def transform_divisions(text):
    """The clean-up job w01642000 (2.01 on: w017AD080) divides 18 times a job by GCC's 64-bit routine, 61 passes each: 9 % of
    a job. All passes but the last two are done in two host registers; those set every other register the loop leaves."""
    n = 0

    def go(m):
        nonlocal n
        g = m.groupdict()
        made = [g[x] for x in ("gt", "eq", "sx", "c", "bg", "mk", "z", "k", "or", "q", "b", "m", "end", "sh", "r", "sw", "hi", "n")]
        if len(set(made)) != len(made) or g["d"] in made:
            return m.group(0)
        n += 1
        nl = "\r\n" if "\r\n" in g["head"] else "\n"
        return (f"{g['head']}        gt5_div_passes({g['d']}, &{g['n']}, &{g['k']}, &{g['b']}, &{g['q']}, "
                f"spu_ls_lq(ctx, _ls, _rd, {g['at2']}));{nl}{g['body']}")
    new = DIV_LOOP.sub(go, text)
    new = _add_helper(new, DIV_HELPER) if n else None
    return (new, n) if new else (text, 0)


# A loop that takes a word from local store to main memory by a PUT of its own a pass, waiting for each: first as a loop of one
# function, then as the lift's functions for the same addresses, which jump to each other (a job gets there when the call in
# front of the loop came back another way).
_PUT_PASS = [
    _DEAD + r"(?P<low>r\d+) = spu_andi\((?P<ea>r\d+), 15\);",
    _DEAD + r"(?P<w>r\d+) = spu_ls_lq\(ctx, _ls, _rd, spu_w0\((?P<src>r\d+)\) \+ 0x0\);",
    r"r4 = spu_ori\((?P=ea), 0\);" + _U,
    r"(?P=ea) = spu_ai\((?P=ea), 4\);(?P<uea> _u\d+ = r\d+;)?",
    _DEAD + r"r3 = spu_a\((?P<buf>r\d+), (?P=low)\);" + _U,
    r"r5 = spu_il\(4\);" + _U,
    r"r6 = spu_il\(\d+\);" + _U,
    r"r7 = spu_il\(32\);" + _U,
    r"(?P<v>r\d+) = spu_rotqby\((?P=w), (?P=src)\);",
    r"(?P=src) = spu_ai\((?P=src), 4\);(?P<usrc> _u\d+ = r\d+;)?",
    _DEAD + r"(?P<s>r\d+) = spu_shufb\((?P=v), (?P=v), (?P<pat>r\d+)\);",
    _DEAD + r"spu_ls_sq\(ctx, _ls, _wd, spu_w0\(r1\) \+ (?P<off>0x[0-9A-F]+), (?P=s)\);",
    r"(?P<call>r0 = spu_link\((?P<ret>0x[0-9A-F]+)\); )(?:ctx->gpr\[\d+\] = r\d+; )+\{ int32_t _si = \(int32_t\)ctx->image_id; "
    r"ctx->host_depth\+\+; (?P<fn>gt5_\w+_spu_func_[0-9A-F]{8}_sv)\(ctx\); spu_drain_call\(ctx, (?P=ret)\); ctx->host_depth--; "
    r"spu_img_restore\(ctx, _si\); \} ?"]
PUT_LOOP = _loop(
    "at", *_PUT_PASS,
    r"loc_[0-9A-F]{8}:" + _N + _IRQ + _J,
    _DEAD + _DEAD + r"(?P<c>r\d+) = spu_ceq\((?P<e>r\d+), (?P=ea)\);",
    r"if \(spu_w0\((?P=c)\) == 0\) \{ (?:r\d+ = ctx->gpr\[\d+\]; (?:_u\d+ = r\d+; )?)*goto loc_(?P=at); \}")
_DECLS = r"(?:        (?:uint8_t\* const _ls|\(void\)_ls|u128 r\d)[^\n]*\n)+"
PUT_LOOP_SPLIT = re.compile(
    r"(?P<head>\nSPU_SV void (?P<me>gt5_\w+_spu_func_[0-9A-F]{8})_sv\(spu_context\* ctx\) \{" + _N + _DECLS + r")(?P<body>" + _J
    + "".join("        " + x + _N + _J for x in _PUT_PASS) + r"        \{ SPU_DIRECT_SV\(ctx, (?P=ret), (?P<next>gt5_\w+_spu_func_[0-9A-F]{8})\); \}" + _N + r"\})")
_PUT_TEST = (r"\nSPU_SV void %s_sv\(spu_context\* ctx\) \{" + _N + _DECLS + "        " + _DEAD + _DEAD + r"(?P<c>r\d+) = spu_ceq\((?P<e>r\d+), %s\);" + _N
             + r"        if \(spu_w0\((?P=c)\) == 0\) \{ (?:ctx->gpr\[\d+\] = r\d+; )*SPU_DIRECT_SV\(ctx, 0x[0-9A-F]+, %s\); \}")
PUT_HELPER = """/* spu_native_patch.py: a loop that PUTs the words from src on to main memory from ea on, one by one through the quadword at
 * r1 + off, until ea is `end`: how many bytes all passes but the last take, done at once here (0: none were). */
extern uint32_t spu_mfc_put_words(spu_context* ctx, uint32_t lsa, uint32_t ea, uint32_t size);     /* runtime, spu_channels.c */
static inline uint32_t gt5_put_words(spu_context* ctx, u128 ea, u128 end, u128 src, u128 buf, u128 pat, uint32_t slot)
{
    const uint32_t n = spu_w0(end) - spu_w0(ea) - 4u, s = spu_w0(src), at = slot & (SPU_LS_MASK & ~15u);
    if (n - 16u > 0x8000u || (n & 3u) || (s & 3u) || (spu_w0(ea) & 3u) || spu_w0(buf) != slot || (slot & 15u)) return 0;
    if (s >= SPU_LS_SIZE || n + 4u > SPU_LS_SIZE - s || (at < s + n + 4u && s < at + 16u) || (g_spu_ls_rdiag | g_spu_ls_wdiag)) return 0;
    if (pat._u32[0] != 0x00010203u || pat._u32[1] != 0x00010203u || pat._u32[2] != 0x00010203u || pat._u32[3] != 0x00010203u) return 0;
    return spu_mfc_put_words(ctx, s, spu_w0(ea), n);
}
"""
_PUT_WAIT = ["LSA r3", "EAL r4", "Size r5", "TagID r9", "Cmd r7", "WrTagMask r8", "WrTagUpdate r2"]


def _is_put_wait(text, name):
    """is this function the SDK's "transfer and wait": r3 lsa, r4 ea, r5 size, r6 tag, r7 command, interrupts off meanwhile?"""
    i = text.find(f"SPU_SV void {name}(spu_context* ctx) {{")
    if i < 0:
        return False
    t = text[i:text.find("\n}", i)]
    t = re.sub(r"        if \(SPU_IRQ_PENDING\(ctx\)\) \{[^\n]*\}|/\*.*?\*/;?|ctx->gpr\[\d+\] = (?:spu_opq\(r\d+\)|r\d+);", "", t)
    t = t[:t.find("SPU_RET(ctx);")]
    sets = re.findall(r"\b(r\d+) = ([^;]*);", re.sub(r"\b(r\d+) = ctx->gpr\[\d+\];", "", t))
    return (re.findall(r"spu_wrch\(ctx, MFC_(\w+), (r\d+)\)", t) == [tuple(x.split()) for x in _PUT_WAIT]
            and [a for a, _ in sets] == ["r2", "r2", "r10", "r2", "r9", "r8", "r3"]
            and [b for _, b in sets][1:] == ["spu_ai(r2, 8)", "spu_il(1)", "spu_il(2)", "spu_ori(r6, 0)", "spu_shl(r10, r6)",
                                             "spu_rdch(ctx, MFC_RdTagStat)"]
            and not re.search(r"spu_ls_[ls]q", t) and "if (" not in t and "SPU_DIRECT" not in t and "(ctx);" not in t
            and t.count("int_enable = 0") == 1 and t.rstrip().endswith("ctx->int_enable = 1;"))


def transform_put_words(text):
    """The clean-up job w01642000 (2.01 on: w017AD080) copies a block of 4 KB to main memory with a thousand PUTs of four bytes,
    each through a stack slot and each waited for: 30 % of a job. All passes but the last are one copy (spu_mfc_put_words in the
    runtime, which leaves anything a PUT of the short path would leave to the long one); the last one sets every register, the
    slot and the channels as the loop leaves them."""
    n = 0
    waits = {}

    def fits(g, test):
        made = [g[x] for x in ("low", "w", "ea", "src", "v", "s")] + [test["c"], "r0", "r3", "r4", "r5", "r6", "r7"]
        if len(set(made)) != len(made) or {test["e"], g["buf"], g["pat"], "r1"} & (set(made) | {"r2", "r8", "r9", "r10"}):
            return False
        if g["fn"] not in waits:
            waits[g["fn"]] = _is_put_wait(text, g["fn"])
        return waits[g["fn"]]

    def go(m):
        nonlocal n
        g = m.groupdict()
        if "= ctx->gpr[" in g["body"][:g["body"].index(g["call"])] or not fits(g, g):
            return m.group(0)                                    # (a register loaded inside the loop: not this form)
        n += 1
        nl = "\r\n" if "\r\n" in g["head"] else "\n"
        return (f"{g['head']}        {{ const int _n = (int)gt5_put_words(ctx, {g['ea']}, {g['e']}, {g['src']}, {g['buf']}, {g['pat']}, "
                f"spu_w0(r1) + {g['off']}); if (_n) {{ {g['ea']} = spu_ai({g['ea']}, _n);{g['uea'] or ''} "
                f"{g['src']} = spu_ai({g['src']}, _n);{g['usrc'] or ''} }} }}{nl}{g['body']}")

    def go_split(m):
        nonlocal n
        g = m.groupdict()
        test = re.search(_PUT_TEST % (g["next"], g["ea"], g["me"]), text)
        if not test or not fits(g, test.groupdict()):
            return m.group(0)
        n += 1
        nl = "\r\n" if "\r\n" in g["head"] else "\n"
        ea, src, buf, pat, e = (f"ctx->gpr[{x[1:]}]" for x in (g["ea"], g["src"], g["buf"], g["pat"], test["e"]))
        return (f"{g['head']}        {{ const int _n = (int)gt5_put_words(ctx, {ea}, {e}, {src}, {buf}, {pat}, spu_w0(ctx->gpr[1]) + {g['off']}); "
                f"if (_n) {{ {ea} = spu_ai({ea}, _n); {src} = spu_ai({src}, _n); }} }}{nl}{g['body']}")
    new = PUT_LOOP_SPLIT.sub(go_split, PUT_LOOP.sub(go, text))
    new = _add_helper(new, PUT_HELPER) if n else None
    return (new, n) if new else (text, 0)


_IRQ_LINE = "        if (SPU_IRQ_PENDING(ctx)) {"
_SV_HEAD = re.compile(r"SPU_SV void (gt5_\w+?_spu_func_[0-9A-F]{8}\w*)\(spu_context\* ctx\) \{")
IRQ_LATER = """/* spu_native_patch.py, transform_irq_tests: a test for a pending interrupt that is left to the next one. The same operators as
 * SPU_IRQ_PENDING's, so that clang still takes the function for the one it has branch counts of (spu_prof.txt). */
#define SPU_IRQ_LATER(ctx) (__builtin_expect(0 != 0, 0) && (ctx)->int_enable && ((ctx)->event_status & (ctx)->event_mask))
"""


def transform_irq_tests(text):
    """The lift tests for a pending interrupt at every label. An interrupt comes whenever another processor's write or the
    clock brings it, so where exactly a straight piece of code takes it says nothing, but every label with a test is a place
    where all changed registers have to be at hand. This leaves the test out (SPU_IRQ_LATER, never true) except
      - at a label the function jumps back to: every loop still tests each pass (jumps from one piece of a function to the next,
        SPU_DIRECT_SV, and the dispatcher test as before);
      - in a function that turns interrupts on or off, all of it, and in front of a call of one that turns them off before
        it tests, or of a function not known here: when interrupts go off, a pending one has been taken.
    Returns the text and (the number of tests, how many were left out)."""
    nl = "\r\n" if "\r\n" in text else "\n"
    lines = text.split(nl)
    funcs, i = {}, 0
    while i < len(lines):
        m = _SV_HEAD.match(lines[i])
        if m:
            end = lines.index("}", i)
            funcs[m[1]] = (i + 1, end)
            i = end
        i += 1
    toggles, off = set(), set()
    for f, (a, b) in funcs.items():
        for x in lines[a:b]:
            if "int_enable = " in x and "ctx->int_enable = " in x:
                toggles.add(f)
        if f in toggles:
            for x in lines[a:b]:
                if x.startswith(_IRQ_LINE):
                    break
                if "ctx->int_enable = 0" in x:
                    off.add(f)
                    break
    n = left = 0
    for f, (a, b) in funcs.items():
        tests = [x for x in range(a, b) if lines[x].startswith(_IRQ_LINE)]
        n += len(tests)
        if f in toggles or not tests:
            continue
        at = {lines[x][:12]: x for x in range(a, b) if lines[x].startswith("loc_")}
        keep = {g for x in range(a, b) for g in re.findall(r"goto (loc_[0-9A-F]{8});", lines[x]) if at.get(g, b) <= x}
        lab = None
        for x in range(a, b):
            if lines[x].startswith("loc_"):
                lab = lines[x][:12]
            elif lab and "ctx->host_depth++" in lines[x]:
                c = re.findall(r"ctx->host_depth\+\+; (\w+)\(ctx\);", lines[x])
                if len(c) != lines[x].count("ctx->host_depth++") or any(y not in funcs or y in off for y in c):
                    keep.add(lab)
        lab = None
        for x in range(a, b):
            if lines[x].startswith("loc_"):
                lab = lines[x][:12]
            elif lab and lab not in keep and lines[x].startswith(_IRQ_LINE):
                lines[x] = lines[x].replace("SPU_IRQ_PENDING", "SPU_IRQ_LATER", 1)
                left += 1
    new = _add_helper(nl.join(lines), IRQ_LATER) if left else None
    return (new, (n, left)) if new else (text, (n, 0))


_WL_END = re.compile(r"\n        if \(spu_w0\((?P<c>r\d+)\) (?P<op>==|!=) 0\) \{ goto (?P<at>loc_[0-9A-F]{8}); \}\r?\n")
_WL_HEAD = re.compile(r"loc_[0-9A-F]{8}:" + _N + "(?:        _fa = 1u;" + _N + ")?" + _IRQ.replace("PENDING", "(?:PENDING|LATER)"))
_WL_LABEL = re.compile(r"^(?:loc_[0-9A-F]{8}:|        _fa = 1u;|        if \(SPU_IRQ_(?:PENDING|LATER)\(ctx\)\) \{[^\n]*\}|        /\*[^\n]*\*/;?)$")
_WL_STMT = re.compile(r"(?:(?P<d>(?:r|_u|_ia)\d+|_fa|_fv) = )?(?P<x>[^;{}]*);")
_WL_NAME = re.compile(r"\b(?:r|_u|_ia|_w)\d+\b")
_WL_CALL = re.compile(r"\b[A-Za-z_]\w*(?=\()")
_WL_ADDR = r"spu_w0\((r\d+)\) \+ (?:spu_w0\((r\d+)\)|(-?0x[0-9A-F]+)|\(uint32_t\)\((-?\d+)\))"
_WL_LQ = re.compile(r"spu_ls_lq(?:_fwd)?\(ctx, _ls, _rd, (" + _WL_ADDR + r")(?:, _fa, _fv)?\)")
_WL_SQ = re.compile(r"spu_ls_sq\(ctx, _ls, _wd, (" + _WL_ADDR + r"), (r\d+)\)")
_WL_INS = re.compile(r"spu_ins([bhwd])\((r\d+), (r\d+), (_ia\d+)\)")
_WL_MASK = re.compile(r"spu_c([bhwd])[dx]\([^()]*\)")
WL_HELPER = """#include <string.h>
/* spu_native_patch.py: a word written into the quadword at q, at the place a gives (cwd, lqd, shufb, stqd), and one read
 * the same way (lqd, rotqby), without the other three; and the loops of this image that do it. */
static inline __attribute__((always_inline)) void gt5_wl_stw(uint8_t* ls, uint32_t q, uint32_t a, u128 v)
{ const uint32_t w = __builtin_bswap32(v._u32[0]); memcpy(ls + ((q & (SPU_LS_MASK & ~15u)) | (a & 12u)), &w, 4); }
static inline __attribute__((always_inline)) u128 gt5_wl_ldw(const uint8_t* ls, uint32_t q, uint32_t a)
{ uint32_t w; memcpy(&w, ls + ((q & (SPU_LS_MASK & ~15u)) | (a & 12u)), 4); u128 r = {0}; r._u32[0] = __builtin_bswap32(w); return r; }
"""


class _No(Exception):
    """a loop transform_word_loops leaves as it is, and why"""


def _wl_body(text):
    """the statements [name set or None, the rest] of a loop's text, or _No"""
    out = []
    for line in text.split("\n"):
        line = line.rstrip("\r")
        if not line or _WL_LABEL.match(line):
            continue
        p = 8
        if line[:8].strip():
            raise _No("a line")
        while p < len(line):
            m = _WL_STMT.match(line, p)
            if not m:
                raise _No("a statement")
            out.append([m["d"], m["x"]])
            p = m.end()
            while p < len(line) and line[p] == " ":
                p += 1
    for d, x in out:
        if "ctx->" in x or any(c.startswith(("spu_wrch", "spu_rdch", "spu_rchcnt", "gt5_", "SPU_")) or
                               not c.startswith(("spu_",)) for c in _WL_CALL.findall(x) if c != "uint32_t"):
            raise _No("a call")
        if "&" in x and "SPU_LS_MASK" not in x or d and d.startswith("_u") and x.startswith("ctx"):
            raise _No("a second result")
        if "ctx" in x and not _WL_LQ.fullmatch(x) and not _WL_SQ.fullmatch(x):
            raise _No("a use of ctx")
    return out


def _wl_loop(body, cond, op, name):
    """the C function that does all passes but the last of this loop, and its call; or _No"""
    # what a pass takes over from the one before: the last pass, which the loop itself does, must find it as it would be
    names = [set(_WL_NAME.findall(x)) for d, x in body]
    last = {d: k for k, (d, x) in enumerate(body) if d}
    seen, carried = set(), []
    for d, x in body:
        carried += [r for r in dict.fromkeys(_WL_NAME.findall(x)) if r not in seen and r not in carried and (r in last or r.startswith("_ia"))]
        seen.add(d)
    if any(r.startswith("_ia") for r in carried):
        raise _No("an address from outside")
    # the lift's second copies of float registers: only those something reads
    keep = [not (d or "").startswith("_u") or d in carried and last[d] == k for k, (d, x) in enumerate(body)]
    again = True
    while again:
        again = False
        for k, (d, x) in enumerate(body):
            if not keep[k]:
                for j in list(range(k + 1, len(body))) + list(range(k + 1)):
                    if d in names[j] and keep[j]:
                        keep[k] = again = True
                        break
                    if body[j][0] == d:
                        break
    body = [b for b, k in zip(body, keep) if k]
    uses = [set(_WL_NAME.findall(x)) for d, x in body]
    n = len(body)

    def readers(k):
        """who reads what statement k sets, in this pass or the next (n: the next pass, whoever it is there)"""
        r, out = body[k][0], []
        for j in list(range(k + 1, n)) + [n] + list(range(k + 1)):
            if j == n:
                if r in carried:
                    out.append(n)
                continue
            if r in uses[j]:
                out.append(j)
            if body[j][0] == r:
                return out
        return out

    def last_def(r, k):
        """the statement whose value of r statement k reads: its number, or None (from the pass before, or outside)"""
        for j in range(k - 1, -1, -1):
            if body[j][0] == r:
                return j
        return None
    defs = {}
    for k, (d, x) in enumerate(body):
        if d:
            defs.setdefault(d, []).append(k)
    # how many passes
    k = last_def(cond, n)
    if k is None:
        raise _No("the end test")
    m = re.fullmatch(r"spu_ceq\((r\d+), (r\d+)\)", body[k][1]) if op == "==" else None
    step = None
    if m:
        for i, e in ((m[1], m[2]), (m[2], m[1])):
            if e not in defs and len(defs.get(i, ())) == 1 and defs[i][0] < k:
                step = re.fullmatch(r"spu_ai\(%s, (\d+)\)" % i, body[defs[i][0]][1])
                if step:
                    break
        if not step:
            raise _No("the count")
        s = int(step[1])
        if not s:
            raise _No("the step")
        args, count = [i, e], f"(spu_w0({e}) - spu_w0(*{i}))" + (f" / {s}u" if s > 1 else "")
        guard = [f"!((spu_w0({e}) - spu_w0(*{i})) % {s}u)"] if s > 1 else []
    else:
        m = re.fullmatch(r"spu_ceqi\((r\d+), (\d+)\)", body[k][1]) if op == "==" else None
        if m and len(defs.get(m[1], ())) == 1 and defs[m[1]][0] < k and body[defs[m[1]][0]][1] == f"spu_ai({m[1]}, 1)":
            count, guard = f"{m[2]}u - spu_w0(*{m[1]})", []
        elif op == "!=" and len(defs[cond]) == 1 and body[k][1] == f"spu_ai({cond}, -1)":
            count, guard = f"spu_w0(*{cond})", []
        else:
            raise _No("the count")
    # a word written into its quadword: the quadword loaded, the word put in, the quadword stored
    new = [list(b) for b in body]
    drop, words, reads = set(), 0, 0
    aligned = set()

    def multiple(r, k, deep=0):
        """is r at statement k a multiple of 4 when the registers in `aligned` are at the start of a pass?"""
        j = last_def(r, k)
        if j is None:
            if r in defs and r not in aligned:
                aligned.add(r)
                if not multiple(r, n, deep + 1):
                    return False
            aligned.add(r)
            return True
        x = body[j][1]
        m = re.fullmatch(r"spu_(ai|ori)\((r\d+), (-?\d+)\)", x)
        if m:
            return int(m[3]) % 4 == 0 and (m[1] == "ai" or m[3] == "0") and multiple(m[2], j, deep + 1)
        m = re.fullmatch(r"spu_il\((-?\d+)\)", x)
        if m:
            return int(m[1]) % 4 == 0
        m = re.fullmatch(r"spu_a\((r\d+), (r\d+)\)", x)
        return bool(m) and multiple(m[1], j, deep + 1) and multiple(m[2], j, deep + 1)
    for k, (d, x) in enumerate(body):
        m, ia = _WL_INS.fullmatch(x), None
        if m:
            kind, q, v, ia = m.groups()
        else:
            m = re.fullmatch(r"spu_shufb\((r\d+), (r\d+), (r\d+)\)", x)
            j = last_def(m[3], k) if m else None
            z = _WL_MASK.fullmatch(body[j][1]) if j else None
            if not z or not body[j - 1][0] or not body[j - 1][0].startswith("_ia"):
                continue
            kind, v, q, ia = z[1], m[1], m[2], body[j - 1][0]
        if kind != "w" or not d:
            continue
        lq = last_def(q, k)
        rd = [j for j in readers(k) if body[j][0] != "_fv"]
        if lq is None or len(rd) != 1 or rd[0] == n:
            continue
        sq = rd[0]
        l, s = _WL_LQ.fullmatch(body[lq][1]), _WL_SQ.fullmatch(body[sq][1])
        if not l or not s or s[6] != d or sq < k or l[1] != s[1]:
            continue
        if readers(lq) != [k]:
            continue
        a = set(_WL_NAME.findall(l[1]))
        if any(body[j][0] in a for j in range(lq, sq)) or any(body[j][0] == ia for j in range(k, sq)):
            continue
        if any("spu_ls_sq" in body[j][1] for j in range(lq, sq)):
            continue                            # (another store between might change the rest of the quadword)
        if len(defs.get(ia, ())) != 1 or v == q:
            continue
        drop.add(lq)
        new[k] = [f"_w{k}", v]
        new[sq] = [None, f"gt5_wl_stw(_ls, {s[1]}, {ia}, _w{k})"]
        words += 1
    if not words:
        raise _No("no word is written")
    # a word read out of its quadword
    for k, (d, x) in enumerate(body):
        m = re.fullmatch(r"spu_rotqby\((r\d+), (r\d+)\)", x)
        lq = last_def(m[1], k) if m and m[1] != m[2] else None
        l = _WL_LQ.fullmatch(body[lq][1]) if lq is not None else None
        if not l:
            continue
        if any(j == n or not (new[j][0] or "").startswith("_w") for j in readers(k)):
            continue
        if readers(lq) != [k]:
            continue
        a = set(_WL_NAME.findall(l[1]))
        if any(body[j][0] in a for j in range(lq, k)) or any("spu_ls_sq" in body[j][1] for j in range(lq, k)):
            continue
        keep = set(aligned)
        if not multiple(m[2], k):
            aligned.clear(); aligned |= keep
            continue
        drop.add(lq)
        new[k] = [d, f"gt5_wl_ldw(_ls, {l[1]}, spu_w0({m[2]}))"]
        reads += 1
    guard += [f"!(({' | '.join('spu_w0(%s%s)' % ('*' if r in defs else '', r) for r in sorted(aligned))}) & 3u)"] if aligned else []
    out = []
    for k, (d, x) in enumerate(new):
        if k in drop or d in ("_fa", "_fv"):
            continue
        out.append((d, x.replace("spu_ls_lq_fwd(", "spu_ls_lq(").replace(", _fa, _fv)", ")")))
    seen, inn = set(), list(carried)
    for d, x in out:
        for r in _WL_NAME.findall(x):
            if r not in seen and r not in inn:
                inn.append(r)
        if d:
            seen.add(d)
    for r in _WL_NAME.findall(count + " ".join(guard)):
        if r not in inn:
            inn.append(r)
    outs = [r for r in inn if r in defs]
    if outs != carried:
        raise _No("a register that is not what it seemed")
    loc = sorted(seen - set(outs))
    f = [f"static inline __attribute__((always_inline)) void {name}(spu_context* ctx, uint8_t* const _ls, const int _rd, const int _wd, "
         + ", ".join(("u128* const " if r in outs else "const u128 ") + ("p" if r in outs else "") + r for r in inn) + ")", "{",
         "    const uint32_t _n = " + re.sub(r"\*(r\d+)", r"*p\1", count) + ";",
         "    if (_n < 2u || _n > 0x4000u || (_rd | _wd)" + "".join(" || !(%s)" % re.sub(r"\*(r\d+)", r"*p\1", g) for g in guard) + ") return;",
         "    (void)ctx;"]
    if outs:
        f.append("    u128 " + ", ".join(f"{r} = *p{r}" for r in outs) + ";")
    f.append("    for (uint32_t _k = 1u; _k < _n; _k++) {")
    rest = [r for r in loc if not r.startswith("_ia")]
    ia = [r for r in loc if r.startswith("_ia")]
    if rest:
        f.append("        u128 " + ", ".join(rest) + ";")
    if ia:
        f.append("        uint32_t " + ", ".join(ia) + ";")
    f += ["        " + (f"{d} = " if d else "") + x + ";" for d, x in out]
    f.append("    }")
    f += [f"    *p{r} = {r};" for r in outs]
    f.append("}")
    call = f"        {name}(ctx, _ls, _rd, _wd, " + ", ".join(("&" if r in outs else "") + r for r in inn) + ");"
    return "\n".join(f) + "\n", call, words, reads


def transform_word_loops(text, why=None):
    """A loop of one block that writes words into quadwords runs all its passes but the last in a copy of itself where such
    a write is a 4-byte store (gt5_wl_stw) and not a quadword loaded, changed and stored, and a word fetched from memory a
    4-byte load (gt5_wl_ldw). The SPU has only quadword loads and stores; here the next pass's load of the quadword waits
    for the store before it, so a loop that copies a few words a pass was one long chain.

    The copy keeps every other statement and the order of the loads and stores. It is made only where the number of passes
    is known before the first (a counter against a register the loop leaves alone, against a constant, or down to 0),
    nothing but the store reads the changed quadword, and nothing is stored between the load and the store. It runs with 2
    to 0x4000 passes to go, no local store diagnostics on and, where words are read, addresses that are multiples of 4.
    The loop itself then does the last pass, which sets every register the loop sets: registers and memory end up the same.

    `why`: a list that gets (label, what was done or why not). Returns the text and the number of loops."""
    funcs, edits = [], []
    for m in _WL_END.finditer(text):
        i = text.rfind("\n" + m["at"] + ":", 0, m.start())
        if i < 0 or m.start() - i > 60000:
            continue
        i += 1
        b = text[i:m.start() + 1]
        if "\n}" in b or "spu_ls_sq(" not in b or "goto " in b or not re.search(r"spu_(?:insw|cwd|cwx)\(", b):
            continue
        h = _WL_HEAD.match(text, i)
        try:
            f, call, words, reads = _wl_loop(_wl_body(text[h.end():m.start() + 1]), m["c"], m["op"], f"gt5_wl_{len(funcs)}_{m['at'][7:]}")
        except _No as e:
            if why is not None:
                why.append((m["at"], str(e)))
            continue
        if "_fa" in b and "_fa = 1u;" not in h[0]:
            call += " _fa = 1u;"                # (what was stored last before the loop is not what is there now)
        funcs.append(f)
        edits.append((h.end(), call))
        if why is not None:
            why.append((m["at"], f"{words} words written, {reads} read"))
    if not funcs:
        return text, 0
    nl = "\r\n" if "\r\n" in text else "\n"
    out, p = [], 0
    for at, call in edits:
        out += [text[p:at], call, nl]
        p = at
    out.append(text[p:])
    new = _add_helper("".join(out), WL_HELPER + "".join(funcs))
    return (new, len(funcs)) if new else (text, 0)


def transform_direct_bi(text, image, info):
    iid, kind, lsa, size, pm = info
    tab = [(int(a, 16), f) for a, f in re.findall(r"\{ 0x([0-9A-F]{8})u, gt5_%s_spu_func_([0-9A-F]{8}), \"" % image, text)]
    # each entry's code by its _sv name: defined here, or (a hooked native) named here and defined by the native
    have = set(re.findall(r"\bgt5_%s_spu_func_([0-9A-F]{8})_sv\b" % image, text))
    rets = set(int(x, 16) for x in re.findall(r"spu_link\(0x([0-9A-Fa-f]+)\)", text))
    rets |= set(int(x, 16) for x in re.findall(r"spu_drain_call\(ctx, 0x([0-9A-Fa-f]+)\)", text))
    ents = sorted(set(a for a, f in tab
                      if int(f, 16) == a and not (a & 3) and a not in rets and a not in SERVICE and lsa <= a < lsa + size
                      and f in have))
    first = text.find('#include "spu_recomp.h"')
    heads = re.search(r"^SPU_SV void gt5_%s_spu_func_" % image, text, re.M)
    if not ents or first < 0 or not heads:
        return text, 0, 0
    d = f"gt5_{image}_dbi"
    disp, dchk = f"gt5_{image}_direct_bi_sv", f"gt5_{image}_direct_bi_check_sv"
    call, cchk = f"gt5_{image}_direct_call_sv", f"gt5_{image}_direct_call_check_sv"
    site_re = re.compile(r"ctx->pc = spu_w0\((r\d+)\); g_spu_trampoline_fn = spu_indirect_branch; return;")
    text, sites = site_re.subn(
        lambda m: (f"ctx->pc = spu_w0({m.group(1)}); {{ const int _db = {d}.mode; "
                   f"if (__builtin_expect(_db == 1, 1)) {{ __attribute__((musttail)) return {disp}(ctx); }} "
                   f"if (_db == 2) {{ __attribute__((musttail)) return {dchk}(ctx); }} }} "
                   "g_spu_trampoline_fn = spu_indirect_branch; return;"), text)
    call_old = "ctx->pc = _tg; ctx->host_depth++; spu_indirect_branch(ctx);"
    calls = text.count(call_old)
    text = text.replace(call_old, f"ctx->pc = _tg; ctx->host_depth++; {{ const int _db = {d}.mode; "
                                  f"if (__builtin_expect(_db == 1, 1)) {call}(ctx); else if (_db == 2) {cchk}(ctx); "
                                  "else spu_indirect_branch(ctx); }")
    decl = ("\n/* spu_native_patch.py --direct-bi: a branch or call to a register holding one of this image's entries goes\n"
            " * there directly when the dispatcher would choose the same (src/native/gt5_direct_bi.h) */\n"
            '#include "gt5_direct_bi.h"\n'
            f"static gt5_dbi_image {d};\n"
            f"SPU_SV void {disp}(spu_context* ctx);\nSPU_SV void {dchk}(spu_context* ctx);\n"
            f"SPU_SV void {call}(spu_context* ctx);\nSPU_SV void {cchk}(spu_context* ctx);\n"
            + ("int spu_pm_service(spu_context* ctx);   /* spu_channels.c */\n" if pm else ""))
    # The policy module (n_static, 22 Nov 2026) calls the SPURS kernel's two services through the kernel context
    # (`lqa $r2, 0x1E0; bisl $r0, $r2`: exitToKernel 0x9C0, selectWorkload 0x9D0). The dispatcher serves them
    # with spu_pm_service after nothing but its interrupt-return check, which only acts while an interrupt's
    # registers are saved: so a call there is served directly in a policy-module run with none saved.
    svc = ("    if (__builtin_expect((ctx->pc == 0x9C0u || ctx->pc == 0x9D0u) && ctx->policy_mode && !ctx->irq_saved, 0) &&\n"
           "        spu_pm_service(ctx)) return;\n") if pm else ""
    # The policy module's interrupt handler calls the register save / restore stub the job manager writes at
    # 0x3FEC0 (`brsl $r79, 0x3FEC0`: the lift has a function there that only hands the address to the
    # dispatcher, which runs the stub natively). n_jobmgr, 22 Nov 2026: the stub runs right there, with the
    # dispatcher's result (ctx->pc = its return, the trampoline set: the waiting drain takes it), where the
    # dispatcher's own checks before it could not act (gt5_dbi_step_ok: not the interrupt-return point, no
    # interrupt pending, not a first step); else the dispatcher as before.
    nstub = 0
    if pm:
        stub_re = re.compile(r"(SPU_SV void gt5_%s_spu_func_0003FEC0_sv\(spu_context\* ctx\) \{\r?\n    )"
                             r"ctx->pc = 0x3FEC0u; g_spu_trampoline_fn = spu_indirect_branch; return;" % image)
        text, nstub = stub_re.subn(
            lambda m: m.group(1) + (f"ctx->pc = 0x3FEC0u; if (__builtin_expect({d}.mode != 0, 1) && ctx->policy_mode && "
                                    "gt5_dbi_step_ok(ctx)) (void)spu_wws_irq_stub_direct(ctx); "
                                    "g_spu_trampoline_fn = spu_indirect_branch; return;"), text)
    pos = heads.start()
    text = text[:pos] + decl + text[pos:]
    rows = ",\n".join(f"    {{ 0x{a:X}u, gt5_{image}_spu_func_{a:08X} }}" for a in ents)
    bcases = "\n".join(f"            case 0x{a:X}u: __attribute__((musttail)) return gt5_{image}_spu_func_{a:08X}_sv(ctx);" for a in ents)
    ccases = "\n".join(f"            case 0x{a:X}u: gt5_{image}_spu_func_{a:08X}_sv(ctx); return;" for a in ents)
    lo, hi = ents[0], ents[-1] + 4
    # n_jobmgr, 22 Nov 2026: a target outside this image's entries goes on to the image the dispatcher would
    # resolve it in (gt5_dbi_route: a WWS job's call of the job manager's API, the manager's call of a job),
    # through that image's own switch and confirmation; anything else is the dispatcher's, as before.
    route = (f"        const gt5_dbi_image* _r = gt5_dbi_route(ctx, {kind});\n"
             "        if (_r) {\n"
             "            ctx->pc = _raw;\n"
             "            if (_r->mode == 1) { %s }\n"
             "            if (_r->mode == 2) { %s }\n"
             "        }\n")
    text += (f"\n/* spu_native_patch.py --direct-bi: this image's entries (image {iid}, "
             + (f"resident code at 0x{lsa:X}+0x{size:X}" if kind == 1 else "the context's own image") + ") */\n"
             f"static const gt5_dbi_ent {d}_tab[] = {{\n{rows}\n}};\n"
             f"static gt5_dbi_image {d} = {{ .mode = 0, .name = \"{image}\", .image_id = {iid}, .kind = {kind}, "
             f".lsa = 0x{lsa:X}u, .size = 0x{size:X}u, .lo = 0x{lo:X}u, .hi = 0x{hi:X}u, .tab = {d}_tab, .n = {len(ents)}u, "
             f".branch_sv = {disp}, .branch_chk_sv = {dchk}, .call_sv = {call}, .call_chk_sv = {cchk} }};\n"
             f"__attribute__((constructor)) static void {d}_init(void) {{ gt5_dbi_register(&{d}); }}\n"
             "/* a branch: ctx->pc holds the target */\n"
             f"SPU_SV void {disp}(spu_context* ctx) {{\n"
             "    const uint32_t _raw = ctx->pc;\n"
             "    ctx->pc = _raw & SPU_LS_MASK;   /* as the dispatcher does first (static2_spu 4b) */\n"
             f"    if (__builtin_expect(ctx->pc - 0x{lo:X}u < 0x{hi - lo:X}u, 1)) {{\n"
             f"        if (__builtin_expect(gt5_dbi_ready(ctx, &{d}), 1)) {{\n"
             "            switch (ctx->pc) {\n" + bcases + "\n            default: GT5_DBI_LK(ctx->pc, 5); break;\n            }\n        }\n"
             "    } else {\n"
             + route % ("__attribute__((musttail)) return _r->branch_sv(ctx);", "__attribute__((musttail)) return _r->branch_chk_sv(ctx);")
             + "    }\n"
             "    ctx->pc = _raw;\n"
             "    g_spu_trampoline_fn = spu_indirect_branch;\n}\n"
             f"SPU_SV void {dchk}(spu_context* ctx) {{\n"
             "    const uint32_t _raw = ctx->pc;\n"
             "    ctx->pc = _raw & SPU_LS_MASK;\n"
             f"    if (gt5_dbi_ready(ctx, &{d}) && !gt5_dbi_check(ctx, &{d})) {{ ctx->pc = _raw; g_spu_trampoline_fn = spu_indirect_branch; return; }}\n"
             "    ctx->pc = _raw;\n"
             f"    __attribute__((musttail)) return {disp}(ctx);\n}}\n"
             "/* a call (host_depth already counted): the entry's function as the dispatcher's fast path calls it */\n"
             f"SPU_SV void {call}(spu_context* ctx) {{\n"
             "    const uint32_t _raw = ctx->pc;\n"
             "    ctx->pc = _raw & SPU_LS_MASK;   /* as the dispatcher does first (static2_spu 4b) */\n" + svc +
             f"    if (__builtin_expect(ctx->pc - 0x{lo:X}u < 0x{hi - lo:X}u, 1)) {{\n"
             f"        if (__builtin_expect(gt5_dbi_ready_call(ctx, &{d}), 1)) {{\n"
             "            switch (ctx->pc) {\n" + ccases + "\n            default: GT5_DBI_LK(ctx->pc, 5); break;\n            }\n        }\n"
             "    } else {\n"
             + route % ("_r->call_sv(ctx); return;", "_r->call_chk_sv(ctx); return;")
             + "    }\n"
             "    ctx->pc = _raw;\n"
             "    spu_indirect_branch(ctx);\n}\n"
             f"SPU_SV void {cchk}(spu_context* ctx) {{\n"
             "    const uint32_t _raw = ctx->pc;\n"
             "    ctx->pc = _raw & SPU_LS_MASK;\n"
             f"    if (gt5_dbi_ready_call(ctx, &{d}) && !gt5_dbi_check(ctx, &{d})) {{ ctx->pc = _raw; spu_indirect_branch(ctx); return; }}\n"
             "    ctx->pc = _raw;\n"
             f"    __attribute__((musttail)) return {call}(ctx);\n}}\n")
    return text, sites + calls + nstub, len(ents)


_ALL = (1 << 128) - 1       # every register
_RET = -1                    # a plain return (bi $r0)
_KEEP = 3                    # r0 (the link: SPU_RET reads it) and r1 (the stack: an interrupt handler uses it)
_HEAD = re.compile(r"^SPU_SV void (gt5_(\w+?)_spu_func_[0-9A-F]{8}\w*)\(spu_context\* ctx\) \{\r?$", re.M)
_TOK = re.compile(r"\s+|/\*.*?\*/|//[^\n]*", re.S)
_STORE = re.compile(r"ctx->gpr\[(\d+)\] = (?:spu_opq\(r\d+\)|r\d+);")
_LOAD = re.compile(r"r\d+ = ctx->gpr\[(\d+)\];")
_GPR = re.compile(r"ctx->gpr\[(\w+)\]")
_CALLS = re.compile(r"\b([A-Za-z_]\w*)\s*\(\s*ctx\b")
# the runtime's functions generated code calls with the context that neither read nor change a register
_PURE = {"spu_ls_lq", "spu_ls_sq", "spu_ls_lq_fwd", "spu_ls_keq", "spu_rdch", "spu_wrch", "spu_rchcnt", "spu_fscrrd",
         "spu_fscrwr", "spu_drain_call", "spu_img_restore", "SPU_IRQ_PENDING", "gt5_put_words"}


class _Opaque(Exception):
    pass


def _close(s, i, a, b):
    d = 0
    while True:
        c = s[i]
        if c == a:
            d += 1
        elif c == b:
            d -= 1
            if not d:
                return i
        i += 1


class _Func:
    """One lifted function's text from s[i] to s[end] as blocks [events in order, successors (block numbers)]. Events:
    ("s", register, start, end) a store (end 0: it stays), ("g", registers) reads, ("c", function) a call, ("x", function)
    leaves for it (_RET: a plain return; _ALL: for somewhere unknown). _Opaque: a statement this does not know."""
    def __init__(self, s, i, end):
        self.s, self.end, self.blocks, self.labels, self.gotos = s, end, [], {}, []
        self.cur = self.new()
        self.i, self.keep = i, False
        while self.skip() < end:
            self.stmt()
        self.term(_RET)                     # falling off the end: a plain return
        for b, l in self.gotos:
            if l not in self.labels:
                raise _Opaque(l)
            b[1].append(self.labels[l])

    def new(self):
        self.blocks.append([[], []])        # events (in order), successors
        return self.blocks[-1]

    def skip(self):
        while True:
            m = _TOK.match(self.s, self.i)
            if not m:
                return self.i
            self.i = m.end()

    def term(self, what):                   # leaves the function: what = a function's name, _RET, or _ALL
        self.cur[0].append(("x", what))
        self.cur = self.new()

    def stmt(self):
        s, i = self.s, self.skip()
        if s[i] == "{":
            self.i = i + 1
            while s[self.skip()] != "}":
                self.stmt()
            self.i += 1
            return
        if s.startswith("if (SPU_IRQ_LATER(ctx)) {", i):       # (never)
            self.i = _close(s, i + 24, "{", "}") + 1
            return
        if s.startswith("if (", i):
            j = _close(s, i + 3, "(", ")")
            self.expr(s[i + 3:j + 1], i)
            before = self.cur
            self.cur = self.new()
            before[1].append(len(self.blocks) - 1)
            self.i = j + 1
            self.keep = "SPU_IRQ_PENDING" in s[i:j] or "event_status" in s[i:j]
            self.stmt()
            self.keep = False
            t_end = self.cur
            self.skip()
            if s.startswith("else", self.i) and not (s[self.i + 4].isalnum() or s[self.i + 4] == "_"):
                self.i += 4
                self.cur = self.new()
                before[1].append(len(self.blocks) - 1)
                self.stmt()
                e_end = self.cur
                self.cur = self.new()
                e_end[1].append(len(self.blocks) - 1)
            else:
                self.cur = self.new()
                before[1].append(len(self.blocks) - 1)
            t_end[1].append(len(self.blocks) - 1)
            return
        m = re.compile(r"(loc_[0-9A-F]+):").match(s, i)
        if m:
            nxt = self.new()
            self.cur[1].append(len(self.blocks) - 1)
            self.cur = nxt
            self.labels[m[1]] = len(self.blocks) - 1
            self.i = m.end()
            return
        m = re.compile(r"goto (loc_[0-9A-F]+);").match(s, i)
        if m:
            self.gotos.append((self.cur, m[1]))
            self.cur = self.new()
            self.i = m.end()
            return
        m = re.compile(r"(?:switch|for|while|do|case|default|asm|__asm__|#)\b|#|\w+:(?!:)").match(s, i)
        if m:
            raise _Opaque(m[0])
        # up to the semicolon
        j = i
        while s[j] != ";":
            if s[j] in "({":
                j = _close(s, j, s[j], ")" if s[j] == "(" else "}")
            elif s[j] == "}":
                raise _Opaque(s[i:j])
            j += 1
        t = s[i:j + 1]
        self.i = j + 1
        m = _STORE.fullmatch(t)
        if m:
            self.cur[0].append(("s", int(m[1]), i, 0 if self.keep else j + 1))
            return
        m = _LOAD.fullmatch(t)
        if m:
            self.cur[0].append(("g", 1 << int(m[1])))
            return
        m = re.fullmatch(r"SPU_DIRECT_SV\(ctx, 0x[0-9A-F]+, (\w+)\);", t)
        if m:
            self.term(m[1])
            return
        if t.startswith("SPU_RET(ctx)"):
            self.term(_RET)
            return
        if t.startswith("SPU_RET_REG(") or re.match(r"(__attribute__\(\(musttail\)\) )?return\b", t):
            self.term(_ALL)
            return
        m = re.fullmatch(r"g_spu_trampoline_fn = (\w+);", t)
        if m:
            r = re.compile(r"\s*return;").match(s, self.i)
            if not r:
                raise _Opaque(t)
            self.i = r.end()
            self.term(m[1])
            return
        m = re.fullmatch(r"(gt5_\w+_spu_func_\w+)\(ctx\);", t)
        if m:
            self.cur[0].append(("c", m[1]))
            return
        self.expr(t, i)

    def expr(self, t, i):
        g = 0
        for m in _GPR.finditer(t):
            g |= 1 << int(m[1]) if m[1].isdigit() else _ALL
        for m in _CALLS.finditer(t):
            if m[1] not in _PURE:
                g = _ALL
        if re.search(r"[(,]\s*&?ctx\s*[,)]", _CALLS.sub("(", t)):
            g = _ALL                        # the context handed on in another way
        if re.search(r"\b[A-Z][A-Z0-9_]*\(", t) and re.search(r"\bSPU_(?!IRQ_PENDING\(|LS_MASK\b)[A-Z0-9_]+\(", t):
            g = _ALL                        # a macro this does not know
        if g:
            self.cur[0].append(("g", g))


def transform_dead_stores(text, image):
    """(text without the register stores nothing reads, how many there were, how many went, functions not understood)"""
    funcs, opaque = {}, 0
    for m in _HEAD.finditer(text):
        if m[2] != image:
            continue
        end = text.index("\n}", m.end())
        f = None
        if m[1] in funcs:                   # two definitions of one name: neither is looked into
            opaque += 1
        elif "_orig" not in m[1]:           # not a native's own fallback (its compare mode looks at every register)
            try:
                f = _Func(text, m.end(), end)
            except (_Opaque, IndexError):
                opaque += 1
        funcs[m[1]] = f

    def entry(name):
        f = funcs.get(name)
        if f is None and not name.endswith("_sv"):      # the thunk the dispatcher calls: NAME calls NAME_sv
            f = funcs.get(name + "_sv")
            name += "_sv"
        return name if f is not None else None
    # Two needs per function, both at its entry: live[0] = what it reads itself, live[1] = that and what it hands
    # through to whoever it returns to (a return needs every register there: its caller may be anybody). A call
    # needs what the callee reads, and of what the callee hands through the part this caller reads afterwards.
    # One pass over a function therefore carries the pair (reads, reads or hands through).
    users, live, work = {}, {}, []

    def step(ev, a0, a1):
        for e in reversed(ev):
            k = e[0]
            if k == "s":
                m = ~(1 << e[1]); a0 &= m; a1 &= m
            elif k == "g":
                a0 |= e[1]; a1 |= e[1]
            elif k == "c":
                l0, l1 = live[e[1]] if e[1] else (_ALL, _ALL)
                a0 = l0 | (l1 & a0); a1 = l0 | (l1 & a1)
            elif k == "x":
                a0, a1 = live[e[1]] if e[1] else (_ALL, _ALL)
            else:                           # "r": a return
                a0, a1 = _KEEP, _ALL
        return a0, a1

    for n, f in funcs.items():
        if f is None:
            continue
        live[n] = (0, 0)
        for ev, succ in f.blocks:
            for k, e in enumerate(ev):
                if e[0] in "cx" and e[1] is not _RET:
                    w = entry(e[1]) if isinstance(e[1], str) else None
                    ev[k] = (e[0], w)
                    if w:
                        users.setdefault(w, set()).add(n)
                elif e[0] == "x":
                    ev[k] = ("r",)
        f.inn = [(0, 0)] * len(f.blocks)
        work.append(n)
    queued = set(work)
    while work:
        n = work.pop(); queued.discard(n)
        f = funcs[n]; inn, changed = f.inn, True
        while changed:
            changed = False
            for b in range(len(inn) - 1, -1, -1):
                ev, succ = f.blocks[b]
                a0 = a1 = 0
                for x in succ:
                    a0 |= inn[x][0]; a1 |= inn[x][1]
                v = step(ev, a0, a1)
                if v != inn[b]:
                    inn[b] = v; changed = True
        if inn[0] != live[n]:
            live[n] = inn[0]
            for u in users.get(n, ()):
                if u not in queued:
                    queued.add(u); work.append(u)
    cut, total = [], 0
    for n, f in funcs.items():
        if f is None:
            continue
        for ev, succ in f.blocks:
            a0 = a1 = 0
            for x in succ:
                a0 |= f.inn[x][0]; a1 |= f.inn[x][1]
            for e in reversed(ev):
                if e[0] == "s":
                    total += 1
                    if e[3] and not (a1 >> e[1] & 1) and not (_KEEP >> e[1] & 1):
                        cut.append((e[2], e[3]))
                a0, a1 = step((e,), a0, a1)
    cut.sort()
    out, p = [], 0
    for i, j in cut:
        out.append(text[p:i]); p = j + (text[j] == " ")
    out.append(text[p:])
    return "".join(out), total, len(cut), opaque


# ---- register stores before a jump, a call or a return that no way on reads (--return-stores) ----
_MANAGER = "j75BFE68A"       # the WWS job manager these two were worked out for (its own instructions; the name is their hash)
_MANAGER_READS = sum(1 << k for k in (0, 1, 3, 4, 5, 6, 80, 81))            # its functions a job can call, of the job's registers
_AFTER_JOB = sum(1 << k for k in (0, 1, 3, 4, *range(80, 128)))             # once a job came back; and the next job: "next"
_AT = re.compile(r"loc_([0-9A-F]{8}):|spu_drain_call\(ctx, 0x([0-9A-F]+)\)|_func_([0-9A-F]{8})\w*\(spu_context\* ctx\) \{")
_BY_REG = re.compile(r"ctx->pc = spu_w0\(r(\d+)\);|_tg = spu_w0\(r(\d+)\);")
_JUMP_REG = re.compile(r"\{ const int _db = \w+\.mode; if \(__builtin_expect\(_db == 1, 1\)\) \{ __attribute__\(\(musttail\)\) return \w+_direct_bi_sv\(ctx\); \} "
                       r"if \(_db == 2\) \{ [^}]*\} \} g_spu_trampoline_fn = spu_indirect_branch; return;")
_CALL_REG = re.compile(r"\{ const int _db = \w+\.mode; if \(__builtin_expect\(_db == 1, 1\)\) \w+_direct_call_sv\(ctx\); "
                       r"else if \(_db == 2\) \w+\(ctx\); else spu_indirect_branch\(ctx\); \}")
_DRAIN = re.compile(r"spu_drain_call\(ctx, 0x([0-9A-F]+)\);")
_RET_REG = re.compile(r"SPU_RET_REG\(ctx, (\d+)\);")
_STOP = re.compile(r"spu_(?:stop|halt)\(ctx\); return;")
_OWN = re.compile(r"(?<!->)\b(?:r|_u)(\d+)\b")
_SET = re.compile(r"(r|_u)(\d+) = (.*);", re.S)
_OUT = re.compile(r"(\bspu_\w+_lz\([^()&;]*), &_u\d+\)")       # (their last argument is only written)


class _RFunc(_Func):
    """As _Func, but the events are about the program's own registers: a register taken from the context or put there is the
    same register, not a use of it. ("g", registers) the statement reads them, ("k", register) sets it, "s" as before,
    ("c", function), ("r", site) a call, one through a register, ("d", address) where the program goes on behind a call;
    leaving: ("x", function), ("x", _RET), ("j", site) a jump through a register. site: (the last address the text names
    before it, the register)."""
    def site(self, i):
        b = self.s.rfind("\nSPU_SV void ", 0, i)
        a = None
        for m in _AT.finditer(self.s, b, i):
            a = int(m[1] or m[2] or m[3], 16)
        r = [m[1] or m[2] for m in _BY_REG.finditer(self.s, max(b, i - 6000), i)][-1]
        return a, int(r)

    def stmt(self):
        s, i = self.s, self.skip()
        m = _JUMP_REG.match(s, i)
        if m:
            self.i = m.end()
            self.cur[0].append(("j", self.site(i)))
            self.cur = self.new()
            return
        m = _CALL_REG.match(s, i)
        if m:
            self.i = m.end()
            self.cur[0].append(("r", self.site(i)))
            return
        m = _DRAIN.match(s, i)
        if m:
            self.i = m.end()
            self.cur[0].append(("d", int(m[1], 16)))
            return
        m = _RET_REG.match(s, i)
        if m:
            self.i = m.end()
            self.cur[0].append(("g", 1 << int(m[1])))
            self.term(_RET)
            return
        m = _STOP.match(s, i)
        if m:                               # (the runtime notes the stop and goes on behind the call, as a return does)
            self.i = m.end()
            self.term(_RET)
            return
        if s.startswith("if (ctx->irq_saved && (g_gt5_direct_bi == 0 ||", i):       # back from an interrupt: the same address
            j = _close(s, i + 3, "(", ")")
            self.i = _close(s, s.index("{", j), "{", "}") + 1
            return
        m = _LOAD.match(s, i)
        if m:
            if not m[0].startswith(f"r{m[1]} ="):
                raise _Opaque(m[0])
            self.i = m.end()
            return
        m = _STORE.match(s, i)
        if m and m[0] not in (f"ctx->gpr[{m[1]}] = r{m[1]};", f"ctx->gpr[{m[1]}] = spu_opq(r{m[1]});"):
            raise _Opaque(m[0])
        super().stmt()

    def term(self, what):
        if what == _ALL:
            raise _Opaque("leaves for somewhere unknown")
        super().term(what)

    def expr(self, t, i):
        if t.startswith("u128 ") and "=" not in t:
            return
        m, n = _SET.fullmatch(t), None
        if m:
            n, t = int(m[2]), m[3]
            if t in (f"ctx->gpr[{n}]", f"r{n}"):        # its own copy
                return
        g = 0
        for x in _OWN.findall(_OUT.sub(r"\1)", t)):
            g |= 1 << int(x)
        if g:
            self.cur[0].append(("g", g))
        super().expr(t, i)
        if m and m[1] == "r":
            self.cur[0].append(("k", n))


def _places(funcs):
    """a short name for the set of addresses that have a function of their own in a lifted text"""
    import hashlib
    return hashlib.sha1(" ".join(sorted(n[-11:-3] for n in funcs if re.search(r"_func_[0-9A-F]{8}_sv$", n))).encode()).hexdigest()[:12]


def _jump_facts(image, listing, programs, text):
    """What src/native/spu_jumps.txt knows about this program (programs/<image>.bin, found by its content; another version
    of the game may have it under another name) as it was lifted into these functions, or None: {"words": its instructions, "base", "entry",
    "held": functions whose address it holds, "back": [(function, address it comes back to)], "at": {jump: targets},
    "next": what the next job may read of the registers nobody set for it,
    "reads": {jump to code that was not lifted: registers read there}, "after": [(function that code calls, registers read
    after it)], "unreached": functions no way through the program leads to (data the lifter took for code)}"""
    import hashlib
    import os
    import struct
    try:
        blob = open(os.path.join(programs, image + ".bin"), "rb").read()
        lines = open(listing, encoding="utf-8").read().splitlines()
    except OSError:
        return None
    sha, f, known = hashlib.sha1(blob).hexdigest(), None, False
    for line in lines:
        w = line.split("#", 1)[0].split()
        if w[:1] == ["program"]:
            if f:
                break
            if w[2] == sha and not known:
                known, funcs = True, _places([m[1] for m in _HEAD.finditer(text) if m[2] == image])
            if w[2] == sha and w[5] == funcs:
                f = {"base": int(w[3], 16), "entry": int(w[4], 16), "held": [], "back": [], "at": {}, "next": _ALL, "reads": {}, "after": [], "unreached": []}
        elif w and f:
            if w[0] == "unreached":         # (a-b: every instruction from a to b)
                for x in w[1:]:
                    a, _, b = x.partition("-")
                    f["unreached"] += range(int(a, 16), int(b or a, 16) + 4, 4)
                continue
            v = [int(x, 16) for x in w[1:]]
            if w[0] == "held":
                f["held"] += v
            elif w[0] == "back":
                f["back"].append((v[0], v[1]))
            elif w[0] == "next":
                f["next"] = v[0]
            elif w[0] == "at":
                f["at"].setdefault(v[0], []).extend(v[1:])
            elif w[0] == "reads":
                f["reads"][v[0]] = v[1]
            elif w[0] == "after":
                f["after"].append((v[0], v[1]))
            else:
                raise ValueError(line)
    if known and not f:
        raise ValueError("lifted into other functions than spu_jumps.txt was made for: tools/jumpfacts.py makes it anew")
    if f:
        f["words"] = struct.unpack(">%dI" % (len(blob) // 4), blob[:len(blob) // 4 * 4])
    return f


def _program(text, image):
    """the lifted functions of an image: name -> _RFunc"""
    funcs = {}
    for m in _HEAD.finditer(text):
        if m[2] == image:
            if m[1] in funcs or "_orig" in m[1] or "_lifted_" in text[m.start():m.end()]:
                raise ValueError(m[1])
            funcs[m[1]] = _RFunc(text, m.end(), text.index("\n}", m.end()))
    return funcs


def _return_stores(funcs, facts):
    """(per function: registers it reads itself, those and the ones it leaves alone on some way to its return, registers
    read after its return; and the stores nobody reads: (start, end, register))"""
    at = {int(n[-11:-3], 16): n for n in funcs if re.search(r"_func_[0-9A-F]{8}_sv$", n)}
    held = [at[a] for a in facts["held"]]
    words, base = facts["words"], facts["base"]

    def jump(site, call):
        """the address of the jump (bi, biz, binz, bihz, bihnz) or call (bisl) through this register"""
        a, r = site
        while True:
            w = words[(a - base) >> 2]
            if (w >> 21 in ((0x1A9,) if call else (0x1A8, 0x128, 0x129, 0x12A, 0x12B))) and w >> 7 & 0x7F == r:
                return a
            a += 4

    # what each event means: [functions it goes to, registers read outside the program, may it be outside]
    unlisted = (held, _MANAGER_READS, True)
    idle = {at[a] for a in facts["unreached"]}
    into = {n: 0 for n in funcs}            # how many ways lead to a function
    inside, users = [], {n: set() for n in funcs}

    def to(n, f):
        into[f] += 1
        users[f].add(n)
        return f

    for n, f in funcs.items():
        for lab in f.labels:                # a function for a place inside this one: it comes back to the same callers
            q = at.get(int(lab[4:], 16))
            if q and q != n:
                inside.append((n, q))
                into[q] += 1
        for b, (ev, succ) in enumerate(f.blocks):
            for k, e in enumerate(ev):
                if e[0] == "x" and e[1] == "spu_indirect_branch":       # a branch out of the program: whatever is there
                    ev[k] = ("x", ([], _ALL, True))
                elif e[0] == "c" or e[0] == "x" and e[1] is not _RET:
                    q = e[1] if e[1] in funcs else e[1] + "_sv"
                    ev[k] = (e[0], ([to(n, q)], 0, False))          # (KeyError: another image's: left alone)
                elif e[0] == "d":
                    q = at.get(e[1])
                    ev[k] = ("d", to(n, q)) if q else ("g", 0)      # (no function of its own there: only this text goes on)
                elif e[0] in "jr":
                    a = jump(e[1], e[0] == "r")
                    t = facts["at"].get(a)
                    if t == [a + 4] and a + 4 not in at and words[(a - base) >> 2] >> 21 != 0x1A8:
                        ev.pop()            # taken or not, on to the next instruction: behind the if
                        succ.append(b + 1)
                        break
                    if a in facts["reads"]:
                        ev[k] = ("x", ([], facts["reads"][a], True))
                        continue
                    ev[k] = ("x" if e[0] == "j" else "c", unlisted if t is None else ([to(n, at[x]) for x in t], 0, False))
                    if t is None:
                        for q in held:
                            to(n, q)
        f.order = range(len(f.blocks) - 1, -1, -1)
    own = dict.fromkeys(funcs, 0)           # what a function reads itself ..
    thru = dict.fromkeys(funcs, 0)          # .. and that and what it leaves alone on some way to a return
    after = dict.fromkeys(funcs, 0)         # what is read once it has returned
    for a, m in facts["after"]:
        after[at[a]] = m
        into[at[a]] += 1
    for n in funcs:
        if not into[n] and n not in idle:   # nobody seems to call it
            after[n] = _ALL
    for a in (facts["entry"], *(r for q, r in facts["back"])):
        after[at[a]] = _AFTER_JOB | facts["next"]

    def step(e, a0, a1, a2, r, tell):
        """backwards over one event: (read itself, read or handed on, read with r read after the return)"""
        k = e[0]
        if k == "k":
            m = ~(1 << e[1])
            return a0 & m, a1 & m, a2 & m
        if k == "g":
            return a0 | e[1], a1 | e[1], a2 | e[1]
        if k == "s":
            return a0, a1, a2
        if k == "d":
            q = e[1]
            if tell:
                tell(q, r)
            return a0 | own[q], a1 | thru[q], a2 | own[q] | thru[q] & r
        if e[1] is _RET:
            return _KEEP, _ALL, r | _KEEP
        fs, l0, out = e[1]
        l1 = _ALL if out else 0
        for q in fs:
            l0 |= own[q]
            l1 |= thru[q]
        if k == "c":
            if tell:
                for q in fs:
                    tell(q, a2)
            return l0 | l1 & a0, l0 | l1 & a1, l0 | l1 & a2
        if tell:
            for q in fs:
                tell(q, r)
        return l0, l1, l0 | l1 & r

    def solve(n, r, tell=None):
        f = funcs[n]
        B, inn = f.blocks, [(0, 0, 0)] * len(f.blocks)
        go = True
        while go:
            go = False
            for b in f.order:
                ev, succ = B[b]
                a = (0, 0, 0)
                for x in succ:
                    a = tuple(map(int.__or__, a, inn[x]))
                for e in reversed(ev):
                    a = step(e, *a, r, None)
                if a != inn[b]:
                    inn[b] = a
                    go = True
        if tell:
            for ev, succ in B:
                a = (0, 0, 0)
                for x in succ:
                    a = tuple(map(int.__or__, a, inn[x]))
                for e in reversed(ev):
                    a = step(e, *a, r, tell)
        return inn

    work = set(funcs)
    while work:
        now, work = work, set()
        for n in now:
            v = solve(n, 0)[0]
            if (v[0], v[1]) != (own[n], thru[n]):
                own[n], thru[n] = v[0], v[1]
                work |= users[n]
    work = set(funcs)

    def more(q, m):
        if after[q] | m != after[q]:
            after[q] |= m
            work.add(q)

    while work:
        now, work = work, set()
        for n in now:
            solve(n, after[n], more)
        for n, q in inside:
            more(q, after[n])
        for q, r in facts["back"]:
            more(at[r], after[at[facts["entry"]]])
            more(at[q], own[at[r]] | thru[at[r]] & after[at[r]])
    cut = []

    def look(n):
        f, r = funcs[n], after[n]
        inn = solve(n, r)
        for ev, succ in f.blocks:
            a = (0, 0, 0)
            for x in succ:
                a = tuple(map(int.__or__, a, inn[x]))
            for e in reversed(ev):
                if e[0] == "s" and e[3] and not (a[2] | _KEEP) >> e[1] & 1:
                    cut.append((e[2], e[3], e[1]))
                a = step(e, *a, r, None)

    for n in funcs:
        if n not in idle:
            look(n)
    return own, thru, after, sorted(cut)


def transform_return_stores(text, image, facts, poison=False):
    """(text, stores left out). transform_dead_stores has to take a jump or call through a register and every return for a
    reader of all registers. With the places such jumps can go to known (spu_jumps.txt), the whole program is: what is
    read after a function's return is what its callers read there, whoever they are; a store of a register no way on
    reads goes. poison: 0xDEAD00NN is stored in its place (for tests: it must never show up anywhere else)."""
    cut = _return_stores(_program(text, image), facts)[3]
    out, p = [], 0
    for i, j, r in cut:
        out.append(text[p:i])
        if poison:
            out.append(f"spu_poison(ctx, {r}); ")
        p = j + (text[j] == " ")
    out.append(text[p:])
    text = "".join(out)
    if poison and cut:
        i = text.index("\nSPU_SV ")
        text = (text[:i] + "\nstatic inline void spu_poison(spu_context* c, uint32_t n) { for (int i = 0; i < 4; i++) "
                "c->gpr[n]._u32[i] = 0xDEAD0000u | n; }" + text[i:])
    return text, len(cut)


def transform_job_call(text):
    """The WWS job manager calls its jobs at one place (`bisl r0,r5` at 0x327C, back at 0x3280). Just before, its registers are
    kept (spu_job_call_save), and where it runs on, that is over (spu_job_call_done): a job that can't go on is given up and the
    manager continues (runtime/spu/spu_channels.c, spu_job_give_up). Returns the text and the number of places changed, 2 or 0."""
    call = re.compile(r"r0 = spu_link\(0x3280\);[^\n]*? ctx->pc = _tg; (?=ctx->host_depth\+\+;)")
    back = re.compile(r"SPU_SV void gt5_" + _MANAGER + r"_spu_func_00003280_sv\(spu_context\* ctx\) \{\r?\n")
    if len(call.findall(text)) != 1 or len(back.findall(text)) != 1:
        return text, 0
    text = call.sub(lambda m: m[0] + "spu_job_call_save(ctx); ", text)
    return back.sub(lambda m: m[0] + "        spu_job_call_done(ctx);\n", text), 2


def _or_as_it_was(transform, text, done, nothing=0):
    """a transform that only makes the code faster: when it trips over a text it does not know, the text stays as it was"""
    try:
        return transform(text)
    except Exception as e:                      # (the build must not stop for it)
        done.append(f"{transform.__name__} left out ({type(e).__name__}: {e})")
        return text, nothing


def main():
    args = sys.argv[1:]
    jobs_c = None
    if "--direct-bi" in args:
        i = args.index("--direct-bi")
        jobs_c = args[i + 1]
        del args[i:i + 2]
    dead = "--dead-stores" in args
    if dead:
        args.remove("--dead-stores")
    returns = None
    poison = "--poison" in args
    if poison:
        args.remove("--poison")
    if "--return-stores" in args:
        i = args.index("--return-stores")
        returns = args[i + 1:i + 3]
        del args[i:i + 3]
    src, dst, image = args[:3]
    listings = args[3:]
    text = open(src, encoding="latin-1", newline="").read()
    nl = "\r\n" if "\r\n" in text else "\n"
    tail = []
    for listing in listings:
        for line in open(listing, encoding="utf-8"):
            f = line.split("#", 1)[0].split()
            if len(f) < 4 or f[0] != image:
                continue
            addr, native = f[1].upper().rjust(8, "0"), f[2]
            pure = "pure" in f[4:]
            hooked = "hooked" in f[4:]
            if not hooked and not re.fullmatch(r"[A-Za-z_]\w*", native):
                sys.exit(f"[spu-native] {listing}: {native!r} is not a C identifier")
            old = f"gt5_{image}_spu_func_{addr}_sv"
            new = f"gt5_{image}_lifted_{addr}_sv"
            head = f"SPU_SV void {old}(spu_context* ctx) {{"
            if text.count(head) != 1:
                sys.exit(f"[spu-native] {image}: `{head}` stands {text.count(head)} times in {src}, not once")
            if hooked:
                # The native source defines the old name itself and calls ..._orig_sv for what it leaves.
                text = text.replace(head, f"SPU_SV void gt5_{image}_spu_func_{addr}_orig_sv(spu_context* ctx) {{")
                n_hooked = locals().get("n_hooked", 0) + 1
                continue
            text = text.replace(head, f"SPU_SV void {new}(spu_context* ctx) {{")
            tail += [f"/* native replacement of {image} 0x{addr} (GT5/src/native) */",
                     f"extern void {native}(spu_context* ctx);",
                     f"SPU_SV void {old}(spu_context* ctx) {{",
                     "    const int m = g_gt5_spu_native;",
                     f"    if (m == 1) {{ {native}(ctx); return; }}",
                     (f"    if (m == 2) {{ gt5_spu_native_compare(ctx, {native}, {new}, \"{image}:{addr}\"); return; }}"
                      if pure else "    /* not pure: compare mode runs the lifted function */"),
                     f"    {new}(ctx);",
                     "}"]
    if listings and not tail and not locals().get("n_hooked"):
        sys.exit(f"[spu-native] {' '.join(listings)} has no line for {image}")
    done = []
    if jobs_c:
        text, nirq = transform_irq_fallback(text)
        if nirq:
            done.append(f"{nirq} interrupt fallbacks narrowed")
        text, nfill = transform_fill_loops(text)
        if nfill:
            done.append(f"{nfill} filling loops done at once")
        text, ndiv = _or_as_it_was(transform_divisions, text, done)
        if ndiv:
            done.append(f"{ndiv} 64-bit divisions")
        text, nput = _or_as_it_was(transform_put_words, text, done)
        if nput:
            done.append(f"{nput} loops of small PUTs done at once")
        info = image_info(jobs_c, image)
        if info:
            text, n, ne = transform_direct_bi(text, image, info)
            done.append(f"direct branches: {n} dispatcher branches and calls, {ne} entries")
        else:
            done.append("no direct branches (not a WWS job's code or the job manager)")
    if tail:
        text += nl + '#include "spu_native.h"' + nl + nl.join(tail) + nl
    if jobs_c:
        text, (n, nlater) = _or_as_it_was(transform_irq_tests, text, done, (0, 0))
        if nlater:
            done.append(f"{nlater} of {n} interrupt tests left to the next one")
    if dead:
        text, n, ncut, nopq = transform_dead_stores(text, image)
        done.append(f"{ncut} of {n} register stores nothing reads left out"
                    + (f", {nopq} function(s) not understood and left alone" if nopq else ""))
    if returns and jobs_c and not listings:
        def return_stores(x):
            facts = _jump_facts(image, *returns, x)
            if not facts or _MANAGER not in open(jobs_c, encoding="utf-8", errors="replace").read():
                return x, 0
            return transform_return_stores(x, image, facts, poison)
        text, nret = _or_as_it_was(return_stores, text, done)
        if nret:
            done.append(f"{nret} more nobody reads after a jump or a return" + (" (POISONED: a test build)" if poison else ""))
    if image == _MANAGER:
        text, ncall = _or_as_it_was(transform_job_call, text, done)
        done.append("a job that can't go on goes back to the manager" if ncall else "THE CALL OF THE JOBS WAS NOT FOUND")
    if jobs_c:                                  # (last: the stores the passes above leave out are in the loops' way)
        text, nwl = _or_as_it_was(transform_word_loops, text, done)
        if nwl:
            done.append(f"{nwl} loops of word writes")
    same = write_if_changed(dst, text)
    print(f"[spu-native] {image}: {len(tail) // 8 + locals().get('n_hooked', 0)} function(s) switched"
          + (f", {', '.join(done)}" if done else "") + (" (unchanged)" if same else ""))


def write_if_changed(dst, text):
    """Write the copy only when its text changed, and whole: a new file beside it, then renamed over it.

    The copy unchanged keeps its time, so the build (restat) leaves its object alone: a change to
    natives.txt, spu_jobs.c or this script no longer recompiles all 43 copies, only those whose text it
    changes. A build stopped while this ran leaves the old copy or the new one, never half of one.
    True when the copy was already this text.
    """
    import os
    try:
        with open(dst, encoding="latin-1", newline="") as f:
            if f.read() == text:
                return True
    except OSError:
        pass
    tmp = dst + ".tmp"
    with open(tmp, "w", encoding="latin-1", newline="") as f:
        f.write(text)
    try:
        os.replace(tmp, dst)
    except OSError:                       # held open elsewhere (a virus scanner): write it in place, as before
        with open(dst, "w", encoding="latin-1", newline="") as f:
            f.write(text)
        try:
            os.remove(tmp)
        except OSError:
            pass
    return False


if __name__ == "__main__":
    main()
