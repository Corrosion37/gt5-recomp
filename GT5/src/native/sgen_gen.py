#!/usr/bin/env python3
r"""sgen_gen.py: a whole WWS job image as ordinary C, made at build time from this copy's own game files.

    sgen_gen.py <lifted spu_recomp.c of the image> <output folder> [--image-from <folder>]   (natives.txt `generate`)

Writes <output folder>/sgen_<image>_gen.inc, which src/native/sgen_<image>.c includes. Nothing of the game's code is in
this script or in the repository: the instructions are read from this copy's files, as wgen_gen.py does it, whose reading of
the image (procedures, labels, jump tables) is used here.

What is different from the lifted code and from wgen_gen.py. The model program follows pointers: nine instructions of ten
handle one word, while the SPU knows only quadwords. Reading a field is a quadword load, a rotation by the pointer; writing
one is a load, a shuffle and a store; every procedure keeps its caller's registers on its stack. The lifted code does all of
that, 16 bytes at a time. Here a procedure is taken apart into values (SSA form: one name for each result), and it is worked
out which BYTES of each value anything ever needs. Then
  - a value of which only words are needed is a uint32_t, not a quadword; words nobody needs aren't worked out at all;
  - a load whose quadword is only rotated by its own pointer is a load of that field;
  - a store of a quadword that was loaded there, with a field changed, is a store of that field;
  - registers kept on the stack for the caller, and values put aside there, are C variables of the procedure;
  - a call hands over the words the callee needs and gives back the ones the caller needs, over all procedures at once;
  - switching the SPU's interrupts off and on again is nothing, but for a look at the latter whether one waits (sg_poll).
What a load, a store and a transfer do to local store and to memory, and their order, is the program's.

What it relies on (all checked by a build with --check, SG_CHECK in native_sgen.h, over the recorded jobs):
  - a word lies at an address a multiple of 4, a halfword of 2 (the compiler of the game laid them out so);
  - between the load and the store of a changed quadword nothing else writes that quadword (the compiler moved the load up);
  - the procedures keep the call rules: r1 and r80..r127 are the caller's again at the return. Checked here, when it runs.
"""
import hashlib
import re
import struct
import sys
from collections import defaultdict
from pathlib import Path

M32 = 0xFFFFFFFF
# the job images this was compared with (image -> SHA-1 of the bytes loaded at LS 0x4000); other versions': native_ports.txt
IMAGES = {"w01695680": "690d958c848dde4fbcffaaf7bfc88237241cc5b0"}
# the code written for them and compared with the lifted job (shape(): the text without its numbers, which are other ones in
# another region's copy). Whatever comes out differently -- an instruction or a jump this script does not expect, another
# Python -- is not used: the job stays lifted. After a change to this script: the capture proof, then the new numbers here.
PROVED = {"1.00": "5d6caed294794f0ef1ec1deb0aa15cd758726ed7",
          "2.01": "01978ce875db7f13e5e646f68de0338eecd7b4d0",
          "2.11": "39c7882fcd52338f0718f514bbad965dd87341b5"}
# Where native_skept.h takes hold (kept draws, rsx_scene.h): the same code in every version, at other places. Found by the
# instructions that stand there (`look`), not by the image's name: a region's own copy has other numbers in it.
#   hooks: place -> (function, registers it is shown, where the program goes on if it says so; None: a mere call)
#     part   a part of a model has passed every test, nothing of it is written yet;  over   behind the part, drawn or not
#     mute   in the procedure that writes a shader's constants: loading the vertex program, setting the pixel program
#     model  a model has passed every test and its script comes next;  test  a part's record is there, none of its tests is made;  done
#            behind the script
#     box    a part's box is tested next; where it goes on if the part shall pass as one that is in the picture
#     label  the next constant of a vertex program is made, from this entry of its list;  pixel  of a pixel program;  fixed  the next
#            ones stand in the material;  off  the arrays of this mask are switched off next; where it goes on when they are off already
#   calls: procedures it calls;  marks: addresses in local store (STATE: what is set already; CMD: the command writer; LEVEL: where in
#     the frame of the script's procedure the level of detail stands);
#     FLAGS is a mask: the bits of STATE's flags that the commands depend on (another one says which half of last picture's
#     "was seen" bits a model looks at: it changes with every picture)
def _kept(name, part, consts, variant, pair, blend, flush, arrays, vpinfo, room, state, cmd, table, h1, fmt, branch, reloc, time, flags, model, regs, word, out, mvp, inverse, level, vauto, pauto, fixed, box, off, moves):
    return {"name": name,
            "look": {part: 0x7E002B06, part + 4: 0x32800002, part + 0x1CC: 0x34080080, consts: 0x40FEE010, consts + 0x2BC: 0x34018083,
                     consts + 0x2DC: 0x34006904, consts + 0x478: 0x04002884, consts + 0x484: 0x339EFAD4, variant: 0x40800002,
                     pair: 0x1C090182, flush + 4: 0x24FF80D1, arrays: 0x40FFFF82,
                     model: word, out: 0x40800003, part - 0x198: 0x1C0B2809, mvp: 0x40890607, inverse + 8: 0x7C03C202,
                     vauto: 0x427FFF88, pauto: 0x427FFF88, fixed: 0x04000209,
                     box: 0x200002D1, box + 0x48: 0x408000D0, off - 0x1C: 0x040001D0, off - 4: 0x1CEC0081, off: 0x32000480, off + 0x2C: 0x34018080},
            "hooks": {part: ("part", (1, 80, 81, 82, 83, 84, 85, 86, 87, 88, 89, 90, 92), part + 0x1CC),
                      part + 0x1CC: ("over", (1,), None),
                      consts + 0x2BC: ("mute", (), consts + 0x2DC),
                      consts + 0x478: ("mute", (), consts + 0x484),
                      model: ("model", (1,) + regs, out),
                      part - 0x198: ("test", (1, 80, 83, 81, 84, 82, 90), None),
                      out + (0x90 if level == 0x84 else 0x88): ("done", (1,), None),
                      vauto: ("label", (4,), None), pauto: ("pixel", (4,), None), fixed: ("fixed", (), None),
                      box: ("box", (), box + 0x48),
                      off: ("off", (80,), off + 0x2C)},
            "calls": {"variant": variant, "pair": pair, "blend": blend, "consts": consts, "flush": flush,
                      "arrays": arrays, "vpinfo": vpinfo, "room": room, "mvp": mvp, "inverse": inverse,
                      **dict(zip(("push", "pop", "save", "back", "bone", "var"), moves))},
            "marks": {"STATE": state, "CMD": cmd, "TABLE": table, "H1": h1, "FORMAT": fmt, "BRANCH": branch, "RELOC": reloc, "TIME": time, "FLAGS": flags, "LEVEL": level}}


KEPT = [
    _kept("1.00", 0x122E0, 0x17678, 0x17090, 0x16F58, 0x17C58, 0x21218, 0x19980, 0x1F058, 0x235A8, 0x27270, 0x38000, 0x2AC40, 0x2AB60, 0x28530, 0x282B0, 0x270B0, 0x28420, 0xFF010000,
          0x12F14, (82, 85, 86, 87), 0x1C07291B, 0x15300, 0x1E248, 0x1E830, 0x84, 0x0DB80, 0x0DA50, 0x0F888, 0x11C28, 0x1EC04,
          (0x1DFE8, 0x1DEB0, 0x056F0, 0x05D68, 0x05E40, 0x12BA8)),
    _kept("2.01", 0x12760, 0x175B0, 0x17000, 0x16F88, 0x17AD0, 0x21930, 0x1A4C8, 0x1F9E8, 0x23FC0, 0x27CA0, 0x39000, 0x2B520, 0x2B980, 0x28F50, 0x28CD0, 0x27AC0, 0x28E40, 0xFF004000,
          0x12CC4, (80, 87, 88, 89), 0x34006815, 0x15100, 0x1EBD8, 0x1F1C0, 0x94, 0x0DBE8, 0x0DAB8, 0x0F928, 0x11CF0, 0x1F594,
          (0x1E978, 0x1E840, 0x05BB8, 0x05C00, 0x05F60, 0x12978)),
    _kept("2.11", 0x12778, 0x175C8, 0x17018, 0x16FA0, 0x17AE8, 0x21948, 0x1A4E0, 0x1FA00, 0x23FE0, 0x27CA0, 0x39800, 0x2B520, 0x2B980, 0x28F50, 0x28CD0, 0x27AC0, 0x28E40, 0xFF004000,
          0x12CDC, (80, 87, 88, 89), 0x34006815, 0x15118, 0x1EBF0, 0x1F1D8, 0x94, 0x0DBE8, 0x0DAB8, 0x0F928, 0x11CF0, 0x1F5AC,
          (0x1E990, 0x1E858, 0x05BB8, 0x05C00, 0x05F60, 0x12990)),
]
FV = 1 << 16                 # demand: the quadword as a vector
FA = 1 << 17                 # demand on a load: its address only (a field of it is read, see `win`)
VS = 20                      # ... and from this bit on which bytes of that quadword count
BYTES = 0xFFFF
FULL = FV | BYTES << VS
SAVED = range(80, 128)
CHK = "--check" in sys.argv
TRC = "--trace" in sys.argv
PRV = "--procs" in sys.argv


SKEPT_FRAME = 0x400


def s32(x):
    x &= M32
    return x - (1 << 32) if x >> 31 else x


def s16(x):
    x &= 0xFFFF
    return x - 0x10000 if x >> 15 else x


# ---- one word of the wordwise operations: (Python for constants, C text). x, y: the operands' words
def _cmp(f):
    return lambda x, y: M32 if f(x, y) else 0


W2 = {
    "a": (lambda x, y: (x + y) & M32, "({x} + {y})"),
    "sf": (lambda x, y: (y - x) & M32, "({y} - {x})"),
    "and": (lambda x, y: x & y, "({x} & {y})"),
    "or": (lambda x, y: x | y, "({x} | {y})"),
    "xor": (lambda x, y: x ^ y, "({x} ^ {y})"),
    "nor": (lambda x, y: ~(x | y) & M32, "(~({x} | {y}))"),
    "nand": (lambda x, y: ~(x & y) & M32, "(~({x} & {y}))"),
    "eqv": (lambda x, y: ~(x ^ y) & M32, "(~({x} ^ {y}))"),
    "andc": (lambda x, y: x & ~y & M32, "({x} & ~{y})"),
    "orc": (lambda x, y: (x | ~y) & M32, "({x} | ~{y})"),
    "ceq": (_cmp(lambda x, y: x == y), "(0u - (uint32_t)({x} == {y}))"),
    "cgt": (_cmp(lambda x, y: s32(x) > s32(y)), "(0u - (uint32_t)((int32_t){x} > (int32_t){y}))"),
    "clgt": (_cmp(lambda x, y: x > y), "(0u - (uint32_t)({x} > {y}))"),
    "mpy": (lambda x, y: (s16(x) * s16(y)) & M32, "((uint32_t)((int32_t)(int16_t){x} * (int32_t)(int16_t){y}))"),
    "mpyu": (lambda x, y: (x & 0xFFFF) * (y & 0xFFFF), "((uint32_t)(uint16_t){x} * (uint32_t)(uint16_t){y})"),
    "mpyh": (lambda x, y: ((x >> 16) * (y & 0xFFFF) << 16) & M32, "((({x} >> 16) * (uint32_t)(uint16_t){y}) << 16)"),
}
BITW = {"and", "or", "xor", "nor", "nand", "eqv", "andc", "orc"}
ARITH = {"a", "sf"}
H2 = {"ah": "({x} + {y})", "sfh": "({y} - {x})", "ceqh": "({x} == {y} ? 0xFFFFu : 0u)",
      "cgth": "((int16_t){x} > (int16_t){y} ? 0xFFFFu : 0u)", "clgth": "({x} > {y} ? 0xFFFFu : 0u)"}
H2P = {"ah": lambda x, y: (x + y) & 0xFFFF, "sfh": lambda x, y: (y - x) & 0xFFFF, "ceqh": lambda x, y: 0xFFFF if x == y else 0,
       "cgth": lambda x, y: 0xFFFF if s16(x) > s16(y) else 0, "clgth": lambda x, y: 0xFFFF if x > y else 0}
B2 = {"ceqb": "({x} == {y} ? 0xFFu : 0u)", "cgtb": "((int8_t){x} > (int8_t){y} ? 0xFFu : 0u)",
      "clgtb": "({x} > {y} ? 0xFFu : 0u)"}


def _s8(x):
    return x - 256 if x & 128 else x


B2P = {"ceqb": lambda x, y: 255 if x == y else 0, "cgtb": lambda x, y: 255 if _s8(x) > _s8(y) else 0,
       "clgtb": lambda x, y: 255 if x > y else 0}
