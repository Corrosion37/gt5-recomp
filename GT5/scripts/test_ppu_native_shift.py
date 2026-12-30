#!/usr/bin/env python3
"""Do the hooks of src/native/ppu_natives.txt land where they should in a copy of the game whose code lies a little off?

    python GT5/scripts/test_ppu_native_shift.py <Europe 2.11's EBOOT.elf> [other releases' EBOOT.elf ...]

The game's files are not in the repository: name the executables you have. Nothing is written.

The Japanese copy with update 2.11 has Europe 2.11's code, but from somewhere below 0x000CC108 to somewhere above
0x004BE604 it lies 4 bytes further back. This makes such copies in memory: one word taken out, one put in further on, every
branch from one stretch to another put right; for several places of both, as nobody here has seen where they are. In each,
every hook with a near: line has to be found, in one place, and that place has to be the one it was moved to. Then, in the
executables themselves: Europe 2.11's near: lines have to say the same as its other lines, in no other release may
any of them count, no hook may be in twice, and the patched text has to be the one without near: lines, byte for byte.
"""
import array
import collections
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.dont_write_bytecode = True
import ppu_native_patch as P      # noqa: E402

LISTING = os.path.join(HERE, "..", "src", "native", "ppu_natives.txt")
CODE_END = 0x00FA63A0             # Europe 2.11: read-only data from here on
# No near: line, so not in a Japanese copy: two of the player card's five functions have twins close by that differ only in the
# addresses of their data. It needs all five.
WITHOUT = {"wrap:user_profile_ask", "wrap:grim_ready", "wrap:http_done", "wrap:user_profile_decode", "wrap:photo_path"}
# Where the word is taken out, where one is put in.
SHIFTS = [(0x00010240, 0x00842000), (0x000CC0F0, 0x004BF800), (0x00050000, 0x00560000), (0x00080000, 0x00600000),
          (0x000CC0F0, 0x00690000), (0x000A0000, 0x00720000)]
wrong = 0


def check(ok, what):
    global wrong
    if not ok:
        wrong += 1
        print("WRONG: " + what)
    return ok


def signed(v, bits):
    return v - (1 << bits) if v >> (bits - 1) & 1 else v


def words_of(path):
    base, blob = P.elf_segments(path)[0]
    w = array.array("I", blob[:len(blob) & ~3])
    if sys.byteorder == "little":
        w.byteswap()
    return base, w


def branches(base, w):
    """[(index, target index, how many bits, the bits that stay)] of the code's relative branches."""
    out, n = [], (CODE_END - base) // 4
    for i in range(n):
        x = w[i]
        op = x >> 26
        if op == 18 and not x & 2:
            t, bits, keep = i + (signed(x & 0x03FFFFFC, 26) >> 2), 26, 0xFC000003
        elif op == 16 and not x & 2:
            t, bits, keep = i + (signed(x & 0xFFFC, 16) >> 2), 16, 0xFFFF0003
        else:
            continue
        if 0 <= t < n:
            out.append((i, t, bits, keep))
    return out


