#!/usr/bin/env python3
r"""seasonal_page.py: events of your own on GT Mode's real Seasonal Events page, offline: a card per event with its picture
and text, the races, prize money, trophies and stars kept in the save, a prize car for winning every race.

    ..\venv\Scripts\python.exe scripts\seasonal_page.py add track-day-1
    ..\venv\Scripts\python.exe scripts\seasonal_page.py list
    ..\venv\Scripts\python.exe scripts\seasonal_page.py remove track-day-1
    ..\venv\Scripts\python.exe scripts\seasonal_page.py setup

Commands:
  add PACK     Put a pack on the page: a name from GT5\seasonal\page or GT5\seasonal, or a .txt file of your own. Again:
               it is written anew, and its trophies stay. --test: every race is one lap from pole.
  remove PACK  Take it off. The trophies stay in the save.
  list         What is on the page.
  setup        Once, for a game without the GT5 Master Mod: makes the page read the folder (seasonal_page_script.py) from
               your own game's script. The game starts for it; quit at the title screen. --off takes that out again.

Options: --gt5 DIR, --json, --force (gt5.exe running), --script FILE (setup: a gtmode.adc you have already).

A pack is seasonal.py's text (its first lines have the format), with a few more lines, all optional:

    text: Four quick races and a wet one.    on the event's card
    picture: my-picture.png                  beside the pack's file; 480 x 270. Without one: the title on a plain picture
    background: my-background.png            the page behind it; 1280 x 720
    number: 1                                the event's number, 1 to 9999 (without it: one made from the pack's name)

    race: tsukuba
    name: Tsukuba Sprint                     the race's own name (without it: the pack's title)
    text: Brake late.                        and its text

Where it goes: GT5\hdd0\game\<title>\USRDIR\event\gt5: event_list.xml (the cards), event_<number>.xml (the races), the
pictures, and seasonal_page.json (what this tool wrote). The GT5 Master Mod's page reads that folder when not signed in;
the idea is the Master Mod's. Nothing of the game's own is replaced.

What the game's scripts ask for (read there, and tried on North America 2.11 with and without the Master Mod):
  - a race's event_id and game_id have to be 1,000,000 or more: below that a win is looked up among the A-Spec events and
    not kept;
  - an event without a ranking_list (it can be empty) is left out, and one with a voucher, "0" too, is shown only to
    owners of that voucher;
  - the prize is given once per event number and save.
"""
import argparse
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import zlib
from pathlib import Path
from xml.sax.saxutils import escape

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
sys.path.insert(0, str(HERE))
import race_maker as rm  # noqa: E402
import seasonal  # noqa: E402

RECORD = "seasonal_page.json"
MOD = "seasonal-page"
SCRIPT = "projects/gt5/gtmode/gtmode.adc"
GAME_DIR = "/APP_DATA_RAW/event/gt5/"
PACK_MORE, RACE_MORE = seasonal.PAGE_KEYS, seasonal.PAGE_RACE_KEYS
TEXT_MOST = 300
PICTURE_MOST = 8 << 20
FIRST_RACE = 1000000
PER_EVENT = 10                       # race numbers kept for one event (a pack has up to rm.MAX_RACES races)
LIST_LANGS = ("JP", "US", "GB", "FR", "DE", "IT", "ES", "PT", "NL", "RU", "PL", "TR", "EL", "TW", "KR")
RACE_LANGS = ("US", "GB", "JP", "FR", "DE", "IT", "ES")


class Fail(rm.Fail):
    pass


