"""psp_cars.py: the cars brought over from a PSP (the game's garage for Arcade Mode), and into GT Mode with them.

  psp_cars.py list                       the cars in it, and which were moved already
  psp_cars.py move --cars 1041:3,872:0   a Special Car Coupon in Gifts for each of them, in the car's own colour
  psp_cars.py move --all                 ... for every car not moved yet, as many as Gifts and the garage have room for
  psp_cars.py arcade --all --max 200     tick the cars for Arcade Mode, up to that many
Options: --gt5 DIR, --title-id, --json, --force (gt5.exe running).

How the save keeps them: table t_import_garage of the save's database, one row a car and colour (car_code, color, the names;
favorite 1 = ticked, which is what Arcade Mode lists). Each PSP transfer empties the table and writes it again from everything
the PSP has, so its row numbers mean nothing the next time: a car is known by its code and colour here. The moved ones are in
a table of ours in the same database (MOVED), so a restored backup takes both back together.

The game turned the PSP's cars into its own when it brought them over (where GT5 has the car as a premium one, into the
standard version that is only in this garage; seven gift cars into their GT5 namesakes), and left out the three GT5 does not
have. The rest are cars its garage can hold: the coupon names the car and its colour (argument1), and opening it in Gifts puts
that car in the garage like any other prize car. The PSP garage keeps its copy for Arcade Mode.

The save is changed the way save_edit.py does it (edit(): a backup first, then both copies of the save)."""
import argparse
import json
import sqlite3
import sys
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import save_edit as se                                                                              # noqa: E402
import save_tracker as st                                                                           # noqa: E402

Fail = se.Fail
TABLE = "t_import_garage"
NEED = {"garage_id", "car_code", "color", "favorite", "year", "power", "name_JP", "name_EN"}
MOVED = "gt5recomp_psp_moved"
MOVED_SQL = "CREATE TABLE IF NOT EXISTS %s (car_code INTEGER, color INTEGER, PRIMARY KEY (car_code, color))" % MOVED
GARAGE_MAX = 2000                                                       # the game's Garage2.getMax()
ARCADE_MAX = 50                                                         # the game's own number of ticked cars


def psp_rows(d):
    cols = set(d.cols(TABLE))
    if not cols:
        return []
    if not NEED <= cols:
        raise Fail("layout", "The save's garage of PSP cars is laid out in a way this tool does not know; nothing was changed")
    return d.rows("SELECT * FROM %s ORDER BY name_EN, garage_id" % TABLE)


def moved(d):
    return {(r["car_code"], r["color"]) for r in d.rows("SELECT * FROM %s" % MOVED)} if d.cols(MOVED) else set()


def room(d, raw, spans):
    """How many cars Gifts and the garage can still take: a car's coupon that is still in Gifts needs a place in both."""
    count = lambda sql, *args: d.con.execute(sql, args).fetchone()[0]                                # noqa: E731
    gifts = (se._num(raw, spans, se.GIFTS_ROOM, se.GIFTS_MAX) or se.GIFTS_MAX) - count("SELECT COUNT(*) FROM t_itembox_user")
    cars = GARAGE_MAX - count("SELECT COUNT(*) FROM t_garage")
    cars -= count("SELECT COUNT(*) FROM t_itembox_user WHERE type_id = ? AND category_id = ?", *se.CAR_GIFT)
    return max(0, min(gifts, cars))


def labels(gt5):
    return {code: lab for lab, code in st.car_codes(gt5).items()}


def cars_of(text):
    """'1041:3,872:0' -> [(1041, 3), (872, 0)]"""
    out = []
    for part in (text or "").replace(" ", "").split(","):
        code, _, colour = part.partition(":")
        if not (code.isdigit() and colour.isdigit()):
            raise Fail("nothing", "Name the cars as code:colour,code:colour (psp_cars.py list)")
        if (int(code), int(colour)) not in out:
            out.append((int(code), int(colour)))
    return out


def cmd_list(a):
    tid, game, _ = se.save_folders(a.gt5, a.title_id)
    raw, spans, d = se.open_copy(game)
    try:
        rows, done, left = psp_rows(d), moved(d), room(d, raw, spans)
    finally:
        d.close()
    names, colours = labels(a.gt5), se.car_colours(a.gt5) or {}
    cars = []
    for r in rows:
        key = (r["car_code"], r["color"])
        cars.append({"car": "%d:%d" % key, "code": key[0], "colour": key[1], "name": r["name_EN"] or "", "name_jp": r["name_JP"] or "",
                     "maker": r.get("tuner_label") or "", "year": r["year"], "power": r["power"], "known": key[0] in names,
                     "colour_name": dict(colours.get(key[0], [])).get(key[1], ""), "arcade": bool(r["favorite"]), "moved": key in done})
    r = {"title_id": tid, "cars": cars, "room": left, "names": bool(names)}
    lines = ["%-10s %s%s%s%s" % (c["car"], c["name"], " - " + c["colour_name"] if c["colour_name"].strip() else "",
                                 "  [Arcade Mode]" if c["arcade"] else "", "  [GT Mode]" if c["moved"] else "") for c in cars]
    return r, "\n".join(lines) or "No cars were brought over from a PSP yet"


