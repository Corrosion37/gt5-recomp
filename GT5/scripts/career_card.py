#!/usr/bin/env python3
r"""What the career card shows, read from the save: nothing is changed, so the game may be running.

Run it with the install's own Python, from the GT5 folder:

    ..\venv\Scripts\python.exe scripts\career_card.py read
    ..\venv\Scripts\python.exe scripts\career_card.py picture --id 12

Commands:
  read      A-Spec and B-Spec level, wins, golds, cars, the distance on the cars' odometers and up to 24 cars to choose
            from, the favourite first (with --json also its picture).
  picture   One car's picture (--json: as base64; else --out FILE.png).

Options:
  --gt5 DIR        The GT5 folder (default: the one this script is in).
  --title-id ID    Which save, when there is more than one release's (e.g. BCES00569).
  --id N           picture: the car's number in the garage.
  --out FILE       picture: where to write it.
  --json           One line of JSON instead of sentences (the launcher's window).

Golds are the A-Spec races won at least once, the licence tests and the special events at gold: the results the save keeps.
The favourite car is one marked as favourite in the game, else any: the one that was driven most often (t_garage.ride_count).
t_garage.odometer is in metres; a used car's counts what it had run before it was bought, as the game shows it.

The game draws a picture of each car in the garage itself: USRDIR\car\L\<user>\<number, hex>.png, 384 x 216, with
course_tracks.py's save key over it. A car it has no picture of yet has none here either.
"""
import argparse
import base64
import json
import sqlite3
import struct
import sys
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(Path(__file__).resolve().parent))
import save_edit as se     # noqa: E402
import save_tracker as st  # noqa: E402

Fail = se.Fail
CARS = 24
P = "user_profile/"


