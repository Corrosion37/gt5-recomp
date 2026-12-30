#!/usr/bin/env python3
r"""The career outside the game: the used car lot (which cars it has today and on the next days), moving the game's
day on, New Game+ (a new career that keeps the garage) and a shuffled career (an events mod made from a seed).

Run it with the install's own Python, from the GT5 folder, with the game closed:

    ..\venv\Scripts\python.exe scripts\career_tool.py used-cars
    ..\venv\Scripts\python.exe scripts\career_tool.py used-cars --days 30 --look-for skyline,nsx
    ..\venv\Scripts\python.exe scripts\career_tool.py next-day --days 1
    ..\venv\Scripts\python.exe scripts\career_tool.py new-game-plus
    ..\venv\Scripts\python.exe scripts\career_tool.py shuffle --seed 1234

Commands:
  used-cars   The cars in GT Mode's used car lot today and on the next --days days (default 6): the car, its
              kilometres and price, and whether you bought it already. --look-for names words to look for (in the
              car's label, commas between): only the days with such a car are listed.
  next-day    --days N (1 to 30): move the game's day on N days, as N races do. The used car lot changes with the
              day (6 of its 30 cars a day); nothing else is done. The whole save is backed up first.
  new-game-plus  A new career that keeps what you own: every A-Spec, B-Spec and special event back to not done (and
              their prizes to be won again); the garage, the gifts, the credits, the levels and the licences stay,
              unless --licences (back to not done too), --levels (A-Spec and B-Spec back to level 0) or --credits N.
              The whole save is backed up first.
  shuffle     --seed N: write the events mod GT5\mods\shuffled-career (on; the launcher's Mods page turns it off):
              the A-Spec and B-Spec events change places, among places with the same number of races, the same kind
              (championship or not) and a required level in the same band of five (0-4, 5-9, ...). Each event keeps
              its own rules (the cars it allows), prize money and name; a place keeps its results and its prize car.
              So every event is still there once and the career can still be finished. Same seed, same career.
              Results stay with the places (the save keeps them by place), so it suits a new career best.
              --prize-cars also shuffles the prize cars still to be won among the A-Spec and B-Spec events (in the
              save: backed up first). --off takes the mod away again (prize cars stay where they went).
  --look      new-game-plus and shuffle: change nothing, only say what there is to start over, or where each A-Spec
              event would be with this seed.

Options:
  --gt5 DIR        The GT5 folder (default: the one this script is in).
  --title-id ID    Which save, when there is more than one release's (e.g. BCES00569).
  --name NAME      used-cars: the player name the game runs with (PS3_NP_ONLINE_ID), when there is one.
  --force          Change the save even though gt5.exe is running (the game writes its own copy back later).
  --json           One line of JSON instead of sentences (the launcher's windows).

How the used car lot works (read from the game's own scripts, GTModeProject's UsedCarUtil; Europe 1.00 and 2.11):
the lot has 30 cars. Car i (0 to 29) on game day D has the number seed + 2i + 12D, where seed is the sum of the six
bytes of the console's network address; the port's address is 00:04:1F:AB:CD:EF (seed 650) unless a player name
is set (PS3_NP_ONLINE_ID: then the last three bytes come from the name) or LAN play's own address is. From that
number the game draws the car's place in the lot's table (db\system.db, t_usedcar: each car has a range of the
numbers 0 to 2^31-1, so rarer cars have smaller ranges), its kilometres between the table's least and most, and its
price: the table's price, less 1/20 of it for each 10,000 km (above 300,000 km it counts from 300,000 again).
1.00 draws with pdistd::MRandom::GetValue (a CRC-32 step of 17 * number + 17, made a number from 0 to 1); 2.xx's
lot outside online play with a Mersenne Twister seeded by the number. A car bought is noted by its number in the
save (user_profile/context/used_car_buy_list): the 1.00 lot shows it as sold, 2.xx's leaves it out. With each
game day the numbers move on 12, so 6 cars leave the lot and 6 new ones come.
Checked: 1.00 against a save (the car it bought, its kilometres, the new-car marks). 2.xx: worked out from the code
only, not yet checked against a 2.xx save that has seen the lot.
"""
import argparse
import json
import os
import random
import re
import sqlite3
import struct
import sys
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(Path(__file__).resolve().parent))
import save_edit as se  # noqa: E402

