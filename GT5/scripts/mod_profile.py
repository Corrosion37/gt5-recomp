#!/usr/bin/env python3
"""Mod profiles and the race code: which of the mods that are on change a race, as one short code two players
compare before a LAN race, and named sets of mods to switch between.

    python scripts/mod_profile.py code [--json]                     the race code of the mods that are on now
    python scripts/mod_profile.py compare "<a friend's code or list>" [--json]
    python scripts/mod_profile.py list [--json]                     the saved profiles
    python scripts/mod_profile.py save "<name>" [--json]            the mods that are on now, kept under that name
    python scripts/mod_profile.py use "<name>" [--json]             that profile's mods on, every other mod off
    python scripts/mod_profile.py delete "<name>" [--json]

Which mods are on: GT5_MOD_<NAME> in GT5\\settings.bat (Windows) or GT5/settings.sh (Linux), else the mod's own
"default", as the game decides it. --on <folder> (once per mod; --on "" for none) gives the list instead: the
launcher passes its own. --settings <file> reads, and for "use" writes, another settings file; --no-settings makes
"use" leave the settings alone (the launcher sets the switches itself from the answer).

The race code (8 characters, "7F3K-QX2M"; "0000-0000" when no mod that is on changes a race) is made from what the
mods change in a race, not from their names or words: the same mod from the same zip gives the same code on every
PC, and a mod changed by hand gives another. What counts:
  - game code and game data ("patches", "data"): the list for this copy of the game (all lists when there is no
    GT5\\input\\EBOOT.elf to tell); a mod with no list for this copy does nothing here and does not count;
  - car values ("cars"), except the dealer's price;
  - the mod's files folder (every file's path and contents);
  - where two such mods change the same thing, which of them wins (the mods' order, GT5\\mods\\order.txt).
What does not count: event values ("events": prize money, experience and laps are the career's, not a LAN room's),
the port's own frame-rate mods (half-rate, unlock-fps), and a mod whose mod.json says "race": false (its maker says
it changes nothing in a race, such as a colour or text change) when it changes only game data or files: car values
and game code always count.

"copy" text (the "text" of code --json): "GT5 mods for racing 7F3K-QX2M: light-fiat:1a2b3c car-stats:9f8e7d". A
friend's text, or only their code, goes to "compare", which says whether the two match and, from a list, which mods
differ: only one player has it, both have it but not the same copy, or the same mods win in another order.

Profiles are kept in GT5\\mods\\profiles.json: {"format": 1, "profiles": [{"name", "on": [folders], "order":
[folders], "code", "saved"}]}. A profile names mods by folder; "use" turns on the ones that are here, turns every other
mod off (not half-rate and unlock-fps: those are the Frame rate setting) and says which are missing; their order
goes first in GT5\\mods\\order.txt.
"""
import argparse
import datetime
import hashlib
import json
import os
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import mod_tool  # noqa: E402  (this folder's: the same checks the Mods page uses)

ROOT = Path(__file__).resolve().parent.parent
FRAME_MODS = {"half-rate", "unlock-fps"}      # the port's own: the Frame rate setting, not a mod a player picks
NOT_RACE_CAR_FIELDS = {"price"}
NONE_CODE = "0000-0000"
ALPHABET = "0123456789ABCDEFGHJKMNPQRSTVWXYZ"   # no I, L, O, U: read out loud or typed, they can't be mixed up
CODE_RE = re.compile(r"\b([0-9A-Z]{4})-([0-9A-Z]{4})\b")
TOKEN_RE = re.compile(r"(?<![a-z0-9-])([a-z0-9][a-z0-9-]{0,47}):([0-9a-f]{6})\b")
WIN_RE = re.compile(r"(?<![a-z0-9-])([a-z0-9][a-z0-9-]{0,47})>([a-z0-9][a-z0-9-]{0,47})(?![a-z0-9-])")
PROFILE_MAX = 40


class Refused(Exception):
    def __init__(self, why, text):
        Exception.__init__(self, text)
        self.why, self.text = why, text


# ---- the mods that are here, and which are on --------------------------------------------------------------------

def switch_of(name):
    return "GT5_MOD_" + name.replace("-", "_").upper()


