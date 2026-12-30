#!/usr/bin/env python3
r"""The saves of this install at a glance, for the launcher's Save page: only read, so the game may be running.

    python scripts/save_look.py profiles          each profile (save_profiles.py): levels, credits, cars, wins, last played
    python scripts/save_look.py backups           the same of each backup zip (save_backup.py)
    --gt5 DIR     the GT5 folder (default: the one this script is in)
    --json        one line of JSON instead of sentences, with the pictures (base64)

Each entry of the two lists gets a "look":
    title, aspec, bspec, credits, races, wins (A-Spec), golds, day, garage, km, played, mod, face, cars
  cars: the one that is driven, then those driven most: id, name, name_jp, maker, year, pp, driving, code, colour, picture
  face: the profile picture that was chosen in the game (USRDIR\photo), "" when there is none
A save that can't be read has {"why": ...} there and nothing else.

A backup never changes, so what was read of one is kept in save_backups\looks.json and only read again when its size or
date differs. Losing that file costs a second.
"""
import argparse
import base64
import datetime
import json
import os
import re
import sqlite3
import struct
import sys
import zipfile
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(Path(__file__).resolve().parent))
import career_card as cc      # noqa: E402  (same folder)
import course_tracks as ct    # noqa: E402  (the key over the game's own pictures)
import save_backup as sb      # noqa: E402
import save_edit as se        # noqa: E402
import save_profiles as sp    # noqa: E402
import save_tracker as st     # noqa: E402

GAME = re.compile(r"^savedata/([A-Z]{4}\d{5})-GAME(?:/GT5\.0)?$")
MANY, FEW = 4, 1                                           # cars with a picture: of the save in the game, of any other
CACHE, SHAPE = "looks.json", 2                             # SHAPE: another number when a look has something new in it
P = "user_profile/"
UNREAD = (se.Fail, sb.Fail, ct.Fail, OSError, KeyError, ValueError, EOFError, RuntimeError, sqlite3.Error, struct.error, zlib.error, zipfile.BadZipFile)


# ------------------------------------------------------------------ where the files of a save lie
class Folder:
    """A save in folders: parts is what save_backup.save_parts and save_profiles.stored_parts give, name -> path."""
    def __init__(self, parts):
        self.parts = dict(parts)

    def _at(self, name):
        bits = name.split("/")
        for k in range(len(bits), 0, -1):
            p = self.parts.get("/".join(bits[:k]))
            if p is not None:
                return Path(p).joinpath(*bits[k:])
        return None

    def read(self, name):
        p = self._at(name)
        return p.read_bytes() if p is not None and p.is_file() else None

    def when(self, name):
        return self._at(name).stat().st_mtime

    def names(self, below):
        p = self._at(below)
        return ["%s/%s" % (below, f.relative_to(p).as_posix()) for f in p.rglob("*") if f.is_file()] if p is not None and p.is_dir() else []

    def titles(self):
        return [m.group(1) for m in map(GAME.match, self.parts) if m and self.read("savedata/%s-GAME/GT5.0" % m.group(1)) is not None]


class Zip:
    """A backup zip: the same names inside."""
    def __init__(self, z):
        self.z = z
        self.all = {i.filename: i for i in z.infolist()}

    def read(self, name):
        i = self.all.get(name)
        return self.z.read(i) if i is not None and i.file_size <= 64 << 20 else None

    def when(self, name):
        d = self.all[name].date_time
        return datetime.datetime(*d).timestamp() if d[0] > 1980 else 0

    def names(self, below):
        return [n for n in self.all if n.startswith(below + "/") and not n.endswith("/")]

    def titles(self):
        return [m.group(1) for m in map(GAME.match, self.all) if m and m.group(0).endswith("/GT5.0")]


# ------------------------------------------------------------------ the game's pictures of the cars
_keys = {}


def key_of(gt5, title):
    if title not in _keys:
        k = ct.BUILT_IN_KEYS.get(title)
        if k is None:                                      # the other releases: out of the game that is installed here
            try:
                k, whose = ct.key_from_eboot(str(Path(gt5) / "input" / "EBOOT.elf"))
                k = k if whose in (None, title) else None
            except (ct.Fail, OSError, struct.error, IndexError, TypeError):
                k = None
        _keys[title] = k
    return _keys[title]