Fail = se.Fail
LOT = 30
GAMEDAY = "user_profile/gameday"
BUY_LIST = "user_profile/context/used_car_buy_list/%d"
MAC_DEFAULT = (0x00, 0x04, 0x1F, 0xAB, 0xCD, 0xEF)


# ---------------------------------------------------------------- the game's random numbers
def _f32(x):
    return struct.unpack(">f", struct.pack(">f", x))[0]


def _crc_steps(v):
    """The game's CRC-32 of a word's four bytes, low byte first, from 0, no final xor (EBOOT 1.00 0x00BE5F90)."""
    return (~zlib.crc32(struct.pack("<I", v & 0xFFFFFFFF), 0xFFFFFFFF)) & 0xFFFFFFFF


def _unit(x):
    """The game's word -> float from 0 to 1 (EBOOT 1.00 0x00BDA4C0)."""
    if x == 0:
        return 0.0
    clz = 32 - x.bit_length()
    e = 126 - clz
    sh = (128 - e) & 63
    v = (x << sh) & 0xFFFFFFFF if sh < 32 else 0
    return struct.unpack(">f", struct.pack(">I", ((e << 23) | (v >> 9)) & 0xFFFFFFFF))[0]


def get_value(lo, hi, seed):
    """pdistd::MRandom::GetValue(lo, hi, seed) of Europe 1.00, in single precision as the game does it."""
    f = _unit(_crc_steps((seed * 17 + 17) & 0xFFFFFFFF))
    flo, fhi = _f32(float(lo)), _f32(float(hi))
    r = _f32(flo + _f32(f * _f32(fhi - flo)))
    return max(-2 ** 31, min(2 ** 31 - 1, int(r)))


class MT:
    """MT19937 as pdistd::MRandom's mt_seed / getMTInt (2.xx)."""

    def __init__(self, seed):
        self.mt = [seed & 0xFFFFFFFF]
        for i in range(1, 624):
            self.mt.append((0x6C078965 * (self.mt[-1] ^ (self.mt[-1] >> 30)) + i) & 0xFFFFFFFF)
        self.i = 624

    def next(self):
        if self.i >= 624:
            mt = self.mt
            for k in range(624):
                y = (mt[k] & 0x80000000) | (mt[(k + 1) % 624] & 0x7FFFFFFF)
                mt[k] = mt[(k + 397) % 624] ^ (y >> 1) ^ (0x9908B0DF if y & 1 else 0)
            self.i = 0
        y = self.mt[self.i]
        self.i += 1
        y ^= y >> 11
        y ^= (y << 7) & 0x9D2C5680
        y ^= (y << 15) & 0xEFC60000
        return y ^ (y >> 18)


# ---------------------------------------------------------------- the used car lot
def mac_seed(name=None, lan_ip=None):
    """The sum of the port's network address bytes (runtime libs/network/cellNetCtl.c)."""
    mac = list(MAC_DEFAULT)
    if name or lan_ip:
        h = 2166136261
        for ch in (name or "").encode("latin-1", "replace"):
            h = ((h ^ ch) * 16777619) & 0xFFFFFFFF
        if lan_ip:
            h = ((h ^ ord("@")) * 16777619) & 0xFFFFFFFF
            for ch in lan_ip.encode("ascii", "replace"):
                h = ((h ^ ch) * 16777619) & 0xFFFFFFFF
        mac[3:] = [(h >> 16) & 0xFF, (h >> 8) & 0xFF, h & 0xFF]
    return sum(mac)


