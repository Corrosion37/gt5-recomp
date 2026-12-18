#!/usr/bin/env python3
"""The mods in GT5/mods: what each one does on this copy of the game, and mods as zip files to share.

    python scripts/mod_tool.py status                       every mod: what it changes, whether it fits this game
    python scripts/mod_tool.py check   <mod.zip | folder>   would this mod install, and what would it do here
    python scripts/mod_tool.py install <mod.zip | folder>   check it, then put it in GT5/mods/<name>
    python scripts/mod_tool.py export  <name> <out.zip>     a mod of yours as a zip someone else can install
    python scripts/mod_tool.py index-entry <mod.zip> --url <https link to the zip>   its entry for mods-index.json
    python scripts/mod_tool.py index-check <mods-index.json> [<mod.zip>...]         the index, and each zip against it

--json prints one JSON object instead of text (the launcher's Mods page reads that), --replace lets install put a
newer copy over a mod that is already there, --as <name> gives an exported mod another name, --sha256 <hex> makes
check and install refuse a zip that is not that file (the launcher's mod list gives it), --page and --releases fill
an index entry's page link and release names.

The mods' order is GT5/mods/order.txt (one folder a line, the top of the launcher's Mods page first; the folders it
does not name follow in name order), as the game reads it (src/gt5_modjson.h). Where two mods change the same thing,
the one that comes first wins; status lists every such pair per mod ("conflicts": what, and who wins). Game code is
the exception: scripts/mods.py builds both versions in and the name that sorts first wins, whatever the order.

mods-index.json (the launcher's Find mods window reads it from the published repository; MODDING.md has the format):
{"format": 1, "mods": [{"name", "title", "author", "version", "description", "changes": [...], "releases": [...],
"eboots": [...], "zip": "https://...", "size": n, "sha256": "...", "page": "https://..."}]}. index-entry makes one
from a zip; index-check says what is wrong with an index and whether each zip given is the one its entry names.

A mod zip holds one mod.json, at the top or in one folder, and may have text files (.txt, .md) and a picture
(preview.png / .jpg) beside it. Nothing else is ever copied out of a zip: a mod is data this port reads, never a
program. Before a mod goes in, its game-code part is checked against this copy's EBOOT the way scripts/mods.py
checks it at a re-lift, so a mod with a mistake is refused here instead of stopping the next build.

"status" says per mod:
  fits     yes / no (made for another release or update of the game: it does nothing here) / unknown (no EBOOT)
  built    for a mod that changes the game's code: whether the game was built with it (analysis/insn_patches.json,
           which the last re-lift wrote); "no" means it does nothing until the game is built again
  clashes  other mods that change the same place (any kind: code, data, car values, event values, files)
  conflicts  the same, one entry per other mod and kind: {"with": folder, "name", "kind", "what", "count", "wins": folder}
  mistake  why the game can't be built while this mod is here
"""
import argparse
import hashlib
import io
import json
import os
import re
import shutil
import struct
import sys
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
NAME = re.compile(r"[a-z0-9][a-z0-9-]{0,47}")
# half-rate, unlock-fps and real-prices come with the port; car-stats is the one the launcher's Car stats window writes.
RESERVED = {"half-rate", "unlock-fps", "car-stats", "event-changes", "real-prices"}
TEXT_EXT, PICTURES = {".txt", ".md"}, {"preview.png", "preview.jpg", "preview.jpeg"}
MAX_JSON, MAX_TEXT, MAX_PICTURE, MAX_EXTRA = 8 << 20, 1 << 20, 4 << 20, 12
LO, HI = 0x00010000, 0x10000000     # where the EBOOT and its data are (src/gt5_moddata.cpp)


class Refused(Exception):
    """Why a mod can't go in: a short code the launcher has words for, and a plain sentence."""
    def __init__(self, why, text):
        Exception.__init__(self, text)
        self.why, self.text = why, text


class Eboot:
    """The decrypted EBOOT.elf: its SHA-1 (what mod.json lists are keyed by) and its loaded bytes by address."""
    def __init__(self, path):
        self.d = Path(path).read_bytes()
        self.sha1 = hashlib.sha1(self.d).hexdigest().upper()
        d = self.d
        e_phoff = struct.unpack(">Q", d[32:40])[0]
        e_phentsize, e_phnum = struct.unpack(">HH", d[54:58])
        self.segs = []
        for i in range(e_phnum):
            o = e_phoff + i * e_phentsize
            p_type, _, p_offset, p_vaddr, _, p_filesz, p_memsz = struct.unpack(">IIQQQQQ", d[o:o + 48])
            if p_type == 1 and p_memsz:
                self.segs.append((p_vaddr, p_offset, p_filesz, p_memsz))

    def word(self, addr):
        """The instruction word at addr, as scripts/mods.py reads it (file bytes only)."""
        for va, off, fsz, _ in self.segs:
            if fsz and va <= addr < va + fsz - 3:
                return struct.unpack(">I", self.d[off + addr - va:off + addr - va + 4])[0]
        return None

    def find(self, words):
        pat = b"".join(struct.pack(">I", w) for w in words)
        out = []
        for va, off, fsz, _ in self.segs:
            i = self.d.find(pat, off, off + fsz)
            while i >= 0:
                if (i - off) % 4 == 0:
                    out.append(va + i - off)
                i = self.d.find(pat, i + 1, off + fsz)
        return out

    def data(self, addr, n):
        """n bytes as the game finds them once the EBOOT is loaded (zeros past a segment's file part), or None."""
        for va, off, fsz, msz in self.segs:
            if va <= addr and addr + n <= va + msz:
                o = addr - va
                got = self.d[off + o:off + min(o + n, fsz)] if o < fsz else b""
                return got + b"\0" * (n - len(got))
        return None