def settings_file(gt5, given=None):
    if given:
        return Path(given)
    return Path(gt5) / ("settings.bat" if os.name == "nt" else "settings.sh")


SET_BAT = re.compile(r'^\s*set\s+"?([A-Za-z0-9_]+)=([^"\r\n]*)"?\s*$', re.I)
SET_SH = re.compile(r'^\s*(?:export\s+)?([A-Za-z0-9_]+)=(.*?)\s*$')


def read_settings(path):
    """{KEY: value} of a settings.bat (set "K=V") or settings.sh (export K=V); later lines win."""
    out = {}
    try:
        text = Path(path).read_text(encoding="utf-8-sig", errors="replace")
    except OSError:
        return out
    bat = str(path).lower().endswith(".bat")
    for line in text.splitlines():
        if bat:
            m = SET_BAT.match(line)
        else:
            if line.lstrip().startswith("#"):
                continue
            m = SET_SH.match(line)
        if m:
            v = m.group(2).strip()
            if not bat and len(v) >= 2 and v[0] == v[-1] and v[0] in "'\"":
                v = v[1:-1]
            out[m.group(1).upper()] = v
    return out


def installed(gt5):
    """The mods in GT5/mods in the mods' order: [{folder, name, m (mod.json), dir}] (unreadable ones left out)."""
    d = Path(gt5) / "mods"
    found = {}
    if d.is_dir():
        for mj in d.glob("*/mod.json"):
            try:
                m = json.loads(mj.read_text(encoding="utf-8-sig"))
            except (OSError, ValueError):
                continue
            if isinstance(m, dict):
                found[mj.parent.name] = m
    out = []
    for folder in mod_tool.mod_order(d, list(found)):
        m = found[folder]
        name = str(m.get("name") or folder).lower()
        out.append({"folder": folder, "name": name, "m": m, "dir": d / folder})
    return out


def on_now(mods, settings, given_on):
    """The folders of the mods that are on: given_on (from --on), else each mod's switch, else its "default"."""
    if given_on is not None:
        want = {x.lower() for x in given_on if x}
        return [x["folder"] for x in mods if x["folder"].lower() in want]
    out = []
    for x in mods:
        v = settings.get(switch_of(x["name"]), "")
        if (x["m"].get("default") is True) if v == "" else v == "1":
            out.append(x["folder"])
    return out


# ---- what a mod changes in a race ---------------------------------------------------------------------------------

class HashCache:
    """SHA-256 of the files of mods' files folders, kept in GT5/mods/.race_hashes.json by path, size and time."""
    def __init__(self, gt5):
        self.path = Path(gt5) / "mods" / ".race_hashes.json"
        try:
            self.d = json.loads(self.path.read_text(encoding="utf-8"))
            if not isinstance(self.d, dict):
                self.d = {}
        except (OSError, ValueError):
            self.d = {}
        self.used, self.changed = {}, False

    def sha(self, p):
        st = p.stat()
        key = str(p)
        e = self.d.get(key)
        if isinstance(e, list) and len(e) == 3 and e[0] == st.st_size and e[1] == st.st_mtime_ns:
            self.used[key] = e
            return e[2]
        h = mod_tool.file_sha256(p)
        self.used[key] = [st.st_size, st.st_mtime_ns, h]
        self.changed = True
        return h

    def save(self):
        if not self.changed and len(self.used) == len(self.d):
            return
        try:
            self.path.write_text(json.dumps(self.used), encoding="utf-8")
        except OSError:
            pass


def file_list(folder, cache, limit=50000):
    """[(path the game knows it by, SHA-256)] of a mod's files folder, as src/gt5_modfiles.cpp keys the paths."""
    root = Path(folder) / "files"
    out = []
    if not root.is_dir():
        return out
    for p in sorted(root.rglob("*")):
        try:
            if p.is_file():
                key = "/".join(x for x in p.relative_to(root).as_posix().lower().split("/") if x)
                out.append((key, cache.sha(p)))
                if len(out) >= limit:
                    break
        except (OSError, ValueError):
            continue
    return out