def clean_name(n):
    """As the port cleans an online ID (np_psnr.c): letters, digits, - and _, 16 at most; None when not a valid one."""
    out = "".join(c for c in (n or "") if c.isascii() and (c.isalnum() or c in "-_"))[:16]
    return out if len(out) >= 3 and out[0].isalpha() else None


def settings_value(gt5, key):
    """A setting's value from GT5\\settings.bat (set "KEY=value"), or None."""
    p = Path(gt5) / "settings.bat"
    try:
        for line in p.read_text(encoding="utf-8", errors="replace").splitlines():
            m = re.match(r'\s*set\s+"?%s=([^"\r\n]*)"?\s*$' % re.escape(key), line, re.I)
            if m:
                return m.group(1).strip()
    except OSError:
        pass
    return None


def used_car(rows, ver, seed_x):
    """(table row, kilometres, price) of the car with this number, as the game draws it."""
    if ver == "1.00":
        odds = get_value(0, 2147483647, seed_x)
        rnd = None
    else:
        rnd = MT(seed_x)
        odds = rnd.next() % 2147483647
    row = None
    for r in rows:                       # ORDER BY usedcar_id, the first whose range holds the number
        if r["odds_start"] <= odds < r["odds_end"]:
            row = r
            break
    if row is None:
        return None, 0, 0
    lo, hi = int(row["odometer_min"]), int(row["odometer_max"])
    if ver == "1.00":
        km = get_value(lo, hi, seed_x)
    else:
        if row["color"] == -1:
            rnd.next()                   # the colour's draw (the car's number of colours is in the car database)
        km = rnd.next() % (hi - lo) + lo if hi != lo else 0
    price = row["price"]
    calc = km - 300000 if km >= 300000 else km
    price = int(price - (calc / 10000.0 * price / 20.0) + 0.5)
    return row, km, price


def lot_rows(gt5, tid):
    try:
        import course_tracks as ct
    except ImportError:
        raise Fail("cars", "The game's used car table couldn't be read (course_tracks.py is missing)")
    try:
        sdb = ct.Save(os.path.join(str(gt5), "hdd0", "game"), title_id=tid).db()
    except ct.Fail as e:
        raise Fail("cars", "The game's used car table couldn't be read: %s" % e)
    except (OSError, ValueError, struct.error) as e:
        raise Fail("cars", "The game's used car table couldn't be read (%s)" % e)
    d = se.Db(sdb.sqlite)
    try:
        rows = d.rows("SELECT usedcar_id, car_code, color, odometer_min, odometer_max, odds_start, odds_end, price "
                      "FROM t_usedcar ORDER BY usedcar_id")
    except Exception as e:  # sqlite3.Error
        raise Fail("cars", "The game's used car table couldn't be read (%s)" % e)
    finally:
        d.close()
    if not rows:
        raise Fail("cars", "The game's used car table in db\\system.db is empty: start GT Mode once, then try again")
    return rows


def nice(label):
    """A car's label as words ("s15_silvia_specs_aero_99" -> "s15 silvia specs aero '99")."""
    w = label.strip("_").split("_")
    if w and re.fullmatch(r"\d\d", w[-1]):
        w[-1] = "'" + w[-1]
    return " ".join(w)