def load_eboot(gt5):
    f = Path(gt5) / "input" / "EBOOT.elf"
    try:
        return Eboot(f) if f.is_file() else None
    except (OSError, struct.error):
        return None


def nonempty_lists(part):
    return isinstance(part, dict) and any(isinstance(v, list) and v for v in part.values())


def check_code(name, m, eb):
    """The "patches" part against this EBOOT, as scripts/mods.py does it.
    -> (state, detail, [(addr, orig, new)]): none | unknown | other | ok | error."""
    part = m.get("patches")
    if not nonempty_lists(part):
        return "none", "", []
    for key, lst in part.items():
        if not isinstance(lst, list) or any(not isinstance(p, dict) for p in lst):
            return "error", "\"patches\" holds lists of {addr, orig, new} or {find, new}", []
    if not NAME.fullmatch(name):
        return "error", "its name must be lowercase letters, digits and dashes", []
    if eb is None:
        return "unknown", "", []
    mine = part.get(eb.sha1) or part.get(eb.sha1.lower()) or part.get("*")
    if not mine:
        return "other", "it has no list for this copy of the game", []
    out = []
    for p in mine:
        if "find" in p:
            try:
                words = [int(w, 16) for w in str(p["find"]).split()]
                at = int(p.get("at", 0))
                if not words or not 0 <= at < len(words):
                    raise ValueError
            except (ValueError, TypeError):
                return "error", "\"find\" is a run of hex instruction words, \"at\" an index into it", []
            hits = eb.find(words)
            if len(hits) != 1:
                return "other", f"its code turns up {len(hits)} times in this copy of the game, not once", []
            addr, orig = hits[0] + 4 * at, words[at]
            try:
                new = int(str(p["new"]), 0)
            except (KeyError, ValueError):
                return "error", "each patch needs \"new\" as a number", []
        else:
            try:
                addr, orig, new = (int(str(p[k]), 0) for k in ("addr", "orig", "new"))
            except (KeyError, ValueError):
                return "error", "each patch needs addr, orig and new as numbers", []
            have = eb.word(addr)
            if have is None:
                return "error", f"0x{addr:08X} is not in the game's code", []
            if have != orig:
                return "error", f"0x{addr:08X} holds 0x{have:08X}, the mod expects 0x{orig:08X}", []
        out.append((addr, orig, new & 0xFFFFFFFF))
    return "ok", "", out


def read_writes(lst):
    """One "data" list -> [(addr, orig bytes, new bytes)], or None when it can't be read (gt5_moddata.cpp's rules)."""
    if not isinstance(lst, list):
        return None
    out = []
    for w in lst:
        if not isinstance(w, dict):
            return None
        a, o, n = w.get("addr"), w.get("orig"), w.get("new")
        if not isinstance(o, str) or not isinstance(n, str):
            return None
        try:
            addr = int(a, 0) if isinstance(a, str) else int(a) if isinstance(a, (int, float)) and a >= 0 else None
            ob, nb = bytes.fromhex(re.sub(r"\s+", "", o)), bytes.fromhex(re.sub(r"\s+", "", n))
        except (ValueError, TypeError):
            return None
        if addr is None or not ob or len(ob) != len(nb) or addr < LO or addr + len(nb) > HI:
            return None
        out.append((addr, ob, nb))
    return out


def data_lists(m):
    """The "data" part's lists of writes, or None when one can't be read."""
    lists = []
    for key, lst in (m.get("data") or {}).items():
        if isinstance(lst, list) and not lst:
            continue
        w = read_writes(lst)
        if w is None:
            return None
        lists.append(w)
    return lists


def check_data(m, eb):
    """The "data" part. -> (state, detail, [(addr, orig, new)]): none | unknown | other | ok | error."""
    part = m.get("data")
    if not nonempty_lists(part):
        return "none", "", []
    lists = data_lists(m)
    if lists is None:
        return "error", "a \"data\" list holds {addr, orig, new} with orig and new as hex bytes of one length", []
    if eb is None:
        return "unknown", "", []
    for w in lists:                     # the first list whose every "orig" is there is the one the game writes
        if all(eb.data(a, len(o)) == o for a, o, _ in w):
            return "ok", "", w
    return "other", "none of its lists matches this copy of the game", []


def data_on_top(m, eb, written):
    """A mod made on top of mods before it (src/gt5_moddata.cpp): its first list whose every "orig" is what the EBOOT
    holds once their writes are in (written: {addr: (byte, folder)}). -> (writes, {folders under it}) or None."""
    for w in data_lists(m) or []:
        under = set()
        ok = True
        for a, o, _ in w:
            have = eb.data(a, len(o))
            if have is None:
                ok = False
                break
            b = bytearray(have)
            for i in range(len(o)):
                if a + i in written:
                    b[i] = written[a + i][0]
                    under.add(written[a + i][1])
            if bytes(b) != o:
                ok = False
                break
        if ok and under:
            return w, under
    return None