def has_cars(m):
    cars = m.get("cars")
    return isinstance(cars, dict) and any(isinstance(f, dict) and any(str(k).lower() not in NOT_RACE_CAR_FIELDS for k in f)
                                          for f in cars.values())


def race_parts(x, eb, cache):
    """What one mod changes in a race, as plain data to hash; None when nothing (see the top of this file)."""
    m, name = x["m"], x["name"]
    if name in FRAME_MODS:
        return None
    if m.get("race") is False and not mod_tool.nonempty_lists(m.get("patches")) and not has_cars(m):
        return None                                  # its maker's word, for game data and files only
    out = {}
    cs, _, code = mod_tool.check_code(name, m, eb)
    if cs == "ok":
        out["patches"] = [[a, o, n] for a, o, n in code]
    elif cs == "unknown":
        out["patches"] = m.get("patches")
    ds, _, data = mod_tool.check_data(m, eb)
    if ds == "ok":
        out["data"] = [[a, o.hex(), n.hex()] for a, o, n in data]
    elif ds == "unknown":
        out["data"] = m.get("data")
    cars = m.get("cars")
    if isinstance(cars, dict):
        c = {}
        for car, fields in cars.items():
            if isinstance(fields, dict):
                f = {str(k): v for k, v in fields.items() if str(k).lower() not in NOT_RACE_CAR_FIELDS}
                if f:
                    c[str(car).lower()] = f
        if c:
            out["cars"] = c
    files = file_list(x["dir"], cache)
    if files:
        out["files"] = files
    return out or None


def digest(obj):
    return hashlib.sha256(json.dumps(obj, sort_keys=True, separators=(",", ":"), ensure_ascii=True,
                                     default=str).encode("ascii")).hexdigest()


def touches(parts):
    """{kind: set of things} a mod's race parts change, to find two mods that change the same thing."""
    t = {"data": set(), "cars": set(), "files": set()}
    for a, o, _ in (parts.get("data") or []) if isinstance(parts.get("data"), list) else []:
        try:
            for i in range(len(bytes.fromhex(o))):
                t["data"].add(int(a) + i)
        except (TypeError, ValueError):
            pass
    for car, fields in (parts.get("cars") or {}).items():
        t["cars"] |= {(car, f) for f in fields}
    t["files"] = {p for p, _ in parts.get("files") or []}
    return t


def short(code_hex):
    """The first 40 bits of a hex digest as 8 characters of ALPHABET, "XXXX-XXXX"."""
    v = int(code_hex[:10], 16)
    s = "".join(ALPHABET[(v >> (5 * i)) & 31] for i in range(7, -1, -1))
    return s[:4] + "-" + s[4:]


def race_code(gt5, on_folders, mods=None):
    """The race code of these mods: {code, mods: [{folder, name, version, hash, parts}], wins: [[a, b]], text}."""
    mods = installed(gt5) if mods is None else mods
    eb = mod_tool.load_eboot(gt5)
    cache = HashCache(gt5)
    on = {f.lower() for f in on_folders}
    rows = []
    for x in mods:                                   # in the mods' order: the earlier wins where two overlap
        if x["folder"].lower() not in on:
            continue
        parts = race_parts(x, eb, cache)
        if parts is None:
            continue
        rows.append({"folder": x["folder"], "name": x["name"], "version": str(x["m"].get("version") or "")[:20],
                     "hash": digest({"name": x["name"], "parts": parts}), "parts": sorted(parts),
                     "_t": touches(parts)})
    cache.save()
    wins = []
    for i, a in enumerate(rows):
        for b in rows[i + 1:]:
            if any(a["_t"][k] & b["_t"][k] for k in ("data", "cars", "files")):
                wins.append([a["name"], b["name"]])
    for r in rows:
        del r["_t"]
    if rows:
        lines = sorted("%s:%s" % (r["name"], r["hash"]) for r in rows) + sorted("%s>%s" % (a, b) for a, b in wins)
        code = short(hashlib.sha256("\n".join(lines).encode("utf-8")).hexdigest())
    else:
        code = NONE_CODE
    toks = [("%s:%s" % (r["name"], r["hash"][:6])) for r in rows] + ["%s>%s" % (a, b) for a, b in wins]
    text = "GT5 mods for racing %s: %s" % (code, " ".join(toks) if toks else "none")
    return {"code": code, "mods": rows, "wins": wins, "text": text, "eboot": eb.sha1 if eb else ""}