def cmd_used_cars(a):
    days = 6 if a.days is None else a.days
    if not 0 <= days <= 365:
        raise Fail("range", "days has to be between 0 and 365")
    tid, game, _ = se.save_folders(a.gt5, a.title_id)
    raw, spans = se.read_file(game)
    ver = {0xF9: "1.00", 0xFA: "2.xx"}.get(struct.unpack_from(">I", raw, 0)[0])
    if ver is None:
        raise Fail("layout", "The save is of a release this tool does not know")
    today = se._num(raw, spans, GAMEDAY)
    if today is None:
        raise Fail("layout", "The save has no game day (%s)" % GAMEDAY)
    bought = {se._num(raw, spans, BUY_LIST % i, 0) for i in range(LOT)} - {0}
    name = a.name if a.name is not None else settings_value(a.gt5, "PS3_NP_ONLINE_ID")
    name = clean_name(name) if name else None
    seed = mac_seed(name, None)
    rows = lot_rows(a.gt5, tid)
    look = [w.strip().lower() for w in (a.look_for or "").split(",") if w.strip()]
    out = []
    for day in range(today, today + days + 1):
        cars = []
        for i in range(LOT):
            sx = seed + i * 2 + day * 12
            row, km, price = used_car(rows, ver, sx)
            if row is None:
                continue
            cars.append({"label": row["car_code"], "name": nice(row["car_code"]), "km": km, "price": price,
                         "sold": sx in bought, "arrives": day > today and i >= LOT - 6})
        found = [c for c in cars if any(w in c["label"].lower() or w in c["name"].lower() for w in look)]
        if look and not found:
            continue
        out.append({"day": day, "in": day - today, "cars": found if look else cars})
    r = {"title_id": tid, "release": ver, "today": today, "seed": seed, "named": bool(name), "days": out,
         "look_for": look}
    lines = ["%s (%s), game day %d%s:" % (tid, ver, today, ", the address from the player name" if name else "")]
    for d in out:
        lines.append("  %s (day %d):" % ("today" if d["in"] == 0 else "in %d day(s)" % d["in"], d["day"]))
        for c in d["cars"]:
            lines.append("    %-40s %8s km %12s cr%s" % (c["name"], format(c["km"], ","), format(c["price"], ","),
                                                         "  (sold)" if c["sold"] else ""))
    if look and not out:
        lines.append("  none of %s in the next %d day(s)" % (", ".join(look), days))
    if ver != "1.00":
        lines.append("2.xx: worked out from the game's code, not yet checked against a 2.xx save.")
    return r, "\n".join(lines)


def cmd_next_day(a):
    n = 1 if a.days is None else a.days
    if not 1 <= n <= 30:
        raise Fail("range", "days has to be between 1 and 30")
    _, game, _ = se.save_folders(a.gt5, a.title_id)
    raw, spans = se.read_file(game)
    if GAMEDAY not in spans:
        raise Fail("layout", "The save has no game day (%s)" % GAMEDAY)
    before = se._num(raw, spans, GAMEDAY)
    top = {1: 0x7F, 2: 0x7FFF, 3: 0x7FFFFFFF, 0x0C: 0xFF, 0x0D: 0xFFFF, 0x0E: 0xFFFFFFFF}.get(spans[GAMEDAY][1], 2 ** 31 - 1)
    if before + n > top:
        raise Fail("range", "The game's day can't go further")

    def change(d, raw2, spans2, own):
        if GAMEDAY not in spans2 or se._num(raw2, spans2, GAMEDAY) != before:
            raise Fail("layout", "the second copy has another day")
        return {"numbers": {GAMEDAY: before + n}, "day": before + n, "was": before}

    return se.edit(a, change, lambda i: "Saved: game day %d (it was %d); the used car lot has moved on." %
                   (i["day"], i["was"]))


# ---------------------------------------------------------------- New Game+
EVENT_PRESENTS = (3, 4, 5, 6, 7, 10)   # t_event_present.eventtype_id: A-Spec and B-Spec events, ending, categories, special
LICENCE_PRESENTS = (9,)
LEVEL_PRESENTS = (1, 2)
NO_TIME = 1209599999
ASPEC_DONE, BSPEC_DONE = "user_profile/record/present_aspec_race_complete", "user_profile/record/present_bspec_race_complete"