def car_drawn(png):
    """Whether a picture out of the garage shows a car: the game leaves the row at the top nearly clear, or of one colour. An early version of
    the port saved a few with whatever lay in that memory before."""
    try:
        w, h, bits, kind = struct.unpack_from(">IIBB", png, 16)
        if bits != 8 or kind != 6:
            return True
        at, idat = 8, b""
        while at + 8 <= len(png) and len(idat) < 65536:
            n, what = struct.unpack_from(">I4s", png, at)
            idat += png[at + 8:at + 8 + n] if what == b"IDAT" else b""
            at += 12 + n
        row = zlib.decompressobj().decompress(idat, 1 + w * 4)
        how, row = row[0], bytearray(row[1:])
        for i in range(4, len(row)):
            row[i] = (row[i] + (row[i - 4] if how in (1, 4) else row[i - 4] // 2 if how == 3 else 0)) & 255
        return len(row) == w * 4 and (max(row[3::4]) < 96 or all(max(row[k::4]) - min(row[k::4]) < 60 for k in range(3)))
    except (struct.error, zlib.error, IndexError, ValueError):
        return False


def picture_of(gt5, tid, garage_id):
    """The PNG the game drew of the car with this garage number, or None."""
    game = Path(gt5) / "hdd0" / "game"
    base = game / tid / "USRDIR" / "car"
    files = [f for size in ("L", "M") if (base / size).is_dir() for user in sorted((base / size).iterdir())
             for f in [user / ("%08x.png" % garage_id)] if f.is_file()]
    if not files:
        return None
    key = None
    for f in files:
        try:
            data = f.read_bytes()
        except OSError:
            continue
        if data[:4] != b"\x89PNG":
            if key is None:
                import course_tracks as ct
                try:
                    key = ct.Save(str(game), title_id=tid).key
                except (ct.Fail, OSError, ValueError, struct.error):
                    return None
            data = ct.xcrypt(data, 0, key)
        if data[:8] == b"\x89PNG\r\n\x1a\n" and b"IEND" in data[-16:] and car_drawn(data):
            return data
    return None


def b64(png):
    return base64.b64encode(png).decode("ascii") if png else ""


def cmd_read(a):
    tid, game, _ = se.save_folders(a.gt5, a.title_id)
    raw, spans, d = se.open_copy(game)
    try:
        garage = d.rows("SELECT * FROM t_garage")

        def golds(table):
            return (d.rows("SELECT COUNT(*) n FROM %s WHERE result = 0" % table)[0]["n"] if st.has_cols(d, table, ("result",)) else 0)
        gold = {"races": golds("t_aspec_race"), "licences": golds("t_license"), "special": golds("t_special_event")}
    except sqlite3.Error as e:
        raise Fail("layout", "The save's database couldn't be read (%s)" % e)
    finally:
        d.close()

    def num(name):
        return se._num(raw, spans, P + name, 0) or 0
    garage.sort(key=lambda r: (not r.get("favorite"), -(r.get("ride_count") or 0), -(r.get("odometer") or 0), r["garage_id"]))
    cars = [{"id": r["garage_id"], "name": r.get("name_EN") or r.get("name_JP") or "", "name_jp": r.get("name_JP") or "",
             "maker": st.maker_name(r.get("tuner_label") or ""), "year": r.get("year") or 0, "pp": r.get("pp") or 0,
             "power": r.get("power") or 0} for r in garage[:CARS]]
    r = {"title_id": tid, "aspec": num("aspec_lv"), "bspec": num("bspec_lv"), "wins": num("total_aspec_win"),
         "races": num("total_aspec_race_complete"), "gold": gold, "golds": sum(gold.values()), "garage": len(garage),
         "km": sum(max(0, c.get("odometer") or 0) for c in garage) // 1000, "cars": cars}
    if a.json and cars:
        r["picture"] = b64(picture_of(a.gt5, tid, cars[0]["id"]))
    text = ("%s: A-Spec level %d, B-Spec level %d; %d wins in %d A-Spec races; %d golds (%d races, %d licence tests, %d special "
            "events); %d cars, %s km on their odometers\n%s" % (
                tid, r["aspec"], r["bspec"], r["wins"], r["races"], r["golds"], gold["races"], gold["licences"], gold["special"],
                len(garage), format(r["km"], ","), "\n".join("  %5d %s" % (c["id"], c["name"]) for c in cars)))
    return r, text


def cmd_picture(a):
    if a.id is None:
        raise Fail("nothing", "Name the car with --id")
    tid, _, _ = se.save_folders(a.gt5, a.title_id)
    png = picture_of(a.gt5, tid, a.id)
    if a.out and png:
        with open(a.out, "wb") as f:
            f.write(png)
    return {"title_id": tid, "id": a.id, "picture": b64(png)}, "%d bytes" % len(png) if png else "The game has no picture of this car yet"


def main():
    for s in (sys.stdout, sys.stderr):
        try:
            s.reconfigure(encoding="utf-8", errors="replace")
        except (AttributeError, ValueError):
            pass
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("command", choices=("read", "picture"))
    p.add_argument("--gt5", default=str(ROOT))
    p.add_argument("--title-id")
    p.add_argument("--id", type=int)
    p.add_argument("--out")
    p.add_argument("--json", action="store_true")
    a = p.parse_args()
    try:
        r, text = {"read": cmd_read, "picture": cmd_picture}[a.command](a)
    except Fail as e:
        if a.json:
            print(json.dumps({"ok": False, "why": e.why, "text": str(e)}))
        else:
            print(e, file=sys.stderr)
        return 1
    except Exception as e:   # a save laid out unexpectedly (a NULL where a number was): one line, no traceback
        text = "The save couldn't be read as expected (%s: %s)" % (type(e).__name__, e)
        print(json.dumps({"ok": False, "why": "error", "text": text}) if a.json else text)
        return 1
    print(json.dumps(dict(r, ok=True), ensure_ascii=True) if a.json else text)
    return 0


if __name__ == "__main__":
    sys.exit(main())