def compare(mine, theirs_text):
    """A friend's code or "GT5 mods for racing" text against mine (race_code's answer)."""
    t = theirs_text or ""
    m = CODE_RE.search(t.upper())
    theirs = (m.group(1) + "-" + m.group(2)) if m else ""
    low = t.lower()
    toks = {n: h for n, h in TOKEN_RE.findall(low)}
    their_wins = sorted(set(WIN_RE.findall(low)))
    has_list = bool(toks) or bool(re.search(r":\s*none\b", low)) or theirs == NONE_CODE
    if not theirs and not has_list:
        raise Refused("nocode", "That is not a race code (four characters, a dash, four characters) or a list of mods")
    my = {r["name"]: r["hash"][:6] for r in mine["mods"]}
    my_wins = sorted({(a, b) for a, b in mine["wins"]})
    r = {"mine": mine["code"], "theirs": theirs, "list": has_list, "only_mine": [], "only_theirs": [], "differ": [],
         "order": False}
    if has_list:
        r["only_mine"] = sorted(n for n in my if n not in toks)
        r["only_theirs"] = sorted(n for n in toks if n not in my)
        r["differ"] = sorted(n for n in my if n in toks and toks[n] != my[n])
        r["order"] = not (r["only_mine"] or r["only_theirs"] or r["differ"]) and \
            [tuple(w) for w in my_wins] != [tuple(w) for w in their_wins]
        same_list = not (r["only_mine"] or r["only_theirs"] or r["differ"] or r["order"])
        r["same"] = same_list and (not theirs or theirs == mine["code"])
    else:
        r["same"] = theirs == mine["code"]
    return r


# ---- profiles -----------------------------------------------------------------------------------------------------

def profiles_path(gt5):
    return Path(gt5) / "mods" / "profiles.json"


def read_profiles(gt5):
    try:
        d = json.loads(profiles_path(gt5).read_text(encoding="utf-8-sig"))
    except (OSError, ValueError):
        return []
    if not isinstance(d, dict) or not isinstance(d.get("profiles"), list):
        return []
    out = []
    for p in d["profiles"]:
        if isinstance(p, dict) and isinstance(p.get("name"), str) and isinstance(p.get("on"), list):
            p["on"] = [str(x) for x in p["on"] if isinstance(x, str)]
            p["order"] = [str(x) for x in p.get("order") or [] if isinstance(x, str)]
            out.append(p)
    return out


def write_profiles(gt5, profiles):
    p = profiles_path(gt5)
    p.parent.mkdir(parents=True, exist_ok=True)
    tmp = p.with_name(p.name + ".part")
    tmp.write_text(json.dumps({"format": 1, "profiles": profiles}, indent=1, ensure_ascii=False) + "\n", encoding="utf-8")
    os.replace(tmp, p)


def clean_name(name):
    n = re.sub(r"\s+", " ", "".join(ch for ch in str(name or "") if ch >= " " and ch != "\x7f")).strip()
    if not n:
        raise Refused("noname", "A profile needs a name")
    if len(n) > PROFILE_MAX:
        raise Refused("longname", "A profile's name is %d characters at most" % PROFILE_MAX)
    return n


def find_profile(profiles, name):
    for i, p in enumerate(profiles):
        if p["name"].lower() == name.lower():
            return i
    return -1


def listing(gt5, on_folders):
    mods = installed(gt5)
    here = {x["folder"].lower() for x in mods}
    now = {f.lower() for f in on_folders if f.lower() not in FRAME_MODS}
    out = []
    for p in read_profiles(gt5):
        on = [f for f in p["on"] if f.lower() not in FRAME_MODS]
        out.append({"name": p["name"], "on": on, "missing": [f for f in on if f.lower() not in here],
                    "code": str(p.get("code") or ""), "saved": str(p.get("saved") or ""),
                    "now": {f.lower() for f in on} == now})
    return out