# ------------------------------------------------------------------ the pack
def parse(text):
    """A pack's text -> (seasonal.py's pack, this page's own lines). seasonal.py reads and checks everything else."""
    page, races, rest = {}, [], []
    for n, raw in enumerate(text.lstrip("\ufeff").splitlines(), 1):
        line = re.sub(r"(^|\s)#.*$", "", raw).strip()
        m = re.fullmatch(r"([a-z][a-z-]*)\s*:\s*(.*)", line)
        key, v = (m.group(1), m.group(2).strip()) if m else ("", "")
        if key == "race":
            races.append({})
        here, keys = (races[-1], RACE_MORE) if races else (page, PACK_MORE)
        if key in keys:
            if key in here:
                raise Fail("line %d: %s given twice" % (n, key))
            here[key] = v
            rest.append("")              # an empty line, so seasonal.py's line numbers stay right
        else:
            rest.append(raw)
    pack = seasonal.parse("\n".join(rest))
    page["text"] = rm._text(page.get("text"), "text", TEXT_MOST)
    for r in races:
        r["name"] = rm._text(r.get("name"), "name", rm.NAME_MAX)
        r["text"] = rm._text(r.get("text"), "text", TEXT_MOST)
    if page.get("number") is not None and not (page["number"].isdigit() and 1 <= int(page["number"]) <= 9999):
        raise Fail("number is from 1 to 9999")
    page["races"] = races
    return pack, page


def pack_file(gt5, name):
    if seasonal.PACK_ID.fullmatch(name):
        for d in (Path(gt5) / "seasonal" / "page", Path(gt5) / "seasonal"):
            if (d / (name + ".txt")).is_file():
                return d / (name + ".txt")
    p = Path(name)
    if p.suffix.lower() == ".txt" and p.is_file():
        return p
    raise Fail("There is no pack %s in GT5\\seasonal\\page or GT5\\seasonal, and no such .txt file" % name, "none")


def read_picture(folder, name, what):
    p = Path(name)
    if p.is_absolute() or ".." in p.parts:
        raise Fail("%s is a file beside the pack's own file" % what)
    try:
        data = (folder / p).read_bytes()
    except OSError:
        raise Fail("%s: there is no %s beside the pack's file" % (what, name))
    if data[:8] != b"\x89PNG\r\n\x1a\n" or len(data) < 33:
        raise Fail("%s: %s is not a PNG picture" % (what, name))
    if len(data) > PICTURE_MOST or max(struct.unpack(">II", data[16:24])) > 4096:
        raise Fail("%s: %s is too large (up to 4096 points a side and 8 MB)" % (what, name))
    return data


# ------------------------------------------------------------------ a plain picture for a pack without one
# 5 x 7 letters, a row in five bits.
FONT = {
    "A": "0e11111f111111", "B": "1e11111e11111e", "C": "0e11101010110e", "D": "1e11111111111e", "E": "1f10101e10101f",
    "F": "1f10101e101010", "G": "0e11101713110f", "H": "1111111f111111", "I": "0e04040404040e", "J": "0702020202120c",
    "K": "11121418141211", "L": "1010101010101f", "M": "111b1515111111", "N": "11191513111111", "O": "0e11111111110e",
    "P": "1e11111e101010", "Q": "0e11111115120d", "R": "1e11111e141211", "S": "0f10100e01011e", "T": "1f040404040404",
    "U": "1111111111110e", "V": "11111111110a04", "W": "11111115151b11", "X": "11110a040a1111", "Y": "11110a04040404",
    "Z": "1f01020408101f", "0": "0e11131519110e", "1": "040c040404040e", "2": "0e11010204081f", "3": "1f02040201110e",
    "4": "02060a121f0202", "5": "1f101e0101110e", "6": "0608101e11110e", "7": "1f010204080808", "8": "0e11110e11110e",
    "9": "0e11110f01020c", "-": "0000001f000000", ".": "00000000000c0c", "!": "04040404040004", "'": "04040800000000",
    "&": "0c12140815120d", " ": "00000000000000",
}