# immediate forms: helper -> (operation, how the immediate fills a word, operand order: the immediate is y unless "x")
IMM = {"ai": ("a", "w"), "sfi": ("sf", "w"), "andi": ("and", "w"), "ori": ("or", "w"), "xori": ("xor", "w"), "ceqi": ("ceq", "w"),
       "cgti": ("cgt", "w"), "clgti": ("clgt", "w"), "ahi": ("ah", "h"), "sfhi": ("sfh", "h"), "andhi": ("and", "h"), "orhi": ("or", "h"),
       "xorhi": ("xor", "h"), "ceqhi": ("ceqh", "h"), "cgthi": ("cgth", "h"), "clgthi": ("clgth", "h"), "andbi": ("and", "b"),
       "orbi": ("or", "b"), "xorbi": ("xor", "b"), "ceqbi": ("ceqb", "b"), "cgtbi": ("cgtb", "b"), "clgtbi": ("clgtb", "b"),
       "mpyi": ("mpy", "w"), "mpyui": ("mpyu", "w"), "iohl": ("or", "l")}
SHI = {"shli", "rotmi", "rotmai", "roti"}
SHV = {"shl", "rotm", "rotma", "rot"}
CXD = {"cbd": 1, "cbx": 1, "chd": 2, "chx": 2, "cwd": 4, "cwx": 4, "cdd": 8, "cdx": 8}
FP_ARGS = {"csflt", "cuflt", "cflts", "cfltu"}


def w_of(b, i):
    return (b[4 * i] << 24) | (b[4 * i + 1] << 16) | (b[4 * i + 2] << 8) | b[4 * i + 3]


def b_of(w):
    return [(w[i >> 2] >> (24 - 8 * (i & 3))) & 255 for i in range(16)]


def low_fill(m):
    """bytes of a word (bit 0 = the high byte) an adder needs for the bytes m of its result: those and all below"""
    if not m:
        return 0
    j = (m & -m).bit_length() - 1
    return 15 & ~((1 << j) - 1)


def bits_of(m):
    return sum(0xFF << (24 - 8 * j) for j in range(4) if m >> j & 1)


def bytes_of(d):
    return sum(1 << j for j in range(4) if d >> (24 - 8 * j) & 255)


class Val:
    __slots__ = ("n", "op", "a", "k", "at", "blk", "dem", "rep", "wins", "pos", "p")

    def __init__(self, n, op, a, k, at, blk, p):
        self.n, self.op, self.a, self.k, self.at, self.blk, self.p = n, op, a, k, at, blk, p
        self.dem = 0
        self.rep = None
        self.wins = None
        self.pos = 0


def R(v):
    while v.rep is not None:
        v = v.rep
    return v


class Blk:
    __slots__ = ("key", "ins", "items", "cur", "live", "preds", "succ", "term", "start")

    def __init__(self, key):
        self.key = key
        self.ins = []
        self.items = []
        self.cur = {}
        self.live = {}
        self.preds = []
        self.succ = []
        self.term = None
        self.start = 0


class Site:
    __slots__ = ("n", "p", "t", "val", "snap", "ret", "at", "after")

    def __init__(self, n, p, t, val, at):
        self.n, self.p, self.t, self.val, self.at = n, p, t, val, at
        self.snap, self.ret = {}, {}
        self.after = at + 4


class Proc:
    def __init__(self, e, front):
        self.e = e
        self.front = front
        self.blks = []
        self.entry = {}
        self.sites = []
        self.rets = []
        self.over = {}           # branch through a register at an address: what it turned out to be
        self.slots = {}          # stack accesses kept in variables: instruction -> slot register (128 + n)
        self.retdem = defaultdict(int)
        self.bad = None