def car_fields(m):
    """{(car label, field)} of the "cars" part ("*" = every car), as src/gt5_carstats.cpp tells them apart."""
    out = set()
    cars = m.get("cars")
    if isinstance(cars, dict):
        for car, fields in cars.items():
            if isinstance(fields, dict):
                out |= {(str(car).lower(), str(f)) for f in fields}
    return out


EVENT_TAGS = {"experience": ["point"], "laps": ["race_limit_laps"],
              "opponents": ["ai_skill", "ai_skill_breaking", "ai_skill_cornering"]}


def event_fields(m):
    """{(event file, tag)} of the "events" part ("*" = every event file), as src/gt5_modevents.cpp keys them."""
    out = set()
    ev = m.get("events")
    if isinstance(ev, dict):
        for key, fields in ev.items():
            if not isinstance(fields, dict):
                continue
            k = str(key).replace("\\", "/").lower()
            if len(k) > 4 and k.endswith(".xml"):
                k = k[:-4]
            k = k.lstrip("/")
            if k.startswith("textdata/gt5/"):
                k = k[13:]
            if k:
                out |= {(k, t) for f in fields for t in EVENT_TAGS.get(f, [f])}
    return out


def file_paths(folder, limit=50000):
    """The paths a mod's files folder replaces, as src/gt5_modfiles.cpp keys them (lower case, '/')."""
    root = Path(folder) / "files"
    out = set()
    try:
        for p in root.rglob("*"):
            if p.is_file():
                out.add("/".join(x for x in p.relative_to(root).as_posix().lower().split("/") if x))
                if len(out) >= limit:
                    break
    except (OSError, ValueError):
        pass
    return out


def check_cars(m):
    if "cars" not in m:
        return "none", ""
    cars = m["cars"]
    if not isinstance(cars, dict) or any(not isinstance(v, dict) for v in cars.values()):
        return "error", "\"cars\" holds a car label with its values, such as {\"_500_f_68\": {\"weight\": 450}}"
    return "ok", ""


def check_events(m):
    if "events" not in m:
        return "none", ""
    ev = m["events"]
    if not isinstance(ev, dict) or any(not isinstance(v, dict) for v in ev.values()):
        return "error", "\"events\" holds an event file (or \"*\") with its values, such as {\"*\": {\"prize\": \"x2\"}}"
    return "ok", ""


def built_in(gt5, name, patches):
    """Was the game's code last lifted with these patches of this mod (analysis/insn_patches.json)? A copy of the
    game that was built somewhere else has no such list: then, does its gt5.exe know the mod's switch at all."""
    guard = "g_mod_" + name.replace("-", "_")
    listed = Path(gt5) / "analysis" / "insn_patches.json"
    if not listed.is_file():
        try:
            import mmap
            with open(Path(gt5) / "build" / "gt5.exe", "rb") as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as mm:
                return mm.find(("GT5_MOD_" + name.replace("-", "_").upper()).encode() + b"\0") >= 0
        except (OSError, ValueError):
            return False
    try:
        have = json.loads(listed.read_text(encoding="utf-8"))["patches"]
    except (OSError, ValueError, KeyError):
        return False
    mine = {(int(p["addr"], 0), int(p["new"], 0)) for p in have if p.get("guard") == guard}
    return mine == {(a, n) for a, _, n in patches}


def has_files(folder):
    """Does the mod's folder hold a files folder with a file in it (src/gt5_modfiles.cpp: they replace the game's)?"""
    try:
        return any(p.is_file() for p in (Path(folder) / "files").rglob("*"))
    except OSError:
        return False


def describe(name, m, eb, gt5, files=False):
    """What one mod.json does on this copy of the game (files: its folder has a files folder)."""
    s = lambda k: str(m.get(k) or "") if isinstance(m.get(k), (str, int, float)) else ""
    cs, cd, cp = check_code(name, m, eb)
    ds, dd, dr = check_data(m, eb)
    ks, kd = check_cars(m)
    es, ed = check_events(m)
    r = {"name": name, "title": s("title"), "author": s("author"), "version": s("version"), "url": s("url"),
         "description": s("description"), "source": s("source"), "default": m.get("default") is True,
         "switch": "GT5_MOD_" + name.replace("-", "_").upper(),
         "code": cs != "none", "data": ds != "none", "cars": ks != "none", "events": es != "none", "files": bool(files),
         "mistake": "", "why": "", "built": None, "clashes": [], "conflicts": [], "on_top": [],
         "_code": cp, "_data": [(a, len(o)) for a, o, _ in dr], "_dataw": dr, "_dstate": ds, "_ddetail": dd,
         "_cars": car_fields(m) if ks == "ok" else set(), "_events": event_fields(m) if es == "ok" else set(),
         "_files": set(), "_m": m}
    for state, detail in ((cs, cd), (ds, dd), (ks, kd), (es, ed)):
        if state == "error":
            r["mistake"] = detail
            break
    if not (r["code"] or r["data"] or r["cars"] or r["events"] or r["files"]):
        r["fits"], r["why"] = False, "it changes nothing: it has no \"patches\", \"data\", \"cars\" or \"events\" part and no files folder"
    elif r["mistake"]:
        r["fits"] = False
    elif "ok" in (cs, ds, ks, es) or r["files"]:
        r["fits"] = True
    elif "unknown" in (cs, ds):
        r["fits"] = None
    else:
        r["fits"], r["why"] = False, cd or dd
    if cs == "ok":
        r["built"] = built_in(gt5, name, cp)
    return r


