#!/usr/bin/env python3
"""Switch hand-written native functions in for lifted SPU functions, and take a lifted job image's
branches to its own entries directly, at build time (no re-lift).

    spu_native_patch.py <lifted spu_recomp.c> <patched copy> <image> [<natives list>...] [--direct-bi <spu_jobs.c>] [--dead-stores]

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

A loop that clears memory a word at a time (transform_fill_loops) is done at once but for its last pass.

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
"""


def transform_fill_loops(text):
    """The car job w018CAD00 clears its block of 1280 bytes a word at a time, each pass waiting for the quadword the pass
    before stored: 4 % of a job. All passes but the last are done at once (gt5_fill_words); the interrupt check stays in
    front of them. Every register but the index is set anew by each pass, so the last one leaves them all as they were."""
    def go(m):
        g = m.groupdict()
        if len({g["q"], g["m"], g["t"], g["c"], g["i"]}) != 5 or {g["b"], g["v"], g["e"]} & {g["q"], g["m"], g["t"], g["c"], g["i"]}:
            return m.group(0)                                    # what the loop needs again must not be what it writes
        nl = "\r\n" if "\r\n" in g["head"] else "\n"
        return f"{g['head']}        {g['i']} = gt5_fill_words(_ls, {g['i']}, {g['b']}, {g['v']}, {g['e']});{nl}{g['body']}"
    new = FILL_LOOP.sub(go, text)
    n = new.count(" = gt5_fill_words(_ls, ")
    first = re.search(r"^SPU_SV void gt5_", new, re.M)          # behind the includes
    if not n or not first:
        return text, 0
    helper = "#include <string.h>\n" + FILL_HELPER
    return new[:first.start()] + (helper.replace("\n", "\r\n") if "\r\n" in new else helper) + new[first.start():], n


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
         "spu_fscrwr", "spu_drain_call", "spu_img_restore", "SPU_IRQ_PENDING"}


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
            done.append(f"{nfill} clearing loops done at once")
        info = image_info(jobs_c, image)
        if info:
            text, n, ne = transform_direct_bi(text, image, info)
            done.append(f"direct branches: {n} dispatcher branches and calls, {ne} entries")
        else:
            done.append("no direct branches (not a WWS job's code or the job manager)")
    if tail:
        text += nl + '#include "spu_native.h"' + nl + nl.join(tail) + nl
    if dead:
        text, n, ncut, nopq = transform_dead_stores(text, image)
        done.append(f"{ncut} of {n} register stores nothing reads left out"
                    + (f", {nopq} function(s) not understood and left alone" if nopq else ""))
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
