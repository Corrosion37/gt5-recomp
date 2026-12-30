#!/usr/bin/env python3
"""Switch native functions in for lifted PPU functions at build time (no re-lift).

    ppu_native_patch.py <lifted ppu_recomp_NNN.cpp> <patched copy> <ppu_natives.txt>
    ppu_native_patch.py --where <ppu_natives.txt> <generated folder>     (CMake: the files that get a copy)
    ppu_native_patch.py --pin <generated folder> <ADDR8>...               (list lines for these functions)
    ppu_native_patch.py --elf <EBOOT.elf> <ADDR8>:<N>...                  (guest-code pins, see below)
    ppu_native_patch.py --near <EBOOT.elf> <ADDR8>:<N>...                 (the same for a copy that lies a little off)

GT5/src/native/ppu_natives.txt lists the functions, one a line:

    <ADDR8> leaf <sha1>
    <ADDR8> hook:<name> <sha1>
    <ADDR8> wrap:<name> <sha1>
    <ADDR8> hook:<name> elf:<N>:<sha1>
    <ADDR8> wrap:<name> elf:<N>:<sha1>
    <ADDR8> hook:<name> near:<N>:<sha1>
    <ADDR8> wrap:<name> near:<N>:<sha1>

`hook:<name>`: the lifted function runs as it is, then gt5_hook_<name>(ctx, r3, r4, r5, r6) (src/gt5_*.cpp) sees
its arguments as they were on entry and its result. `wrap:<name>`: the same, and gt5_pre_<name>(ctx) is asked
first: when it answers non-zero it has done the function's work and the lifted function and the hook do not run.
A hook or wrap leaves the lifted code as it is, so it can also be pinned to the game's own code instead of the
lifted text: `elf:<N>:<sha1>` is the SHA-1 of the N instruction words (big-endian, as in the file) from <ADDR8> in
the executable the lift was made from (GT5/input/EBOOT.elf beside GT5/generated). Two copies of the game with the
same code there can lift it to different text (North America 2.11 and Europe 2.11: the lifter finds a few other
function starts elsewhere, and the text of a function changes with them), and the text pin then leaves the hook
out. Several lines may name one address: the first that matches is used. Each hook and wrap that is built in says
so at start-up (gt5_ppu_hook_note, src/gt5_carstats.cpp), so a module can tell whether its hooks are in the build.

`near:<N>:<sha1>` is for a copy of the game with the same code as a known one, a few bytes further on or back in places
(Japan's 2.11 beside Europe's: 4 bytes back over a long stretch). The N words are hashed as for `elf:`, but how far a
`b` or `bl` goes is left out (a call from one stretch to another differs in just that), and they may stand up to
NEAR_BYTES before or after <ADDR8>. The hook goes to where they are, if that is exactly one place; none or two: left
out. These lines count only in a copy that is as good as the known one: a quarter of them must fit at their very
address (Japan's 2.11: more than half; the other releases: none, their hooks have lines of their own). The words must hold
nothing that moves by itself, such as the address of read-only data, and be enough to tell the function from its
neighbours: a short function's pin goes on past its end. See near_places().

`leaf`: the native form is made from this lift's own text of the function by src/native/gen_ppu_leaf.py
(its registers held in C locals; see there). <sha1> is the SHA-1 of the lifted function's text (its
`void func_<ADDR8>(ppu_context* ctx) {` line to its closing brace, LF line ends) the native was proven
on: a function whose text is another (another release or update, another lifter) stays lifted, and so
does one the generator turns away; the build says which and why.

In the copy, the lifted definition is renamed `func_<ADDR8>_lifted` and a function with the old name is
added that picks one at run time (GT5_PPU_NATIVE: 1 = native, the default; 0 = lifted; 2 = compare: the
native's compare form on a copy of the registers with its stores held back, then the lifted function for
real, registers and stored bytes compared, the first differences logged). Every caller, the function
table and the trampolines keep the old name, so nothing else changes. src/native/ppu_native.cpp has the
switch, the counters (the "[ppu-native]" log line) and the compare.
"""
import hashlib
import importlib.util
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ELF_PIN = re.compile(r"elf:([0-9]{1,5}):([0-9a-f]{40})")
NEAR_PIN = re.compile(r"near:([0-9]{1,5}):([0-9a-f]{40})")
NEAR_BYTES = 512
_elf_cache = {}