def mod_order(mods_dir, folders):
    """The folders in the mods' order, as src/gt5_modjson.h's mod_folders() reads it: the ones GT5/mods/order.txt
    names (one a line, '#' lines skipped, names compared in any case), then the others in name order."""
    folders = sorted(folders)
    try:
        text = (Path(mods_dir) / "order.txt").read_text(encoding="utf-8-sig", errors="replace")
    except OSError:
        return folders
    out, taken = [], set()
    for line in text.splitlines():
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        for f in folders:
            if f not in taken and f.lower() == line.lower():
                taken.add(f)
                out.append(f)
                break
    return out + [f for f in folders if f not in taken]


def apply_data_order(mods, eb):
    """The "data" parts in the mods' order (src/gt5_moddata.cpp): a mod that writes bytes a mod before it writes is
    left out whole (its conflict says so); a mod made on top of one before it (its "orig" is what that one wrote)
    goes on after it and fits."""
    written = {}
    for r in mods:
        if r["_dstate"] == "other" and eb is not None and not r["mistake"]:
            top = data_on_top(r["_m"], eb, written)
            if top:
                r["_dataw"], under = top
                r["_data"] = [(a, len(o)) for a, o, _ in r["_dataw"]]
                r["on_top"] = sorted(under)
                r["_dstate"] = "ok"
                if r["fits"] is False and r["why"] == r["_ddetail"]:
                    r["fits"], r["why"] = True, ""
        if r["_dstate"] != "ok":
            continue
        if not r["on_top"] and any(a + i in written for a, o, _ in r["_dataw"] for i in range(len(o))):
            continue                    # left out: the mod before it keeps those bytes
        for a, _, n in r["_dataw"]:
            for i, b in enumerate(n):
                written[a + i] = (b, r["folder"])


def conflict_what(kind, items):
    """A few words for the first thing two mods both change."""
    x = sorted(items)[0]
    if kind in ("code", "data"):
        return "0x%08X" % x
    if kind in ("cars", "events"):
        return ("* " if x[0] == "*" else x[0] + " ") + x[1]
    return x


def find_clashes(mods):
    """Mods (in the mods' order) that change the same thing. Each gets the other's name in "clashes" and an entry in
    "conflicts" per kind with who wins: the one that comes first, but for game code the name that sorts first
    (scripts/mods.py), and not for a mod made on top of the other's data."""
    for i, a in enumerate(mods):
        for b in mods[i + 1:]:
            found = []
            code = {x[0] for x in a["_code"]} & {x[0] for x in b["_code"]}
            if code:
                found.append(("code", code, a if a["name"] <= b["name"] else b))
            data = {x for x, n in b["_data"] for y, m in a["_data"] if x < y + m and y < x + n}
            if data and a["folder"] not in b["on_top"]:
                found.append(("data", data, a))
            for kind in ("cars", "events", "files"):
                both = a["_" + kind] & b["_" + kind]
                if both:
                    found.append((kind, both, a))
            if found and b["name"] not in a["clashes"]:
                a["clashes"].append(b["name"])
                b["clashes"].append(a["name"])
            for kind, items, win in found:
                what = conflict_what(kind, items)
                for x, y in ((a, b), (b, a)):
                    x["conflicts"].append({"with": y["folder"], "name": y["name"], "kind": kind, "what": what,
                                           "count": len(items), "wins": win["folder"]})


def public(r):
    return {k: v for k, v in r.items() if not k.startswith("_")}


def status(gt5):
    eb = load_eboot(gt5)
    mods = []
    d = Path(gt5) / "mods"
    found = {mj.parent.name: mj for mj in d.glob("*/mod.json")} if d.is_dir() else {}
    order = mod_order(d, list(found))
    for folder in order:
        mj = found[folder]
        try:
            m = json.loads(mj.read_text(encoding="utf-8-sig"))
            if not isinstance(m, dict):
                raise ValueError("not an object")
        except (OSError, ValueError) as e:
            mods.append({"name": folder, "folder": folder, "title": "", "author": "", "version": "", "url": "",
                         "description": "", "source": "", "default": False, "switch": "", "code": False, "data": False,
                         "cars": False, "events": False, "files": False, "fits": False, "why": "", "built": None, "clashes": [],
                         "conflicts": [], "on_top": [], "_code": [], "_data": [],
                         "mistake": f"mod.json can't be read ({e})"})
            continue
        r = describe(str(m.get("name") or folder), m, eb, gt5, has_files(mj.parent))
        r["folder"] = folder
        if r["files"]:
            r["_files"] = file_paths(mj.parent)
        mods.append(r)
    fit = [m for m in mods if "_m" in m]
    apply_data_order(fit, eb)
    find_clashes([m for m in fit if m["fits"]])
    return {"eboot": eb.sha1 if eb else "", "order": order, "mods": [public(m) for m in mods]}


# ---- a mod as a zip or a folder -------------------------------------------------------------------------------------

DEVICES = {"con", "prn", "aux", "nul", "conin$", "conout$"} | {p + c for p in ("com", "lpt") for c in "123456789\u00b9\u00b2\u00b3"}