def car_picture(gt5, src, title, garage_id, sizes=("L", "M")):
    """The PNG the game drew of a car in the garage, or None (career_card.picture_of, wherever the save lies)."""
    for size in sizes:
        for n in src.names("usrdir/%s/car/%s" % (title, size)):
            if n.lower().endswith("/%08x.png" % garage_id):
                data = src.read(n)
                if data and data[:4] != b"\x89PNG":
                    key = key_of(gt5, title)
                    data = ct.xcrypt(data, 0, key) if key else b""
                if data and data[:8] == b"\x89PNG\r\n\x1a\n" and b"IEND" in data[-16:] and cc.car_drawn(data):
                    return data
    return None


def face_of(src, title, photo):
    """The profile picture: photo<number>.jpg, square."""
    if photo <= 0:
        return None
    d = src.read("usrdir/%s/photo/photo%04d.jpg" % (title, photo))
    return d if d and d[:3] == b"\xff\xd8\xff" and len(d) <= 1 << 20 else None


# ------------------------------------------------------------------ one save
def look(src, title):
    """What a save says of itself. "photo" is the profile picture's number; the pictures themselves aren't in it."""
    name = "savedata/%s-GAME/GT5.0" % title
    raw = src.read(name)
    if raw is None:
        raise se.Fail("nosave", "There's no save in it")
    raw, spans = se.parse(raw)
    at, n, _ = se.db_block(raw)
    d = se.Db(raw[at:at + n])
    try:
        garage = d.rows("SELECT * FROM t_garage")
        golds = sum(d.rows("SELECT COUNT(*) n FROM %s WHERE result = 0" % t)[0]["n"]
                    for t in ("t_aspec_race", "t_license", "t_special_event") if st.has_cols(d, t, ("result",)))
    finally:
        d.close()

    def num(key):
        return se._num(raw, spans, P + key, 0) or 0
    riding = num("garage/riding_id")
    garage.sort(key=lambda r: (r["garage_id"] != riding, -(r.get("ride_count") or 0), -(r.get("odometer") or 0), -r["garage_id"]))
    cars = [{"id": r["garage_id"], "name": r.get("name_EN") or r.get("name_JP") or "", "name_jp": r.get("name_JP") or "",
             "maker": st.maker_name(r.get("tuner_label") or ""), "year": r.get("year") or 0, "pp": r.get("pp") or 0,
             "driving": r["garage_id"] == riding, "code": r.get("car_code") or 0, "colour": r.get("color") if r.get("color") is not None else -1} for r in garage[:MANY]]
    return {"title": title, "aspec": num("aspec_lv"), "bspec": num("bspec_lv"), "credits": num("cash"),
            "races": num("total_aspec_race_complete"), "wins": num("total_aspec_win"), "golds": golds, "day": num("gameday"), "garage": len(garage),
            "km": sum(max(0, c.get("odometer") or 0) for c in garage) // 1000,
            "mod": raw[:4] == b"\0\0\0\xfa",
            "played": day(src.when(name)),
            "photo": num("context/avatar_photo_id"), "cars": cars}


def day(t):
    """"" for a date that can't be one: lost on the way here (a zip's 1980, a copy's 1970)."""
    try:
        d = datetime.datetime.fromtimestamp(t)
    except (OSError, OverflowError, ValueError):
        return ""
    return d.strftime("%Y-%m-%d %H:%M") if d.year > 1980 else ""


def b64(data):
    return base64.b64encode(data).decode("ascii") if data else ""


def pictures(gt5, src, r, cars, sizes=("L", "M")):
    """The pictures into a look: of the first so many cars, and of the player."""
    r = dict(r, face=b64(face_of(src, r["title"], r["photo"])), cars=[dict(c) for c in r["cars"]])
    for c in r["cars"][:cars]:
        c["picture"] = b64(car_picture(gt5, src, r["title"], c["id"], sizes))
    return r