def save_profile(gt5, name, on_folders):
    name = clean_name(name)
    mods = installed(gt5)
    on = [x["folder"] for x in mods if x["folder"] in on_folders and x["name"] not in FRAME_MODS]
    rc = race_code(gt5, on, mods)
    prof = {"name": name, "on": on, "order": on, "code": rc["code"],
            "saved": datetime.date.today().isoformat()}
    profiles = read_profiles(gt5)
    i = find_profile(profiles, name)
    if i >= 0:
        profiles[i] = prof
    else:
        profiles.append(prof)
    write_profiles(gt5, profiles)
    return {"profile": prof, "replaced": i >= 0}


def delete_profile(gt5, name):
    profiles = read_profiles(gt5)
    i = find_profile(profiles, clean_name(name))
    if i < 0:
        raise Refused("noprofile", "There is no profile named %s" % name)
    gone = profiles.pop(i)
    write_profiles(gt5, profiles)
    return {"deleted": gone["name"]}


def write_order(gt5, first):
    """GT5/mods/order.txt with `first` at the top, then the other mods in their order now; False when unchanged."""
    d = Path(gt5) / "mods"
    folders = [p.parent.name for p in d.glob("*/mod.json")]
    now = mod_tool.mod_order(d, folders)
    lead = [f for f in first if f in now]
    new = lead + [f for f in now if f not in lead]
    if new == now:
        return False
    head = "# The order of the mods, top first: where two mods change the same thing, the one higher up wins. " \
           "The launcher's Mods page writes this file.\n"
    nl = "\r\n" if os.name == "nt" else "\n"
    (d / "order.txt").write_bytes((head + "".join(f + "\n" for f in new)).replace("\n", nl).encode("utf-8"))
    return True


def write_switches(path, switches):
    """The GT5_MOD_ lines of a settings.bat or settings.sh set to these values (changed in place, else added)."""
    path = Path(path)
    bat = str(path).lower().endswith(".bat")
    try:
        text = path.read_text(encoding="utf-8-sig", errors="replace")
    except OSError:
        text = "" if bat else "# Your own settings for play.sh, one \"export NAME=value\" per line.\n"
    nl = "\r\n" if bat else "\n"
    lines = text.splitlines()
    left = dict(switches)
    for i, line in enumerate(lines):
        m = (SET_BAT if bat else SET_SH).match(line)
        if m and m.group(1).upper() in left and not line.lstrip().startswith("#"):
            k = m.group(1).upper()
            lines[i] = ('set "%s=%s"' % (k, left.pop(k))) if bat else ("export %s=%s" % (k, left.pop(k)))
    for k in sorted(left):
        lines.append(('set "%s=%s"' % (k, left[k])) if bat else ("export %s=%s" % (k, left[k])))
    tmp = path.with_name(path.name + ".part")
    tmp.write_bytes((nl.join(lines) + nl).encode("utf-8"))
    os.replace(tmp, path)


def use_profile(gt5, name, settings_path, write_settings):
    profiles = read_profiles(gt5)
    i = find_profile(profiles, clean_name(name))
    if i < 0:
        raise Refused("noprofile", "There is no profile named %s" % name)
    p = profiles[i]
    mods = installed(gt5)
    want = {f.lower() for f in p["on"]}
    here = {x["folder"].lower() for x in mods}
    switches, on, off = {}, [], []
    for x in mods:
        if x["name"] in FRAME_MODS:
            continue
        o = x["folder"].lower() in want
        switches[switch_of(x["name"])] = "1" if o else "0"
        (on if o else off).append(x["folder"])
    missing = [f for f in p["on"] if f.lower() not in here and f.lower() not in FRAME_MODS]
    order = write_order(gt5, [x["folder"] for f in p.get("order") or p["on"] for x in mods if x["folder"].lower() == f.lower()])
    if write_settings:
        write_switches(settings_path, switches)
    rc = race_code(gt5, on)
    return {"name": p["name"], "on": on, "off": off, "missing": missing, "switches": switches,
            "order_changed": order, "code": rc["code"], "saved_code": str(p.get("code") or "")}


# ---- the command line ---------------------------------------------------------------------------------------------