def plain_picture(w, h, title=""):
    """A dark picture with a red and white kerb along the bottom, and the title when there is one."""
    kerb = h // 9
    lines = []
    if title:
        words, line = title.upper().split(), ""
        for word in words:
            if line and len(line) + 1 + len(word) > 11:
                lines.append(line)
                line = word
            else:
                line = (line + " " + word).strip()
        lines = (lines + [line])[:3]
    size = max(2, min(w * 9 // 10 // (6 * max(map(len, lines)) + 2), (h - kerb) * 8 // 10 // (9 * len(lines)))) if lines else 0
    top = (h - kerb - size * (9 * len(lines) - 2)) // 2
    out = bytearray()
    for y in range(h):
        out.append(0)
        if y >= h - kerb:
            for x in range(w):
                out += b"\xd6\x28\x28" if (x + y) // (kerb * 3 // 2) % 2 else b"\xeb\xeb\xeb"
            continue
        if y >= h - kerb - max(2, kerb // 8):
            out += b"\xf0\xaa\x1e" * w
            continue
        k = y / h
        row = bytearray(bytes((int(26 - 12 * k), int(28 - 12 * k), int(34 - 14 * k))) * w)
        n, r = divmod(y - top, 9 * size) if lines and y >= top else (len(lines), 0)
        if n < len(lines) and r < 7 * size:
            text = lines[n]
            colour = b"\xf0\xaa\x1e" if n and n == len(lines) - 1 else b"\xf5\xf5\xf5"
            left = (w - size * (6 * len(text) - 1)) // 2 + (3 * size - r) // 4      # a little slanted
            for i, c in enumerate(text):
                bits = int(FONT.get(c, FONT[" "])[2 * (r // size):2 * (r // size) + 2], 16)
                for b in range(5):
                    if bits >> (4 - b) & 1:
                        x = left + size * (6 * i + b)
                        if 0 <= x and x + size <= w:
                            row[3 * x:3 * (x + size)] = colour * size
        out += row

    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data) & 0xFFFFFFFF)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(bytes(out), 9)) + chunk(b"IEND", b""))


# ------------------------------------------------------------------ the files
def race_id(number, race):
    """The game's number for an event's race (its results in the save are kept under it)."""
    return FIRST_RACE + (number - 1) * PER_EVENT + race


def langs(text, tags):
    return "".join("<%s>%s</%s>" % (t, escape(text), t) for t in tags)


def races_file(pack, page, number, version, test):
    """event_<number>.xml: one <GameParameter> per race, in race_maker.py's layout, with its number, name and text."""
    parts = []
    desc = pack["race"]
    if test:
        desc = dict(desc, field=dict(desc["field"], grid="front"))
    for i, r in enumerate(desc["races"], 1):
        if test:
            r = dict(r, laps=1, minutes=0)
        own = page["races"][i - 1]
        x = rm.event_file(desc, [r], "mygame", False, version).decode("utf-8")
        rid = race_id(number, i)
        name = langs(own["name"] or pack["title"], RACE_LANGS)
        # EVENT_RACE: a SINGLE_RACE looks at no rules and pays nothing
        for pat, new in ((r'<event_id value="0" />', '<event_id value="%d" />' % rid),
                         (r'<game_id value="0" />', '<game_id value="%d" />' % rid),
                         (r'<game_mode value="[A-Z_]+" />', '<game_mode value="EVENT_RACE" />'),
                         (r'<one_line_title />|<one_line_title>.*?</one_line_title>', "<one_line_title>%s</one_line_title>" % name),
                         (r'<title />|<title>.*?</title>', "<title>%s</title>" % name),
                         (r'<description />', "<description>%s</description>" % langs(own["text"], RACE_LANGS)
                          if own["text"] else "<description />")):
            x, n = re.subn(pat, lambda m: new, x)
            if n != 1:
                raise Fail("race_maker.py's event file is not as this tool knows it (%s)" % pat)
        if test:
            x = re.sub(r'<player_pos value="\d+" />', '<player_pos value="0" />', x)
        parts.append(x[x.index("<GameParameter "):x.index("</GameParameter>") + len("</GameParameter>")])
    head = x[:x.index("<GameParameter ")]
    return (head + "\r\n".join(parts) + "\r\n</xml>\r\n").encode("utf-8")


def card(e, full):
    """One event of event_list.xml. full: the pictures by their whole path (the game's own page knows only that)."""
    d = GAME_DIR if full else ""
    f = lambda tag, v: "<%s>%s</%s>" % (tag, v, tag)
    prize = e.get("prize") or {}
    return "\n".join(["<event>", f("id", e["number"]), f("title", langs(e["title"], LIST_LANGS)),
                      f("description", langs(e["text"], LIST_LANGS)), "<ranking_list></ranking_list>",
                      f("registration", 0), f("bg_image", d + e["background"]), f("icon_image", d + e["picture"]),
                      f("begin_date", "2010/11/01 00:00:00"), f("end_date", "2037/12/31 23:59:59"),
                      f("new_date", "2010/11/01 00:00:00"), f("event_type", 0),
                      f("gameitem_type", prize.get("type", 0)), f("gameitem_category", prize.get("category", 0)),
                      f("gameitem_id", prize.get("id", 0)), f("gameitem_value", prize.get("car", 0)),
                      f("dlc_flag", 0), f("argument2", 0), f("argument3", 0), f("argument4", 0),
                      f("event_id_list", ",".join(str(race_id(e["number"], i)) for i in range(1, e["races"] + 1))), "</event>"])


def folder(gt5):
    """(USRDIR\\event\\gt5, the title, the game's version, the Master Mod's name or "")."""
    tid, version, mm, usr = rm.game_info(gt5)
    if not usr:
        raise Fail("The game isn't in this folder yet (GT5\\hdd0\\game): set it up first", "nogame")
    if not mm and version < "02":
        raise Fail("Version %s's Seasonal Events page isn't known to this tool: it needs 2.x" % version, "version")
    return Path(usr) / "event" / "gt5", tid, version, mm


def record(d):
    try:
        r = json.loads((d / RECORD).read_text(encoding="utf-8"))
        if isinstance(r, dict) and isinstance(r.get("events"), dict):
            return r
    except (OSError, ValueError):
        pass
    return {"format": "gt5-seasonal-page", "events": {}}


def write_all(d, rec, full):
    """event_list.xml from the record. Somebody else's list is kept beside it, and comes back with the last event gone."""
    lst, own = d / "event_list.xml", d / "event_list.before.xml"
    if lst.is_file() and not rec.get("list") and not own.exists():
        os.replace(lst, own)
    if rec["events"]:
        cards = [card(e, full) for _, e in sorted(rec["events"].items(), key=lambda x: (x[1]["title"], x[0]))]
        rm.write_file(lst, ('<?xml version="1.0" encoding="UTF-8"?>\n<event_list>\n' + "\n".join(cards)
                            + "\n</event_list>\n").encode("utf-8"))
        rec["list"] = True
        rm.write_file(d / RECORD, (json.dumps(rec, indent=1, ensure_ascii=False) + "\n").encode("utf-8"))
        return
    for f in (lst if rec.get("list") else None, d / RECORD):
        if f is not None and f.exists():
            f.unlink()
    if own.exists():
        os.replace(own, lst)


def number_for(pid, wanted, rec):
    """The pack's event number: the one it has, its own line's, or one from its name (the same on every PC)."""
    taken = {e["number"]: k for k, e in rec["events"].items() if k != pid}
    if wanted:
        n = int(wanted)
        if n in taken:
            raise Fail("Number %d is already used by %s" % (n, taken[n]))
        return n
    if pid in rec["events"]:
        return rec["events"][pid]["number"]
    n = 100 + zlib.crc32(pid.encode("ascii")) % 9900
    while n in taken:
        n = 100 + (n - 99) % 9900
    return n


def prize_of(gt5, tid, car):
    """The Special Car Coupon for that car, as the game's own list of gifts has it (None: it can't be read), and a note or None."""
    import save_edit
    try:
        labels, coupon = save_edit.game_cars(gt5, tid)
    except save_edit.Fail as e:
        return None, "Without its prize car: %s" % e.text
    if not coupon or tuple(coupon[1:]) != save_edit.CAR_GIFT:
        return None, "Without its prize car: the game's Special Car Coupon is not where it was expected"
    note = None if car in labels else "The game itself never gives %s: check that the label is right" % car
    return {"id": coupon[0], "type": coupon[1], "category": coupon[2], "car": car}, note


# ------------------------------------------------------------------ the page's script (a game without the Master Mod)
def mod_dir(gt5):
    return Path(gt5) / "mods" / MOD


def script_state(gt5, tid, version, mm):
    """"" when the page reads the folder, else what to do. Our script over the Master Mod's own would undo the mod's."""
    d = mod_dir(gt5)
    if mm:
        if d.exists():
            shutil.rmtree(d)
        return ""
    try:
        m = json.loads((d / "mod.json").read_text(encoding="utf-8"))
        if (d / "files" / SCRIPT).is_file() and m.get("made_from") == "%s %s" % (tid, version):
            return ""
    except (OSError, ValueError, AttributeError):
        pass
    return "Now run it once with setup: this game's page has to be told to read the folder"


def dump_script(gt5):
    """The game's own gtmode.adc, written by the game itself (GT5_MODS_FETCH) at a start."""
    out = Path(gt5) / "mods_dump" / SCRIPT
    if out.exists():
        out.unlink()
    env = dict(os.environ, GT5_MODS_DUMP="1", GT5_MODS_FETCH=SCRIPT)
    print("The game starts now: quit it at the title screen.", file=sys.stderr, flush=True)
    run = ["cmd", "/c", "play.bat"] if os.name == "nt" else ["bash", str(Path(gt5) / "play.sh")]
    subprocess.run(run, cwd=str(gt5), env=env, stdout=subprocess.DEVNULL)
    if not out.is_file():
        raise Fail("The game didn't write its script (%s)" % out, "script")
    data = out.read_bytes()
    out.unlink()                     # the game's own file: not needed any longer
    return data


def setup(gt5, script=None, off=False, force=False):
    import mod_profile
    import seasonal_page_script
    if not force and rm.game_running():
        raise Fail("Close the game first", "game")
    if off:
        had = mod_dir(gt5).exists()
        if had:
            shutil.rmtree(mod_dir(gt5))
        return {"on": False}, "The page is the game's own again." if had else "It wasn't set up."
    _, tid, version, mm = folder(gt5)
    if mm:
        script_state(gt5, tid, version, mm)
        return {"on": True, "needed": False}, "Nothing to do: the Master Mod's page reads the folder by itself."
    data = Path(script).read_bytes() if script else dump_script(gt5)
    try:
        new = seasonal_page_script.change(data)
    except seasonal_page_script.Fail as e:
        raise Fail("%s %s: the page's script was not changed (%s)" % (tid, version, e), "script")
    d = mod_dir(gt5)
    rm.write_file(d / "files" / SCRIPT, new)
    rm.write_file(d / "mod.json", (json.dumps({
        "name": MOD, "description": "GT Mode's Seasonal Events page reads its events from the game's folder, without a "
        "server (GT5\\scripts\\seasonal_page.py made it from this game's own script; not for a game with the Master Mod).",
        "default": True, "made_from": "%s %s" % (tid, version)}, indent=2) + "\n").encode("utf-8"))
    mod_profile.write_switches(mod_profile.settings_file(gt5), {"GT5_MODS_STREAM": "1"})
    return {"on": True, "needed": True}, ("The page reads the folder from the next start (the mod %s, and "
                                          "GT5_MODS_STREAM=1 in the settings: the game reads this script in pieces)." % MOD)


# ------------------------------------------------------------------ add, remove, list
def add(gt5, name, test=False, force=False):
    if not force and rm.game_running():
        raise Fail("Close the game first", "game")
    f = pack_file(gt5, name)
    try:
        pack, page = parse(f.read_text(encoding="utf-8-sig"))
    except UnicodeDecodeError:
        raise Fail("%s is not UTF-8 text" % f.name)
    d, tid, version, mm = folder(gt5)
    tl, _ = rm.tracks(gt5, tid)
    cl, _ = rm.cars(gt5)
    stop, notes = rm.problems(pack["race"], tl, cl or None, version)
    if stop:
        raise Fail("; ".join(stop))
    rec = record(d)
    pid = pack["id"]
    n = number_for(pid, page.get("number"), rec)
    e = {"number": n, "title": pack["title"], "text": page["text"] or pack["title"], "races": len(pack["race"]["races"]),
         "picture": "event_%d_icon.png" % n, "background": "event_%d_bg.png" % n, "test": test}
    if pack["prize_car"]:
        e["prize"], note = prize_of(gt5, tid, pack["prize_car"])
        if note:
            notes.append(note)
    # everything is made before anything is written
    files = {"event_%d.xml" % n: races_file(pack, page, n, version, test),
             e["picture"]: read_picture(f.parent, page["picture"], "picture") if page.get("picture")
             else plain_picture(480, 270, pack["title"]),
             e["background"]: read_picture(f.parent, page["background"], "background") if page.get("background")
             else plain_picture(1280, 720)}
    old = rec["events"].get(pid)
    if old and old["number"] != n:
        drop_files(d, old["number"])
    for k, data in files.items():
        rm.write_file(d / k, data)
    rec["events"][pid] = e
    write_all(d, rec, not mm)
    todo = script_state(gt5, tid, version, mm)
    return {"pack": pid, "number": n, "notes": notes, "setup": bool(todo)}, "\n".join(
        ["%s is on the Seasonal Events page from the next start%s." % (pack["title"], " (test: one lap from pole)" if test else "")]
        + ["  " + x for x in notes] + ([todo + "."] if todo else []))


def drop_files(d, n):
    for k in ("event_%d.xml", "event_%d_icon.png", "event_%d_bg.png"):
        p = d / (k % n)
        if p.exists():
            p.unlink()


def take_off(gt5, pid):
    """A pack off the page. -> [its title], or [] when it isn't on it."""
    try:
        d, _, _, mm = folder(gt5)
    except Fail:
        return []
    rec = record(d)
    if pid not in rec["events"]:
        return []
    e = rec["events"].pop(pid)
    drop_files(d, e["number"])
    write_all(d, rec, not mm)
    return [e["title"]]


def remove(gt5, pid, force=False):
    if not force and rm.game_running():
        raise Fail("Close the game first", "game")
    gone = take_off(gt5, pid)
    if not gone:
        raise Fail("%s isn't on the page" % pid, "none")
    return {"pack": pid}, "%s is off the page from the next start." % gone[0]


def show(gt5):
    d, tid, version, mm = folder(gt5)
    ev = record(d)["events"]
    todo = script_state(gt5, tid, version, mm)
    lines = ["%d event(s) on the Seasonal Events page:" % len(ev)]
    lines += ["  %s: %s (%d races, number %d%s%s)" % (k, e["title"], e["races"], e["number"],
              ", prize car " + e["prize"]["car"] if e.get("prize") else "", ", test" if e.get("test") else "")
              for k, e in sorted(ev.items())]
    return {"events": ev, "setup": bool(todo)}, "\n".join(lines + ([todo + "."] if todo and ev else []))


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("what", choices=["add", "list", "remove", "setup"])
    ap.add_argument("pack", nargs="?", default="")
    ap.add_argument("--test", action="store_true")
    ap.add_argument("--off", action="store_true")
    ap.add_argument("--script")
    ap.add_argument("--gt5", default=str(ROOT))
    ap.add_argument("--force", action="store_true")
    ap.add_argument("--json", action="store_true")
    a = ap.parse_args(argv)
    for s in (sys.stdout, sys.stderr):
        try:
            s.reconfigure(encoding="utf-8")
        except (AttributeError, ValueError):
            pass
    why = "error"
    try:
        if a.what in ("add", "remove") and not a.pack:
            raise Fail("Name the pack", "nothing")
        r, text = (add(a.gt5, a.pack, a.test, a.force) if a.what == "add" else remove(a.gt5, a.pack, a.force)
                   if a.what == "remove" else setup(a.gt5, a.script, a.off, a.force) if a.what == "setup" else show(a.gt5))
        r["ok"] = True
        print(json.dumps(r, ensure_ascii=False) if a.json else text)
        return 0
    except rm.Fail as e:
        why, text = e.why, e.text
    except (OSError, ValueError) as e:
        why, text = "io", "That didn't work (%s)" % (getattr(e, "strerror", None) or e)
    print(json.dumps({"ok": False, "why": why, "text": text}) if a.json else text)
    return 1


if __name__ == "__main__":
    sys.exit(main())