def plain_name(name):
    """A file name that stays in the mod's own folder on Windows: no folder, no drive or stream (a colon: a zip's
    "C:notes.txt" was written by pathlib to the current folder of drive C, outside GT5\\mods), no device (CON, NUL,
    COM1 ...), no control characters, not hidden, no dot or space at the end (Windows drops them)."""
    if not name or len(name) > 100 or name.startswith(".") or name[-1] in ". ":
        return False
    if any(c in '<>:"/\\|?*' or ord(c) < 32 for c in name):
        return False
    return name.split(".")[0].rstrip(" ").lower() not in DEVICES


def extra_ok(name, size):
    """A file beside mod.json that goes along: a text file or the preview picture, of a sane size."""
    if not plain_name(name):
        return False
    low = name.lower()
    if low in PICTURES:
        return size <= MAX_PICTURE
    return os.path.splitext(low)[1] in TEXT_EXT and size <= MAX_TEXT


def read_package(src):
    """-> (mod.json's bytes, {file name: bytes} of what goes along, [names left out])."""
    src = Path(src)
    if src.is_dir():
        mj = src / "mod.json"
        inner = [p for p in src.glob("*/mod.json")]
        if not mj.is_file() and len(inner) == 1:
            mj = inner[0]
        if not mj.is_file():
            raise Refused("nomod", "There's no mod.json in that folder")
        if mj.stat().st_size > MAX_JSON:
            raise Refused("toobig", "Its mod.json is too big")
        extras, left = {}, []
        for p in sorted(mj.parent.iterdir()):
            if p.name == "mod.json":
                continue
            # (a link is left out: Share would have put the file it points at, anywhere on the PC, in the zip)
            if p.is_file() and not p.is_symlink() and extra_ok(p.name, p.stat().st_size) and len(extras) < MAX_EXTRA:
                extras[p.name] = p.read_bytes()
            else:
                left.append(p.name)
        return mj.read_bytes(), extras, left
    if not src.is_file():
        raise Refused("nofile", f"There's no file {src}")
    try:
        z = zipfile.ZipFile(src)
    except (zipfile.BadZipFile, OSError):
        raise Refused("nozip", "This isn't a zip that can be read")
    with z:
        infos = [i for i in z.infolist() if not i.is_dir()]
        if len(infos) > 2000:
            raise Refused("notmod", "This zip isn't a mod for GT5\\mods (it has too many files)")
        names = [i.filename.replace("\\", "/") for i in infos]
        mods = [n for n in names if n.split("/")[-1] == "mod.json" and n.count("/") <= 1]
        if not mods:
            raise Refused("nomod", "This zip has no mod.json: it isn't a mod for GT5\\mods")
        if len(mods) > 1:
            raise Refused("many", "This zip holds more than one mod: install them one at a time")
        base = mods[0][:-len("mod.json")]
        info = infos[names.index(mods[0])]
        if info.file_size > MAX_JSON:
            raise Refused("toobig", "Its mod.json is too big")
        try:
            raw = z.read(info)
            extras, left = {}, []
            for i, n in zip(infos, names):
                if n == mods[0]:
                    continue
                leaf = n[len(base):] if n.startswith(base) else None
                if leaf and "/" not in leaf and extra_ok(leaf, i.file_size) and len(extras) < MAX_EXTRA:
                    extras[leaf] = z.read(i)
                else:
                    left.append(n)
        except (zipfile.BadZipFile, OSError, RuntimeError):
            raise Refused("nozip", "This zip can't be read (damaged, or it has a password)")
        return raw, extras, left


def check_package(src, gt5, rename=None):
    """Read and check a mod. -> (name, what it does here, mod.json bytes, extras, left out)."""
    raw, extras, left = read_package(src)
    try:
        m = json.loads(raw.decode("utf-8-sig"))
        if not isinstance(m, dict):
            raise ValueError
    except (ValueError, UnicodeDecodeError):
        raise Refused("badjson", "Its mod.json isn't valid JSON")
    if rename:
        m["name"] = rename
        raw = (json.dumps(m, indent=2, ensure_ascii=False) + "\n").encode("utf-8")
    name = m.get("name")
    if not isinstance(name, str) or not NAME.fullmatch(name):
        raise Refused("badname", "Its mod.json needs a \"name\" of lowercase letters, digits and dashes (48 at most)")
    if name in RESERVED:
        raise Refused("reserved", f"The name {name} is one the port uses itself: the mod needs another \"name\"")
    # A files folder (changed copies of the game's files) is not carried in a zip or installed from here.
    if any(x == "files" or "/files/" in "/" + x.replace("\\", "/") for x in left):
        raise Refused("files", "This mod comes with a files folder, which a zip doesn't carry: "
                               "copy the mod's folder into GT5\\mods by hand")
    r = describe(name, m, load_eboot(gt5), gt5)
    if not (r["code"] or r["data"] or r["cars"] or r["events"]):
        raise Refused("empty", "This mod changes nothing: its mod.json has no \"patches\", \"data\", \"cars\" or \"events\" part")
    if r["mistake"]:
        raise Refused("mistake", r["mistake"])
    return name, r, raw, extras, left