def look_new_game(a):
    """What a new career starts over and what it keeps, counted; nothing is written."""
    _, game, _ = se.save_folders(a.gt5, a.title_id)
    raw, spans, d = se.open_copy(game)
    try:
        def n(sql):
            try:
                return d.rows(sql)[0]["n"]
            except (se.Fail, sqlite3.Error):
                return 0
        r = {"races": n("SELECT COUNT(*) n FROM t_aspec_race WHERE result <> -1") + n("SELECT COUNT(*) n FROM t_bspec_race WHERE result <> -1"),
             "special": n("SELECT COUNT(*) n FROM t_special_event WHERE result <> -1"), "licences": n("SELECT COUNT(*) n FROM t_license WHERE result <> -1"),
             "prizes": n("SELECT COUNT(*) n FROM t_event_present WHERE get_flag <> 0 AND eventtype_id IN (%s) AND carcode <> ''" % ",".join(str(k) for k in EVENT_PRESENTS)),
             "cars": n("SELECT COUNT(*) n FROM t_garage")}
    finally:
        d.close()
    for k, p in (("credits", "cash"), ("aspec", "aspec_lv"), ("bspec", "bspec_lv")):
        r[k] = se._num(raw, spans, "user_profile/" + p, 0) or 0
    return r, "To start over: %(races)d race and %(special)d special event result(s). To keep: %(cars)d car(s), %(credits)d Cr." % r


def cmd_new_game_plus(a):
    if a.look:
        return look_new_game(a)
    if a.credits is not None and not 0 <= a.credits <= se.CREDITS_MAX:
        raise Fail("range", "credits has to be between 0 and %s" % format(se.CREDITS_MAX, ","))
    numbers_wanted = {}
    if a.levels:
        numbers_wanted.update({"user_profile/aspec_lv": 0, "user_profile/bspec_lv": 0,
                               "user_profile/aspec_point": 0, "user_profile/bspec_point": 0})
    if a.credits is not None:
        numbers_wanted["user_profile/cash"] = a.credits

    def change(d, raw, spans, own):
        tables = {r[0] for r in d.con.execute("SELECT name FROM sqlite_master WHERE type='table'")}
        need = {"t_aspec_race", "t_bspec_race", "t_special_event", "t_event_present"}
        if not need <= tables:
            raise Fail("layout", "The save's event results are not laid out as this tool knows them; nothing was changed")
        n = {}
        for t in ("t_aspec_race", "t_bspec_race"):
            n[t] = d.con.execute("UPDATE %s SET result = -1 WHERE result <> -1" % t).rowcount
        cols = set(d.cols("t_special_event"))
        sets = ["result = -1"] + [s for c, s in (("best_time", "best_time = %d" % NO_TIME), ("best_score", "best_score = 0"),
                                                  ("best_order", "best_order = -1")) if c in cols]
        n["t_special_event"] = d.con.execute("UPDATE t_special_event SET %s WHERE result <> -1" % ", ".join(sets)).rowcount
        kinds = EVENT_PRESENTS + (LICENCE_PRESENTS if a.licences else ()) + (LEVEL_PRESENTS if a.levels else ())
        n["presents"] = d.con.execute("UPDATE t_event_present SET get_flag = 0 WHERE get_flag <> 0 AND eventtype_id IN (%s)"
                                      % ",".join(str(k) for k in kinds)).rowcount
        numbers = dict(numbers_wanted)
        for flag in (ASPEC_DONE, BSPEC_DONE):   # the prize for every A-Spec (B-Spec) race done: to be won again
            if flag in spans and se._num(raw, spans, flag, 0):
                numbers[flag] = 0
        if a.licences:
            rows = se.licence_rows(d)
            d.con.execute("UPDATE t_license SET result = -1, best_time = ?, best_order = -1 WHERE result <> -1",
                          (NO_TIME,))
            if se.CLEAR_FLAGS in spans:
                numbers[se.CLEAR_FLAGS] = 0
            n["licences"] = sum(1 for r in rows.values() if r["result"] != -1)
        for p in numbers:
            if p not in spans:
                raise Fail("layout", "The save has no %s; nothing was changed" % p)
        return {"numbers": numbers, "reset": n}

    def said(i):
        r = i["reset"]
        text = ("Saved: a new career. %d A-Spec, %d B-Spec and %d special event result(s) back to not done, %d prize(s) "
                "to be won again" % (r["t_aspec_race"], r["t_bspec_race"], r["t_special_event"], r["presents"]))
        if "licences" in r:
            text += ", %d licence test(s) back to not done" % r["licences"]
        return text + "; the garage and the gifts stay."

    return se.edit(a, change, said, keep="before New Game+")   # kept: ten later edits would prune an automatic one