def why(e):
    return {"why": getattr(e, "why", "") or "unread", "text": str(e)}


def pick(titles, title):
    """Saves of two releases side by side: the one of the game that is here."""
    return title if title in titles else titles[0]


def title_here(gt5):
    import save_import as si
    try:
        return si.here(gt5)["title"]
    except (sb.Fail, OSError, KeyError, ValueError):
        return ""


def glance(gt5, src, title, cars=FEW, sizes=("L", "M")):
    """A save with its pictures, or why there is nothing to see. (save_import.py asks for those it could bring over.)"""
    try:
        return pictures(gt5, src, look(src, title), cars, sizes)
    except UNREAD as e:
        return why(e)


# ------------------------------------------------------------------ the two lists
def cmd_profiles(a):
    r = sp.describe(a.gt5)
    title = title_here(a.gt5)
    for x in r["profiles"]:
        if not x["has_save"]:
            continue
        src = Folder(sb.save_parts(a.gt5)[0] if x["active"] else sp.stored_parts(a.gt5, x["id"]))
        titles = src.titles()
        if not titles:                                     # tracks or replays, and no save of the game itself yet
            x["has_save"] = False
            continue
        x["look"] = glance(a.gt5, src, pick(titles, title), (MANY if x["active"] else FEW) if a.json else 0)
    return r


def cmd_backups(a):
    r = sb.listing(a.gt5)
    title, f = title_here(a.gt5), sb.backup_dir(a.gt5) / CACHE
    try:
        was = json.loads(f.read_text(encoding="utf-8"))
        was = was["looks"] if was.get("shape") == SHAPE and isinstance(was.get("looks"), dict) else {}
    except (OSError, ValueError, KeyError, AttributeError):
        was = {}
    now = {}
    for x in r["backups"]:
        try:
            with zipfile.ZipFile(x["zip"]) as z:
                src, mark = Zip(z), "%d %d" % (x["size"], os.stat(x["zip"]).st_mtime_ns)
                k = was.get(x["name"])
                if not (isinstance(k, dict) and k.get("mark") == mark and isinstance(k.get("look"), dict)):
                    titles = src.titles()
                    k = {"mark": mark, "look": look(src, pick(titles, title)) if titles else {"why": "nosave"}}
                now[x["name"]] = k
                x["look"] = pictures(a.gt5, src, k["look"], FEW, ("M", "L")) if a.json and "why" not in k["look"] else k["look"]
        except UNREAD as e:
            x["look"] = why(e)
    if now != was and r["backups"]:
        try:
            sp.write_whole(f, {"shape": SHAPE, "looks": now})
        except OSError:
            pass                                           # read again the next time
    return r


def line(x):
    k = x.get("look") or {}
    if not k or "why" in k:
        return "no save" if not k or k["why"] == "nosave" else "can't be read"
    return "A-Spec %d, B-Spec %d, %s credits, %d cars, %d wins, last played %s%s" % (
        k["aspec"], k["bspec"], format(k["credits"], ","), k["garage"], k["wins"], k["played"] or "?", "; drives " + k["cars"][0]["name"] if k["cars"] else "")


def main():
    for s in (sys.stdout, sys.stderr):
        try:
            s.reconfigure(encoding="utf-8", errors="replace")
        except (AttributeError, ValueError):
            pass
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("command", choices=("profiles", "backups"))
    p.add_argument("--gt5", default=str(ROOT))
    p.add_argument("--json", action="store_true")
    a = p.parse_args()
    try:
        r = {"profiles": cmd_profiles, "backups": cmd_backups}[a.command](a)
    except Exception as e:                                 # one line, no traceback
        r = why(e)
        print(json.dumps(dict(r, ok=False)) if a.json else r["text"], file=sys.stdout if a.json else sys.stderr)
        return 1
    if a.json:
        print(json.dumps(dict(r, ok=True), ensure_ascii=True))
    else:
        for x in r[a.command]:
            print("%s%s: %s" % (x["name"], " (in the game)" if x.get("active") else "", line(x)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
