#!/usr/bin/env python3
"""native_ports.py: the native SPU functions of version 1.00's job images in the images of the other game versions.

    native_ports.py --gt5 <GT5 folder> --natives <list> --out <folder> [--fast-float <image,...>] [--fast-double <image,...>]
                    [--seconds <n>]
    native_ports.py --pin <image file> <function address:instructions[:operand addresses not hashed]> ...
    native_ports.py --pin-job <image file>

natives.txt names images: the job images of version 1.00 (and what later versions kept of them byte for byte). A game
update rebuilds most jobs: the same functions sit at other addresses, in an image with another name. The build runs
this script when it is configured. It reads this copy's own job images (GT5/analysis), looks in every image natives.txt
does not name for the functions native_ports.txt describes, and writes into <folder>:

    native_ports.list                 more lines for the build, in the form of natives.txt (the sources are in <folder>),
                                      and `<image> lift <file>`: compile this lifted file in the place of spu/jobs/<image>'s
    <image>/port_<source>.c           the names and addresses of that image, then an #include of src/native/<source>
    <image>/blk_*.inc                 what the source's generators cut from that image's lift
    <image>/wgen_<image>_gen.inc      a whole job as generated code (wgen_gen.py), with port_wgen_<image>.c
    <image>/sgen_<image>_gen.inc      the same by sgen_gen.py, with port_sgen_<image>.c
    done.json                         what each image gave, for the next time: an image that is done stays done
    lift/<image>/                     the image lifted again as the native functions know it, with the functions kept
                                      whole (WWS jobs, as natives.txt's `lift-sha1` images are: without
                                      lift_spu_jobs.py's FIND_NEW and LIFT_NEW, with --frozen-funcs)

How a function is recognised: by its instructions. The SHA-1 is of the instruction words with the parts that say where
something is left out -- a branch out of the function, and those addresses the native source gets from here (`at`) or
does not depend on (`free`); every other bit must be the same, so what the native function was written against is what
the image has. A loop is hashed to its last instruction, however the lift cuts it into functions (--pin sees to that):
the native function does its passes. A second hash in a row is another release's code for the same work, with other
registers, that the native function was compared with too. All functions of a source must be found, each at exactly one
place, or the source is not used there. What a native function takes the place of without being its first instruction is
in a `code` line: it must be in the image at the same address. A whole job (`job`) is recognised by the SHA-1 of all its words, less every
address: only images whose generated code was compared with their lift are listed.

The lifter is pinned like the lifts of natives.txt: the native functions hand over to lifted code, and that was
compared as this lifter writes it.

A line of natives.txt that starts with @ is a source for its own image, but by way of this script too, like another
version's: its hook is a place the lift in spu/jobs only comes to within a function, so the image is lifted again here.

Whatever does not fit -- no such image, another lifter, a script that fails -- leaves the image lifted, as it is
without this script: it never stops a build. Exit code 0 always, but for a fault in its arguments.
On a slow computer a whole job takes minutes to generate. After --seconds no further image is begun; the list and the log
are complete after every image, so a run that is cut short leaves both in order (the log's last line says how many images
are still to come), and the next one goes on from there.
Nothing of the game's code is in this script or its table: hashes, lengths and addresses.
"""
import hashlib
import json
import os
import re
import struct
import sys
import time
import traceback
import zlib
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))

# spu_lifter.py / spu_disasm.py (SHA-1, line ends ignored) whose lifts the table's functions and jobs were compared with
LIFTER_SHA1 = {"7cc17677e83b63ccfe57b81d0db96fa5e876992d"}
DISASM_SHA1 = {"27cd4992c16f86e56ebf9f5004af6feaeb6ed04c"}

# SPU instructions with a place in them: opcode (9 bits) -> relative to the instruction?
REL = {0x064, 0x066, 0x040, 0x042, 0x044, 0x046, 0x067, 0x047}     # br brsl brz brnz brhz brhnz lqr stqr
ABS = {0x060, 0x062, 0x061, 0x041}                                 # bra brasl lqa stqa
LOADS = {0x067, 0x047, 0x061, 0x041}


def words(blob):
    n = len(blob) // 4
    return struct.unpack(">%dI" % n, blob[:4 * n])