# ---------------------------------------------------------------- the shuffled career
SHUFFLE_MOD = "shuffled-career"
MADE_BY = "career_tool.py shuffle"
CAR_PRIZE = (9, 901)            # a prize car: SPECIAL ITEM / Free Car Gift Card, the car in carcode
CAR_PRIZE_EVENTS = (3, 4)       # t_event_present.eventtype_id of A-Spec and B-Spec event prizes


def shuffled(rows, seed, bspec=False):
    """{place: the event file in it} as src\\gt5_modevents.cpp shuffles a list of (place, file, level, races, championship)."""
    m64 = (1 << 64) - 1
    s = ((seed * 0x9E3779B97F4A7C15) & m64) ^ (0xB5 if bspec else 0xA5)
    now, groups = [r[1] for r in rows], {}
    for k, r in enumerate(rows):
        groups.setdefault("%d/%d/%d" % (r[2] // 5, r[3], r[4]), []).append(k)
    for g in sorted(groups):
        v = groups[g]
        for k in range(len(v), 1, -1):
            s = (s + 0x9E3779B97F4A7C15) & m64
            z = ((s ^ (s >> 30)) * 0xBF58476D1CE4E5B9) & m64
            z = ((z ^ (z >> 27)) * 0x94D049BB133111EB) & m64
            j = (z ^ (z >> 31)) % k
            now[v[k - 1]], now[v[j]] = now[v[j]], now[v[k - 1]]
    return {r[0]: f for r, f in zip(rows, now)}


def shuffle_on(gt5):
    """The seed of the shuffled career that is there, or None."""
    try:
        d = json.loads((Path(gt5) / "mods" / SHUFFLE_MOD / "mod.json").read_text(encoding="utf-8"))
        return int(d["events"]["aspec_race/*"]["shuffle"]) if d.get("made_by") == MADE_BY else None
    except (OSError, ValueError, KeyError, TypeError, AttributeError):
        return None


def look_shuffle(a):
    """Where each A-Spec event would be with this seed; no list when this game's places are not the ones known here."""
    import race_maker as rm
    r = {"on": shuffle_on(a.gt5), "seed": a.seed, "places": []}
    pl, _ = rm.places(a.gt5)
    rows = rm.save_rows(a.gt5, a.title_id)
    if rows is not None and any(rows.get(p["place"]) not in (None, p["races"] + bool(p["championship"])) for p in pl):
        return r, "This game's list of events is not the one known here"
    now, by = shuffled([(p["place"], p["file"], p["level"], p["races"], int(p["championship"])) for p in pl], a.seed), {p["file"]: p for p in pl}
    for p in pl:
        e = by[now[p["place"]]]
        r["places"].append({"place": p["place"], "level": p["level"], "from": e["place"], "file": e["file"], "tracks": e["tracks"],
                            "names": [rm.track_name(t[2:] if t.startswith("r_") else t) for t in e["tracks"]]})
    return r, "\n".join("  %d  level %2d  <- %d  %s" % (x["place"], x["level"], x["from"], ", ".join(x["names"])) for x in r["places"])


def cmd_shuffle(a):
    if not a.off and (a.seed is None or not 0 <= a.seed <= 2147483647):
        raise Fail("range", "Give the seed with --seed, a whole number from 0 to 2147483647")
    if a.look:
        return look_shuffle(a)
    folder = Path(a.gt5) / "mods" / SHUFFLE_MOD
    mj = folder / "mod.json"
    if mj.is_file():
        try:
            old = json.loads(mj.read_text(encoding="utf-8"))
        except (OSError, ValueError):
            old = None
        if not isinstance(old, dict) or old.get("made_by") != MADE_BY:
            raise Fail("mod", "GT5\\mods\\%s is a mod of someone else's: rename it first; nothing was changed" % SHUFFLE_MOD)
    if a.off:
        if mj.is_file():
            mj.unlink()
            try:
                folder.rmdir()
            except OSError:
                pass
        return {"mod": SHUFFLE_MOD, "removed": True}, "The shuffled career is gone: the events are in their own places again."
    r = {"mod": SHUFFLE_MOD, "seed": a.seed, "prize_cars": 0}
    text = ("Saved: GT5\\mods\\%s, seed %d. From the next start of the game the A-Spec and B-Spec events are in other "
            "places (the same number of races, levels a band of five apart). Turn it off on the launcher's Mods page."
            % (SHUFFLE_MOD, a.seed))
    if a.prize_cars:
        rnd = random.Random(a.seed)

        def change(d, raw, spans, own):
            rows = d.rows("SELECT present_id, carcode FROM t_event_present WHERE get_flag = 0 AND type_id = ? AND "
                          "category_id = ? AND eventtype_id IN (%s) AND carcode <> '' ORDER BY present_id"
                          % ",".join(str(k) for k in CAR_PRIZE_EVENTS), CAR_PRIZE)
            cars = [x["carcode"] for x in rows]
            rnd.seed(a.seed)                                # the same order on the game's copy and the -BKUP copy
            rnd.shuffle(cars)
            moved = 0
            for x, c in zip(rows, cars):
                if c != x["carcode"]:
                    d.con.execute("UPDATE t_event_present SET carcode = ? WHERE present_id = ?", (c, x["present_id"]))
                    moved += 1
            return {"prize_cars": moved, "of": len(rows)}

        r2, said = se.edit(a, change, lambda i: "Saved: %d of the %d prize cars still to be won now come with other "
                                               "events." % (i["prize_cars"], i["of"]),
                           keep="before the prize cars were shuffled")   # --off doesn't move them back
        r.update(r2)
        text += " " + said
    folder.mkdir(parents=True, exist_ok=True)
    doc = {"name": SHUFFLE_MOD, "made_by": MADE_BY, "default": True,
           "description": "A shuffled career, seed %d: the A-Spec and B-Spec events in other places of the same "
                          "band of levels. Made by the launcher's Career window." % a.seed,
           "events": {"aspec_race/*": {"shuffle": a.seed}, "bspec_race/*": {"shuffle": a.seed}}}
    tmp = mj.with_suffix(".part")
    tmp.write_text(json.dumps(doc, indent=2) + "\n", encoding="utf-8")
    os.replace(tmp, mj)
    return r, text


COMMANDS = {"used-cars": cmd_used_cars, "next-day": cmd_next_day, "new-game-plus": cmd_new_game_plus,
            "shuffle": cmd_shuffle}


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("what", choices=sorted(COMMANDS))
    ap.add_argument("--days", type=int)
    ap.add_argument("--look-for")
    ap.add_argument("--name")
    ap.add_argument("--licences", action="store_true")
    ap.add_argument("--levels", action="store_true")
    ap.add_argument("--credits", type=int)
    ap.add_argument("--seed", type=int)
    ap.add_argument("--prize-cars", action="store_true")
    ap.add_argument("--off", action="store_true")
    ap.add_argument("--look", action="store_true")
    ap.add_argument("--gt5", default=str(ROOT))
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
    except Fail as e:
        print(json.dumps({"ok": False, "why": e.why, "text": e.text}) if a.json else e.text)
        return 1
    except OSError as e:
        text = "The save couldn't be read (%s)" % (e.strerror or e)
        print(json.dumps({"ok": False, "why": "io", "text": text}) if a.json else text)
        return 1
    r["ok"] = True
    print(json.dumps(r) if a.json else text)
    return 0


if __name__ == "__main__":
    sys.exit(main())