class SGen:
    def __init__(self, g):
        self.g = g
        self.img = g.img
        self.vals = 0
        self.nsite = 0
        self.warn = []
        self.const_cache = {}
        self.stat = defaultdict(int)
        self.kept = next((k for k in KEPT if all(a in g.ins and (g.ins[a].raw ^ w) & (0xFF80007F if w >> 23 == 0x67 else 0xFFFFFFFF) == 0
                                                  for a, w in k["look"].items())), None)
        self.hooks = self.kept["hooks"] if self.kept else {}
        self.find_taken()
        self.build_all()
        self.demand()

    # ------------------------------------------------------------------------------------------- procedures reached
    def find_taken(self):
        self.taken_all = set(self.g.taken)

    def outside(self, s):
        """A call through a pointer that stands in a structure a global points to: the job manager's function table. Such a
        call takes the registers the call rules give arguments in; the others go to procedures of the image."""
        v = R(s.val)
        if v.op != "rotqby" or R(v.a[0]).op != "lq":
            return False
        bs, _ = self.alin(R(v.a[0]).a)
        if len(bs) != 1:
            return False
        q = bs[0]
        while q.op in ("rotqbyi", "shlqbyi", "or") and R(q.a[-1]) is not q:
            q = R(q.a[0])
        return q.op == "lq" and not self.alin(q.a)[0]

    def reach(self, start, seen, ind):
        work = [start]
        g = self.g
        while work:
            e = work.pop()
            if e in seen:
                continue
            seen.add(e)
            p = g.procs[e]
            for a in p["body"]:
                i = g.ins[a]
                if i.mn in ("brsl", "brasl"):
                    t = g.call_target(i)
                    if t is not None and t in g.procs:
                        work.append(t)
                if i.mn == "bisl" or p["switches"].get(a, ("",))[0] == "table":
                    ind[0] = True
                for t in g.exits_of(p, i):
                    if t in g.procs:
                        work.append(t)
        return seen

    def build_all(self):
        """All procedures; again when that showed where a branch through a register goes that the reading of the image had
        not seen (a register set to an address some way before): more code belongs to the procedure then."""
        for rnd in range(6):
            self.build_once()
            new = {(P.e, a): t[1] for P in self.procs.values() for a, t in P.over.items() if t[0] == "const"}
            if all(k in self.g.known for k in new):
                return
            self.g.known.update(new)
            self.g.procs = {e: self.g.walk(e) for e in sorted(self.g.entries)}
            self.g.contracts()
        raise RuntimeError("the program's jumps do not settle")

    def build_once(self):
        g = self.g
        seen, ind = set(), [False]
        self.reach(g.entry, seen, ind)
        self.taken = set()
        if ind[0]:
            for e in sorted(self.taken_all):
                self.reach(e, seen, ind)
            self.taken = set(self.taken_all)
        self.sets(seen)
        self.procs = {}
        for e in sorted(seen):
            self.procs[e] = self.build(e)
        self.stat["procs"] = len(self.procs)

    def sets(self, seen):
        """The registers a procedure and everything it calls may read and write (`None`: a call through a pointer)."""
        g = self.g
        self.T, self.Wr = {None: set()}, {None: set()}
        calls = {None: set(self.taken)}
        for e in seen:
            p = g.procs[e]
            self.T[e], self.Wr[e] = set(p["used"]), set(p["wrote"])
            c = calls[e] = set()
            for a in p["body"]:
                i = g.ins[a]
                if i.mn in ("brsl", "brasl"):
                    t = g.call_target(i)
                    if t in g.procs:
                        c.add(t)
                if i.mn == "bisl" or p["switches"].get(a, ("",))[0] == "table":
                    c.add(None)
                c |= {t for t in g.exits_of(p, i) if t in g.procs}
        ch = True
        while ch:
            ch = False
            for e, c in calls.items():
                for q in c:
                    if not self.T[q] <= self.T[e] or not self.Wr[q] <= self.Wr[e]:
                        self.T[e] |= self.T[q]
                        self.Wr[e] |= self.Wr[q]
                        ch = True

    # ------------------------------------------------------------------------------------------- SSA form
    def new(self, op, a=(), k=None, at=0, blk=None):
        self.vals += 1
        return Val(self.vals, op, list(a), k, at, blk, self.P)

    def const(self, w):
        w = tuple(x & M32 for x in w)
        c = self.const_cache.get(w)
        if c is None:
            c = self.const_cache[w] = self.new("const", (), w)
        return c

    def build(self, e):
        front = self.g.procs[e]
        P = Proc(e, front)
        for rnd in range(6):
            self.P = P
            P.blks, P.entry, P.sites, P.rets = [], {}, [], []
            self.ssa(P)
            if P.bad:
                break
            self.simplify(P)
            again = self.refine(P)
            if not again:
                break
        else:
            P.bad = "does not settle"
        if P.bad:
            self.warn.append(f"0x{e:05X}: {P.bad}")
        return P

    def blocks(self, P):
        g, body = self.g, P.front["body"]
        lead = {P.e} | {x for x in P.front["labels"] if x in body} | {x[1] for x in P.over.values() if x[0] == "const" and x[1] in body}
        for a in body:
            i = g.ins[a]
            mn = i.mn
            if mn in ("br", "bra", "brz", "brnz", "brhz", "brhnz"):
                t = g.target(i)
                if t in body:
                    lead.add(t)
                lead.add(a + 4)
            elif mn in ("bi", "biz", "binz", "bihz", "bihnz", "stop", "stopd", "iret", "bisled"):
                sw = P.front["switches"].get(a)
                if sw:
                    lead |= {x for x in ([sw[1]] if sw[0] == "const" else sw[1]) if x in body}
                lead.add(a + 4)
        lead |= {x for a, (_, _, to) in self.hooks.items() for x in (a, to) if x in body}
        B = {}
        cur = None
        prev = None
        for a in sorted(body):
            if a in lead or cur is None or prev != a - 4:
                cur = Blk(a)
                B[a] = cur
            cur.ins.append(a)
            prev = a
        return B

    def ssa(self, P):
        g, body = self.g, P.front["body"]
        B = self.blocks(P)
        ent = Blk("entry")
        ent.succ = [P.e]
        order = [ent] + [B[k] for k in sorted(B)]
        extra = {}

        def ext(t):                      # a branch out of the procedure: a call and a return
            k = ("T", t)
            if k not in extra:
                b = extra[k] = Blk(k)
                order.append(b)
            return k

        def goto(t):
            if t in B:
                return t
            if t in body:
                raise AssertionError(hex(t))
            return ext(t)

        def viareg(a, i, reg):           # where a branch through a register goes: (successors, terminator part)
            ov = P.over.get(a)
            sw = P.front["switches"].get(a)
            if ov:
                if ov[0] == "ret":
                    return ("R", a), None
                if ov[0] == "const":
                    return goto(ov[1]), None
            if sw is None:
                return ("R", a), None
            if sw[0] == "const":
                return goto(sw[1]), None
            return ("S", a), [x for x in sw[1] if x in B]

        def synth(k, reg, targets):
            if k[0] in "RS" and k not in extra:
                b = extra[k] = Blk(k)
                order.append(b)
                b.term = ("bi", reg, targets or [], k[1])
                if k[0] == "S":
                    b.succ = list(targets)
            return k
        terms = {}
        for k in [k for k in sorted(B) if k in self.hooks and self.hooks[k][2] is not None]:
            n = B[k + 1] = Blk(k + 1)            # the hook in a block of its own, and what stood there behind it
            n.ins, B[k].ins = B[k].ins, []
            order.append(n)
        for k in sorted(B):
            b = B[k]
            if not b.ins:
                b.succ = [goto(self.hooks[k][2]), k + 1]
                terms[k] = ("hook", self.hooks[k][0])
                continue
            a = b.ins[-1]
            i = g.ins[a]
            mn = i.mn
            if mn in ("br", "bra"):
                t = g.target(i)
                if t == a:
                    terms[k] = ("stop", a, "a loop to itself")
                else:
                    b.succ = [goto(t)]
                    terms[k] = ("br",)
            elif mn in ("brz", "brnz", "brhz", "brhnz"):
                t, f = goto(g.target(i)), goto(a + 4)
                b.succ = [t, f]
                terms[k] = ("cbr", mn, g.reg(i.ops[0]))
            elif mn == "bi":
                reg = g.reg(i.ops[0])
                t, tg = viareg(a, i, reg)
                if t not in B:
                    synth(t, reg, tg)
                b.succ = [t]
                terms[k] = ("br",)
            elif mn in ("biz", "binz", "bihz", "bihnz"):
                reg = g.reg(i.ops[1])
                t, tg = viareg(a, i, reg)
                if t not in B:
                    synth(t, reg, tg)
                f = goto(a + 4)
                b.succ = [t, f]
                terms[k] = ("cbr", {"biz": "brz", "binz": "brnz", "bihz": "brhz", "bihnz": "brhnz"}[mn], g.reg(i.ops[0]))
            elif mn in ("stop", "stopd", "iret", "bisled"):
                terms[k] = ("stop", a, mn, i.raw & 0x3FFF if mn == "stop" else 0x3FFF)
            else:
                if a + 4 in body or g.code(a + 4):
                    b.succ = [goto(a + 4)]
                    terms[k] = ("br",)
                else:
                    terms[k] = ("stop", a, "the end of the image", 0x3FFF)
        idx = {b.key: b for b in order}
        # only what the entry reaches
        seen, work = set(), ["entry"]
        while work:
            k = work.pop()
            if k in seen:
                continue
            seen.add(k)
            work += idx[k].succ
        order = [b for b in order if b.key in seen]
        for b in order:
            for s in b.succ:
                idx[s].preds.append(b.key)
        self.B = {b.key: b for b in order}
        P.blks = order
        for b in order:
            self.fill(P, b, terms)
        # the values that come into a block
        work = [(b, r) for b in order for r in b.live]
        while work:
            b, r = work.pop()
            v = b.live[r]
            if b.key == "entry":
                continue
            for pk in b.preds:
                q = self.B[pk]
                if r in q.cur:
                    v.a.append(q.cur[r])
                else:
                    if r not in q.live:
                        self.livein(P, q, r)
                        work.append((q, r))
                    v.a.append(q.live[r])

    def livein(self, P, b, r):
        if b.key == "entry":
            if r >= 128:                 # a stack slot read before anything was put there: whatever lay there before
                b.live[r] = self.const((0, 0, 0, 0))
                return b.live[r]
            if r not in P.entry:
                P.entry[r] = self.new("entry", (), r, 0, "entry")
            v = P.entry[r]
        else:
            v = self.new("phi", (), r, 0, b.key)
        b.live[r] = v
        return v

    def rd(self, P, b, r):
        if r in b.cur:
            return b.cur[r]
        if r in b.live:
            return b.live[r]
        return self.livein(P, b, r)

    def fill(self, P, b, terms):
        g = self.g
        k = b.key
        if k == "entry":
            return
        if isinstance(k, tuple):
            if k[0] == "T":
                if k[1] in g.procs:
                    self.call(P, b, k[1], None, k[1], True)
                else:
                    b.term = ("stop", k[1], "a branch out of the program", 0x3FFF)
                    return
                b.term = ("ret", len(P.rets))
                self.ret(P, b)
            else:                        # a branch through a register: ("bi", reg, targets, address)
                _, reg, tg, a = b.term
                v = self.rd(P, b, reg)
                b.term = ["bi", v, tg, a, None]
                if k[0] == "R":
                    self.ret(P, b)
                    b.term = ["ret", len(P.rets) - 1, v, a]
                else:
                    if not tg:                                           # a procedure: a call and a return
                        s = self.call(P, b, None, v, a, True, item=False)
                        b.term[4] = (s, len(P.rets))
                        self.ret(P, b)
            return
        if k in self.hooks and b.ins:
            b.items.append(("hook", self.hooks[k][0], [self.rd(P, b, r) for r in self.hooks[k][1]]))
        for a in b.ins:
            self.insn(P, b, a)
        t = terms[k]
        if t[0] == "hook":
            t = ("hook", t[1], [self.rd(P, b, r) for r in self.hooks[k][1]])
        if t[0] == "cbr":
            t = ("cbr", t[1], self.rd(P, b, t[2]))
        b.term = t

    def ret(self, P, b):
        # every register a caller may look at; which ones it does look at comes out later
        P.rets.append({"b": b, "v": {}, "saved": {}})
        rec = P.rets[-1]
        wr = self.Wr[P.e]
        for r in range(2, 80):
            if r in wr:
                rec["v"][r] = self.rd(P, b, r)
        for r in [1] + list(SAVED):
            if r in P.front["wrote"]:
                rec["saved"][r] = self.rd(P, b, r)

    def call(self, P, b, t, val, a, tail, item=True):
        g = self.g
        self.nsite += 1
        s = Site(self.nsite, P, t, val, a)
        need, mod = self.T[t], self.Wr[t]
        for r in need | {1}:
            if r < 80 or t is not None:
                s.snap[r] = self.rd(P, b, r)
        if t is None:
            s.snap[1] = self.rd(P, b, 1)
        P.sites.append(s)
        if item:
            b.items.append(("call", s))
        for r in mod:
            if 2 <= r < 80:
                v = self.new("ret", (), (s, r), a, b.key)
                s.ret[r] = v
                b.cur[r] = v
        b.cur[0] = self.const(((a + 4) & 0x3FFFC, 0, 0, 0))
        return s

    def args(self, txt):
        out, depth, cur = [], 0, ""
        for ch in txt:
            if ch == "," and depth == 0:
                out.append(cur.strip())
                cur = ""
                continue
            depth += ch == "("
            depth -= ch == ")"
            cur += ch
        out.append(cur.strip())
        return out

    def insn(self, P, b, a):
        g = self.g
        i = g.ins[a]
        mn = i.mn
        txt, _, _, kind = g.data_line(i)
        if kind == "nop":
            return
        if kind == "handback":
            P.bad = f"instruction {mn} at 0x{a:05X}"
            return
        if kind == "control":
            if mn in ("brsl", "brasl"):
                t = g.target(i)
                lr = i.raw & 0x7F
                if t == a + 4:
                    b.cur[lr] = self.const(((a + 4) & 0x3FFFC, 0, 0, 0))
                    return
                if t not in g.procs:
                    P.bad = f"a call out of the program at 0x{a:05X}"
                    return
                b.cur[lr] = self.const(((a + 4) & 0x3FFFC, 0, 0, 0))
                self.call(P, b, t, None, a, False)
            elif mn == "bisl":
                v = self.rd(P, b, g.reg(i.ops[-1]))
                self.call(P, b, None, v, a, False)
            elif mn in ("heqi", "hgti", "hlgti", "heq", "hgt", "hlgt"):
                x = self.rd(P, b, g.reg(i.ops[1]))
                if mn.endswith("i"):
                    y = self.const([int(self.g.L._imm(i.ops[2]), 0)] * 4)
                else:
                    y = self.rd(P, b, g.reg(i.ops[2]))
                b.items.append(("halt", {"h": mn.rstrip("i"), "x": x, "y": y, "at": a}))
            if mn in ("bi", "biz", "binz", "bihz", "bihnz", "bisl") and i.raw & 0x40000:
                b.items.append(("poll", self.rd(P, b, 1), a))
            return
        # an operation
        if txt.startswith("spu_arch_fence"):
            b.items.append(("fence",))
            return
        m = re.match(r"spu_wrch\(ctx, (\w+), r(\d+)\);$", txt)
        if m:
            b.items.append(("wrch", m[1], self.rd(P, b, int(m[2])), self.rd(P, b, 1), a))
            return
        m = re.match(r"spu_ls_sq\(ctx, _ls, _wd, (.*), r(\d+)\);$", txt)
        if m:
            v = self.rd(P, b, int(m[2]))
            if a in P.slots:
                b.cur[P.slots[a]] = v
                return
            b.items.append(("sq", self.addr(P, b, m[1]), v, a, int(m[2])))
            return
        m = re.match(r"r(\d+) = spu_ls_lq\(ctx, _ls, _rd, (.*)\);$", txt)
        if m:
            if a in P.slots:
                b.cur[int(m[1])] = self.rd(P, b, P.slots[a])
                return
            v = self.new("lq", self.addr(P, b, m[2]), None, a, b.key)
            b.cur[int(m[1])] = v
            b.items.append(("val", v))
            return
        m = re.match(r"r(\d+) = spu_rdch\(ctx, (\w+)\);$", txt)
        if m:
            v = self.new("rdch", (), m[2], a, b.key)
            b.cur[int(m[1])] = v
            b.items.append(("val", v))
            return
        m = re.match(r"r(\d+) = spu_(\w+)\((.*)\);$", txt, re.S)
        if not m:
            P.bad = f"text {txt!r} at 0x{a:05X}"
            return
        rt, fn = int(m[1]), m[2]
        ar = []
        for x in self.args(m[3]) if m[3] else []:
            y = re.match(r"^(?:spu_opq\()?r(\d+)\)?$", x)
            ar.append(self.rd(P, b, int(y[1])) if y else int(x, 0))
        v = self.norm(fn, ar, a, b.key)
        if ar and isinstance(ar[0], Val) and ar[0].op == "ret" and rt != ar[0].k[1]:
            ar[0].pos = 1                # moved to another register: it may be handed on there
        b.cur[rt] = v
        if v.op != "const":
            b.items.append(("val", v))

    def addr(self, P, b, t):
        """the operands of a load's or store's address: [value or None, value or None, constant]"""
        m = re.match(r"^spu_w0\(r(\d+)\) \+ spu_w0\(r(\d+)\)$", t)
        if m:
            return [self.rd(P, b, int(m[1])), self.rd(P, b, int(m[2])), self.const([0] * 4)]
        m = re.match(r"^spu_w0\(r(\d+)\) \+ (-?0x[0-9A-Fa-f]+|-?\d+)$", t)
        if m:
            return [self.rd(P, b, int(m[1])), self.const([0] * 4), self.const([int(m[2], 0)] * 4)]
        return [self.const([0] * 4), self.const([0] * 4), self.const([int(t, 0)] * 4)]

    def norm(self, fn, ar, at, blk):
        """A helper call as one of the operations known here."""
        c = self.const
        if fn == "il":
            return c([ar[0]] * 4)
        if fn == "ila":
            return c([ar[0] & 0x3FFFF] * 4)
        if fn == "ilhu":
            return c([(ar[0] & 0xFFFF) << 16] * 4)
        if fn == "ilh":
            return c([(ar[0] & 0xFFFF) * 0x10001] * 4)
        if fn == "fsmbi":
            b = [255 if ar[0] >> (15 - j) & 1 else 0 for j in range(16)]
            return c([w_of(b, j) for j in range(4)])
        if fn in IMM:
            op, how = IMM[fn]
            k = ar[1]
            k = {"w": k & M32, "h": (k & 0xFFFF) * 0x10001, "b": (k & 0xFF) * 0x01010101, "l": k & 0xFFFF}[how]
            fn, ar = op, [ar[0], c([k] * 4)]
        k = None
        if ar and isinstance(ar[-1], int):
            k = ar[-1]
            ar = ar[:-1]
        return self.new(fn, ar, k, at, blk)

    # ------------------------------------------------------------------------------------------- simplification
    def ev(self, v):
        """The value of an operation on constants, or None."""
        op = v.op
        a = [R(x) for x in v.a]
        if not a or any(x.op != "const" for x in a):
            return None
        q = [x.k for x in a]
        if op in W2:
            f = W2[op][0]
            return [f(q[0][i], q[1][i]) for i in range(4)]
        if op in SHI:
            return [self.shi(op, q[0][i], v.k) for i in range(4)]
        if op == "shl":
            return [self.shi("shli", q[0][i], q[1][i]) for i in range(4)]
        if op == "selb":
            return [(q[0][i] & ~q[2][i] | q[1][i] & q[2][i]) & M32 for i in range(4)]
        if op == "xshw":
            return [s16(q[0][i]) & M32 for i in range(4)]
        if op == "xsbh":
            return [((_s8(q[0][i] >> 16 & 255) & 0xFFFF) << 16) | (_s8(q[0][i] & 255) & 0xFFFF) for i in range(4)]
        if op in B2P:
            f = B2P[op]
            x, y = b_of(q[0]), b_of(q[1])
            r = [f(x[j], y[j]) for j in range(16)]
            return [w_of(r, i) for i in range(4)]
        if op in H2P:
            f = H2P[op]
            return [(f(q[0][i] >> 16, q[1][i] >> 16) << 16) | f(q[0][i] & 0xFFFF, q[1][i] & 0xFFFF) for i in range(4)]
        m = self.pmap(v)
        if m is not None:
            bs = [b_of(x) for x in q]
            r = [k if s < 0 else bs[s][k] for s, k in m]
            return [w_of(r, i) for i in range(4)]
        return None

    @staticmethod
    def shi(op, x, k):
        if op == "shli":
            n = k & 63
            return 0 if n > 31 else (x << n) & M32
        if op == "rotmi":
            n = -k & 63
            return 0 if n > 31 else x >> n
        if op == "rotmai":
            n = min(-k & 63, 31)
            return (s32(x) >> n) & M32
        n = k & 31
        return ((x << n) | (x >> (32 - n))) & M32 if n else x

    def pmap(self, v):
        """Where each byte of the result comes from: 16 times (operand, its byte) or (-1, the value); None: not such an
        operation, or one that depends on what isn't known here."""
        op = v.op
        if op == "rotqbyi":
            n = v.k & 15
            return [(0, (j + n) & 15) for j in range(16)]
        if op == "shlqbyi":
            n = v.k & 31
            return [(0, j + n) if j + n < 16 else (-1, 0) for j in range(16)]
        if op == "rotqmbyi":
            n = -v.k & 31
            return [(0, j - n) if j >= n else (-1, 0) for j in range(16)]
        if op == "rotqby" or op == "shlqby":
            c = R(v.a[1])
            if c.op == "const":
                n = c.k[0] & (15 if op == "rotqby" else 31)
                return [(0, (j + n) & 15) if op == "rotqby" or j + n < 16 else (-1, 0) for j in range(16)]
            return None
        if op == "shufb":
            c = R(v.a[2])
            if c.op != "const":
                return None
            out = []
            for s in b_of(c.k):
                if s & 0xE0 == 0xE0:
                    out.append((-1, 0x80))
                elif s & 0xC0 == 0xC0:
                    out.append((-1, 0xFF))
                elif s & 0x80:
                    out.append((-1, 0))
                else:
                    out.append((s >> 4 & 1, s & 15))
            return out
        if op == "ins" and v.k[1] is not None:
            sz, pos = v.k
            m = [(1, j) for j in range(16)]
            f = {1: 3, 2: 2, 4: 0, 8: 0}[sz]
            for j in range(sz):
                m[pos + j] = (0, f + j)
            return m
        return None

    def lin(self, v):
        """word 0 of v as (sum of values, constant)"""
        v = R(v)
        if v.op == "const":
            return ((), v.k[0])
        if v.op == "a":
            (x, c), (y, d) = self.lin(v.a[0]), self.lin(v.a[1])
            if len(x) + len(y) <= 2:
                return (tuple(sorted(x + y, key=lambda z: z.n)), (c + d) & M32)
        if v.op == "sf":
            (x, c), (y, d) = self.lin(v.a[0]), self.lin(v.a[1])
            if not x:
                return (y, (d - c) & M32)
        if v.op == "phi":
            u = {self.phil.get(v)} if v in self.phil else None
            if u:
                return next(iter(u))
        return ((v,), 0)

    def alin(self, a):
        """a load's or store's address the same way"""
        (x, c), (y, d), k = self.lin(a[0]), self.lin(a[1]), R(a[2]).k[0]
        if len(x) + len(y) <= 2:
            return (tuple(sorted(x + y, key=lambda z: z.n)), (c + d + k) & M32)
        return (tuple(sorted((R(a[0]), R(a[1])), key=lambda z: z.n)), k)

    def values(self, P):
        for b in P.blks:
            for v in b.live.values():
                yield v
            for it in b.items:
                if it[0] == "val":
                    yield it[1]

    def simplify(self, P):
        self.phil = {}
        vals = list(self.values(P))
        phis = [v for v in vals if v.op == "phi"]
        ops = [v for v in vals if v.op not in ("phi", "entry", "ret", "rdch", "lq")]
        for rnd in range(50):
            ch = False
            # phis: hopeful, all of them undecided first
            st = {}
            live = [v for v in phis if v.rep is None]
            upd = True
            while upd:
                upd = False
                for v in live:
                    if st.get(v) is v:
                        continue
                    got = None
                    for x in v.a:
                        x = R(x)
                        if x.op == "phi":
                            x = st.get(x)
                            if x is None:
                                continue
                        if got is None:
                            got = x
                        elif got is not x:
                            got = v
                            break
                    if got is not None and st.get(v) is not got:
                        st[v] = got
                        upd = True
            for v in live:
                u = st.get(v)
                if u is not None and u is not v:
                    v.rep = u
                    ch = True
            for v in ops:
                if v.rep is None and self.simp1(v):
                    ch = True
            if not ch:
                break
        # registers that hold the stack pointer (or a constant) plus a constant, over loops too
        for b in P.blks:
            b.items = [it for it in b.items if it[0] != "val" or it[1].rep is None]

    def simp1(self, v):
        op = v.op
        a = [R(x) for x in v.a]
        c = self.ev(v)
        if c is not None:
            v.rep = self.const(c)
            return True
        z = None
        if op in ("or", "a", "xor") and a[1].op == "const" and not any(a[1].k):
            z = a[0]
        elif op in ("or", "a", "xor") and a[0].op == "const" and not any(a[0].k):
            z = a[1]
        elif op in ("or", "and") and a[0] is a[1]:
            z = a[0]
        elif op == "sf" and a[0].op == "const" and not any(a[0].k):
            z = a[1]
        elif op in ("rotqbyi", "shlqbyi", "rotqmbyi", "shli", "rotmi", "rotmai", "roti") and v.k & (15 if op == "rotqbyi" else 31) == 0 \
                and not (op != "rotqbyi" and v.k & 32):
            z = a[0]
        if z is not None:
            v.rep = z
            return True
        if op == "a" and a[1].op == "const" and a[0].op == "a" and R(a[0].a[1]).op == "const":
            # (x + c) + d: one sum
            v.a = [R(a[0].a[0]), self.const([p + q for p, q in zip(R(a[0].a[1]).k, a[1].k)])]
            return True
        if op == "a" and a[0].op == "const" and a[1].op != "const":
            v.a = [a[1], a[0]]
            return True
        if op == "sf" and a[0].op == "const":
            v.op = "a"
            v.a = [a[1], self.const([-x for x in a[0].k])]
            return True
        if op == "shufb" and a[2].op in CXD:
            # the insertion of a byte, halfword, word or doubleword
            x = a[2]
            ad = self.cxd_lin(x)
            sz = CXD[x.op]
            v.op = "ins"
            v.a = [a[0], a[1], x]
            v.k = (sz, None)
            if all(self.is_sp(z) for z in ad[0]):
                v.k = (sz, ad[1] & (16 - sz))
            return True
        if op == "ins" and v.k[1] is None:
            ad = self.cxd_lin(a[2])
            if all(self.is_sp(z) for z in ad[0]):
                v.k = (v.k[0], ad[1] & (16 - v.k[0]))
                return True
        return False

    def is_sp(self, v):
        return v.op == "entry" and v.k == 1

    def cxd_lin(self, x):
        if x.op[-1] == "d":
            b, c = self.lin(x.a[0])
            return (b, (c + (x.k or 0)) & M32)
        (p, c), (q, d) = self.lin(x.a[0]), self.lin(x.a[1])
        if len(p) + len(q) <= 2:
            return (tuple(sorted(p + q, key=lambda z: z.n)), (c + d) & M32)
        return (tuple(sorted((R(x.a[0]), R(x.a[1])), key=lambda z: z.n)), 0)

    # ------------------------------------------------------------------------------------------- what only the values show
    def refine(self, P):
        """Branches through registers that turned out to be returns or constants, and the stack slots that can be variables.
        True: the SSA form has to be made again with what was found."""
        again = False
        links = {0} | set(self.g.links.get(P.e, ()))
        for b in P.blks:
            t = b.term
            if t and t[0] == "bi" and t[3] not in P.over:
                v = R(t[1])
                if v.op == "entry" and v.k in links:
                    P.over[t[3]] = ("ret",)
                    again = True
                elif v.op == "const":
                    P.over[t[3]] = ("const", v.k[0] & 0x3FFFC)
                    again = True
            if t and t[0] == "ret" and len(t) > 2 and t[3] not in P.over and R(t[2]).op == "const":
                c = R(t[2]).k[0] & 0x3FFFC          # a return to a place the procedure has put into r0 itself
                P.over[t[3]] = ("const", c)
                again = True
        # ---- the stack
        if P.slots or again:
            return again or self.moreslots(P)
        acc = {}                           # instruction -> (offset from the stack pointer at the entry, load?, value, register)
        esc = []                           # offsets of addresses in the frame that go anywhere but into a load or store
        saves = {}

        def offs(v):
            bs, c = self.lin(v)
            return s32(c) if len(bs) == 1 and self.is_sp(bs[0]) else None

        def note(v, ok=False):
            if v is None:
                return
            v = R(v)
            bs, c = self.lin(v)
            if any(self.is_sp(z) for z in bs):
                esc.append(s32(c) if len(bs) == 1 else -(1 << 30))
        for b in P.blks:
            for it in b.items:
                if it[0] == "val":
                    v = it[1]
                    if v.op == "lq":
                        bs, c = self.alin(v.a)
                        if len(bs) == 1 and self.is_sp(bs[0]):
                            acc[v.at] = (s32(c) & ~15, True, v, self.g.ins[v.at].raw & 127)
                        elif any(self.is_sp(z) for z in bs):
                            esc.append(s32(c) if s32(c) < 0 else -(1 << 30))
                    elif v.op in ("a", "sf") or v.op in CXD:
                        if v.op in ("a", "sf"):
                            bs, c = self.lin(v)
                            if any(self.is_sp(z) for z in bs) and len(bs) > 1:
                                esc.append(s32(c))
                            elif not any(self.is_sp(z) for z in bs):
                                for x in v.a:
                                    note(x)
                    elif v.op == "ins":
                        note(v.a[0])
                        note(v.a[1])
                    else:
                        for x in v.a:
                            note(x)
                elif it[0] == "sq":
                    bs, c = self.alin(it[1])
                    if len(bs) == 1 and self.is_sp(bs[0]):
                        acc[it[3]] = (s32(c) & ~15, False, it[2], it[4])
                    elif any(self.is_sp(z) for z in bs):
                        esc.append(s32(c) if s32(c) < 0 else -(1 << 30))
                    if it[4] != 1:
                        note(it[2])
                elif it[0] == "wrch":
                    note(it[2])
                elif it[0] == "call":
                    for r, x in it[1].snap.items():
                        if r != 1:
                            note(x)
                elif it[0] == "hook":
                    for x in it[2]:
                        if not self.is_sp(R(x)):
                            note(x)
            if b.term and b.term[0] == "hook":
                for r, x in zip(self.hooks[b.key][1], b.term[2]):
                    if r != 1:
                        note(x)
            for r, v in b.live.items():
                if v.op == "phi" and v.rep is None:
                    if r != 1:
                        for x in v.a:
                            note(x)
        for rec in P.rets:
            for r, x in rec["v"].items():
                note(x)
        P.esc = min(esc) if esc else None
        by = defaultdict(list)
        for at, (o, ld, v, r) in acc.items():
            by[o].append((at, ld, v, r))
        # registers of the caller's, put aside and taken back (by each of the functions a procedure goes on in)
        put = {o for o, xs in by.items() if any(not x[1] for x in xs) and all(x[3] in SAVED or x[3] in (0, 1) for x in xs)}

        def callers(v, r, seen):
            v = R(v)
            if v in seen:
                return True
            seen.add(v)
            if v.op == "entry":
                return v.k == r
            if v.op == "phi":
                return all(callers(x, r, seen) for x in v.a)
            return v.op == "lq" and v.at in acc and acc[v.at][0] in put and acc[v.at][3] == r
        ch = True
        while ch:
            bad = {o for o in put if not all(callers(x[2], x[3], set()) for x in by[o] if not x[1])}
            put -= bad
            ch = bool(bad)
        n = 0
        for o, xs in sorted(by.items()):
            st = [x for x in xs if not x[1]]
            lds = [x for x in xs if x[1]]
            keep = False
            if o in put:
                keep = True                    # a register of the caller's, put aside
            elif st and all(x[3] == 1 for x in st) and not lds:
                keep = True                    # the chain of frames
            elif st and o < 0 and (P.esc is None or o < P.esc):
                keep = True                    # a value put aside, below every address that leaves the procedure
            if o > 16 or (o == 16 and not keep):
                self.warn.append(f"0x{P.e:05X}: stack offset {o} used")
            if keep:
                for x in xs:
                    P.slots[x[0]] = 128 + n
                n += 1
                self.stat["slots"] += 1
            else:
                self.stat["frame_kept"] += len(xs)
        return bool(P.slots)

    def moreslots(self, P):
        return False

    # ------------------------------------------------------------------------------------------- demand
    def demand(self):
        """Which bytes of each value are needed. A procedure called through a pointer reads its arguments, but which of the
        procedures it is isn't known: a call hands over what any of them reads. What still lies in a register from an earlier
        call then (r4 and up, never moved) is no argument, and nothing for that call to give back: found by leaving the
        calls through pointers out the first time."""
        self.real = None
        self.demand_once()
        self.real = {v for P in self.procs.values() for s in P.sites for v in s.ret.values() if v.dem}
        for P in self.procs.values():
            P.retdem.clear()
            for b in P.blks:
                for it in b.items:
                    if it[0] == "val" and isinstance(it[1].k, tuple) and it[1].op == "rotqby":
                        it[1].k = None
            for v in self.allvals(P):
                v.dem, v.wins = 0, None
        for v in self.const_cache.values():
            v.dem = 0
        self.stat["fields"] = self.stat["quads"] = 0
        self.demand_once()

    def allvals(self, P):
        yield from self.values(P)
        yield from P.entry.values()
        for s in P.sites:
            yield from s.ret.values()

    def demand_once(self):
        self.phil = {}
        self.callers = defaultdict(list)
        self.icalls = []
        self.ocalls = set()
        for P in self.procs.values():
            for s in P.sites:
                if s.t is not None:
                    self.callers[s.t].append(s)
                elif self.outside(s):
                    self.ocalls.add(s.n)
                else:
                    self.icalls.append(s)
        self.idem = defaultdict(int)
        self.comps = {}
        self.work = []
        for P in self.procs.values():
            if P.bad:
                continue
            for r, bad in self.unsaved(P):
                self.warn.append(f"0x{P.e:05X}: r{r} is not the caller's at a return ({bad})")
            for b in P.blks:
                for it in b.items:
                    self.root(P, b, it)
                t = b.term
                if t and t[0] == "ret" and len(t) > 2:
                    v = R(t[2])
                    if v.op != "entry" or v.k not in {0} | set(self.g.links.get(P.e, ())):
                        self.warn.append(f"0x{P.e:05X}: the branch at 0x{t[3]:05X} is no return ({v.op} {v.k})")
                if t and t[0] == "hook":
                    self.root(P, b, t)
                if t and t[0] == "cbr":
                    self.need(t[2], 0xF if t[1] in ("brz", "brnz") else 0xC)
                elif t and t[0] == "bi":
                    self.need(t[1], 0xF)
                    if t[4]:
                        self.root(P, b, ("call", t[4][0]))
            if P.e == self.g.entry:
                self.retwant(P, 3, FULL)
            if self.kept and P.e in self.kept["calls"].values() and 3 in self.Wr[P.e]:
                self.retwant(P, 3, 0xF)
        while self.work:
            v = self.work.pop()
            self.push(v)

    def unsaved(self, P):
        out = []
        for rec in P.rets:
            for r, v in rec["saved"].items():
                v = R(v)
                if r == 1:
                    bs, c = self.lin(v)
                    if len(bs) != 1 or not self.is_sp(bs[0]) or c:
                        out.append((r, v.op))
                elif v.op != "entry" or v.k != r:
                    out.append((r, v.op))
        return sorted(set(out))

    def need(self, v, m):
        v = R(v)
        if v.op == "ret" and self.real is not None and v.k[1] > 3 and v not in self.real and not v.pos:
            self.stat["leftover"] += 1
            return
        if m & ~v.dem:
            v.dem |= m
            self.work.append(v)

    def root(self, P, b, it):
        k = it[0]
        if k == "wrch":
            self.need(it[2], 0xF)
            if it[1] in ("MFC_WrTagUpdate",):
                pass
        elif k == "poll":
            self.need(it[1], 0xF)
        elif k == "halt":
            self.need(it[1]["x"], 0xF)
            self.need(it[1]["y"], 0xF)
        elif k == "call":
            if it[1].t is None:
                self.need(it[1].val, 0xF)
                self.need(it[1].snap[1], 0xF)
                if it[1].n in self.ocalls:
                    for r in range(3, 9):
                        self.need(it[1].snap[r], FULL)
        elif k == "val":
            if it[1].op == "rdch" and it[1].k not in ("MFC_RdTagStat", "MFC_RdAtomicStat", "SPU_RdMachStat", "SPU_RdDec"):
                self.need(it[1], 0xF)
        elif k == "sq":
            self.store(P, b, it)
        elif k == "hook":
            for v in it[2]:
                self.need(v, 0xF)

    def need_addr(self, bases):
        for z in bases:
            self.need(z, 0xF)

    def store(self, P, b, it):
        q = self.alin(it[1])
        self.need_addr(q[0])
        v = R(it[2])
        parts = []
        cover = set()
        x = v
        while x.op == "ins":
            ad = self.cxd_lin(R(x.a[2]))
            sz = x.k[0]
            parts.append((x.a[0], ad, sz, x.k[1]))
            if x.k[1] is not None:
                cover |= set(range(x.k[1], x.k[1] + sz))
            x = R(x.a[1])
        how = None
        if parts:
            if len(cover) == 16:
                how = "all"
            elif x.op == "lq" and self.same_quad(self.alin(x.a), q) and self.quiet(P, x, b, it):
                how = "field"
        if how:
            self.stat["fields"] += len(parts)
            for src, ad, sz, pos in parts:
                self.need(src, {1: 0x8, 2: 0xC, 4: 0xF, 8: 0xFF}[sz])
                if pos is None and ad[0] != q[0]:
                    self.need_addr(ad[0])
            if CHK and how == "field":
                self.need(x, FULL)
                self.need(v, FULL)
            self.stores[it[3], P.e] = (how, parts, x, v)
        else:
            self.stores[it[3], P.e] = None
            self.stat["quads"] += 1
            self.need(v, FULL)

    stores = {}

    def same_quad(self, p, q):
        if p == q:
            return True
        return p[0] == q[0] and all(self.is_sp(z) for z in p[0]) and p[1] & ~15 == q[1] & ~15

    def quiet(self, P, L, b, it):
        """no call and no transfer between the load L and the store"""
        B = {x.key: x for x in P.blks}
        its = b.items
        k = its.index(it)
        seen = 0
        while True:
            for j in range(k - 1, -1, -1):
                x = its[j]
                if x[0] == "val" and x[1] is L:
                    return True
                if x[0] in ("call", "hook") or (x[0] == "wrch" and x[1] in ("MFC_Cmd", "MFC_WrTagUpdate")):
                    return False
            if len(b.preds) != 1 or seen > 8:
                return False
            b = B[b.preds[0]]
            its = b.items
            k = len(its)
            seen += 1

    def retwant(self, Q, r, d):
        if d & ~Q.retdem[r]:
            Q.retdem[r] |= d
            for rec in Q.rets:
                if r in rec["v"]:
                    self.need(rec["v"][r], Q.retdem[r])

    def push(self, v):
        op, d, P = v.op, v.dem, v.p
        need = self.need
        a = v.a
        if op == "const" or op == "rdch":
            return
        if op == "phi":
            for x in a:
                need(x, d)
            return
        if op in ("entry", "ret") and d & FV:        # handed over as a quadword: its words are taken from that
            d |= (d & BYTES) << VS
        if op == "entry":
            r = v.k
            for s in self.callers[P.e]:
                need(s.snap[r], d)
            if P.e in self.taken and r < 80 and d & ~self.idem[r] and self.real is not None:
                self.idem[r] |= d
                for s in self.icalls:
                    need(s.snap[r], self.idem[r])
            return
        if op == "ret":
            s, r = v.k
            if s.n in self.ocalls:
                return
            for Q in ([self.procs[s.t]] if s.t is not None else [self.procs[e] for e in self.taken]):
                self.retwant(Q, r, d)
            return
        if op == "lq":
            self.need_addr(self.alin(a)[0])
            return
        if op == "rotqby":
            L = R(a[0])
            if L.op == "lq" and not d & FV and self.pmap(v) is None:
                q, s = self.alin(L.a), self.lin(a[1])
                same = q[0] == s[0]
                if same or (v.blk == L.blk and all(z.op in ("entry", "phi") or z.blk != L.blk or z.n < L.n for z in s[0])):
                    if L.wins is None:
                        L.wins = []
                    if v not in L.wins:
                        L.wins.append(v)
                    v.k = ("win", (s[1] - q[1]) & 15, None if same else s)
                    if not same:
                        self.need_addr(s[0])
                    need(L, FA | (FULL if CHK else 0))
                    return
            if L.op == "lq" and L.wins and v in L.wins:      # a quadword after all
                L.wins.remove(v)
                v.k = None
        self.vdem(v, d)

    def vonly(self, v):
        """An operation done on whole quadwords, whatever is needed of it."""
        op = v.op
        if op in W2 or op in H2 or op in B2 or op in SHI or op in SHV or op in ("selb", "xsbh", "xshw", "fsm", "gb", "gbb", "orx", "clz",
                                                                              "rothmi", "shlhi", "ins"):
            return False
        if self.pmap(v) is not None:
            return False
        return True

    def comp(self, v):
        """Where each byte of v comes from, through every shuffle, insertion and rotation with a known pattern:
        16 times (value, byte) or (None, constant)."""
        v = R(v)
        c = self.comps.get(v)
        if c is None:
            pm = self.pmap(v)
            if pm is None:
                c = [(None, x) for x in b_of(v.k)] if v.op == "const" else [(v, j) for j in range(16)]
            else:
                need = {s for s, _ in pm if s >= 0}
                sub = {s: self.comp(v.a[s]) for s in need}
                c = [(None, b) if s < 0 else sub[s][b] for s, b in pm]
            self.comps[v] = c
        return c

    def words(self, v):
        """v as four words, each a word of some value ((value, word) or (None, constant)); None: not that simple."""
        c = self.comp(v)
        out = []
        for i in range(4):
            q = c[4 * i:4 * i + 4]
            if all(x is None for x, _ in q):
                out.append((None, w_of([b for _, b in q] * 4, 0)))
            elif q[0][0] is not None and q[0][1] % 4 == 0 and all(x is q[0][0] and b == q[0][1] + j for j, (x, b) in enumerate(q)):
                out.append((q[0][0], q[0][1] // 4))
            else:
                return None
        return out

    def vmask(self, v):
        """which bytes of its quadword count"""
        d = v.dem
        return (d >> VS | (d if self.fromv(v) else 0)) & BYTES

    def vneed(self, v, m):
        """bytes m of v as an operand of a quadword operation: from one word if they lie in one"""
        if m:
            self.need(v, m if self.oneword(m) is not None else FV | m << VS)

    def vdem(self, v, d):
        a, need = v.a, self.need
        if d & BYTES and not self.fromv(v):
            for x, m in zip(a, self.srcs(v, d & BYTES)):
                if m:
                    need(x, m)
        m = self.vmask(v)
        if m:
            w = self.words(v) if self.pmap(v) is not None else None
            if w is not None:
                for i, (x, k) in enumerate(w):
                    if x is not None and m >> 4 * i & 15:
                        need(x, (m >> 4 * i & 15) << 4 * k)
                return
            pre = self.prefonly(v.op)
            for j, (x, k) in enumerate(zip(a, self.srcs(v, m))):
                if j in pre:
                    need(x, 0xF)
                else:
                    self.vneed(x, k)
        if v.op == "ins" and v.k[1] is None:
            self.need_addr(self.cxd_lin(R(a[2]))[0])

    LANES = {"fa", "fs", "fm", "fma", "fms", "fnms", "fi", "frest", "frsqest", "fceq", "fcgt", "fcmeq", "fcmgt", "csflt", "cuflt",
             "cflts", "cfltu"}

    def srcs(self, v, d):
        """which bytes of each operand the bytes d of the result depend on"""
        op, a = v.op, v.a
        w = [(d >> 4 * i) & 15 for i in range(4)]

        def each(f):
            return sum(f(w[i]) << 4 * i for i in range(4) if w[i])
        if op in BITW or op == "selb":
            return [sum((w[i] & self.bitneed(op, a, j, i)) << 4 * i for i in range(4)) for j in range(len(a))]
        if op in ARITH:
            return [each(low_fill)] * 2
        if op in ("mpy", "mpyu", "mpyh"):
            return [each(lambda x: 3 if op == "mpyh" else 12), each(lambda x: 12)]
        if op in W2 or op == "clz" or op in self.LANES:
            return [each(lambda x: 15)] * len(a)
        if op in H2 or op in ("rothmi", "shlhi"):
            return [each(lambda x: (3 if x & 3 else 0) | (12 if x & 12 else 0))] * len(a)
        if op in B2:
            return [d] * 2
        if op in SHI:
            return [each(lambda x: self.shneed(op, bits_of(x), v.k))]
        if op in SHV:
            return [each(lambda x: 15), each(lambda x: 8)]
        if op == "xsbh":
            return [each(lambda x: (2 if x & 3 else 0) | (8 if x & 12 else 0))]
        if op == "xshw":
            return [each(lambda x: 12)]
        if op == "fsm":
            return [8]
        if op == "gb":
            return [0x8888 if w[0] else 0]
        if op == "gbb":
            return [BYTES if w[0] else 0]
        if op == "orx":
            return [w[0] * 0x1111]
        m = self.pmap(v)
        if m is not None:
            nd = [0] * len(a)
            for j in range(16):
                if d >> j & 1 and m[j][0] >= 0:
                    nd[m[j][0]] |= 1 << m[j][1]
            return nd
        if op == "ins":                      # at a place not known here
            return [{1: 0x8, 2: 0xC, 4: 0xF, 8: 0xFF}[v.k[0]], d, 0]
        return [BYTES] * len(a)

    @staticmethod
    def srcmask(pm, j):
        """the bytes of operand j that a shuffle takes"""
        return sum(1 << b for b in {b for s, b in pm if s == j})

    @staticmethod
    def oneword(m):
        """the only word the bytes m lie in, or None"""
        return next((i for i in range(4) if not m & ~(15 << 4 * i)), None)

    @staticmethod
    def prefonly(op):
        """operands of which only the preferred word counts"""
        if op in CXD:
            return (0, 1)
        if op in ("rotqby", "shlqby", "rotqmby", "rotqbybi", "shlqbybi", "rotqmbybi", "shlqbi", "rotqbi", "rotqmbi"):
            return (1,)
        if op in ("fsm", "fsmh", "fsmb"):
            return (0,)
        return ()

    @staticmethod
    def bitneed(op, a, j, i):
        """bytes of word i of operand j a bitwise operation can pass on (the others are fixed by a constant)"""
        if op == "selb":
            c = R(a[2])
            if c.op != "const":
                return 15
            if j == 2:
                return 0
            w = c.k[i]
            return sum(1 << b for b in range(4) if (w >> (24 - 8 * b) & 255) != (0xFF if j == 0 else 0))
        o = R(a[1 - j])
        if o.op != "const":
            return 15
        w = o.k[i]
        fixed = {"and": 0, "nand": 0, "or": 255, "nor": 255, "andc": 255 if j == 0 else 0, "orc": 0 if j == 0 else 255}.get(op)
        if fixed is None:
            return 15
        return sum(1 << b for b in range(4) if (w >> (24 - 8 * b) & 255) != fixed)

    @staticmethod
    def shneed(op, d, k):
        if op == "shli":
            n = k & 63
            return 0 if n > 31 else bytes_of(d >> n)
        if op == "rotmi":
            n = -k & 63
            return 0 if n > 31 else bytes_of((d << n) & M32)
        if op == "rotmai":
            n = min(-k & 63, 31)
            r = (d << n) & M32
            if (d << n) >> 31:
                r |= 0x80000000
            return bytes_of(r)
        n = k & 31
        return bytes_of(((d >> n) | (d << (32 - n))) & M32 if n else d)

    # ------------------------------------------------------------------------------------------- C text
    def V(self, v):
        """the quadword of v"""
        v = R(v)
        if v.op == "const":
            return "SGK(0x%Xu, 0x%Xu, 0x%Xu, 0x%Xu)" % v.k
        if v.op == "ret" and not v.dem:
            return "SGK(0, 0, 0, 0)"
        return f"v{v.n}"

    def W(self, v, i):
        """word i of v"""
        v = R(v)
        if v.op == "const":
            return f"0x{v.k[i]:X}u"
        if (v.op == "rdch" and i) or (v.op == "ret" and not v.dem):
            return "0u"
        if self.fromv(v):
            return f"SGW(v{v.n}, {i})"
        return f"v{v.n}_{i}"

    def fromv(self, v):
        """its words are taken out of its quadword"""
        if not v.dem & FV:
            return v.op not in ("phi", "entry", "ret", "lq", "rdch") and not (v.op == "rotqby" and v.k) and self.vonly(v)
        return v.op not in ("phi", "lq")

    def forms(self, v):
        """the C variables of v: "v" the quadword, 0..3 its words"""
        out = []
        d = v.dem
        fv = self.fromv(v)
        if d & FV or (fv and d & BYTES):
            out.append("v")
        if not fv:
            out += [i for i in range(4) if d >> 4 * i & 15]
        return out

    def PV(self, v, m):
        """a quadword with the bytes m of v (vneed)"""
        v = R(v)
        if v.op == "const":
            return self.V(v)
        if m and (v.dem & FV or self.fromv(v)) and not m & ~self.vmask(v):
            return self.V(v)
        w = ["0"] * 4
        if m:
            k = self.oneword(m)
            w[k] = self.W(v, k)
            if k == 0:
                return f"SGP({w[0]})"
        return f"SGK({', '.join(w)})"

    def pv(self, v):
        """a quadword of which only word 0 counts"""
        v = R(v)
        return self.PV(v, 0xF)

    def ls(self, q, k=0, align=0):
        """The place in local store of address q + k. align 16: of its quadword (+ k)."""
        bs, c = q
        if all(self.is_sp(z) for z in bs):
            c = s32(c)
            if align:
                c &= ~15
            return (f"SGS({self.W(bs[0], 0)}, {c + k})" if bs else f"SGC(0x{(c + k) & 0x3FFFF:X}u)")
        c = s32(c)
        if len(bs) == 1 and -1024 <= c <= 1024 and (not align or c % 16 == 0):
            self.reach = [min(self.reach[0], c + k), max(self.reach[1], c + k)]
            return f"SG{'Q' if align else 'A'}({self.W(bs[0], 0)}, {c + k})"
        e = " + ".join(self.W(z, 0) for z in bs) + (f" + 0x{c & M32:X}u" if c else "")
        return f"SG{'Q' if align else 'A'}({e}, {k})"

    def field(self, q, d, n):
        """The place of n bytes, d bytes after address q but inside q's quadword (d counts round its end)."""
        d &= 15
        bs, c = q
        if all(self.is_sp(z) for z in bs):
            c = s32(c)
            return self.ls((bs, (c & ~15) + ((c + d) & 15)))
        if d == 0:
            return self.ls(q)
        e = " + ".join(self.W(z, 0) for z in bs) + (f" + 0x{c & M32:X}u" if c else "")
        self.stat["round"] += 1
        return f"SGR({e}, {d})"

    def load(self, v, o):
        """a load, all that is needed of it"""
        q = self.alin(v.a)
        if v.dem & FV:
            o.append(f"v{v.n} = SGLQ({self.ls(q, 0, 16)});")
        for i in range(4):
            if v.dem >> 4 * i & 15:
                o.append(f"v{v.n}_{i} = SGL4({self.ls(q, 4 * i, 16)});")
        for w in v.wins or ():
            if w.k is None or w.dem & FV:
                continue
            d0, by = w.k[1:]
            for i in range(4):
                m = w.dem >> 4 * i & 15
                if not m:
                    continue
                lo = (m & -m).bit_length() - 1
                hi = m.bit_length() - 1
                d1 = (d0 if by is None else by[1]) + 4 * i
                if not d1 % 4 and hi - lo == 2 or (hi - lo == 1 and (d1 + lo) % 2):
                    lo, hi = 0, 3
                # in pieces that lie at a multiple of their size from the address: a quadword is turned round its end, and
                # only such a piece can't lie across it (a halfword read as the lower half of a word begins 2 bytes before it)
                es = []
                while lo <= hi:
                    n = 4 if not (d1 + lo) % 4 and lo + 3 <= hi else 2 if not (d1 + lo) % 2 and lo + 1 <= hi else 1
                    if by is None:
                        e = f"SGL{n}({self.field(q, d1 + lo, n)})"
                    else:                       # turned by something else than its address
                        x = " + ".join([self.W(z, 0) for z in by[0]] + [f"0x{(d1 + lo) & 15:X}u"])
                        e = f"SGL{n}({self.ls(q, 0, 16)} + (({x}) & 15u))"
                    sh = 8 * (4 - lo - n)
                    es.append(f"({e} << {sh})" if sh else e)
                    lo += n
                self.stat["pieces"] += len(es) > 1
                e = " | ".join(es)
                o.append(f"v{w.n}_{i} = {e};")
                self.stat["wins"] += 1

    def wexpr(self, v, i):
        """word i of an operation, from words"""
        op, a, W = v.op, v.a, self.W
        m = v.dem >> 4 * i & 15
        if op in W2:
            x, y = W(a[0], i), W(a[1], i)
            if op in BITW:
                return self.bitexpr(op, a, i, m)
            return W2[op][1].format(x=x, y=y)
        if op == "selb":
            c = R(a[2])
            if c.op == "const":
                p, q = self.bitneed(op, a, 0, i) & m, self.bitneed(op, a, 1, i) & m
                k = c.k[i]
                t = []
                if p:
                    t.append(f"({W(a[0], i)} & 0x{~k & M32:X}u)" if q else W(a[0], i))
                if q:
                    t.append(f"({W(a[1], i)} & 0x{k:X}u)" if p else W(a[1], i))
                return "(" + " | ".join(t) + ")" if t else "0u"
            z = W(a[2], i)
            return f"(({W(a[0], i)} & ~{z}) | ({W(a[1], i)} & {z}))"
        if op in SHI:
            x = W(a[0], i)
            k = v.k
            if op == "shli":
                n = k & 63
                return "0u" if n > 31 else f"({x} << {n})"
            if op == "rotmi":
                n = -k & 63
                return "0u" if n > 31 else f"({x} >> {n})"
            if op == "rotmai":
                return f"((uint32_t)((int32_t){x} >> {min(-k & 63, 31)}))"
            n = k & 31
            return f"(({x} << {n}) | ({x} >> {32 - n}))" if n else x
        if op in SHV:
            return f"sg_{op}({W(a[0], i)}, {W(a[1], i)})"
        if op in H2:
            t = []
            if m & 3:
                t.append("((uint32_t)(uint16_t)" + H2[op].format(x=f"({W(a[0], i)} >> 16)", y=f"({W(a[1], i)} >> 16)") + " << 16)")
            if m & 12:
                t.append("(uint32_t)(uint16_t)" + H2[op].format(x=f"(uint16_t){W(a[0], i)}", y=f"(uint16_t){W(a[1], i)}"))
            return "(" + " | ".join(t) + ")"
        if op in ("rothmi", "shlhi"):
            n = (-v.k if op == "rothmi" else v.k) & 31
            if n > 15:
                return "0u"
            s = ">>" if op == "rothmi" else "<<"
            t = []
            if m & 3:
                t.append(f"((uint32_t)(uint16_t)(({W(a[0], i)} >> 16) {s} {n}) << 16)")
            if m & 12:
                t.append(f"(uint32_t)(uint16_t)((uint16_t){W(a[0], i)} {s} {n})")
            return "(" + " | ".join(t) + ")"
        if op in B2:
            t = []
            for j in range(4):
                if m >> j & 1:
                    s = 24 - 8 * j
                    x = f"(uint8_t)({W(a[0], i)} >> {s})" if s else f"(uint8_t){W(a[0], i)}"
                    y = f"(uint8_t)({W(a[1], i)} >> {s})" if s else f"(uint8_t){W(a[1], i)}"
                    e = B2[op].format(x=x, y=y)
                    t.append(f"({e} << {s})" if s else e)
            return "(" + " | ".join(t) + ")"
        if op == "xsbh":
            t = []
            if m & 3:
                t.append(f"((uint32_t)(uint16_t)(int16_t)(int8_t)({W(a[0], i)} >> 16) << 16)")
            if m & 12:
                t.append(f"(uint32_t)(uint16_t)(int16_t)(int8_t){W(a[0], i)}" if m & 3 else f"(uint32_t)(int32_t)(int8_t){W(a[0], i)}")
            return "(" + " | ".join(t) + ")"
        if op == "xshw":
            return f"((uint32_t)(int32_t)(int16_t){W(a[0], i)})"
        if op == "clz":
            return f"sg_clz({W(a[0], i)})"
        if op == "fsm":
            return f"(0u - ({W(a[0], 0)} >> {3 - i} & 1u))"
        if op == "gb":
            if i:
                return "0u"
            return "(" + " | ".join(f"(({W(a[0], j)} & 1u) << {3 - j})" for j in range(4)) + ")"
        if op == "gbb":
            if i:
                return "0u"
            return "(" + " | ".join(f"(sg_gb4({W(a[0], j)}) << {12 - 4 * j})" for j in range(4)) + ")"
        if op == "orx":
            return "(" + " | ".join(W(a[0], j) for j in range(4)) + ")" if i == 0 else "0u"
        pm = self.pmap(v)
        if pm is not None:
            terms = defaultdict(int)
            const = 0
            for j in range(4):
                if m >> j & 1:
                    s, b = pm[4 * i + j]
                    if s < 0:
                        const |= b << (24 - 8 * j)
                    else:
                        terms[(s, b >> 2, (b & 3) - j)] |= 0xFF << (24 - 8 * j)
            t = []
            for (s, w, sh), mask in terms.items():
                x = W(a[s], w)
                if sh > 0:
                    x = f"({x} << {8 * sh})"
                elif sh < 0:
                    x = f"({x} >> {-8 * sh})"
                if len(terms) > 1 or const:
                    # masks only where the other parts could show
                    x = f"({x} & 0x{mask:X}u)"
                t.append(x)
            if const or not t:
                t.append(f"0x{const:X}u")
            return "(" + " | ".join(t) + ")"
        if op == "ins":
            sz = v.k[0]
            q = self.cxd_lin(R(a[2]))
            e = " + ".join([self.W(z, 0) for z in q[0]] + [f"0x{q[1]:X}u"])
            if sz == 4:
                return f"((({e}) >> 2 & 3u) == {i}u ? {W(a[0], 0)} : {W(a[1], i)})"
            if sz == 8:
                return f"((({e}) >> 3 & 1u) == {i >> 1}u ? {W(a[0], i & 1)} : {W(a[1], i)})"
            f = "sg_ins2" if sz == 2 else "sg_ins1"
            return f"{f}({W(a[1], i)}, {W(a[0], 0)}, {e}, {i})"
        raise AssertionError(op)

    def bitexpr(self, op, a, i, m):
        p, q = self.bitneed(op, a, 0, i) & m, self.bitneed(op, a, 1, i) & m
        x, y = self.W(a[0], i), self.W(a[1], i)
        if not p and not q:
            return f"0x{W2[op][0](R(a[0]).k[i] if R(a[0]).op == 'const' else 0, R(a[1]).k[i] if R(a[1]).op == 'const' else 0):X}u"
        if not p and R(a[1]).op == "const":
            # every byte that is needed is fixed by the constant
            return f"0x{W2[op][0](0, R(a[1]).k[i]):X}u"
        if not q and R(a[0]).op == "const":
            return f"0x{W2[op][0](R(a[0]).k[i], 0):X}u"
        return W2[op][1].format(x=x, y=y)

    def vexpr(self, v):
        """the whole operation on quadwords: the lift's own helper"""
        op = v.op
        w = self.words(v) if self.pmap(v) is not None else None
        if w is not None:
            m = self.vmask(v)
            return "SGK(" + ", ".join("0" if not m >> 4 * i & 15 else f"0x{k:X}u" if x is None else self.W(x, k)
                                      for i, (x, k) in enumerate(w)) + ")"
        fp = "spu_" + op in self.front_fp or op in FP_ARGS
        pre = self.prefonly(op)
        if op == "ins":
            x = R(v.a[2])
            if v.k[1] is not None:
                c = [0x10 + j for j in range(16)]
                sz, pos = v.k
                f = {1: 3, 2: 2, 4: 0, 8: 0}[sz]
                for j in range(sz):
                    c[pos + j] = f + j
                ctl = "SGK(" + ", ".join(f"0x{w_of(c, i):X}u" for i in range(4)) + ")"
            else:
                q = self.cxd_lin(x)
                e = " + ".join([self.W(z, 0) for z in q[0]] + [f"0x{q[1]:X}u"])
                ctl = f"SGO(spu_{x.op[:2]}d(SGU(SGP({e})), 0))"
            m = self.srcs(v, self.vmask(v))
            return f"SGO(spu_shufb(SGU({self.PV(v.a[0], m[0])}), SGU({self.PV(v.a[1], m[1])}), SGU({ctl})))"
        ar = []
        for j, (x, m) in enumerate(zip(v.a, self.srcs(v, self.vmask(v)))):
            t = "SGU(" + (self.pv(x) if j in pre else self.PV(x, m)) + ")"
            ar.append(f"spu_opq({t})" if fp else t)
        if v.k is not None and not isinstance(v.k, tuple):
            ar.append(str(v.k))
        return f"SGO(spu_{op}({', '.join(ar)}))"

    def decl(self, P):
        q, w = [], []
        seen = set()

        def add(v):
            v = R(v)
            if v.n in seen or v.op == "const" or not v.dem:
                return
            seen.add(v.n)
            for f in self.forms(v):
                (q if f == "v" else w).append(f"v{v.n}" if f == "v" else f"v{v.n}_{f}")
        for b in P.blks:
            for v in b.live.values():
                if v.op == "phi" and v.rep is None:
                    add(v)
            for it in b.items:
                if it[0] == "val":
                    add(it[1])
        for s in P.sites:
            for v in s.ret.values():
                if v.rep is None:
                    add(v)
        o = []
        for t, x in (("sgq", q), ("uint32_t", w)):
            for k in range(0, len(x), 14):
                o.append(f"    {t} " + ", ".join(x[k:k + 14]) + ";")
        return o

    def params(self, P):
        """[(register, "v" or word)] the procedure is handed"""
        out = []
        for r in sorted(P.entry):
            v = P.entry[r]
            if r < 128 and v.dem and v.rep is None:
                out += [(r, f) for f in self.pforms(v.dem)]
        return out

    @staticmethod
    def pforms(d):
        if d & FV:
            return ["v"]
        return [i for i in range(4) if d >> 4 * i & 15]

    def results(self, P):
        out = []
        for r in sorted(P.retdem):
            if P.retdem[r] and any(r in rec["v"] for rec in P.rets):
                out += [(r, f) for f in self.pforms(P.retdem[r])]
        return out

    def sig(self, P):
        ps, rs = self.params(P), self.results(P)
        rt = "void" if not rs else ("sgq" if rs[0][1] == "v" else "uint32_t")
        a = ["spu_context* ctx"]
        for r, f in ps:
            v = P.entry[r]
            a.append(f"sgq v{v.n}" if f == "v" else f"uint32_t v{v.n}_{f}")
        return f"static SPU_SV {rt} sg_{P.e:05X}({', '.join(a)})"

    def hand(self, v, f):
        return self.V(v) if f == "v" else self.W(v, f)

    def slotc(self, r, f):
        return f"SGO(ctx->gpr[{r}])" if f == "v" else f"ctx->gpr[{r}]._u32[{f}]"

    @staticmethod
    def setc(r, f, x):
        return f"ctx->gpr[{r}] = SGU({x});" if f == "v" else f"ctx->gpr[{r}]._u32[{f}] = {x};"

    def emit_call(self, s, o):
        if s.t is None:                                  # through a pointer: the registers in the context
            out = s.n in self.ocalls
            dem = {r: FULL for r in range(3, 9)} if out else self.idem
            for r in sorted(dem):
                if r in s.snap and r != 1:
                    for f in self.pforms(dem[r]):
                        o.append(self.setc(r, f, self.hand(s.snap[r], f)))
            o.append(f"sg_{'o' if out else 'i'}call(ctx, {self.W(s.val, 0)}, {self.W(s.snap[1], 0)}, 0x{s.after:X}u);")
            for r, v in sorted(s.ret.items()):
                if v.rep is None and v.dem:
                    for f in self.pforms(v.dem):
                        o.append(f"v{v.n}{'' if f == 'v' else '_%d' % f} = {self.slotc(r, f)};")
            return
        Q = self.procs[s.t]
        if Q.bad:
            o.append(f"sg_dead(ctx, 0x{s.t:X}u);")
            return
        ar = ["ctx"] + [self.hand(s.snap[r], f) for r, f in self.params(Q)]
        rs = self.results(Q)
        t = f"sg_{s.t:05X}({', '.join(ar)})"
        got = {(r, f): v for r, v in s.ret.items() if v.rep is None and v.dem for f in self.pforms(v.dem)}
        part = [(f, v) for (r, f), v in got.items() if f != "v" and rs and rs[0] == (r, "v")]
        if part:
            o.append("{ const sgq _q = " + t + "; " + " ".join(f"v{v.n}_{f} = SGW(_q, {f});" for f, v in part) + " }")
        else:
            if rs and self.rvar(rs[0], got):
                t = f"{self.rvar(rs[0], got)} = {t}"
            o.append(t + ";")
        for x in rs[1:]:
            n = self.rvar(x, got)
            if n:
                o.append(f"{n} = {self.slotc(*x)};")
        # words the caller takes out of a quadword the callee hands back for others
        for (r, f), v in got.items():
            if (r, f) not in rs and (r, "v") in rs[1:] and f != "v":
                o.append(f"v{v.n}_{f} = ctx->gpr[{r}]._u32[{f}];")

    @staticmethod
    def rvar(x, got):
        v = got.get(x)
        if v is None:
            return None
        return f"v{v.n}" if x[1] == "v" else f"v{v.n}_{x[1]}"

    def emit_ret(self, P, n, o):
        rec = P.rets[n]
        rs = self.results(P)

        def e(x):
            r, f = x
            if r not in rec["v"]:
                return "SGK(0, 0, 0, 0)" if f == "v" else "0u"
            return self.hand(rec["v"][r], f)
        for x in rs[1:]:
            o.append(self.setc(*x, e(x)))
        o.append(f"return {e(rs[0])};" if rs else "return;")

    def edge(self, P, b, t):
        """what a jump from b to t does: the values that come into t"""
        T = self.BM[t]
        k = T.preds.index(b.key)
        cp = []
        for v in T.live.values():
            if v.op != "phi" or v.rep is not None or not v.dem:
                continue
            x = R(v.a[k])
            if x is v:
                continue
            for f in self.forms(v):
                cp.append((f"v{v.n}" + ("" if f == "v" else f"_{f}"), self.hand(x, f), f))
        o = []
        if len(cp) == 1:
            o.append(f"{cp[0][0]} = {cp[0][1]};")
        elif cp:
            names = {c[0] for c in cp}
            hot = [c for c in cp if any(n in names for n in re.findall(r"v\d+(?:_\d)?", c[1]))]
            if hot:
                o.append("{ " + " ".join(f"const {'sgq' if f == 'v' else 'uint32_t'} t{j} = {s};" for j, (d, s, f) in enumerate(cp))
                         + " " + " ".join(f"{d} = t{j};" for j, (d, s, f) in enumerate(cp)) + " }")
            else:
                o += [f"{d} = {s};" for d, s, f in cp]
        o.append(f"goto {self.lab(t)};")
        return " ".join(o)

    @staticmethod
    def lab(k):
        return f"L_{k:05X}" if isinstance(k, int) else ("L_entry" if k == "entry" else f"L_{k[0]}{k[1]:05X}")

    def emit_proc(self, P):
        self.BM = {b.key: b for b in P.blks}
        o = [self.sig(P) + " {"]
        if P.bad:
            o.append(f"    sg_dead(ctx, 0x{P.e:X}u);")
            rs = self.results(P)
            if rs:
                o.append("    return SGK(0, 0, 0, 0);" if rs[0][1] == "v" else "    return 0u;")
            o.append("}")
            return o
        o += self.decl(P)
        ps = self.params(P)
        if TRC:
            o.append(f"    SG_ARGS(0x{P.e:X}u, " + ", ".join((f"SGW(v{P.entry[r].n}, 0), 1" if (r, "v") in ps else f"v{P.entry[r].n}_0, 1"
                                                             if (r, 0) in ps else "0u, 0") if r in P.entry else "0u, 0" for r in (1, 3, 4, 5, 6, 7, 8)) + ");")
        for b in P.blks:
            if b.key != "entry":
                o.append(f"{self.lab(b.key)}:;")
            if P.e in self.deep and b.key == P.e and P.entry.get(1) is not None and P.entry[1].dem:
                o.append(f"    SG_DEEP(ctx, {self.W(P.entry[1], 0)}, 0x{P.e:X}u);")
            if TRC and b.key == P.e:
                o.append(f"    SG_ENTER(0x{P.e:X}u);")
            x = []
            for it in b.items:
                self.emit_item(P, b, it, x)
            t = b.term
            if t is None:
                x.append(self.edge(P, b, b.succ[0]))
            elif t[0] == "br":
                x.append(self.edge(P, b, b.succ[0]))
            elif t[0] == "cbr":
                w = self.W(t[2], 0)
                c = {"brz": f"{w} == 0", "brnz": f"{w} != 0", "brhz": f"(uint16_t){w} == 0", "brhnz": f"(uint16_t){w} != 0"}[t[1]]
                if b.succ[0] == b.succ[1]:
                    x.append(self.edge(P, b, b.succ[0]))
                else:
                    x.append(f"if ({c}) {{ {self.edge(P, b, b.succ[0])} }}")
                    x.append(self.edge(P, b, b.succ[1]))
            elif t[0] == "hook":
                x.append(f"if (SKEPT_{t[1]}({', '.join(['ctx'] + [self.W(v, 0) for v in t[2]])})) {{ {self.edge(P, b, b.succ[0])} }}")
                x.append(self.edge(P, b, b.succ[1]))
            elif t[0] == "ret":
                self.emit_ret(P, t[1], x)
            elif t[0] == "stop":
                x.append(f"sg_stop(ctx, 0x{t[1]:X}u, 0x{t[3] if len(t) > 3 else 0x3FFF:X}u);")
                self.emit_dead(P, x)
            elif t[0] == "bi":
                if t[2]:
                    x.append(f"switch ({self.W(t[1], 0)} & 0x3FFFCu) {{")
                    for k in t[2]:
                        x.append(f"case 0x{k:X}u: {self.edge(P, b, k)}")
                    x.append("default: break; }")
                    x.append(f"sg_stop(ctx, 0x{t[3]:X}u, 0x3FFFu);")
                    self.emit_dead(P, x)
                else:
                    s, n = t[4]
                    self.emit_call(s, x)
                    self.emit_ret(P, n, x)
            o += ["    " + y for y in x]
        o.append("}")
        return o

    def cycles(self):
        """Which procedures can come round to themselves without a call through a pointer (SG_DEEP looks at the stack pointer
        there), and how deep the stack can get between two such looks."""
        out = {e: sorted({s.t for s in P.sites if s.t is not None}) for e, P in self.procs.items()}
        hooked = {P.e for P in self.procs.values() for b in P.blks if b.term and b.term[0] == "hook" and self.hooks[b.key][0] in ("part", "model")}
        for e in hooked:                     # (native_skept.h calls them from there, SKEPT_FRAME further down)
            out[e] = sorted(set(out[e]) | set(self.kept["calls"].values()))
        self.deep, state, depth = set(), {}, {}
        for root in sorted(out):
            if root in state:
                continue
            st = [(root, iter(out[root]))]
            state[root] = 1
            while st:
                e, it = st[-1]
                t = next(it, None)
                if t is None:
                    state[e] = 2
                    st.pop()
                elif state.get(t) == 1:
                    self.deep.add(t)         # (the call back closes the ring: each ring has one)
                elif t not in state:
                    state[t] = 1
                    st.append((t, iter(out[t])))

        def down(e, seen):
            if e not in depth:
                depth[e] = self.frame(self.procs[e]) + SKEPT_FRAME * (e in hooked) + max((down(t, seen) for t in out[e] if t not in self.deep), default=0)
            return depth[e]
        self.frames = max(down(e, ()) for e in sorted(out))
        odd = [e for e in self.deep if any(len(self.lin(s.snap[1])[0]) != 1 for s in self.procs[e].sites)]
        self.stat["odd stack"] = len(odd)
        self.stat["deep"] = len(self.deep)

    def frame(self, P):
        """how far below the stack pointer it was called with a procedure hands it on"""
        m = 0
        for s in P.sites:
            bs, c = self.lin(s.snap[1])
            if len(bs) == 1 and self.is_sp(bs[0]):
                m = max(m, -s32(c))
            else:
                self.deep.add(P.e)
        return m

    def emit_dead(self, P, x):
        rs = self.results(P)
        x.append("return;" if not rs else "return SGK(0, 0, 0, 0);" if rs[0][1] == "v" else "return 0u;")

    def emit_item(self, P, b, it, o):
        k = it[0]
        if k == "val":
            v = it[1]
            if v.rep is not None or not v.dem:
                return
            if v.op == "lq":
                return self.load(v, o)
            if v.op == "rdch":
                if v.dem:
                    o.append(f"v{v.n}_0 = SGRD({v.k});" if not v.dem & FV else f"v{v.n} = SGP(SGRD({v.k}));")
                return
            if v.op == "rotqby" and isinstance(v.k, tuple):
                return                                      # read with its load
            for f in self.forms(v):
                if f == "v":
                    o.append(f"v{v.n} = {self.vexpr(v)};")
                else:
                    o.append(f"v{v.n}_{f} = {self.wexpr(v, f)};")
        elif k == "sq":
            self.emit_store(P, it, o)
        elif k == "wrch":
            o.append(f"SGWR_{it[1]}({self.W(it[2], 0)});" if it[1].startswith("MFC_") else f"(spu_wrch)(ctx, {it[1]}, SGP({self.W(it[2], 0)}));")
        elif k == "fence":
            o.append("spu_arch_fence();")
        elif k == "poll":
            o.append(f"SGPOLL({self.W(it[1], 0)});")
        elif k == "halt":
            h = it[1]
            x, y = self.W(h["x"], 0), self.W(h["y"], 0)
            c = {"heq": f"{x} == {y}", "hgt": f"(int32_t){x} > (int32_t){y}", "hlgt": f"{x} > {y}"}[h["h"]]
            o.append(f"if (SG_RARE({c})) sg_stop(ctx, 0x{h['at']:X}u, 0x3FFFu);")
        elif k == "call":
            self.emit_call(it[1], o)
        elif k == "hook":
            o.append(f"SKEPT_{it[1]}({', '.join(['ctx'] + [self.W(v, 0) for v in it[2]])});")

    def emit_store(self, P, it, o):
        q = self.alin(it[1])
        st = self.stores[it[3], P.e]
        if st is None:
            o.append(f"SGSQ({self.ls(q, 0, 16)}, {self.V(it[2])});")
            return
        how, parts, L, v = st
        for src, ad, sz, pos in reversed(parts):
            if pos is not None:
                at = self.ls(q, pos, 16)
            elif ad[0] == q[0] and not (ad[1] - q[1]) % 16:
                at = self.ls(q)
            else:
                e = " + ".join([self.W(z, 0) for z in ad[0]] + [f"0x{ad[1]:X}u"])
                at = f"({self.ls(q, 0, 16)} + (({e}) & {16 - sz}u))"
                self.stat["round"] += 1
            if sz == 8:
                o.append(f"SGS4({at}, {self.W(src, 0)}); SGS4({at} + 4, {self.W(src, 1)});")
            else:
                o.append(f"SGS{sz}({at}, {self.W(src, 0)});")
        if CHK and how == "field":
            o.append(f"SG_SAME({self.ls(q, 0, 16)}, {self.V(v)}, 0x{it[3]:X}u);")

    def bi_r0(self):
        """the address of a lifted function that is nothing but `bi $r0`: where a waiting interrupt is taken"""
        for f in self.g.lift_starts:
            i = self.g.ins.get(f)
            if i and i.raw == 0x35000000:
                return f
        raise RuntimeError("no function that only returns")

    def emit_kept(self):
        """What native_skept.h needs of this program: the calls, with the registers as an array, and the places."""
        o = [f"#define SKEPT_FRAME 0x{SKEPT_FRAME:X}u"]
        o += [f"#define SKEPT_{n} 0x{a:X}u" for n, a in self.kept["marks"].items()]
        for n, e in self.kept["calls"].items():
            P = self.procs[e]
            ps, rs = self.params(P), self.results(P)
            # (some take a register whole and hand it on: its first word in all four, as the program's own callers have it; r1 only the
            #  first word: it goes into the frame as the caller's. What a caller takes from a second register is not seen here.)
            if P.bad or any(r > 15 for r, f in ps) or (rs and rs[0] != (3, 0)):
                raise RuntimeError(f"skept: {n} at 0x{e:X} has another form ({ps} -> {rs})")
            o.append(f"#define SKC_{n}(r) sg_{e:05X}({', '.join(['ctx'] + [f'(r)[{r}]' if f == 0 else f'SGP((r)[{r}])' if r == 1 else f'SKEPT_4((r)[{r}])' for r, f in ps])})")
        return o + ["#define SKEPT_4(w) SGK((w), (w), (w), (w))", '#include "native_skept.h"']

    def emit(self):
        self.front_fp = self.g_fp
        o = [f"/* Generated by sgen_gen.py from this copy's {self.img}: do not edit, do not publish. */"]
        ps = [self.procs[e] for e in sorted(self.procs)]
        o.append(f"#define SGEN_PROCS {len(ps)}")
        o += [self.sig(P) + ";" for P in ps]
        if self.kept:
            o += self.emit_kept()
        body = []
        self.reach = [0, 16]                 # the smallest and largest offset from an address that has been masked
        self.cycles()
        for P in ps:
            body += self.emit_proc(P)
        o += [f"#define SGEN_REACH_LO {-self.reach[0]}", f"#define SGEN_REACH_HI {self.reach[1]}", f"#define SGEN_FRAMES {self.frames}"]
        # through a pointer, and the job's entry: the registers from the context
        tk = sorted(self.taken | {self.g.entry})
        o += body
        for e in tk:
            P = self.procs[e]
            ar = ["ctx"] + [self.slotc(r, f) for r, f in self.params(P)]
            o.append(f"static SPU_SV void sgp_{e:05X}(spu_context* ctx) {{")
            rs = self.results(P)
            c = f"sg_{e:05X}({', '.join(ar)});"
            o.append("    " + (self.setc(*rs[0], c[:-1]) if rs else c))
            o.append("}")
        lo, hi = min(tk), max(tk)
        o.append(f"#define SG_LO 0x{lo:X}u")
        o.append(f"static const sg_fn sg_tab[{(hi - lo) // 4 + 1}] = {{")
        o += [f"    [{(e - lo) // 4}] = sgp_{e:05X}," for e in tk]
        o.append("};")
        o.append(f"#define SGEN_ENTRY sgp_{self.g.entry:05X}")
        o.append(f"#define SGEN_BI_R0 0x{self.bi_r0():X}u")
        if TRC or PRV:
            o.append("static const uint32_t sg_procs[] = {" + ", ".join(f"0x{P.e:X}" for P in ps) + "};")
        return "\n".join(o) + "\n"


def front(img, blob, dis, lif, lifted, base=0x4000, entry=0x4030):
    """The image as wgen_gen.py reads it, but for what is a procedure and where a jump table leads: there a guess too many
    only costs, here it would cut a procedure in two."""
    import wgen_gen

    class Front(wgen_gen.Gen):
        known = {}                   # (procedure, branch through a register) -> where it goes: SGen.build_all
        at = None

        def walk(self, e):
            self.at = e
            return super().walk(e)

        def block_const(self, i, reg):
            v = self.known.get((self.at, i.addr))
            return super().block_const(i, reg) if v is None else v

        def find_entries(self):
            strong, dt = {self.entry}, set()
            self.links = defaultdict(set)
            for a, i in self.ins.items():
                if i.mn in ("brsl", "brasl"):
                    t = self.target(i)
                    if t is not None and t != a and t != a + 4 and self.code(t):
                        strong.add(t)
                        self.links[t].add(i.raw & 0x7F)
                elif i.mn in ("br", "bra") or i.mn in wgen_gen.COND_BR:
                    t = self.target(i)
                    if t is not None:
                        dt.add(t)
            self.strong = strong
            self.entries = set(strong)
            self.jt = {}
            for a, i in self.ins.items():
                if i.mn in ("bi", "biz", "binz", "bihz", "bihnz"):
                    r = self.reg(i.ops[0 if i.mn == "bi" else 1])
                    v = self.block_const(i, r)
                    if v is not None:
                        dt.add(v & 0x3FFFC)
                    elif r:
                        dt |= set(self.inline_table(a))
            sbody = set()
            for e in strong:
                sbody |= self.walk(e)["body"]
            end = max(sbody) + 4
            taken = set()

            def start(c, strict):
                return self.code(c) and c < end and (c in strong or (self.after_flow_break(c) and self.ins[c].raw >= 0x10000
                                                                     and (c not in dt or not strict)))
            # the address an image is linked for (its header; 0 in 1.00, where it is loaded in the later versions)
            hd = struct.unpack(">12I", self.blob[:48])
            add = self.base - hd[10] if hd[8] == 0xC0DEC0DE and hd[10] in (0, self.base) else self.base
            for o in range(end - self.base, len(self.blob) - 3, 4):
                v = struct.unpack(">I", self.blob[o:o + 4])[0]
                if start(v + add, True):
                    taken.add(v + add)
            for a, i in self.ins.items():
                if i.mn == "ila" and i.raw & 0x7F:      # (into r0: a return address the start-up code makes)
                    v = int(i.ops[1], 0) + add
                    if start(v, True):
                        taken.add(v)
            taken.discard(self.entry)
            self.taken = taken
            self.entries = strong | taken
            self.stats["weak"] = len(taken - strong)

        def inline_table(self, a):
            """the offsets a compiler puts right behind the jump they are for: up to the first place they lead to"""
            out, k, lo = [], a + 4, self.end
            while k < lo and k in self.ins and not self.ins[k].raw & 3:
                w = s32(self.ins[k].raw)
                t = a + 4 + w
                if not self.code(t) or not -0x10000 < w < 0x10000 or 0 <= w <= k - a - 4:
                    break
                out.append(t)
                if w > 0:
                    lo = min(lo, t)
                k += 4
            return out

        def table_targets(self, e, a):
            return sorted(set(self.inline_table(a)))
    return Front(img, blob, dis, lif, lifted, ("wws", base, entry), set())


def generate(fr):
    """fr: front() of the image. The text of the .inc file, and the generator."""
    import wgen_gen
    sys.setrecursionlimit(20000)
    SGen.g_fp = wgen_gen.FP_HELPERS
    SGen.stores = {}
    s = SGen(fr)
    return s.emit(), s


def shape(img, text):
    return hashlib.sha1(re.sub(r"0x[0-9A-Fa-f]+u?|[0-9A-F]*[0-9][0-9A-F]*u?", "#", text.replace(img, "")).encode()).hexdigest()


def text_for(img, blob, lifted, tools, base=0x4000, entry=0x4030):
    """The text of sgen_<img>_gen.inc: for 1.00's image, or one native_ports.py recognised by its code (another version's)."""
    sys.path.insert(0, str(tools))
    import spu_disasm
    import spu_lifter
    text = generate(front(img, blob, spu_disasm, spu_lifter, lifted, base, entry))[0]
    if shape(img, text) not in PROVED.values():
        raise RuntimeError("the code written is not the one compared with the lifted job: re-pin after the capture proof, shape " + shape(img, text))
    return text


def main():
    import wgen_gen
    args = sys.argv[1:]
    src = None
    if "--image-from" in args:
        i = args.index("--image-from")
        src = Path(args[i + 1])
        del args[i:i + 2]
    pin = "--pin" in args
    args = [a for a in args if not a.startswith("--")]
    lifted, outdir = Path(args[0]), Path(args[1])
    img = lifted.resolve().parent.name
    outdir.mkdir(parents=True, exist_ok=True)
    out = outdir / f"sgen_{img}_gen.inc"
    gt5 = lifted.resolve().parents[3]
    tools = gt5.parent / "ps3recomp" / "tools"

    def stub(why):
        out.write_text(f"/* sgen_gen.py: no native code for {img} in this copy ({why}): the job stays lifted. */\n", encoding="utf-8")
        print(f"[sgen] {img}: {why}: the job stays lifted")
    if img not in IMAGES:
        return stub("an image this generator does not know")
    own = gt5 / "analysis" / "spu_wws" / f"{img}.bin"
    blob = None
    if src is not None and (src / f"{img}.bin").exists():
        blob = (src / f"{img}.bin").read_bytes()
    elif own.exists():
        blob = own.read_bytes()
    elif (gt5 / "input" / "EBOOT.elf").exists():
        blob = wgen_gen.image_from_eboot(gt5 / "input" / "EBOOT.elf", int(img[1:], 16))
    if blob is None:
        return stub("no job image")
    if pin:
        print("IMAGE_SHA1", hashlib.sha1(blob).hexdigest())
        print("LIFTER_SHA1", wgen_gen.sha1_text(tools / "spu_lifter.py"))
        print("DISASM_SHA1", wgen_gen.sha1_text(tools / "spu_disasm.py"))
        return None
    if hashlib.sha1(blob).hexdigest() != IMAGES[img]:
        return stub("another job image: re-pin after the capture proof, sgen_gen.py --pin")
    if wgen_gen.sha1_text(tools / "spu_disasm.py") not in wgen_gen.DISASM_SHA1:
        return stub("another SPU disassembler: re-pin after the capture proof, sgen_gen.py --pin")
    # (the lifter's own text is not in the result: only its list of the functions is read, for where code begins)
    try:
        text = text_for(img, blob, lifted, tools)
    except Exception as e:                                         # never a build that stops
        import traceback
        traceback.print_exc()
        return stub("%s: %s" % (type(e).__name__, str(e)[:200].replace("\n", " ").replace("*/", "")))
    out.write_text(text, encoding="utf-8", newline="\n")
    print(f"[sgen] {img}: {text.count('static SPU_SV ')} procedures and entries, {len(text) >> 10} KB")
    return None


if __name__ == "__main__":
    main()