def write_if_changed(dst, text):
    """Write the copy only when its text changed, and whole: a new file beside it, then renamed over it.

    The copy unchanged keeps its time, so the build (restat) leaves its object alone: a change to the list or
    to this script no longer recompiles all 21 copies, only those whose text it changes. A build stopped while
    this ran leaves the old copy or the new one, never half of one. True when the copy was already this text.
    """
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


def elf_for(gdir):
    """The executable a lift was made from: GT5/input/EBOOT.elf beside GT5/generated."""
    return os.path.normpath(os.path.join(os.path.abspath(gdir), "..", "input", "EBOOT.elf"))


def elf_segments(path):
    """The loaded parts of a 64-bit big-endian ELF: [(address, bytes)]; [] when there is no such file."""
    if path not in _elf_cache:
        segs = []
        try:
            d = open(path, "rb").read()
            if d[:4] == b"\x7fELF" and d[4] == 2 and d[5] == 2:
                phoff, = struct.unpack(">Q", d[0x20:0x28])
                phentsize, phnum = struct.unpack(">HH", d[0x36:0x3A])
                for i in range(phnum):
                    o = phoff + i * phentsize
                    typ, _flags, off, vaddr, _paddr, filesz = struct.unpack(">IIQQQQ", d[o:o + 40])
                    if typ == 1 and filesz:
                        segs.append((vaddr, d[off:off + filesz]))
        except OSError:
            pass
        _elf_cache[path] = segs
    return _elf_cache[path]


def elf_sha1(path, addr, n):
    """SHA-1 of n instruction words from addr in the ELF, or None when they are not in it."""
    for vaddr, blob in elf_segments(path):
        if vaddr <= addr and addr + 4 * n <= vaddr + len(blob):
            return hashlib.sha1(blob[addr - vaddr:addr - vaddr + 4 * n]).hexdigest()
    return None


def near_places(path, addr, n, sha, reach=NEAR_BYTES):
    """Where within `reach` bytes of addr the n words with this near: hash stand, in the ELF's code."""
    for vaddr, blob in elf_segments(path)[:1]:
        lo, hi = max(vaddr, addr - reach), min(vaddr + len(blob) - 4 * n, addr + reach)
        if lo > hi:
            continue
        words = struct.unpack(f">{(hi - lo) // 4 + n}I", blob[lo - vaddr:hi - vaddr + 4 * n])
        # opcode 18 is b, ba, bl, bla: its 24 bits of "how far" are not looked at.
        b = struct.pack(f">{len(words)}I", *(w & 0xFC000003 if w >> 26 == 18 else w for w in words))
        return [lo + o for o in range(0, hi - lo + 4, 4) if hashlib.sha1(b[o:o + 4 * n]).hexdigest() == sha]
    return []


def near_sha1(path, addr, n):
    """The near: hash of n words at addr, or None when they are not in the ELF."""
    for vaddr, blob in elf_segments(path)[:1]:
        if vaddr <= addr and addr + 4 * n <= vaddr + len(blob):
            words = struct.unpack(f">{n}I", blob[addr - vaddr:addr - vaddr + 4 * n])
            return hashlib.sha1(struct.pack(f">{n}I", *(w & 0xFC000003 if w >> 26 == 18 else w for w in words))).hexdigest()
    return None


def placed(lines, elf):
    """The lines with every near: one at the address its words have in this executable.

    Left out: all of them when the executable is not as good as the one they were made from (see above), and each one
    whose words are nowhere near or in more than one place.
    """
    near = [(int(a, 16), k, p, NEAR_PIN.fullmatch(p)) for a, k, p in lines if NEAR_PIN.fullmatch(p)]
    if not near:
        return lines
    out = [x for x in lines if not NEAR_PIN.fullmatch(x[2])]
    if 4 * sum(near_sha1(elf, a, int(m.group(1))) == m.group(2) for a, k, p, m in near) < len(near):
        return out
    for a, k, p, m in near:
        at = near_places(elf, a, int(m.group(1)), m.group(2))
        if len(at) == 1:
            out.append((f"{at[0]:08X}", k, p))
    return out