def check_sha256(src, want):
    """--sha256: the zip must be this very file (the launcher's mod list names it), before anything is read from it."""
    if not want:
        return
    if not re.fullmatch(r"[0-9a-fA-F]{64}", want):
        raise Refused("hash", "--sha256 takes 64 hex digits")
    if not Path(src).is_file():
        raise Refused("hash", "Only a zip file can be checked against the mod list")
    h = hashlib.sha256()
    with open(src, "rb") as f:
        for block in iter(lambda: f.read(1 << 20), b""):
            h.update(block)
    if h.hexdigest().lower() != want.lower():
        raise Refused("hash", "This zip is not the file the mod list names (it differs from it): nothing was installed")


def install(src, gt5, replace=False):
    name, r, raw, extras, left = check_package(src, gt5)
    dest = Path(gt5) / "mods" / name
    try:
        s, d = Path(src).resolve(), dest.resolve()
        same = Path(src).is_dir() and dest.exists() and (s == d or s in d.parents or d in s.parents)
    except OSError:
        same = False
    if same:
        raise Refused("there", f"That folder is the installed mod {name} itself")
    was_there = dest.exists()
    if was_there and not replace:
        raise Refused("there", f"A mod named {name} is already there")
    tmp = dest.parent / (".adding-" + name)
    if tmp.exists():
        shutil.rmtree(tmp)
    tmp.mkdir(parents=True)
    (tmp / "mod.json").write_bytes(raw)
    for n, b in extras.items():
        (tmp / n).write_bytes(b)
    if was_there:
        shutil.rmtree(dest)
    tmp.rename(dest)
    r = public(r)
    r.update(left_out=left, replaced=was_there)
    return r


def export(folder, out, gt5, rename=None):
    if not NAME.fullmatch(folder):
        raise Refused("nomod", f"There's no mod {folder} in GT5\\mods")
    src = Path(gt5) / "mods" / folder
    if not (src / "mod.json").is_file():
        raise Refused("nomod", f"There's no mod {folder} in GT5\\mods")
    try:
        m = json.loads((src / "mod.json").read_text(encoding="utf-8-sig"))
    except (OSError, ValueError):
        m = None
    if not isinstance(m, dict):
        raise Refused("badjson", "Its mod.json isn't valid JSON")
    if m.get("source") == "rpcs3":
        raise Refused("rpcs3", "This mod was made from RPCS3's patch list, which is its authors' work: "
                               "anyone can add the same patch from the launcher's Mods page")
    if rename is None and str(m.get("name") or folder) in RESERVED:
        raise Refused("reserved", "Give it a name of its own (--as <name>): this one is the port's")
    name, r, raw, extras, _ = check_package(src, gt5, rename)
    out = Path(out)
    buf = io.BytesIO()
    with zipfile.ZipFile(buf, "w", zipfile.ZIP_DEFLATED) as z:
        z.writestr(f"{name}/mod.json", raw)
        for n, b in extras.items():
            z.writestr(f"{name}/{n}", b)
    out.parent.mkdir(parents=True, exist_ok=True)
    out.write_bytes(buf.getvalue())
    r = public(r)
    r["zip"] = str(out)
    return r


# ---- mods-index.json: the list of mods the launcher's Find mods window shows ---------------------------------------
# One file in the published repository. The launcher downloads it only when the player presses Get the list, shows
# each entry, and downloads a mod's zip only when the player presses Install on it, from the "zip" link (https only),
# then checks its size and SHA-256 against the entry and installs it with "install <zip> --sha256 <hex>".

INDEX_KEYS = {"name": str, "title": str, "author": str, "version": str, "description": str, "changes": list,
              "releases": list, "eboots": list, "zip": str, "size": int, "sha256": str, "page": str}
INDEX_NEEDED = ("name", "title", "author", "zip", "size", "sha256", "changes")
CHANGES = ("code", "data", "cars", "events")
HTTPS = re.compile(r"https://[A-Za-z0-9.-]+(?::[0-9]{1,5})?/[^\s\"<>]*")


def file_sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for block in iter(lambda: f.read(1 << 20), b""):
            h.update(block)
    return h.hexdigest()


def eboots_of(m):
    """The EBOOT SHA-1s a mod's code and data lists are for: ["*"] when one is for every copy, [] when it has
    neither (car values and events fit every copy)."""
    keys = set()
    for part in ("patches", "data"):
        p = m.get(part)
        if isinstance(p, dict):
            keys |= {str(k).upper() if k != "*" else "*" for k, v in p.items() if isinstance(v, list) and v}
    return ["*"] if "*" in keys else sorted(keys)


def index_entry(src, gt5, url, page="", releases=""):
    """The index entry for a mod zip, from its mod.json and the zip's own bytes."""
    if not HTTPS.fullmatch(url or ""):
        raise Refused("url", "--url must be the https link the zip can be downloaded from")
    if page and not HTTPS.fullmatch(page):
        raise Refused("url", "--page must be an https link")
    if not Path(src).is_file():
        raise Refused("nofile", f"There's no file {src}")
    name, r, raw, _, _ = check_package(src, gt5)
    m = json.loads(raw.decode("utf-8-sig"))
    s = lambda k, n: (str(m.get(k)) if isinstance(m.get(k), (str, int, float)) else "")[:n]
    e = {"name": name, "title": s("title", 80) or name, "author": s("author", 60), "version": s("version", 20),
         "description": s("description", 300), "changes": [k for k in CHANGES if r[k]],
         "releases": [x.strip() for x in releases.split(",") if x.strip()], "eboots": eboots_of(m),
         "zip": url, "size": Path(src).stat().st_size, "sha256": file_sha256(src)}
    if page:
        e["page"] = page
    return e