def operand(w, pc):
    """(kind, address) of an instruction that names a place: 'br' (branches), 'ls' (lqr, stqr, lqa, stqa), 'ila', 'hint'."""
    op = w >> 23
    if op in REL or op in ABS:
        i = (w >> 7) & 0xFFFF
        if i & 0x8000:
            i -= 0x10000
        return ("ls" if op in LOADS else "br"), ((pc if op in REL else 0) + 4 * i) & 0x3FFFF
    if w >> 25 == 0x21:
        return "ila", (w >> 7) & 0x3FFFF
    if w >> 25 in (0x08, 0x09) or w >> 21 == 0x1AC:                # hbra, hbrr, hbr
        return "hint", None
    return None, None


def loose(w):
    """The word without any place it names (for the search, and for whole jobs)."""
    kind, _ = operand(w, 0)
    if kind == "hint":
        return 0x10000000
    if kind == "ila":
        return w & 0xFE00007F
    return w & 0xFF80007F if kind else w


def fn_sha1(ws, base, a, n, masked):
    """The SHA-1 of a function's code; masked: offsets whose operand is not part of it."""
    h = hashlib.sha1()
    for k in range(n):
        pc = a + 4 * k
        w = ws[(pc - base) // 4]
        kind, to = operand(w, pc)
        if kind == "hint" or (kind and 4 * k in masked) or (kind == "br" and not a <= to < a + 4 * n):
            w = loose(w)
        elif kind in ("br", "ls") and a <= to < a + 4 * n:         # inside: how far, whatever the form
            w = loose(w)
            h.update(struct.pack(">I", to - a))
        h.update(struct.pack(">I", w))
    return h.hexdigest()


def crc4(lw, i):
    return zlib.crc32(struct.pack(">4I", *lw[i:i + 4]))


def job_sha1(blob):
    return hashlib.sha1(struct.pack(">%dI" % (len(blob) // 4), *(loose(w) for w in words(blob)))).hexdigest()


def sha1_text(p):
    return hashlib.sha1(Path(p).read_bytes().replace(b"\r\n", b"\n")).hexdigest()


# ---------------------------------------------------------------------------------------------------- the table
class Source:
    def __init__(self, name, image, floats):
        self.name, self.image, self.floats = name, image, floats
        self.fns = []            # (address, instructions, crc32 of the first four words, {SHA-1, ...})
        self.code = []           # the same for code that is only looked at, at this very address
        self.at = []             # (macro, add, address of the instruction)
        self.free = set()        # addresses of instructions
        self.base = []           # (macro, address)
        self.names = []
        self.gens = []           # (script, macro of the function's address[, macro])
        self.like = None         # used in the builds that use this other source
        self.loop = False        # the hook is inside a loop: the lift must come to it as a function from everywhere


def read_table(p):
    sources, jobs = {}, {}
    for ln in p.read_text(encoding="utf-8").splitlines():
        f = ln.split("#", 1)[0].split()
        if not f:
            continue
        if f[0] == "source":
            sources[f[1]] = Source(f[1], f[2], f[3])
        elif f[0] == "fn":
            sources[f[1]].fns.append((int(f[2], 16), int(f[3]), int(f[4], 16), set(f[5:])))
        elif f[0] == "code":
            sources[f[1]].code.append((int(f[2], 16), int(f[3]), int(f[4], 16), set(f[5:])))
        elif f[0] == "at":
            m, _, add = f[2].partition("+")
            sources[f[1]].at.append((m, int(add or "0", 16), int(f[3], 16)))
        elif f[0] == "free":
            sources[f[1]].free |= {int(x, 16) for x in f[2:]}
        elif f[0] == "base":
            sources[f[1]].base.append((f[2], int(f[3], 16)))
        elif f[0] == "name":
            sources[f[1]].names += f[2:]
        elif f[0] == "like":
            sources[f[1]].like = f[2]
        elif f[0] == "loop":
            sources[f[1]].loop = True
        elif f[0] == "gen":
            sources[f[1]].gens.append(f[2:])
        elif f[0] == "job":
            jobs[f[2]] = (f[1], int(f[3], 16), int(f[4], 16), f[5] if len(f) > 5 else "wgen")   # SHA-1 -> kind, load address, entry, by
        else:
            raise ValueError("native_ports.txt: " + ln)
    return sources, jobs


# ---------------------------------------------------------------------------------------------------- one image
class Image:
    def __init__(self, name, blob, lifted):
        self.name, self.blob, self.lifted = name, blob, lifted
        self.wws = name[0] == "w"
        self.base = 0x4000 if self.wws else 0
        self.ws = words(blob)
        self.lw = [loose(w) for w in self.ws]
        self.crc = {}
        for i in range(len(self.lw) - 3):
            self.crc.setdefault(crc4(self.lw, i), []).append(self.base + 4 * i)
        self.text = None

    def has_function(self, a):
        if self.text is None:
            self.text = self.lifted.read_text(encoding="latin-1")
        return "SPU_SV void gt5_%s_spu_func_%08X_sv(spu_context* ctx) {" % (self.name, a) in self.text

    def match(self, s):
        """Where the source's functions are in this image: ({address in s.image: address here}, {macro: value}), or None."""
        to = {}
        for a, n, crc, sha in s.fns:
            masked = {x - a for x in s.free | {x for _, _, x in s.at} if a <= x < a + 4 * n}
            hits = [b for b in self.crc.get(crc, ()) if (b - self.base) // 4 + n <= len(self.ws)
                    and fn_sha1(self.ws, self.base, b, n, masked) in sha and (self.wws or self.has_function(b))]
            if len(hits) != 1:
                return None
            to[a] = hits[0]
        for a, n, _, sha in s.code:
            if (a - self.base) // 4 + n > len(self.ws) or fn_sha1(self.ws, self.base, a, n, set()) not in sha:
                return None
        macros = {}
        for m, add, x in s.at:
            a = next(a for a, n, _, _ in s.fns if a <= x < a + 4 * n)
            pc = to[a] + x - a
            v = operand(self.ws[(pc - self.base) // 4], pc)[1] - add
            if macros.setdefault(m, v) != v:
                return None
        for m, a in s.base:
            macros[m] = to[a]
        return to, macros


def write(p, text):
    """Only when it changes: a file written again would be compiled again."""
    p.parent.mkdir(parents=True, exist_ok=True)
    data = text.encode("utf-8")
    if not p.exists() or p.read_bytes() != data:
        t = p.with_name(p.name + ".tmp")                           # whole or not at all
        t.write_bytes(data)
        os.replace(t, p)


def wrapper(img, s, to, macros, rename):
    """port_<source>: the names of the image's functions under those the source uses, then the source."""
    if img == s.image:                                             # written for this very image
        return '/* Written by native_ports.py. */\n#include "%s"\n' % s.name
    old, new = "gt5_%s_spu_func_" % s.image, "gt5_%s_spu_func_" % img
    want = {(a, "_sv") for a in to} | {(a, "_orig_sv") for a in to}
    for x, tail in re.findall(re.escape(old) + r"([0-9A-F]{8})(_orig_sv|_sv)\b", (HERE / s.name).read_text(encoding="utf-8")):
        want.add((int(x, 16), tail))
    out = ["/* Written by native_ports.py: %s for %s, which has the same functions as %s at other addresses. */" % (s.name, img, s.image)]
    for x, tail in sorted(want):
        fn = [(a, n) for a, n, _, _ in s.fns if a <= x < a + 4 * n]
        if not fn and any(a <= x < a + 4 * n for a, n, _, _ in s.code):
            out.append("#define %s%08X%s %s%08X%s" % (old, x, tail, new, x, tail))
            continue
        if not fn:
            raise ValueError("%s uses 0x%X, which is in none of its functions" % (s.name, x))
        out.append("#define %s%08X%s %s%08X%s" % (old, x, tail, new, to[fn[0][0]] + x - fn[0][0], tail))
    out += ["#define %s 0x%Xu" % (m, v) for m, v in sorted(macros.items())]
    if rename:
        out += ["#define %s %s_%s" % (x, x, img) for x in s.names]
    out.append('#include "%s"' % s.name)
    return "\n".join(out) + "\n"


WGEN_SRC = """/* Written by native_ports.py: the job %(img)s as native code, generated by wgen_gen.py from this copy's own game
 * files (native_wgen.h: GT5_WGEN_%(up)s / GT5_WGEN = 0 lifted, 1 native, 2 compared). */
#define WG_IMG_NAME "%(img)s"
#define WG_ENV "GT5_WGEN_%(up)s"
#include "native_wgen.h"
#include "wgen_%(img)s_gen.inc"
WG_HOOK(%(img)s, %(entry)08X)
"""


SGEN_SRC = """/* Written by native_ports.py: the job %(img)s as ordinary C, generated by sgen_gen.py from this copy's own game
 * files (native_sgen.h: GT5_SGEN_%(up)s / GT5_SGEN = 0 lifted, 1 native). */
#define SG_IMG_NAME "%(img)s"
#define SG_ENV "GT5_SGEN_%(up)s"
#include "native_sgen.h"
#include "sgen_%(img)s_gen.inc"
SG_HOOK(%(img)s, %(entry)08X)
"""


class Ports:
    def __init__(self, gt5, natives, out, floats):
        self.gt5, self.out, self.floats = gt5, out, floats
        self.tools = gt5.parent / "ps3recomp" / "tools"
        self.sources, self.jobs = read_table(HERE / "native_ports.txt")
        self.lines, self.log = [], []
        self.named, hooks = set(), {}
        for ln in natives.read_text(encoding="utf-8", errors="replace").splitlines():
            f = ln.split("#", 1)[0].split()
            if len(f) >= 4:
                if f[0][0] != "@":
                    self.named.add(f[0])
                hooks.setdefault((f[0].lstrip("@"), f[3]), set()).add(int(f[1], 16))
        # a source this build does not use at home (left out below AVX2, or switched off in the list) is not used elsewhere
        table = dict(self.sources)
        for s in table.values():
            o = table[s.like] if s.like else s
            if hooks.get((o.image, o.name)) != {a for a, _, _, _ in o.fns}:
                del self.sources[s.name]
        self.by = {g for g in ("wgen", "sgen") if any(x.startswith(g + "_") for _, x in hooks)}

    def blob(self, name):
        if name[0] == "w":
            p = self.gt5 / "analysis" / "spu_wws" / (name + ".bin")
            return p.read_bytes() if p.exists() else None
        ps = sorted((self.gt5 / "analysis" / "spu_miss").glob("spujob_%s*.bin" % name[1:]))
        return ps[0].read_bytes() if len(ps) == 1 else None

    def float_model(self, name):
        return next((k for k, v in self.floats.items() if name in v), "plain")

    def inputs(self):
        """What the results depend on besides the images, for a build folder that is configured again."""
        h = hashlib.sha1()
        ps = [p for p in sorted(HERE.glob("*.py")) + [HERE / "native_ports.txt", HERE / "natives.txt",
              self.gt5 / "scripts" / "lift_spu_jobs.py", self.gt5 / "scripts" / "spu_static_entries.txt",
              self.tools / "spu_lifter.py", self.tools / "spu_disasm.py", self.tools / "find_spu_functions.py"] if p.exists()]
        for p in ps:
            h.update(p.name.encode() + p.read_bytes())
        h.update(repr((sorted(self.sources), sorted(self.jobs), sorted(self.named), sorted(self.floats.items()), sorted(self.by))).encode())
        return h.hexdigest()

    def image_key(self, name, common, home):
        h = hashlib.sha1((common + name).encode() + (self.blob(name) or b"-"))
        h.update((self.gt5 / "spu" / "jobs" / name / "spu_recomp.c").read_bytes())
        h.update(repr(sorted(home)).encode())
        return h.hexdigest()

    def files(self, name):
        """What the build folder holds for an image: file -> size."""
        return {p.relative_to(self.out).as_posix(): p.stat().st_size for d in (self.out / name, self.out / "lift" / name) if d.exists()
                for p in sorted(d.rglob("*")) if p.is_file() and p.suffix != ".tmp"}

    def relift(self, im, addrs, loops):
        """The WWS job lifted again, as the native functions know it and with these functions kept whole; the file.
        loops: hooks inside a loop, which no function may have a copy of (a copy would run without the native one)."""
        sys.path.insert(0, str(self.gt5 / "scripts"))
        import lift_spu_jobs as L
        L.OUT = L.WWS_DIR = self.out / "lift"
        L.ANY_OPTS = []                                            # the any-address form of spu/jobs/<image> stays in use
        L.FIND_NEW = L.LIFT_NEW = []                               # the lift the native functions were compared with
        opts = [x for o, s in (("--frozen-funcs", addrs - loops), ("--keep-entries", loops)) if s
                for x in (o, ",".join(hex(a) for a in sorted(s)))]
        L.native_opts = lambda image: opts
        entry = struct.unpack(">12I", im.blob[:0x30])[4]
        L.lift_wws((im.name, 0, entry, len(im.blob), im.blob))
        return self.out / "lift" / im.name / "spu_recomp.c"

    def image(self, name, home):
        blob = self.blob(name)
        if blob is None or len(blob) < 64:
            return
        im = Image(name, blob, self.gt5 / "spu" / "jobs" / name / "spu_recomp.c")
        found = []
        for s in self.sources.values():
            if s.floats == self.float_model(name):
                r = im.match(s)
                if r:
                    found.append((s, *r))
        job = self.jobs.get(job_sha1(blob))
        if job and job[3] not in self.by:
            job = None
        if not found and not job:
            return
        d, lines, said = self.out / name, [], []
        lifted = im.lifted
        if im.wws:                                                 # a whole job too: its code is made from this lift
            addrs = {b for _, to, _ in found for b in to.values()}
            loops = {b for s, to, _ in found if s.loop for b in to.values()}
            lifted = self.relift(im, addrs, loops)
            names = re.compile(r"^void (gt5_\w+)\(spu_context\* ctx\)", re.M)
            text = lifted.read_text(encoding="latin-1")
            gone = set(names.findall(im.lifted.read_text(encoding="latin-1"))) - set(names.findall(text))
            if gone:                                               # spu_anyaddr.c and spu_jobs.c may call them
                raise ValueError("the new lift is without %s" % sorted(gone)[0])
            for b in addrs:
                if "SPU_SV void gt5_%s_spu_func_%08X_sv(spu_context* ctx) {" % (name, b) not in text:
                    raise ValueError("the new lift has no function 0x%X" % b)
            for b in loops:
                if "loc_%08X:" % b in text:
                    raise ValueError("the new lift has a copy of the loop at 0x%X" % b)
            lines.append("%s lift lift/%s/spu_recomp.c" % (name, name))
        for s, to, macros in found:
            for g in s.gens:                                       # script, macro of the function's address, key=macro ...
                mod = __import__(g[0][:-3])
                port = {"image": name, "at": macros[g[1]]}
                port.update((k, macros[m]) for k, m in (x.split("=") for x in g[2:]))
                d.mkdir(parents=True, exist_ok=True)
                mod.main(str(lifted), str(d), port)
            write(d / ("port_" + s.name), wrapper(name, s, to, macros, s.name in home))
            home.add(s.name)
            lines += ["%s %08X - %s/port_%s hooked" % (name, b, name, s.name) for b in sorted(to.values())]
            said.append("%d functions of %s (%s)" % (len(to), s.image, s.name))
        if job:
            kind, base, entry, by = job
            if by == "sgen":
                import sgen_gen
                text = sgen_gen.text_for(name, blob, lifted, self.tools, base, entry)
            else:
                import wgen_gen
                text = wgen_gen.generate(name, blob, lifted, self.tools, kind, base, entry, {b for _, to, _ in found for b in to.values()})
            write(d / ("%s_%s_gen.inc" % (by, name)), text)
            write(d / ("port_%s_%s.c" % (by, name)), (SGEN_SRC if by == "sgen" else WGEN_SRC) % {"img": name, "up": name.upper(), "entry": entry})
            # short, as in natives.txt: not one of the addresses the lift keeps whole
            lines.append("%s %X - %s/port_%s_%s.c hooked" % (name, entry, name, by, name))
            said.append("the whole job as generated code")
        self.lines += lines
        self.log.append("%s: %s" % (name, ", ".join(said)))

    def run(self, seconds=0, progress=False):
        start = time.monotonic()
        names = sorted(p.parent.name for p in (self.gt5 / "spu" / "jobs").glob("*/spu_recomp.c")
                       if re.fullmatch(r"[jw][0-9A-F]{8}", p.parent.name) and p.parent.name not in self.named)
        lst, said, kept = self.out / "native_ports.list", self.out / "log.txt", self.out / "done.json"
        self.out.mkdir(parents=True, exist_ok=True)
        (self.out / "key.txt").unlink(missing_ok=True)             # (an earlier form of done.json)
        try:
            done = {n: x for n, x in json.loads(kept.read_text(encoding="utf-8")).items() if len(x) == 5}
        except (OSError, ValueError, AttributeError, TypeError):
            done = {}

        def tell(left):
            write(lst, "".join(x + "\n" for x in self.lines))
            more = ["%d job images are not done yet (%s): they stay lifted until the build is configured again" %
                    (len(left), ", ".join(left[:4]) + (" ..." if len(left) > 4 else ""))] if left else []
            write(said, "".join(x + "\n" for x in self.log + more))
        if sha1_text(self.tools / "spu_lifter.py") not in LIFTER_SHA1 or sha1_text(self.tools / "spu_disasm.py") not in DISASM_SHA1:
            self.log.append("another SPU lifter than the one the native functions were compared with: other versions' images stay lifted")
            names = []
        # the long ones last: a whole job that sgen_gen.py takes apart (no source of the table is used in them)
        slow = {n for n in names if (self.jobs.get(job_sha1(self.blob(n) or b"")) or ("",) * 4)[3] == "sgen"}
        names = [n for n in names if n not in slow] + sorted(slow)
        # the sources whose own image is in this copy too: their global names are taken
        home = {s.name for s in self.sources.values() if (self.gt5 / "spu" / "jobs" / s.image / "spu_recomp.c").exists()}
        common, new, late = self.inputs(), {}, []
        for i, n in enumerate(names):
            key = self.image_key(n, common, home)
            was = done.get(n)
            if was and was["key"] == key and was["files"] == (self.files(n) if was["files"] else {}):
                new[n] = was
                self.lines += was["lines"]
                self.log += was["log"]
                home |= set(was["home"])
                continue
            if seconds and time.monotonic() - start > seconds:
                late.append(n)
                continue
            tell(late + names[i:])
            if progress:     # the launcher reads this line while it updates (launcher/app/Updating.cs)
                print("Native SPU: %s, %d of %d done" % (n, i - len(late), len(names)), flush=True)
            at, h0 = (len(self.lines), len(self.log)), set(home)
            ok = True
            try:
                self.image(n, home)
            except (Exception, SystemExit) as e:
                traceback.print_exc()
                ok = not isinstance(e, (OSError, MemoryError))     # these may be gone the next time
                self.log.append("%s stays lifted (%s: %s)" % (n, type(e).__name__, str(e)[:200].replace("\n", " ")))
            if ok:
                gave = len(self.lines) > at[0]
                new[n] = {"key": key, "lines": self.lines[at[0]:], "log": self.log[at[1]:], "home": sorted(home - h0), "files": self.files(n) if gave else {}}
                if gave:
                    write(kept, json.dumps({**done, **new}, indent=0))
        write(kept, json.dumps({**{n: done[n] for n in late if n in done}, **new}, indent=0))
        tell(late)
        if not progress:     # (CMake prints log.txt itself)
            print(said.read_text(encoding="utf-8"), end="")


def main():
    a = sys.argv[1:]
    if a and a[0] == "--pin":
        p = Path(a[1]); blob = p.read_bytes(); base = 0x4000 if p.name[0] == "w" else 0
        ws = words(blob)
        for x in a[2:]:
            f = x.split(":")
            at, n = int(f[0], 16), int(f[1])
            masked = {int(y, 16) - at for y in f[2].split(",")} if len(f) > 2 else set()
            # the native functions do a loop's passes: all of the loop has to be in the hash, wherever the lift cut it
            for i, w in enumerate(ws):
                pc = base + 4 * i
                if operand(w, pc) == ("br", at) and w >> 23 not in (0x62, 0x66) and at + 4 * n <= pc < at + 0x2000:
                    sys.exit("%X: the loop back to it ends at %X: %d instructions at least" % (at, pc, (pc - at) // 4 + 1))
            print("%X %d %08X %s" % (at, n, crc4([loose(w) for w in ws[(at - base) // 4:(at - base) // 4 + 4]], 0), fn_sha1(ws, base, at, n, masked)))
        return 0
    if a and a[0] == "--pin-job":
        print(job_sha1(Path(a[1]).read_bytes()))
        return 0
    progress = "--progress" in a
    a = [x for x in a if x != "--progress"]
    opt = dict(zip(a[::2], a[1::2]))
    floats = {"fast-float": opt.get("--fast-float", ""), "fast-double": opt.get("--fast-double", "")}
    ports = Ports(Path(opt["--gt5"]).resolve(), Path(opt["--natives"]), Path(opt["--out"]).resolve(),
                  {k: [x for x in re.split("[,;]", v) if x] for k, v in floats.items()})
    ports.run(float(opt.get("--seconds", 0)), progress)
    return 0


if __name__ == "__main__":
    sys.exit(main())
