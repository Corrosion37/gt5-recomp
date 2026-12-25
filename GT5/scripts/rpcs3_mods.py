#!/usr/bin/env python3
"""Turn RPCS3 game patches (patch.yml) into the port's mods (GT5/mods), where they fit.

    python scripts/rpcs3_mods.py <patch.yml>                        list the patches for this copy
    python scripts/rpcs3_mods.py <patch.yml> --json                 the same list as JSON (the launcher's Mods page)
    python scripts/rpcs3_mods.py <patch.yml> --add "Disable Dithering" [--add "..."]

RPCS3 patches are listed per game executable under "PPU-<hash>"; this works out that hash for the
EBOOT the port was lifted from (GT5/input/EBOOT.elf, the same one relift.ps1 and mods.py read), so
only the patches written for exactly this release and update are offered.

A patch's writes come in two kinds here:
- An instruction (a be32, be16 or byte write inside a function the lifter turned into C++, as
  analysis/functions.json lists them, or in code between those that they branch to): swapped for one that doesn't branch, the same shape a game-code
  mod has (scripts/mods.py). Those need a re-lift and a build before they take effect.
- Everything else the game loaded (constants, tables and text next to the code, the data segments,
  zeroed memory): written into the game's memory once the EBOOT is loaded, before the game starts, as
  RPCS3 does (src/gt5_moddata.cpp). Those need no re-lift, and switch on and off at the next start.
RPCS3 writes its patches while the game runs; here the code was turned into PC code ahead of time,
so a patch that adds code of its own (code caves, jumps), branches somewhere new, or writes outside
the memory the game loaded can't be brought over, and is left out whole.

--add writes GT5/mods/rpcs3-<name>/mod.json, on by default (GT5_MOD_RPCS3_<NAME>=0 turns it off), with
each original read from your EBOOT: "patches" for instructions, "data" for the rest. With instructions,
run scripts\\relift.ps1 and scripts\\build.cmd gt5 after (as for any mod, see MODDING.md; the launcher's
Mods page does it). The patches stay RPCS3's authors' work: the mod names them, and you get them from
RPCS3's own patch list or your own patch.yml; don't put the generated mods in a repository of your own
without their permission.
"""
import argparse
import bisect
import hashlib
import json
import re
import struct
import sys
from array import array
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

OP_RE = re.compile(r"^\s*-\s*\[\s*([A-Za-z0-9_]+)\s*(?:,\s*([^,\]]+?)\s*)?(?:,\s*(.+?)\s*)?\]\s*(?:#.*)?$")
PATCH_NAME_RE = re.compile(r'^  "(.+)":\s*(?:#.*)?$')
FIELD_RE = re.compile(r'^    (Author|Notes):\s*(.*?)\s*$')