def unpinned(gen, ftext, addr, pin, elf):
    """None when the function is the one the line was made for; else why not."""
    if NEAR_PIN.fullmatch(pin):
        return None                        # placed() has looked: these are its words
    m = ELF_PIN.fullmatch(pin)
    if m:
        if elf_sha1(elf, int(addr, 16), int(m.group(1))) == m.group(2):
            return None
        return "the game's code there is not the one the hook was made for"
    if gen.fn_sha1(ftext) == pin:
        return None
    return "its lifted text is not the one the native was proven on"


def by_address(lines):
    """The lines grouped by address, in the order the addresses first appear: [(addr, [(kind, pin), ...])]."""
    order, groups = [], {}
    for addr, kind, pin in lines:
        if addr not in groups:
            groups[addr] = []
            order.append(addr)
        groups[addr].append((kind, pin))
    return [(a, groups[a]) for a in order]


def load_gen(listing):
    path = os.path.join(os.path.dirname(os.path.abspath(listing)), "gen_ppu_leaf.py")
    if not os.path.exists(path):
        path = os.path.join(HERE, "..", "src", "native", "gen_ppu_leaf.py")
    spec = importlib.util.spec_from_file_location("gen_ppu_leaf", path)
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def read_list(listing):
    out = []
    for n, line in enumerate(open(listing, encoding="utf-8"), 1):
        f = line.split("#", 1)[0].split()
        if not f:
            continue
        if len(f) != 3 or not (f[1] == "leaf" or re.fullmatch(r"(hook|wrap):[a-z0-9_]+", f[1])) \
                or not re.fullmatch(r"[0-9A-Fa-f]{1,8}", f[0]) \
                or not (re.fullmatch(r"[0-9a-f]{40}", f[2])
                        or (f[1] != "leaf" and (ELF_PIN.fullmatch(f[2]) or NEAR_PIN.fullmatch(f[2])))):
            sys.exit(f"[ppu-native] {listing}:{n}: not `<ADDR8> leaf|hook:<name>|wrap:<name> <sha1>` or "
                     f"`<ADDR8> hook:<name>|wrap:<name> elf|near:<N>:<sha1>`: {line.strip()}")
        out.append((f[0].upper().rjust(8, "0"), f[1], f[2]))
    return out


def hook_text(text, src, listing):
    """The text of a lifted file with its hooks and wraps in, for scripts/ppu_opt.py (which has no use for leaves)."""
    text = patch_text(text, src, listing, [x for x in read_list(listing) if x[1] != "leaf"])[0]
    return text.replace('#include "ppu_native.h"\n', "", 1)     # only the leaves need it


def patch(src, dst, listing):
    text = open(src, encoding="latin-1", newline="").read()
    text, done, kept = patch_text(text, src, listing, read_list(listing))
    same = write_if_changed(dst, text)
    msg = f"[ppu-native] {os.path.basename(src)}: {len(done)} function(s) native" + (" (unchanged)" if same else "")
    if kept:
        msg += "; stay lifted: " + ", ".join(kept)
    print(msg)