def cmd_move(a):
    want = None if a.all else cars_of(a.cars)
    tid, _, _ = se.save_folders(a.gt5, a.title_id)
    names = labels(a.gt5)
    if not names:
        raise Fail("nolist", "The list of the game's cars isn't there yet: start the game once with GT5_CAR_LIST=1; nothing was changed")
    _, coupon = se.game_cars(a.gt5, tid)
    if not coupon or tuple(coupon[1:]) != se.CAR_GIFT:
        raise Fail("layout", "The game's Special Car Coupon is not where it was expected; nothing was changed")
    go = []

    def change(d, raw, spans, own):
        rows = {(r["car_code"], r["color"]): r for r in psp_rows(d)}
        done, places, rest = moved(d), room(d, raw, spans), 0
        if own:
            for key in want if want is not None else rows:
                if key not in rows:
                    raise Fail("id", "The PSP garage has no car %d:%d; nothing was changed" % key)
                if key[0] in names and key not in done:
                    go.append(key)
                elif want is not None and len(want) == 1:
                    raise Fail("again" if key in done else "label", "That car is in GT Mode already; nothing was changed" if key in done else
                               "GT5's list of cars has no car %d; nothing was changed" % key[0])
            if not go:
                raise Fail("again", "Every car is in GT Mode already; nothing was changed")
            if not places:
                raise Fail("full", "Gifts or the garage has no room left; nothing was changed")
            rest = len(go) - places if len(go) > places else 0
            del go[places:]
        elif len(go) > places or any(key not in rows or key in done for key in go):
            raise Fail("other", "the second copy has other cars")
        now, day = int(time.time()) + se.JD_1970, se._num(raw, spans, se.GAMEDAY, 0) or 0
        d.con.execute(MOVED_SQL)
        for code, colour in go:
            se._insert(d, {"create_date": now, "gameday": day, "status": 1, "type_id": se.CAR_GIFT[0], "category_id": se.CAR_GIFT[1],
                           "gameitem_id": coupon[0], "exp_threshold": 0, "item_name": "", "argument1": colour, "argument2": 0,
                           "argument3": 0, "argument4": 0, "code": names[code], "blob": ""})
            d.con.execute("INSERT INTO %s VALUES (?, ?)" % MOVED, (code, colour))
        return {"moved": ["%d:%d" % k for k in go], "count": len(go), "left": rest,
                "name": (rows[go[0]]["name_EN"] or "") if len(go) == 1 else ""}

    def said(i):
        return ("Saved: %s in Gifts. Open %s in GT Mode and the car is in your garage." %
                ((i["name"] or "a car", "it") if i["count"] == 1 else ("%d cars" % i["count"], "them")) +
                (" %d more did not fit." % i["left"] if i["left"] else ""))

    return se.edit(a, change, said)


def cmd_arcade(a):
    if not 1 <= a.max <= 2000:
        raise Fail("range", "max has to be between 1 and 2000")
    want = None if a.all else cars_of(a.cars)
    go = []

    def change(d, raw, spans, own):
        rows = {(r["car_code"], r["color"]): r for r in psp_rows(d)}
        ticked = sum(1 for r in rows.values() if r["favorite"])
        rest = 0
        if own:
            for key in want if want is not None else rows:
                if key not in rows:
                    raise Fail("id", "The PSP garage has no car %d:%d; nothing was changed" % key)
                if a.off if rows[key]["favorite"] else not a.off:
                    go.append(key)
            if not go:
                raise Fail("nothing", "There is nothing to change")
            if not a.off:
                places = max(0, a.max - ticked)
                if not places:
                    raise Fail("full", "Arcade Mode has its %d cars already; nothing was changed" % a.max)
                rest = max(0, len(go) - places)
                del go[places:]
        elif any(key not in rows for key in go):
            raise Fail("other", "the second copy has other cars")
        d.con.executemany("UPDATE %s SET favorite = ? WHERE car_code = ? AND color = ?" % TABLE, [(0 if a.off else 1, c, k) for c, k in go])
        return {"count": len(go), "left": rest, "arcade": ticked + (-len(go) if a.off else len(go))}

    return se.edit(a, change, lambda i: "Saved: %d cars from the PSP in Arcade Mode." % i["arcade"] +
                                        (" %d more did not fit." % i["left"] if i["left"] else ""))


COMMANDS = {"list": cmd_list, "move": cmd_move, "arcade": cmd_arcade}


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("what", choices=sorted(COMMANDS))
    ap.add_argument("--cars", metavar="CODE:COLOUR,...")
    ap.add_argument("--all", action="store_true")
    ap.add_argument("--off", action="store_true")
    ap.add_argument("--max", type=int, default=ARCADE_MAX)
    ap.add_argument("--gt5", default=str(se.ROOT))
    ap.add_argument("--title-id")
    ap.add_argument("--force", action="store_true")
    ap.add_argument("--json", action="store_true")
    a = ap.parse_args()
    for s in (sys.stdout, sys.stderr):
        try:
            s.reconfigure(encoding="utf-8")
        except (AttributeError, ValueError):
            pass
    try:
        r, text = COMMANDS[a.what](a)
    except (Fail, OSError, sqlite3.Error) as e:
        why, text = (e.why, e.text) if isinstance(e, Fail) else ("io", "The save couldn't be read (%s)" % e)
        print(json.dumps({"ok": False, "why": why, "text": text}) if a.json else text)
        return 1
    r["ok"] = True
    print(json.dumps(r) if a.json else text)
    return 0


if __name__ == "__main__":
    sys.exit(main())