class Elf:
    """The EBOOT as the game loads it: the file SHA-1 (mods.py's key), RPCS3's PPU hash, its loaded segments,
    and the lifted functions (to tell an instruction from data stored next to the code)."""

    def __init__(self, path, functions=None):
        d = path.read_bytes()
        phoff = struct.unpack(">Q", d[0x20:0x28])[0]
        es, n = struct.unpack(">HH", d[0x36:0x3A])
        h = hashlib.sha1()
        self.segs = []          # (vaddr, file offset, file size, memory size, executable)
        for i in range(n):
            o = phoff + i * es
            p_type, p_flags, p_offset, p_vaddr, _, p_filesz, p_memsz = struct.unpack(">IIQQQQQ", d[o:o + 48])
            # RPCS3's PPU hash (ppu_load_exec): type and flags of every program header, then the
            # address, size and file bytes of each loadable one.
            h.update(struct.pack(">II", p_type, p_flags))
            if p_type == 1 and p_memsz:
                h.update(struct.pack(">QQ", p_vaddr, p_memsz))
                h.update(d[p_offset:p_offset + p_filesz])
                self.segs.append((p_vaddr, p_offset, p_filesz, p_memsz, bool(p_flags & 1)))
        # The sections, where the EBOOT keeps its table (GT5's do): code (SHF_EXECINSTR) apart from the constants and
        # text stored in the same executable segment. Without it, a whole executable segment counts as code.
        self.between = {}       # segment -> targets_between, worked out once
        self.text = []
        shoff = struct.unpack(">Q", d[0x28:0x30])[0]
        shes, shn = struct.unpack(">HH", d[0x3A:0x3E])
        for i in range(shn if shoff and shoff + shn * shes <= len(d) else 0):
            o = shoff + i * shes
            _, _, sflags, saddr, _, ssize = struct.unpack(">IIQQQQ", d[o:o + 40])
            if saddr and ssize and sflags & 2 and sflags & 4:
                self.text.append((saddr, saddr + ssize))
        self.d = d
        self.sha1 = hashlib.sha1(d).hexdigest().upper()
        self.ppu = "PPU-" + h.hexdigest()
        # The lifted functions: [start, end) pairs, sorted. Without the list every write into an executable
        # segment counts as an instruction (the old rule).
        self.fn_starts, self.fn_ends = [], []
        fpath = Path(functions) if functions else ROOT / "analysis" / "functions.json"
        try:
            fl = sorted((int(f["start"], 16), int(f["end"], 16)) for f in json.loads(fpath.read_text()))
            self.fn_starts = [s for s, _ in fl]
            self.fn_ends = [e for _, e in fl]
        except (OSError, ValueError, KeyError, TypeError):
            pass

    def seg(self, addr):
        for va, off, fs, ms, x in self.segs:
            if va <= addr < va + ms:
                return va, off, fs, ms, x
        return None

    def byte(self, addr):
        """The byte the game loads at addr (0 past the file's part of the segment), or None outside them."""
        s = self.seg(addr)
        if s is None:
            return None
        va, off, fs, ms, x = s
        return self.d[off + addr - va] if addr - va < fs else 0

    def code_word(self, addr):
        s = self.seg(addr)
        if s is None or not s[4] or addr % 4 or addr + 4 > s[0] + s[2]:
            return None
        return struct.unpack(">I", bytes(self.byte(addr + i) for i in range(4)))[0]

    def is_code(self, addr):
        """In the game's code (where an instruction is), as opposed to data the game loaded."""
        s = self.seg(addr)
        if s is None or not s[4]:
            return False
        return any(a <= addr < b for a, b in self.text) if self.text else True

    def is_lifted(self, addr):
        """In a function the lifter turned into C++ (code the port runs)."""
        if not self.is_code(addr):
            return False
        if not self.fn_starts:
            return True
        i = bisect.bisect_right(self.fn_starts, addr) - 1
        return (i >= 0 and addr < self.fn_ends[i]) or self.is_lifted_between(addr, i)

    def is_lifted_between(self, addr, i):
        """In code between two listed functions (after number i) that the lifter turned into C++ all the same: a branch in a
        listed function leads there, and from its target on everything up to the next listed function is lifted
        (tools/ppu_lifter.py generate_mid_function_entries; start-up code that sets constants is often like this).
        Where no branch leads there, nothing runs it here: a patch's own code in unused space stays refused."""
        lo = self.fn_ends[i] if i >= 0 else 0
        s = self.seg(addr)
        if s is None or i + 1 >= len(self.fn_starts):
            return False
        if s[0] not in self.between:
            self.between[s[0]] = self.targets_between(s)
        targets = self.between[s[0]]
        k = bisect.bisect_right(targets, addr) - 1          # the last one before it
        return k >= 0 and targets[k] >= lo and addr - targets[k] < 0x6000     # the lifter's longest piece

    def targets_between(self, s):
        """Where the listed functions of a segment branch to outside every listed function, in order."""
        va, off, fs, _, _ = s
        words = array("I", self.d[off:off + fs // 4 * 4])
        if sys.byteorder == "little":
            words.byteswap()
        found = set()
        for k, w in enumerate(words):
            if w >> 26 != 18 or w & 2:                       # b, bl
                continue
            a = va + 4 * k
            t = a + ((w & 0x03FFFFFC) ^ 0x02000000) - 0x02000000
            j = bisect.bisect_right(self.fn_starts, t) - 1
            if j < 0 or t >= self.fn_ends[j]:
                j = bisect.bisect_right(self.fn_starts, a) - 1
                if j >= 0 and a < self.fn_ends[j]:
                    found.add(t)
        return sorted(found)


def read_elf(path):
    """The ELF's file SHA-1, RPCS3's PPU hash, and a reader for code words (kept for other scripts)."""
    e = Elf(path)
    return e.sha1, e.ppu, e.code_word


def parse_anchors(lines):
    """{anchor: {"ops": [...], "text": "..."}}: the shared write lists and notes patches refer to
    with `- [ load, *name ]` and `Notes: *name`."""
    anchors, cur, indent = {}, None, 0
    for line in lines:
        if not line.strip() or line.lstrip().startswith("#"):
            continue
        ind = len(line) - len(line.lstrip(" "))
        m = re.match(r"^(\s*)[^\s:]+:\s*&(\S+)\s*(?:#.*)?$", line)
        if m:
            cur, indent = anchors.setdefault(m.group(2), {"ops": [], "text": ""}), len(m.group(1))
            continue
        if cur is None or ind <= indent:
            cur = None
            continue
        m = OP_RE.match(line)
        if m:
            cur["ops"].append((m.group(1).lower(), m.group(2) or "", m.group(3) or ""))
        elif line.strip().startswith('"') and not cur["text"]:
            cur["text"] = line.strip()[1:-1].replace('\\"', '"') if line.strip().endswith('"') else ""
    return anchors


def anchor_blocks(lines):
    """({anchor: its block's lines}, {anchor: scalar text}): the anchors patches use for their Configurable Values
    (a block, `Name: &anchor` and the lines under it) and the values inside them (`Value: &anchor 3.5`)."""
    blocks, scalars, cur, indent = {}, {}, None, 0
    for line in lines:
        if not line.strip() or line.lstrip().startswith("#"):
            continue
        ind = len(line) - len(line.lstrip(" "))
        for m in re.finditer(r"&(\S+)\s+([^\s#]+)", line):
            scalars[m.group(1)] = m.group(2)
        m = re.match(r"^(\s*)[^\s:][^:]*:\s*&(\S+)\s*(?:#.*)?$", line)
        if m:
            cur, indent = blocks.setdefault(m.group(2), []), len(m.group(1))
            continue
        if cur is not None and ind > indent:
            cur.append(line)
        else:
            cur = None
    return blocks, scalars


def parse_values(vlines, scalars):
    """[{"name", "type", "value", "min", "max", "allowed": [[label, value]]}] from a Configurable Values block."""
    def scalar(t):
        t = t.split("#")[0].strip()
        m = re.match(r"^&\S+\s+(.*)$", t)
        if m:
            t = m.group(1).strip()
        if t.startswith("*"):
            t = scalars.get(t[1:], "")
        return t.strip('"')
    out, cur, allowed = [], None, False
    base = min((len(l) - len(l.lstrip(" ")) for l in vlines if l.strip()), default=0)
    for line in vlines:
        ind = len(line) - len(line.lstrip(" "))
        t = line.strip()
        m = re.match(r'^"(.+)":\s*(.*)$', t)
        if ind == base and m:
            cur = {"name": m.group(1), "type": "", "value": "", "min": "", "max": "", "allowed": []}
            out.append(cur)
            allowed = False
            continue
        if cur is None:
            continue
        if allowed and m and ind > base:
            cur["allowed"].append([m.group(1), scalar(m.group(2))])
            continue
        m = re.match(r"^(Type|Value|Min|Max|Allowed Values):\s*(.*)$", t)
        if m:
            allowed = m.group(1) == "Allowed Values"
            if not allowed:
                cur[m.group(1).lower()] = scalar(m.group(2))
    return out


def parse_patches(path, ppu):
    """{patch name: {"author", "notes", "ops": [(op, addr_text, value_text)]}} for one PPU hash,
    with `load` writes replaced by the anchor's own (moved by the load's offset, if any)."""
    lines = [raw.rstrip() for raw in path.read_text(encoding="utf-8", errors="replace").splitlines()]
    anchors = parse_anchors(lines)
    blocks, scalars = anchor_blocks(lines)
    out, cur, in_block, in_patch, vlines = {}, None, False, False, None
    for line in lines:
        if not line.strip() or line.lstrip().startswith("#"):
            continue
        if not line.startswith(" "):                       # a top-level key: PPU-..., Anchors:, ...
            in_block = line.split(":")[0].strip().lower() == ppu.lower()
            cur, in_patch = None, False
            continue
        if not in_block:
            continue
        m = PATCH_NAME_RE.match(line)
        if m:
            cur = out.setdefault(m.group(1), {"author": "", "notes": "", "ops": [], "values": []})
            in_patch, vlines = False, None
            continue
        if cur is None:
            continue
        m = FIELD_RE.match(line)
        if m:
            v = m.group(2)
            if v.startswith('"') and v.endswith('"') and len(v) >= 2:
                cur[m.group(1).lower()] = v[1:-1].replace('\\"', '"')
            elif v.startswith("*") and v[1:] in anchors:
                cur[m.group(1).lower()] = anchors[v[1:]]["text"]
            in_patch = False
            continue
        if vlines is not None and not re.match(r"^    \S", line):
            vlines.append(line)
            continue
        if vlines is not None:
            cur["values"] = parse_values(vlines, scalars)
            vlines = None
        m = re.match(r"^    Configurable Values:\s*(\*\S+)?\s*(?:#.*)?$", line)
        if m:
            in_patch = False
            if m.group(1):
                cur["values"] = parse_values(blocks.get(m.group(1)[1:], []), scalars)
            else:
                vlines = []
            continue
        if re.match(r"^    Patch:\s*$", line):
            in_patch = True
            continue
        if re.match(r"^    \S", line):                     # another field of this patch
            in_patch = False
            continue
        if in_patch:
            m = OP_RE.match(line)
            if not m:
                cur["ops"].append(("?", line.strip(), ""))
            elif m.group(1).lower() == "load":
                name = (m.group(2) or "").lstrip("*")
                shift = number(m.group(3)) if m.group(3) else 0
                if name not in anchors or shift is None:
                    cur["ops"].append(("?", line.strip(), ""))
                    continue
                for op, a, v in anchors[name]["ops"]:
                    addr = number(a)
                    cur["ops"].append((op, hex(addr + shift) if addr is not None and op != "load" else a, v))
            else:
                cur["ops"].append((m.group(1).lower(), m.group(2) or "", m.group(3) or ""))
    return out



def number(text):
    t = (text or "").strip().strip('"')
    try:
        return int(t, 0)
    except ValueError:
        pass
    try:
        f = float(t)
    except ValueError:
        return None
    return int(f) if f.is_integer() else None


# Writes that become data written at start-up: their bytes, from the value as RPCS3 writes it.
INT_OPS = {"byte": (">B", 1), "be16": (">H", 2), "be32": (">I", 4), "bd32": (">I", 4), "be64": (">Q", 8),
           "bd64": (">Q", 8), "le16": ("<H", 2), "le32": ("<I", 4), "le64": ("<Q", 8)}
FLOAT_OPS = {"bef32": ">f", "bef64": ">d", "lef32": "<f", "lef64": "<d"}


def encode(op, text):
    """The bytes a data write puts in place, or None for a value this can't read."""
    t = (text or "").strip()
    if op in ("utf8", "c_utf8"):
        if len(t) >= 2 and t[0] == t[-1] and t[0] in "\"'":
            t = t[1:-1].replace('\\"', '"').replace("\\'", "'")
        b = t.encode("utf-8")
        return b + b"\0" if op == "c_utf8" else b
    if op in INT_OPS:
        fmt, size = INT_OPS[op]
        v = number(t)
        if v is None:
            return None
        return struct.pack(fmt, v & ((1 << (size * 8)) - 1))
    if op in FLOAT_OPS:
        try:
            return struct.pack(FLOAT_OPS[op], float(t.strip('"')))
        except ValueError:
            return None
    return None


def pick(values, chosen):
    """{value name: the text written for it}: the chosen value (a number, or one of the allowed labels), else the
    patch's default."""
    out = {}
    for v in values:
        t = str(chosen.get(v["name"], v["value"]))
        for label, val in v["allowed"]:
            if t == label:
                t = val
                break
        out[v["name"]] = t
    return out


def check_value(v, text):
    """None when text is a value the patch allows for v, else why not."""
    labels = [label for label, _ in v["allowed"]]
    if text in labels or text in [val for _, val in v["allowed"]]:
        return None
    if labels:
        return f"'{v['name']}' takes one of: {', '.join(labels)}"
    try:
        f = float(text)
    except ValueError:
        return f"'{v['name']}' takes a number"
    try:
        lo, hi = float(v["min"]), float(v["max"])
    except ValueError:
        return None
    if not lo <= f <= hi:
        return f"'{v['name']}' takes {v['min']} to {v['max']}"
    return None


# Patches that fit but do nothing good in this port, by RPCS3's name for them (lower case): greyed with the reason,
# and --add refuses them. None now.
NO_GOOD_HERE = {}

# Patches that fit and work, with something to know first: added to RPCS3's own notes in the list and in the mod's
# description. "Unlock FPS" sets the game's wait for the screen refresh to 0. Races then run at up to the screen's rate
# (120 on a 120 Hz screen: #195, test build 46; before test build 42 they stayed at 60), and B-Spec races and the menus
# before and after a race go from 30 to 60 (Keroppi, Europe 2.11, 18 Dec 2026). With it
# on, the lists of a LAN room (the cars to pick, the room's messages) stop scrolling or stop half way (Keroppi,
# 17 Dec; they scroll with it off). v0.1.255 greyed it for that; v0.1.261 lets it be added again, with this note.
PORT_NOTES = {
    "unlock fps": "In this port: races are no longer held at 60 fps, and B-Spec races and the menus before and after "
                  "a race are no longer held at 30. With it on, the lists in a LAN room stop scrolling, so take it out "
                  "(and let the game build again) before LAN play.",
}


def no_good_here(name):
    """The reason a patch that fits is still left out (NO_GOOD_HERE), or None."""
    return NO_GOOD_HERE.get((name or "").strip().lower())


def notes_of(name, p):
    """RPCS3's notes for a patch, with this port's note (PORT_NOTES) after them."""
    mine = PORT_NOTES.get((name or "").strip().lower(), "")
    return " ".join(t for t in (p.get("notes") or "", mine) if t)


def convert(patch, elf, chosen=None):
    """(instruction swaps [(addr, orig, new)], data runs [(addr, orig bytes, new bytes)], None) when the patch fits;
    (None, None, reason) when it doesn't. chosen: {configurable value name: value}, the rest at their defaults."""
    ops = patch["ops"]
    if not ops:
        return None, None, "has no writes"
    vals = pick(patch.get("values", []), chosen or {})

    def value(op, v):
        t = (v or "").strip()
        if op not in ("utf8", "c_utf8") and len(t) >= 2 and t[0] == t[-1] == '"' and t[1:-1] in vals:
            return vals[t[1:-1]]
        return t

    words = {}                      # instruction address -> its new word, writes applied in order
    data = {}                       # data byte address -> its new byte, in order
    for op, a, v in ops:
        if op == "?":
            return None, None, f"has a line this can't read ({a[:40]})"
        addr = number(a)
        if addr is None:
            return None, None, "has an address this can't read"
        v = value(op, v)
        if elf.is_code(addr):
            size = {"be32": 4, "be16": 2, "byte": 1}.get(op)
            if size is None:
                return None, None, f"writes data into the game's code at 0x{addr:08X}"
            if not elf.is_lifted(addr & ~3):
                return None, None, f"changes code outside the functions the port converted (0x{addr:08X})"
            val = number(v)
            if val is None:
                return None, None, "has a value this can't read"
            if addr % size:
                return None, None, f"writes {size} bytes at 0x{addr:08X}, not aligned"
            base = addr & ~3
            orig = elf.code_word(base)
            if orig is None:
                return None, None, f"writes past the game's code at 0x{addr:08X}"
            shift = (4 - size - (addr & 3)) * 8              # big-endian: the bytes' place in the word
            mask = ((1 << (size * 8)) - 1) << shift
            cur = words.get(base, orig)
            words[base] = (cur & ~mask & 0xFFFFFFFF) | ((val << shift) & mask)
            continue
        if op not in INT_OPS and op not in FLOAT_OPS and op not in ("utf8", "c_utf8"):
            return None, None, f"has a '{op}' write (code of its own or a jump can't be added after lifting)"
        b = encode(op, v)
        if b is None:
            return None, None, "has a value this can't read"
        for i, x in enumerate(b):
            ad = addr + i
            if elf.byte(ad) is None:
                return None, None, f"writes outside the memory the game loads (0x{ad:08X}: new code or data of its own)"
            if elf.is_code(ad):
                return None, None, f"writes over the game's code at 0x{ad:08X}"
            data[ad] = x
    swaps = []
    for base, new in sorted(words.items()):
        orig = elf.code_word(base)
        if new == orig:
            continue
        # A branch can't be the replacement (the lifter has no labels for new targets), nor the
        # original when it never falls through (b, blr, bctr): the code after it may not be lifted
        # as reachable from there. A conditional branch (bc) may become a plain instruction.
        if (new >> 26) in (16, 17, 18, 19) or (orig >> 26) in (17, 18, 19):
            return None, None, f"changes a branch at 0x{base:08X} (new code paths can't be added after lifting)"
        swaps.append((base, orig, new))
    runs = []
    for ad in sorted(data):
        o = elf.byte(ad)
        if data[ad] == o:
            continue
        if runs and runs[-1][0] + len(runs[-1][2]) == ad:
            runs[-1][1].append(o)
            runs[-1][2].append(data[ad])
        else:
            runs.append([ad, bytearray([o]), bytearray([data[ad]])])
    runs = [(ad, bytes(o), bytes(n)) for ad, o, n in runs]
    if not swaps and not runs:
        return None, None, "changes nothing in this EBOOT"
    return swaps, runs, None


def taken(mods_dir, sha1, skip):
    """({instruction address: mod name}, {data byte address: mod name}) already changed by the mods in mods_dir
    for this EBOOT."""
    code, data = {}, {}
    for mj in sorted(Path(mods_dir).glob("*/mod.json")) if Path(mods_dir).is_dir() else []:
        if mj.parent.name == skip:
            continue
        try:
            m = json.loads(mj.read_text(encoding="utf-8"))
            name = str(m.get("name") or mj.parent.name)
            for p in (m.get("patches") or {}).get(sha1, []):
                code[int(str(p["addr"]), 0)] = name
            for w in (m.get("data") or {}).get(sha1, []):
                ad = int(str(w["addr"]), 0)
                for i in range(len(bytes.fromhex(w["new"]))):
                    data[ad + i] = name
        except (ValueError, KeyError, TypeError, AttributeError):
            continue
    return code, data


def slug(name):
    s = re.sub(r"[^a-z0-9]+", "-", name.lower()).strip("-")
    return ("rpcs3-" + s)[:48].rstrip("-")


def current_values(mod_json):
    """{value name: value} an added mod was made with."""
    try:
        m = json.loads(Path(mod_json).read_text(encoding="utf-8"))
        return {str(v["name"]): str(v["value"]) for v in m.get("values") or []}
    except (OSError, ValueError, KeyError, TypeError):
        return {}


def main():
    try:
        sys.stdout.reconfigure(encoding="utf-8")
    except Exception:
        pass
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("patch_yml", help="RPCS3's patch.yml (or imported_patch.yml)")
    ap.add_argument("--add", action="append", default=[], metavar="NAME", help="patch name to turn into a mod")
    ap.add_argument("--set", action="append", default=[], metavar="VALUE=X",
                    help="a patch's configurable value (a number, or one of its choices), for --add")
    ap.add_argument("--json", action="store_true", help="list the patches for this copy as JSON")
    ap.add_argument("--elf", default=str(ROOT / "input" / "EBOOT.elf"))
    ap.add_argument("--functions", default=None, help="the lifter's functions.json (default analysis/functions.json)")
    ap.add_argument("--mods", default=str(ROOT / "mods"))
    a = ap.parse_args()

    chosen = {}
    for s in a.set:
        k, sep, v = s.partition("=")
        if not sep:
            print(f"--set {s}: write it as NAME=VALUE")
            return 2
        chosen[k.strip()] = v.strip()

    elf = Elf(Path(a.elf), a.functions)
    patches = parse_patches(Path(a.patch_yml), elf.ppu)
    results = {name: convert(p, elf) for name, p in patches.items()}
    # Left out though it fits: what it would change is kept (an added one's "code" count tells the launcher that
    # taking it away needs the game built again).
    results = {name: (r[0], r[1], no_good_here(name) or r[2]) for name, r in results.items()}
    if a.json:
        out = []
        for name, (swaps, runs, why) in sorted(results.items(), key=lambda kv: kv[0].lower()):
            p = patches[name]
            mj = Path(a.mods) / slug(name) / "mod.json"
            cur = current_values(mj)
            out.append({"name": name, "author": p["author"], "notes": notes_of(name, p), "fits": why is None, "why": why or "",
                        "code": len(swaps or []), "data": sum(len(n) for _, _, n in runs or []), "mod": slug(name),
                        "added": mj.exists(),
                        "values": [dict(v, current=cur.get(v["name"], v["value"])) for v in p.get("values", [])]})
        print(json.dumps({"ppu": elf.ppu, "sha1": elf.sha1, "patches": out}, ensure_ascii=False))
        return 0
    print(f"This copy's EBOOT: {elf.ppu} (file SHA-1 {elf.sha1[:12]}...)")
    if not patches:
        print("The patch file has no patches for it.")
        return 1 if a.add else 0
    if not a.add:
        for name, (swaps, runs, why) in results.items():
            by = f" ({patches[name]['author']})" if patches[name]["author"] else ""
            if why is None:
                parts = ([f"{len(swaps)} instruction(s)"] if swaps else []) + \
                        ([f"{sum(len(n) for _, _, n in runs)} byte(s) of data"] if runs else [])
                vals = patches[name].get("values", [])
                extra = ("; settings: " + ", ".join(f"{v['name']}={v['value']}" for v in vals)) if vals else ""
                print(f"  fits:    {name}{by}: {', '.join(parts)}{extra}")
            else:
                print(f"  doesn't: {name}{by}: {why}")
        print('Add one with --add "<name>" (and --set "<setting>=<value>" for its settings). Instructions need'
              ' scripts\\relift.ps1 and scripts\\build.cmd gt5 after; data alone takes effect at the next start.')
        return 0

    status, rebuild = 0, False
    for want in a.add:
        name = next((n for n in patches if n.lower() == want.lower()), None)
        if name is None:
            print(f"'{want}': no patch by that name for this EBOOT")
            status = 1
            continue
        p = patches[name]
        vals = p.get("values", [])
        mine = {v["name"]: chosen[v["name"]] for v in vals if v["name"] in chosen}
        bad = [w for w in (check_value(v, mine[v["name"]]) for v in vals if v["name"] in mine) if w]
        if bad:
            print(f"'{name}': {'; '.join(bad)}")
            status = 1
            continue
        why = no_good_here(name)
        swaps, runs = None, None
        if why is None:
            swaps, runs, why = convert(p, elf, mine)
        if why is not None:
            print(f"'{name}' doesn't fit: {why}")
            status = 1
            continue
        mod = slug(name)
        code_by, data_by = taken(a.mods, elf.sha1, mod)
        both = sorted({code_by[ad] for ad, _, _ in swaps if ad in code_by} |
                      {data_by[ad + i] for ad, _, n in runs for i in range(len(n)) if ad + i in data_by})
        if both:
            print(f"'{name}' changes what {', '.join(both)} already changes: use that mod instead")
            status = 1
            continue
        desc = f"{name}: RPCS3 patch" + (f" by {p['author']}" if p["author"] else "") + \
               (f". {notes_of(name, p)}" if notes_of(name, p) else "")
        doc = {"name": mod, "description": desc, "default": True, "source": "rpcs3", "title": name,
               "author": p["author"]}
        if vals:
            doc["values"] = [{"name": v["name"], "type": v["type"], "min": v["min"], "max": v["max"],
                              "allowed": v["allowed"], "default": v["value"],
                              "value": mine.get(v["name"], v["value"])} for v in vals]
        if swaps:
            doc["patches"] = {elf.sha1: [{"addr": f"0x{ad:08X}", "orig": f"0x{o:08X}", "new": f"0x{n:08X}",
                                          "note": f"from RPCS3's patch list ({elf.ppu})"} for ad, o, n in swaps]}
            rebuild = True
        if runs:
            doc["data"] = {elf.sha1: [{"addr": f"0x{ad:08X}", "orig": o.hex().upper(), "new": n.hex().upper()}
                                      for ad, o, n in runs]}
        out = Path(a.mods) / mod / "mod.json"
        out.parent.mkdir(parents=True, exist_ok=True)
        out.write_text(json.dumps(doc, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
        env = "GT5_MOD_" + mod.replace("-", "_").upper()
        parts = ([f"{len(swaps)} instruction(s)"] if swaps else []) + \
                ([f"{sum(len(n) for _, _, n in runs)} byte(s) of data"] if runs else [])
        print(f"'{name}': {', '.join(parts)} -> {out} (on; {env}=0 turns it off)")
    if status == 0:
        print("Now run scripts\\relift.ps1, then scripts\\build.cmd gt5." if rebuild
              else "It takes effect at the next start.")
    return status


if __name__ == "__main__":
    sys.exit(main())