def patch_text(text, src, listing, lines):
    """(the patched text, the addresses done, those left out and why). src names the lift, for its executable."""
    gen = load_gen(listing)
    elf = elf_for(os.path.dirname(os.path.abspath(src)))
    nl = "\r\n" if "\r\n" in text else "\n"
    tail, done, kept = [], [], []
    for addr, pins in by_address(placed(lines, elf)):
        name = f"func_{addr}"
        span = gen.find_function(text, name)
        if not span:
            continue                                   # in another file of this lift
        ftext = text[span[0]:span[1]]
        kind = first_why = None
        for k, p in pins:                              # the first line that matches is used
            why = unpinned(gen, ftext, addr, p, elf)
            if why is None:
                kind, sha = k, p
                break
            first_why = first_why or why
        if kind is None:
            kept.append(f"{addr} ({first_why})")
            continue
        if kind.startswith("hook:") or kind.startswith("wrap:"):
            # A hook: the lifted function runs as it is, then gt5_hook_<name> (src/gt5_*.cpp) sees its arguments
            # (r3-r6 as they were on entry) and its result (ctx->gpr[3]). Every caller still calls the old name.
            # wrap: gt5_pre_<name> is asked first; when it answers non-zero it has done the function's work itself
            # (the result is in place, the registers a function must keep are as they came) and the lifted function
            # and the hook do not run.
            hook = "gt5_hook_" + kind[5:]
            pre = "gt5_pre_" + kind[5:]
            text = text[:span[0]] + ftext.replace(f"void {name}(ppu_context* ctx) {{", f"void {name}_lifted(ppu_context* ctx) {{", 1) \
                + text[span[1]:]
            if kind.startswith("wrap:"):
                tail += [f'extern "C" int {pre}(ppu_context* ctx);']
            tail += [f'extern "C" void {hook}(ppu_context* ctx, uint64_t r3, uint64_t r4, uint64_t r5, uint64_t r6);',
                     f"void {name}(ppu_context* ctx) {{",
                     "    const uint64_t r3 = ctx->gpr[3], r4 = ctx->gpr[4], r5 = ctx->gpr[5], r6 = ctx->gpr[6];"]
            if kind.startswith("wrap:"):
                tail += [f"    if ({pre}(ctx)) return;"]
            tail += [f"    {name}_lifted(ctx);",
                     "    DRAIN_TRAMPOLINE(ctx);",
                     f"    {hook}(ctx, r3, r4, r5, r6);",
                     "}",
                     # Says at start-up that this hook is built in (how: 0 pinned by the lifted text, 1 by the game's
                     # code); src/gt5_carstats.cpp keeps the list (gt5_ppu_hook_in_build).
                     'extern "C" int gt5_ppu_hook_note(const char* name, unsigned addr, int how);',
                     f'static const int gt5_ppu_hook_k_{addr} = gt5_ppu_hook_note("{kind[5:]}", 0x{addr}u, '
                     f'{1 if ":" in sha else 0});',
                     ""]
            done.append(addr)
            continue
        nat, why = gen.generate(ftext.replace("\r\n", "\n"), name, f"gt5_ppu_native_{addr}", f"gt5_ppu_shadow_{addr}")
        if nat is None:
            kept.append(f"{addr} ({why})")
            continue
        text = text[:span[0]] + ftext.replace(f"void {name}(ppu_context* ctx) {{", f"void {name}_lifted(ppu_context* ctx) {{", 1) \
            + text[span[1]:]
        k = f"gt5_ppu_nat_k_{addr}"
        shadow = f"gt5_ppu_shadow_{addr}" if why is None else "nullptr"
        tail += [nat,
                 f"static const int {k} = gt5_ppu_native_register(\"{addr}\", {0 if why is None else 1});",
                 f"void {name}(ppu_context* ctx) {{",
                 "    const int m = g_gt5_ppu_native;",
                 f"    if (__builtin_expect(m == 1, 1)) {{ gt5_ppu_nat_count({k}); gt5_ppu_native_{addr}(ctx); return; }}",
                 f"    if (m == 2) {{ gt5_ppu_native_compare(ctx, {shadow}, {name}_lifted, {k}); return; }}",
                 f"    gt5_ppu_nat_lifted({k});",
                 f"    {name}_lifted(ctx);",
                 "}", ""]
        done.append(addr)
    if tail:
        body = "\n".join(["", "/* ppu_native_patch.py: native forms of the functions GT5/src/native/ppu_natives.txt lists */",
                          '#include "ppu_native.h"', ""] + tail)
        text += body.replace("\n", nl)
    return text, done, kept