def shifted(base, w, jumps, out_at, in_at):
    """A copy with the word at out_at gone and one more before in_at; and where an address of the old one is now."""
    a, b = (out_at - base) // 4, (in_at - base) // 4
    new = w[:a] + w[a + 1:b] + array.array("I", [0x60000000]) + w[b:]

    def to(i):
        return i - 1 if a < i < b else i
    for i, t, bits, keep in jumps:
        d = to(t) - to(i)
        if d != t - i and i != a:
            check(-(1 << bits - 3) <= d < 1 << bits - 3, "a branch too short for the made-up copy")
            new[to(i)] = w[i] & keep | d << 2 & ((1 << bits) - 1) & ~3
    return new, lambda ea: base + 4 * to((ea - base) // 4)


def as_file(name, base, w):
    b = array.array("I", w)
    if sys.byteorder == "little":
        b.byteswap()
    P._elf_cache[name] = [(base, b.tobytes())]
    return name


class Lift:
    """In place of a lift: every function there, with the text the list's text pins for this release were made from."""
    def __init__(self, gen, pins):
        self.find_function, self.pins = gen.find_function, pins

    def fn_sha1(self, ftext):
        return self.pins.get(ftext[len("void func_"):][:8], "")


def fits(line, elf):
    a, k, p = line
    m = P.ELF_PIN.fullmatch(p)
    return bool(m) and P.elf_sha1(elf, int(a, 16), int(m.group(1))) == m.group(2)


def main(paths):
    if not paths:
        sys.exit(__doc__)
    listed = [x for x in P.read_list(LISTING) if x[1] != "leaf" and x[1] not in WITHOUT]
    near = [x for x in listed if P.NEAR_PIN.fullmatch(x[2])]
    usual = [x for x in listed if not P.NEAR_PIN.fullmatch(x[2])]
    known = paths[0]
    base, w = words_of(known)
    size = {(k): int(P.NEAR_PIN.fullmatch(p).group(1)) for a, k, p in near}

    # Which hooks this release has: the lines whose words are there, and the near: ones' own (some have only a text pin).
    have = {(k, int(a, 16)) for a, k, p in usual if fits((a, k, p), known)}
    mine = {(k, int(a, 16)) for a, k, p in near}
    check(len(size) == len(near) == len(mine), "a hook has two near: lines")
    for k, a in sorted(have - mine):
        check(False, f"{a:08X} {k} is a hook of this release and has no near: line")
    only_text = {a: p for a, k, p in usual if (k, int(a, 16)) in mine and ":" not in p}
    for k, a in sorted(mine - have):
        check(f"{a:08X}" in only_text, f"{a:08X} {k} has a near: line and no other")
    for k, a in mine:
        i = (a - base) // 4
        for x in w[i:i + size[k]]:             # lis: the upper half of an address in the read-only data, which moves by itself
            check(not (x >> 26 == 15 and not x >> 16 & 31 and CODE_END >> 16 <= x & 0xFFFF <= 0x16B),
                  f"{a:08X} {k}: its near: words hold an address of read-only data")

    print(f"{len(near)} hooks. Copies with one word less over a stretch: found by the same words at the same address / by the "
          "same words elsewhere / only without the branches' lengths")
    jumps = branches(base, w)
    for out_at, in_at in SHIFTS:
        for k, a in mine:
            check(not (a - 4 <= out_at < a + 4 * size[k] or a < in_at < a + 4 * size[k]), f"{k} stands across a made-up border")
        copy, to = shifted(base, w, jumps, out_at, in_at)
        elf = as_file("a copy", base, copy)
        got = collections.defaultdict(list)
        for a, k, p in P.placed(listed, elf):
            if P.NEAR_PIN.fullmatch(p) or fits((a, k, p), elf):
                got[k].append(int(a, 16))
        n = [0, 0, 0]
        for k, a in sorted(mine):
            # A line of another release may name the place too: then it is the same place.
            check(set(got[k]) == {to(a)}, f"{k}: is at {to(a):08X}, found at {[f'{x:08X}' for x in got[k]]}")
            i, j = (a - base) // 4, (to(a) - base) // 4
            same = w[i:i + size[k]] == copy[j:j + size[k]]
            n[0 if same and i == j else 1 if same else 2] += 1
        check(set(got) == {k for k, a in mine}, f"hooks that are not this release's: {sorted(set(got) - {k for k, a in mine})}")
        print(f"  out at {out_at:08X}, in at {in_at:08X}: {n[0]} / {n[1]} / {n[2]}, together {sum(n)}")

    real, load = P.load_gen(LISTING), P.load_gen
    for path in paths:
        name = os.path.basename(path)
        if not check(bool(P.elf_segments(path)), f"{path}: not a PS3 executable"):
            continue
        lines = P.placed(listed, path)
        count = sum(1 for x in lines if P.NEAR_PIN.fullmatch(x[2]))
        own = sum(P.near_sha1(path, int(a, 16), int(P.NEAR_PIN.fullmatch(p).group(1))) == P.NEAR_PIN.fullmatch(p).group(2)
                  for a, k, p in near)
        if path == known:
            check(sorted(lines) == sorted(listed), f"{name}: the near: lines say something else than the others")
        else:
            check(lines == usual, f"{name}: near: lines count in a release that has its own")
        at = collections.defaultdict(set)
        for x in lines:
            if P.NEAR_PIN.fullmatch(x[2]) or fits(x, path):
                at[x[1].split(":")[1]].add(x[0])
        for k, v in sorted(at.items()):
            check(len(v) == 1, f"{name}: {k} is in at {sorted(v)}")
        # A made-up lift with a function at every address the list names: the same text with and without the near: lines.
        text = "".join(f"void func_{a}(ppu_context* ctx) {{\n    ctx->gpr[3] = 0;\n}}\n\n" for a in sorted({x[0] for x in listed + lines}))
        P.load_gen = lambda listing: Lift(real, only_text if path == known else {})
        old_for, P.elf_for = P.elf_for, lambda gdir: path
        a, b = (P.patch_text(text, "x/ppu_recomp_000.cpp", LISTING, x) for x in (usual, listed))
        P.load_gen, P.elf_for = load, old_for
        check(a[:2] == b[:2], f"{name}: the patched text is another one with the near: lines")
        print(f"{name}: {len(at)} hooks, {own} of the near: lines fit at their own address, {count} count; "
              f"the patched text {'is the same' if a[0] == b[0] else 'IS ANOTHER ONE'} without them")
    print("all as it should be" if not wrong else f"{wrong} wrong")
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