def index_problems(index):
    """What is wrong with a mods-index.json (parsed): a list of sentences, empty when nothing is."""
    out = []
    if not isinstance(index, dict) or index.get("format") != 1 or not isinstance(index.get("mods"), list):
        return ["the file is {\"format\": 1, \"mods\": [...]}"]
    seen = set()
    for i, e in enumerate(index["mods"]):
        where = f"entry {i + 1}"
        if not isinstance(e, dict):
            out.append(f"{where}: not an object")
            continue
        where = f"entry {i + 1} ({e.get('name')})"
        for k in INDEX_NEEDED:
            if k not in e:
                out.append(f"{where}: no \"{k}\"")
        for k, v in e.items():
            if k not in INDEX_KEYS:
                out.append(f"{where}: \"{k}\" is not a field of an entry")
            elif not isinstance(v, INDEX_KEYS[k]) or isinstance(v, bool):
                out.append(f"{where}: \"{k}\" is a {INDEX_KEYS[k].__name__}")
        name = e.get("name")
        if isinstance(name, str):
            if not NAME.fullmatch(name) or name in RESERVED:
                out.append(f"{where}: \"name\" is lowercase letters, digits and dashes, and not one of the port's own")
            if name in seen:
                out.append(f"{where}: a second entry named {name}")
            seen.add(name)
        if isinstance(e.get("zip"), str) and not (HTTPS.fullmatch(e["zip"]) and e["zip"].lower().split("?")[0].endswith(".zip")):
            out.append(f"{where}: \"zip\" is an https link to a .zip")
        if isinstance(e.get("page"), str) and not HTTPS.fullmatch(e["page"]):
            out.append(f"{where}: \"page\" is an https link")
        if isinstance(e.get("sha256"), str) and not re.fullmatch(r"[0-9a-f]{64}", e["sha256"]):
            out.append(f"{where}: \"sha256\" is 64 lowercase hex digits")
        if isinstance(e.get("size"), int) and not 0 < e["size"] <= MAX_JSON + MAX_EXTRA * MAX_PICTURE + (1 << 20):
            out.append(f"{where}: \"size\" is the zip's size in bytes (a mod zip is small)")
        if isinstance(e.get("changes"), list) and (not e["changes"] or any(c not in CHANGES for c in e["changes"])):
            out.append(f"{where}: \"changes\" lists some of {', '.join(CHANGES)}")
        if isinstance(e.get("eboots"), list) and any(not (x == "*" or re.fullmatch(r"[0-9A-F]{40}", str(x))) for x in e["eboots"]):
            out.append(f"{where}: \"eboots\" holds EBOOT SHA-1s (40 capital hex digits) or \"*\"")
        for k, n in (("title", 80), ("author", 60), ("version", 20), ("description", 300)):
            if isinstance(e.get(k), str) and len(e[k]) > n:
                out.append(f"{where}: \"{k}\" is longer than {n} characters")
        if isinstance(e.get("releases"), list) and any(not isinstance(x, str) or len(x) > 40 for x in e["releases"]):
            out.append(f"{where}: \"releases\" holds short names such as \"Europe 2.11\"")
    return out


def index_check(index_file, zips, gt5):
    """The index's problems, then each zip against the entry of its mod's name."""
    try:
        index = json.loads(Path(index_file).read_text(encoding="utf-8-sig"))
    except (OSError, ValueError) as e:
        raise Refused("badjson", f"The index can't be read ({e})")
    problems = index_problems(index)
    entries = {e.get("name"): e for e in index.get("mods", []) if isinstance(e, dict)} if isinstance(index, dict) else {}
    for z in zips:
        try:
            name, r, raw, _, _ = check_package(z, gt5)
        except Refused as e:
            problems.append(f"{z}: {e.text}")
            continue
        e = entries.get(name)
        if e is None:
            problems.append(f"{z}: the index has no entry named {name}")
            continue
        m = json.loads(raw.decode("utf-8-sig"))
        if e.get("size") != Path(z).stat().st_size:
            problems.append(f"{z}: {Path(z).stat().st_size} bytes, the entry says {e.get('size')}")
        if e.get("sha256") != file_sha256(z):
            problems.append(f"{z}: its SHA-256 is not the entry's (the entry is for another copy of the zip)")
        if sorted(e.get("changes") or []) != sorted(k for k in CHANGES if r[k]):
            problems.append(f"{z}: it changes {', '.join(k for k in CHANGES if r[k])}, the entry says {', '.join(e.get('changes') or [])}")
        if sorted(e.get("eboots") or []) != eboots_of(m):
            problems.append(f"{z}: its lists are for {', '.join(eboots_of(m)) or 'every copy'}, the entry says {', '.join(e.get('eboots') or []) or 'every copy'}")
        for k in ("title", "author", "version"):
            mine = str(m.get(k) or "")
            if k in e and mine and e[k] != mine[:len(e[k])]:
                problems.append(f"{z}: its {k} is {mine!r}, the entry says {e[k]!r}")
    return {"entries": len(entries), "problems": problems}