def where(listing, gdir):
    gen = load_gen(listing)
    elf = elf_for(gdir)
    listed = read_list(listing)
    lines = placed(listed, elf)
    want = {f"func_{a}": (a, pins) for a, pins in by_address(lines)}
    heads = re.compile(r"^void (func_[0-9A-F]{8})\(ppu_context\* ctx\) \{", re.M)
    files, seen = [], set()
    for fn in sorted(os.listdir(gdir)):
        if not re.fullmatch(r"ppu_recomp_\d+\.cpp", fn):
            continue
        text = open(os.path.join(gdir, fn), encoding="latin-1", newline="").read()
        hit = False
        for m in heads.finditer(text):
            if m.group(1) in want:
                seen.add(m.group(1))
                span = gen.find_function(text, m.group(1))
                addr, pins = want[m.group(1)]
                if span and any(unpinned(gen, text[span[0]:span[1]], addr, p, elf) is None for k, p in pins):
                    hit = True
        if hit:
            files.append(fn)
    sys.stdout.write(";".join(files))
    # Code of this release a pin fits, but no function starts there in the lift (the address is a word off): said, or nobody would know.
    for name, (addr, pins) in want.items():
        if name in seen:
            continue
        for kind, p in pins:
            m = ELF_PIN.fullmatch(p)
            if NEAR_PIN.fullmatch(p) or (m and elf_sha1(elf, int(addr, 16), int(m.group(1))) == m.group(2)):
                print(f"ppu_native_patch: {addr} ({kind}) fits this executable, but no function starts there: left out", file=sys.stderr)
                break
    # A copy whose code lies a little off: how many hooks went to another place than the list's, and which found none.
    near = {(k, p): a for a, k, p in listed if NEAR_PIN.fullmatch(p)}
    at = {(k, p): a for a, k, p in lines if NEAR_PIN.fullmatch(p)}
    if at:
        moved = [k for k, a in at.items() if a != near[k]]
        if moved:
            print(f"ppu_native_patch: this copy's code lies a little off the known one: {len(moved)} of {len(near)} hooks moved with it",
                  file=sys.stderr)
        for k in near:
            if k not in at:
                print(f"ppu_native_patch: {near[k]} ({k[0]}): not found near there: left out", file=sys.stderr)


def elf_pins(elf, specs):
    """`<ADDR8> elf:<N>:<sha1>` for each <ADDR8>:<N> (N: the function's instruction words, to its last blr)."""
    for s in specs:
        a, n = s.split(":")
        addr = a.upper().rjust(8, "0")
        sha = elf_sha1(os.path.abspath(elf), int(addr, 16), int(n))
        print(f"{addr} elf:{int(n)}:{sha}" if sha else f"# {addr}: {n} words are not in {elf}")


def near_pins(elf, specs):
    """`<ADDR8> near:<N>:<sha1>` for each <ADDR8>:<N>; refused when the words are not the only such ones near there."""
    for s in specs:
        a, n = s.split(":")
        addr, elf = a.upper().rjust(8, "0"), os.path.abspath(elf)
        sha = near_sha1(elf, int(addr, 16), int(n))
        at = near_places(elf, int(addr, 16), int(n), sha, 2 * NEAR_BYTES) if sha else []
        print(f"{addr} near:{int(n)}:{sha}" if len(at) == 1 else f"# {addr}: {n} words are in {len(at)} places near there")


def pin(gdir, addrs):
    gen = load_gen(os.path.join(HERE, "..", "src", "native", "ppu_natives.txt"))
    want = {"func_" + a.upper().rjust(8, "0") for a in addrs}
    for fn in sorted(os.listdir(gdir)):
        if not re.fullmatch(r"ppu_recomp_\d+\.cpp", fn):
            continue
        text = open(os.path.join(gdir, fn), encoding="latin-1", newline="").read()
        for name in sorted(want):
            span = gen.find_function(text, name)
            if span:
                ftext = text[span[0]:span[1]]
                nat, why = gen.generate(ftext.replace("\r\n", "\n"), name, "n", "s")
                if nat is None:
                    print(f"# {name[5:]} refused: {why}")
                else:
                    print(f"{name[5:]} leaf {gen.fn_sha1(ftext)}" + (f"   # {why}" if why else ""))


def main():
    a = sys.argv[1:]
    if a and a[0] == "--where":
        where(a[1], a[2])
    elif a and a[0] == "--pin":
        pin(a[1], a[2:])
    elif a and a[0] == "--elf" and len(a) >= 3:
        elf_pins(a[1], a[2:])
    elif a and a[0] == "--near" and len(a) >= 3:
        near_pins(a[1], a[2:])
    elif len(a) == 3:
        patch(*a)
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main()