def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("what", choices=["code", "compare", "list", "save", "use", "delete"])
    ap.add_argument("args", nargs="*")
    ap.add_argument("--gt5", default=str(ROOT), help="the GT5 folder (default: this script's)")
    ap.add_argument("--json", action="store_true")
    ap.add_argument("--on", action="append", default=None, help="a mod that is on (its folder); --on \"\" for none")
    ap.add_argument("--settings", default=None, help="the settings file to read (and, for use, to write)")
    ap.add_argument("--no-settings", action="store_true", help="use: leave the settings file alone")
    a = ap.parse_args()
    for s in (sys.stdout, sys.stderr):
        try:
            s.reconfigure(encoding="utf-8")
        except (AttributeError, ValueError):
            pass
    need = {"code": 0, "list": 0, "compare": 1, "save": 1, "use": 1, "delete": 1}[a.what]
    if len(a.args) != need:
        ap.error("%s takes %d argument(s)" % (a.what, need))
    sfile = settings_file(a.gt5, a.settings)
    try:
        mods = installed(a.gt5)
        on = on_now(mods, read_settings(sfile), a.on)
        if a.what == "code":
            r = race_code(a.gt5, on, mods)
        elif a.what == "compare":
            mine = race_code(a.gt5, on, mods)
            r = compare(mine, a.args[0])
            r["text"] = mine["text"]
        elif a.what == "list":
            r = {"profiles": listing(a.gt5, on)}
        elif a.what == "save":
            r = save_profile(a.gt5, a.args[0], on)
        elif a.what == "use":
            r = use_profile(a.gt5, a.args[0], sfile, not a.no_settings)
        else:
            r = delete_profile(a.gt5, a.args[0])
    except Refused as e:
        print(json.dumps({"ok": False, "why": e.why, "text": e.text}) if a.json else e.text)
        return 1
    except OSError as e:
        print(json.dumps({"ok": False, "why": "io", "text": str(e)}) if a.json else str(e))
        return 1
    r["ok"] = True
    if a.json:
        print(json.dumps(r, ensure_ascii=False))
        return 0
    if a.what == "code":
        print(r["text"])
        for m in r["mods"]:
            print("    %s%s: %s" % (m["name"], " " + m["version"] if m["version"] else "", ", ".join(m["parts"])))
        for w in r["wins"]:
            print("    %s and %s change the same thing: %s wins (it comes first)" % (w[0], w[1], w[0]))
    elif a.what == "compare":
        if r["same"]:
            print("The same mods for racing (%s)." % r["mine"])
        else:
            print("Not the same mods for racing: yours %s, theirs %s." % (r["mine"], r["theirs"] or "?"))
            for k, words in (("only_mine", "only you have"), ("only_theirs", "only they have"),
                             ("differ", "both have, but not the same copy of")):
                if r[k]:
                    print("    %s: %s" % (words, ", ".join(r[k])))
            if r["order"]:
                print("    the same mods, but where two change the same thing another one wins (the mods' order)")
            if not r["list"]:
                print("    (with their whole list, not only the code, this says which mods differ)")
    elif a.what == "list":
        for p in r["profiles"]:
            print("%s%s: %s%s" % (p["name"], " (now)" if p["now"] else "", ", ".join(p["on"]) or "no mods",
                                  ("; missing here: " + ", ".join(p["missing"])) if p["missing"] else ""))
        if not r["profiles"]:
            print("No profiles yet (save one with: mod_profile.py save \"<name>\").")
    elif a.what == "save":
        print("%s profile %s: %s (race code %s)." % ("Replaced the" if r["replaced"] else "Saved the", r["profile"]["name"],
                                                    ", ".join(r["profile"]["on"]) or "no mods", r["profile"]["code"]))
    elif a.what == "use":
        print("Profile %s: on %s; off %s. Race code %s." % (r["name"], ", ".join(r["on"]) or "none",
                                                           ", ".join(r["off"]) or "none", r["code"]))
        if r["missing"]:
            print("    not here (install them first): " + ", ".join(r["missing"]))
        if not a.no_settings:
            print("    written to " + str(sfile))
    else:
        print("Deleted the profile %s." % r["deleted"])
    return 0


if __name__ == "__main__":
    sys.exit(main())