def words(r):
    kinds = [k for k, on in (("the game's code", r["code"]), ("the game's data", r["data"]), ("car stats", r["cars"]),
                             ("the game's events", r.get("events")), ("files of the game", r.get("files"))) if on]
    line = f"{r['name']}: changes " + (" and ".join(kinds) if kinds else "nothing")
    if r["mistake"]:
        line += f"\n    MISTAKE: {r['mistake']} (the game can't be built while this mod is here)"
    elif r["fits"] is False:
        line += f"\n    does nothing on this copy of the game: {r['why'] or 'made for another release or update'}"
    elif r["fits"] is None:
        line += "\n    can't tell whether it fits: there's no GT5\\input\\EBOOT.elf here"
    if r["built"] is False:
        line += "\n    not in the game yet: build the game again (launcher: Mods, Build the game again)"
    kinds = {"code": "game code", "data": "game data", "cars": "car values", "events": "event values", "files": "game files"}
    for c in r.get("conflicts") or []:
        win = "this one wins" if c["wins"] == r.get("folder") else f"{c['name']} wins"
        rule = " (game code: the name that sorts first)" if c["kind"] == "code" else " (it comes first)"
        line += f"\n    {c['name']} changes the same {kinds[c['kind']]} ({c['what']}" + \
                (f" and {c['count'] - 1} more" if c["count"] > 1 else "") + f"): {win}{rule}"
    if r.get("on_top"):
        line += "\n    made on top of " + ", ".join(r["on_top"]) + ": goes on after it"
    if r["clashes"] and not r.get("conflicts"):
        line += "\n    changes the same place as " + ", ".join(r["clashes"])
    return line


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("what", choices=["status", "check", "install", "export", "index-entry", "index-check"])
    ap.add_argument("args", nargs="*")
    ap.add_argument("--gt5", default=str(ROOT), help="the GT5 folder (default: this script's)")
    ap.add_argument("--json", action="store_true")
    ap.add_argument("--replace", action="store_true")
    ap.add_argument("--as", dest="rename", default=None)
    ap.add_argument("--sha256", default="", help="check / install: refuse a zip that is not this file")
    ap.add_argument("--url", default="", help="index-entry: the https link the zip is downloaded from")
    ap.add_argument("--page", default="", help="index-entry: an https page about the mod (optional)")
    ap.add_argument("--releases", default="", help="index-entry: the game releases it is for, in words, comma-separated")
    a = ap.parse_args()
    for s in (sys.stdout, sys.stderr):
        try:
            s.reconfigure(encoding="utf-8")
        except (AttributeError, ValueError):
            pass
    need = {"status": 0, "check": 1, "install": 1, "export": 2, "index-entry": 1}.get(a.what)
    if need is not None and len(a.args) != need:
        ap.error(f"{a.what} takes {need} argument(s)")
    if a.what == "index-check" and not a.args:
        ap.error("index-check takes the index file, then any zips to check against it")
    if a.rename is not None and not NAME.fullmatch(a.rename):
        ap.error("--as takes lowercase letters, digits and dashes")
    try:
        if a.what == "index-entry":
            e = index_entry(a.args[0], a.gt5, a.url, a.page, a.releases)
            print(json.dumps({"ok": True, "entry": e}) if a.json else json.dumps(e, indent=2, ensure_ascii=False))
            return 0
        if a.what == "index-check":
            r = index_check(a.args[0], a.args[1:], a.gt5)
            r["ok"] = not r["problems"]
            if a.json:
                print(json.dumps(r))
            else:
                print(f"{r['entries']} entr{'y' if r['entries'] == 1 else 'ies'}; " +
                      ("nothing wrong." if r["ok"] else f"{len(r['problems'])} problem(s):"))
                for p in r["problems"]:
                    print("    " + p)
            return 0 if r["ok"] else 1
        if a.what in ("check", "install"):
            check_sha256(a.args[0], a.sha256)
        if a.what == "status":
            r = status(a.gt5)
            if a.json:
                print(json.dumps(r))
            else:
                print(f"This copy of the game: {r['eboot'] or 'no GT5/input/EBOOT.elf'}")
                if len(r["order"]) > 1:
                    print("Order (the first wins where two change the same thing; GT5\\mods\\order.txt): " + ", ".join(r["order"]))
                for m in r["mods"]:
                    print(words(m))
                if not r["mods"]:
                    print("No mods in GT5\\mods.")
            return 0
        if a.what == "check":
            name, r, _, _, left = check_package(a.args[0], a.gt5)
            r = public(r)
            r["left_out"] = left
        elif a.what == "install":
            r = install(a.args[0], a.gt5, a.replace)
        else:
            r = export(a.args[0], a.args[1], a.gt5, a.rename)
    except Refused as e:
        plain = "This mod has a mistake: " + e.text if e.why == "mistake" else e.text
        print(json.dumps({"ok": False, "why": e.why, "text": e.text}) if a.json else plain)
        return 1
    except OSError as e:
        print(json.dumps({"ok": False, "why": "io", "text": str(e)}) if a.json else str(e))
        return 1
    r["ok"] = True
    if a.json:
        print(json.dumps(r))
    else:
        print({"check": "This mod can be installed.", "install": "Installed.", "export": f"Written: {r.get('zip', '')}"}[a.what])
        print(words(r))
        if r.get("left_out"):
            print("    left out of it (a mod is a mod.json, text files and a preview picture): " + ", ".join(r["left_out"][:8]))
    return 0


if __name__ == "__main__":
    sys.exit(main())
