#!/usr/bin/env python3
r"""Your car collection and your progress, read from the save: nothing is changed, so the game may be running.

Run it with the install's own Python, from the GT5 folder:

    ..\venv\Scripts\python.exe scripts\save_tracker.py cars
    ..\venv\Scripts\python.exe scripts\save_tracker.py cars --missing --find "skyline gt-r"
    ..\venv\Scripts\python.exe scripts\save_tracker.py progress

Commands:
  cars      Every car of the game against the cars in your garage: how many of each you have, its maker,
            country, year, premium or standard, and the ways to get it: the new car dealer (and the level it
            needs), the used car lot (and the first of the next --days days, default 30, it is there), prizes
            (which A-Spec or B-Spec event, level, licence or special event gives it, and whether you had that
            prize), the game's lists of random gift cars, codes (vouchers) and downloadable cars.
            --missing: only the cars you don't have. --find WORDS: only the cars whose name, maker or label
            has every word.

  progress  Medals and progress, and the trophies as far as the save shows them: the medal of each licence test,
            special event race and A-Spec and B-Spec race (by series), levels, wins, races finished, credits;
            then each trophy of the game with what is left for it, or that the save can't tell (photos,
            speeds, distance driven and the like are not kept in the save).

Options:
  --gt5 DIR        The GT5 folder (default: the one this script is in).
  --title-id ID    Which save, when there is more than one release's (e.g. BCES00569).
  --lang CODE      The language of the game's own names that come in several (the gift lists): en, zh, es,
                   pt-br, fr, it, de, ru (default en).
  --json           One line of JSON instead of sentences (the launcher's windows).

Where it all comes from, at run time, from this install's own files (nothing of the game is in this script):
  the save (gamedata\...\<title id>-GAME\GT5.0): the garage (t_garage), the prizes and whether each was had
     (t_event_present), the game day and the used cars bought (its first block);
  db\system.db (read with course_tracks.py's key): t_car_data, every car with its maker, country, year and the
     game's flags (dealer, voucher, kart, downloadable); on Europe 1.00 it holds only the 236 premium cars.
     t_usedcar is the used car lot, t_presentcar and t_gameitem the lists of random gift cars and their names;
  GT5\mods\car_codes.txt, which the game writes when it reads its car database (GT5_CAR_LIST=1, the launcher's
     Car collection window ticks it; or any mod with a "cars" part on): each car's label and number.
Prizes, the used car lot and the gift lists name a car by its label ("s15_silvia_specs_aero_99"); the garage and
t_car_data by its number. Only car_codes.txt ties the two: without it those ways are listed apart, by label, and
are not matched to the list of cars by guessing (names were tried: they match only part of the cars, and some
wrongly).

Car Collector (the trophy for 1,000 cars) counts the cars in the garage, so "in your garage" is that count: two
of the same car count twice there, once in "different cars".

The used car lot is worked out as career_tool.py does (its notes say how). On 2.xx that is from the game's code
only, not yet checked against a 2.xx save that has seen the lot.
"""
import argparse
import json
import os
import re
import sqlite3
import struct
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(Path(__file__).resolve().parent))
import save_edit as se    # noqa: E402
import career_tool as ct  # noqa: E402

Fail = se.Fail
CODES = ("mods", "car_codes.txt")
LOT_DAYS = 30
# The game's own names come in these columns of t_gameitem (item_name_<col>); English is GB's, or US's for a
# North American save.
LANG_COLS = {"en": "GB", "zh": "TW", "es": "ES", "pt-br": "PT", "fr": "FR", "it": "IT", "de": "DE", "ru": "RU", "ja": "JP"}
CATEGORIES = ("Beginner", "Amateur", "Professional", "Expert", "Extreme", "Endurance")   # event_id // 10000 - 1
LICENCES = se.LICENCES                                                                   # B, A, IC, IB, IA, S
MEDALS = {0: "gold", 1: "silver", 2: "bronze"}
# Special events by the number the game gives them (t_special_event.event_type, t_event_present argument2), from
# the function names of its prize rows (SPECIAL_EVENT_KART_CLEAR is 1, ..._VETTEL_CLEAR 8).
SPECIALS = {1: "Karting", 2: "Grand Tour", 3: "AMG Academy", 4: "Top Gear Test Track", 5: "NASCAR School",
            6: "Rally School (Loeb)", 7: "Gran Turismo Rally", 8: "Vettel X1 Challenge"}
# Makers by the game's tuner label: written out where the label is not the name with a capital letter.
MAKERS = {"ac": "AC", "aem": "AEM", "alfaromeo": "Alfa Romeo", "artmorrison": "Art Morrison", "asl": "ASL",
          "astonmartin": "Aston Martin", "au_ford": "Ford (Australia)", "blitz": "BLITZ", "bmw": "BMW",
          "citroen": "Citroën", "dmc": "DMC", "dome": "DOME", "gtg": "GTG", "hep": "HEP", "hks": "HKS", "hpa": "HPA",
          "jayleno": "Jay Leno", "landrover": "Land Rover", "mercedes": "Mercedes-Benz", "mg_mini": "MG",
          "mines": "Mine's", "nismo": "NISMO", "opera": "Opera Performance", "polyphony": "Polyphony Digital",
          "proto": "Proto Motors", "renaultsport": "Renault Sport", "ruf": "RUF", "seat": "SEAT",
          "tesla_motors": "Tesla Motors", "toms": "TOM'S", "trd": "TRD", "tvr": "TVR"}


def nice(label):
    """A car's label in words, as career_tool.py writes it, without the "xx" of a car with no year."""
    w = [x for x in label.strip("_").split("_") if x]
    if len(w) > 1 and w[-1] == "xx":
        w = w[:-1]
    return ct.nice("_".join(w))


def maker_name(label):
    label = label or ""
    return MAKERS.get(label) or label.replace("_", " ").title()


# ---------------------------------------------------------------- reading
def system_db(gt5, tid):
    """db\\system.db of this install, open in SQLite (se.Db)."""
    try:
        import course_tracks
    except ImportError:
        raise Fail("cars", "The list of the game's cars couldn't be read (course_tracks.py is missing)")
    try:
        sdb = course_tracks.Save(os.path.join(str(gt5), "hdd0", "game"), title_id=tid).db()
    except course_tracks.Fail as e:
        raise Fail("cars", "The list of the game's cars couldn't be read: %s" % e)
    except (OSError, ValueError, struct.error) as e:
        raise Fail("cars", "The list of the game's cars couldn't be read (%s)" % e)
    return se.Db(sdb.sqlite)


def car_codes(gt5):
    """{label: number} from GT5\\mods\\car_codes.txt, {} when it is not there (or can't be read)."""
    p = Path(gt5).joinpath(*CODES)
    out = {}
    try:
        for line in p.read_text(encoding="utf-8", errors="replace").splitlines():
            if not line or line.startswith("#") or "\t" not in line:
                continue
            lab, num = line.split("\t", 1)
            if num.strip().isdigit():
                out[lab.strip()] = int(num)
    except OSError:
        return {}
    return out


def has_cols(d, table, cols):
    try:
        return set(cols) <= set(d.cols(table))
    except sqlite3.Error:
        return False


def prize_way(r):
    """A row of t_event_present as a way to get its car (or its gift list): {"how": "prize", "kind": ..., ...}."""
    et, a1, a2, a3 = r.get("eventtype_id"), r.get("argument1"), r.get("argument2"), r.get("argument3")
    w = {"how": "prize", "had": bool(r.get("get_flag"))}
    try:
        a1 = int(a1)
    except (TypeError, ValueError):
        a1 = -1
    try:
        a2 = int(a2)
    except (TypeError, ValueError):
        a2 = -1
    try:
        a3 = int(a3)
    except (TypeError, ValueError):
        a3 = -1
    if et in (1, 2):                              # A-Spec / B-Spec level reached (argument1 the level)
        w.update(kind="alevel" if et == 1 else "blevel", level=a1)
    elif et in (3, 4) and a1 >= 100:              # an event (argument1 = (category + 1) * 100 + event)
        w.update(kind="aspec" if et == 3 else "bspec", cat=a1 // 100 - 1, event=a1 % 100)
    elif et in (6, 7):                            # every event of a category done (argument1 the category)
        w.update(kind="aclear" if et == 6 else "bclear", cat=a1)
    elif et == 9:                                 # a licence: argument2 which, argument1 the medal in every test
        w.update(kind="licence", lic=a2, medal=a1)
    elif et == 10:                                # a special event: argument2 which, argument3 its part, argument1 medal
        w.update(kind="special", event=a2, part=a3, medal=a1)
    elif et == 14:
        w.update(kind="academy")
    elif et == 16:
        w.update(kind="update")
    else:
        w.update(kind="other")
    return w


def way_text(w):
    """A way to get a car, in words (the launcher writes its own, in the player's language)."""
    h = w.get("how")
    if h == "dealer":
        return "new car dealer" + (" (from level %d)" % w["level"] if w.get("level") else "")
    if h == "used":
        if w.get("next") is None:
            return "used car lot (not in the next %d days)" % LOT_DAYS
        when = "today" if w["next"] == 0 else "in %d day(s)" % w["next"]
        return "used car lot: %s, %s km, %s cr%s" % (when, format(w.get("km", 0), ","), format(w.get("price", 0), ","),
                                                   " (you bought that one)" if w.get("sold") else "")
    if h == "voucher":
        return "a code (voucher) of a special edition or offer"
    if h == "dlc":
        return "downloadable content"
    if h == "gift":
        s = "random gift car list \"%s\"" % w.get("list", "")
        if w.get("by"):
            s += " (given for: %s)" % "; ".join(way_text(b) for b in w["by"])
        return s
    if h != "prize":
        return h or "?"
    k = w.get("kind")
    had = " [had]" if w.get("had") else ""
    if k in ("alevel", "blevel"):
        return "%s level %d%s" % ("A-Spec" if k == "alevel" else "B-Spec", w.get("level", 0), had)
    if k in ("aspec", "bspec"):
        cat = CATEGORIES[w["cat"]] if 0 <= w.get("cat", -1) < len(CATEGORIES) else "?"
        return "prize of %s %s event %d%s" % ("A-Spec" if k == "aspec" else "B-Spec", cat, w.get("event", 0), had)
    if k in ("aclear", "bclear"):
        cat = CATEGORIES[w["cat"]] if 0 <= w.get("cat", -1) < len(CATEGORIES) else "?"
        return "every %s %s event done%s" % ("A-Spec" if k == "aclear" else "B-Spec", cat, had)
    if k == "licence":
        lic = LICENCES[w["lic"]] if 0 <= w.get("lic", -1) < len(LICENCES) else "?"
        return "licence %s, %s in every test%s" % (lic, MEDALS.get(w.get("medal"), "?"), had)
    if k == "special":
        part = " part %d" % w["part"] if w.get("part", 0) > 0 else ""
        return "special event %s%s, %s prize%s" % (SPECIALS.get(w.get("event"), "?"), part,
                                                   MEDALS.get(w.get("medal"), "?"), had)
    if k == "academy":
        return "GT Academy gift" + had
    if k == "update":
        return "gift of a game update" + had
    return "a prize" + had


def lot_days(gt5, tid, raw, spans, ver, rows, days):
    """{label: the first day (0 = today) of the next days it is in the used car lot, with its km, price, sold}."""
    today = se._num(raw, spans, ct.GAMEDAY)
    if today is None:
        return {}
    bought = {se._num(raw, spans, ct.BUY_LIST % i, 0) for i in range(ct.LOT)} - {0}
    name = ct.settings_value(gt5, "PS3_NP_ONLINE_ID")
    seed = ct.mac_seed(ct.clean_name(name) if name else None, None)
    first, seen = {}, {}
    for day in range(today, today + days):
        for i in range(ct.LOT):
            sx = seed + i * 2 + day * 12
            if sx not in seen:
                seen[sx] = ct.used_car(rows, ver, sx)
            row, km, price = seen[sx]
            if row is None or row["car_code"] in first:
                continue
            first[row["car_code"]] = {"next": day - today, "km": km, "price": price, "sold": sx in bought}
    return first


def collection(a):
    """The cars command's answer: {"cars": [...], counts}, and the text."""
    tid, game, _ = se.save_folders(a.gt5, a.title_id)
    raw, spans, d = se.open_copy(game)
    ver = {0xF9: "1.00", 0xFA: "2.xx"}.get(struct.unpack_from(">I", raw, 0)[0], "other")
    try:
        garage = d.rows("SELECT * FROM t_garage ORDER BY garage_id")
        prizes = (d.rows("SELECT * FROM t_event_present ORDER BY present_id")
                  if has_cols(d, "t_event_present", ("eventtype_id", "carcode", "gameitem_id", "argument1", "get_flag"))
                  else [])
    except sqlite3.Error as e:
        raise Fail("layout", "The save's database couldn't be read (%s)" % e)
    finally:
        d.close()
    col = LANG_COLS.get((a.lang or "en").lower(), "GB")
    if col == "GB" and tid.startswith("BCUS"):
        col = "US"
    s = system_db(a.gt5, tid)
    try:
        if not has_cols(s, "t_car_data", ("car_code", "is_standard", "tuner_label", "name_EN", "country", "year")):
            raise Fail("cars", "The game's list of cars in db\\system.db is laid out in a way this tool does not know")
        cdata = s.rows("SELECT * FROM t_car_data ORDER BY car_code")
        used = s.rows("SELECT usedcar_id, car_code, color, odometer_min, odometer_max, odds_start, odds_end, price "
                      "FROM t_usedcar ORDER BY usedcar_id")
        name_col = "item_name_" + col if ("item_name_" + col) in s.cols("t_gameitem") else "item_name_GB"
        tickets = {}
        for r in s.rows("SELECT g.gameitem_id AS id, g.item_code AS code, g.%s AS name, g.item_name_GB AS en, "
                        "p.carcode AS label FROM t_gameitem g JOIN t_presentcar p ON p.item_code = g.item_code"
                        % name_col):
            t = tickets.setdefault(r["id"], {"code": r["code"], "name": r["name"] or r["en"] or r["code"],
                                             "labels": set()})
            if r["label"]:
                t["labels"].add(r["label"])
    except sqlite3.Error as e:
        raise Fail("cars", "The list of the game's cars couldn't be read (%s)" % e)
    finally:
        s.close()
    if not cdata:
        raise Fail("cars", "The game's list of cars in db\\system.db is empty: start GT Mode once, then try again")

    codes = car_codes(a.gt5)
    cars, by_code = [], {}

    def entry(code, label=""):
        e = {"code": code, "label": label, "name": "", "maker": "", "country": "", "year": 0, "kind": "", "pp": None,
             "have": 0, "ways": [], "apart": code is None}
        cars.append(e)
        if code is not None:
            by_code[code] = e
        return e

    for r in cdata:
        e = entry(r["car_code"])
        e.update(name=r.get("name_EN") or r.get("name_JP") or "", maker=r.get("tuner_label") or "",
                 country=r.get("country") or "", year=r.get("year") or 0, pp=r.get("pp"),
                 kind="standard" if r.get("is_standard") else "premium")
        flags = {k: r.get(k) for k in ("car_dealer", "voucher", "kart", "dlc", "purchase_level")}
        if flags["voucher"]:
            e["ways"].append({"how": "voucher"})
        elif flags["dlc"]:
            e["ways"].append({"how": "dlc"})
        elif flags["car_dealer"] and not r.get("is_standard"):
            e["ways"].append({"how": "dealer", "level": flags["purchase_level"] or 0})
    premium_only = ver == "1.00" and not any(r.get("is_standard") for r in cdata)
    # The garage: how many of each; a car the game's list does not have (on 1.00 the standard cars) from the
    # garage's own columns.
    garage_n = 0
    for r in garage:
        garage_n += 1
        code = r.get("car_code")
        e = by_code.get(code) or entry(code)
        e["have"] += 1
        if not e["name"]:
            e.update(name=r.get("name_EN") or r.get("name_JP") or "", maker=r.get("tuner_label") or "",
                     country=r.get("country") or "", year=r.get("year") or 0, pp=r.get("pp"),
                     kind="standard" if premium_only else "")
    # The ways the game names by label: prizes, the used car lot, the gift lists.
    by_label = {}

    def label_entry(lab):
        if lab in by_label:
            return by_label[lab]
        code = codes.get(lab)
        if code is not None:
            e = by_code.get(code)
            if e is None:
                e = entry(code)
                e.update(name=nice(lab), kind="standard" if premium_only else "")
            e["label"] = lab
        else:
            e = entry(None, lab)
            e["name"] = nice(lab)
        by_label[lab] = e
        return e

    givers = {}   # a gift list's item id -> the prizes that give it (category clears and special events)
    for r in prizes:
        lab = (r.get("carcode") or "").strip()
        if lab:
            label_entry(lab)["ways"].append(prize_way(r))
        elif r.get("gameitem_id") in tickets:
            givers.setdefault(r["gameitem_id"], []).append(prize_way(r))
    lot = {}
    try:
        lot = lot_days(a.gt5, tid, raw, spans, ver, used, max(0, min(a.days if a.days is not None else LOT_DAYS, 365)))
    except (ValueError, IndexError, KeyError, TypeError):
        lot = {}
    for lab in sorted({r["car_code"] for r in used if r.get("car_code")}):
        w = {"how": "used", "base_price": min(r["price"] for r in used if r["car_code"] == lab), "next": None}
        w.update(lot.get(lab, {}))
        label_entry(lab)["ways"].append(w)
    every = set()
    for t in tickets.values():
        every |= t["labels"]
    for gid, t in sorted(tickets.items()):
        if len(t["labels"]) * 2 > len(every):   # a list of (nearly) every car, such as "Ticket 1000": says nothing
            continue
        for lab in sorted(t["labels"]):
            w = {"how": "gift", "list": t["name"], "item": t["code"]}
            if gid in givers:
                w["by"] = givers[gid]
            label_entry(lab)["ways"].append(w)

    known = [e for e in cars if not e["apart"]]
    have_known = sum(1 for e in known if e["have"])
    missing_codes = sorted(r["car_code"] for r in cdata if r["car_code"] not in set(codes.values())) if codes else []
    words = [w for w in re.split(r"\s+", (a.find or "").lower()) if w]

    def keep(e):
        if a.missing and e["have"]:
            return False
        text = " ".join((e["name"], maker_name(e["maker"]), e["maker"], e["label"])).lower()
        return all(w in text for w in words)

    for e in cars:
        e["maker_name"] = maker_name(e["maker"])
    shown = [e for e in cars if keep(e)]
    shown.sort(key=lambda e: (e["apart"], maker_name(e["maker"]).lower(), e["name"].lower(), e["label"]))
    r = {"title_id": tid, "release": ver, "garage": garage_n, "models": sum(1 for e in cars if e["have"]),
         "known": len(known), "have_known": have_known, "apart": sum(1 for e in cars if e["apart"]),
         "list": bool(codes), "list_missing": len(missing_codes), "list_on": ct.settings_value(a.gt5, "GT5_CAR_LIST") == "1",
         "premium_only": premium_only and not codes, "lot_days": a.days if a.days is not None else LOT_DAYS,
         "lot_checked": ver == "1.00", "cars": shown}
    lines = ["%s (%s): %d car(s) in the garage (%d different); the game knows %d car(s) here, you have %d of them."
             % (tid, ver, garage_n, r["models"], r["known"], have_known)]
    if not codes:
        lines.append("GT5\\mods\\car_codes.txt is not there yet: prizes, the used car lot and the gift lists are "
                     "listed apart, by label (%d). Start the game once with GT5_CAR_LIST=1 to match them." % r["apart"])
    if r["premium_only"]:
        lines.append("Europe 1.00's own list of cars has only its premium cars; the standard ones you have are counted.")
    for e in shown:
        have = "%dx" % e["have"] if e["have"] else ("?" if e["apart"] else "-")
        lines.append("  %-4s %-48s %-18s %s" % (have, e["name"][:48], maker_name(e["maker"])[:18],
                                                "; ".join(way_text(w) for w in e["ways"]) or "-"))
    return r, "\n".join(lines)


def cmd_cars(a):
    return collection(a)


# ---------------------------------------------------------------- progress and trophies
P = "user_profile/"
# The trophies of the game (NPWR00651, the same list on 1.00 and 2.xx) by number, with what the save can say about
# each. The launcher shows each trophy's own name from the game's trophy file; these words are for the text output.
# Judged from the save:
# "Series complete" and "gold everywhere" are judged on the A-Spec races (B-Spec is shown beside them): when it is
# not known whether B-Spec counts, the tracker never says "done" too early.
SERIES = {6: 5, 7: 4, 8: 3, 9: 2, 10: 1, 11: 0}                 # "series complete": category
LICENCE_TROPHIES = {12: 5, 13: 4, 14: 3, 15: 2, 16: 1, 17: 0}    # "licence complete": licence (S ... B)
SPECIAL_TROPHIES = {18: 8, 19: 6, 20: 2, 21: 7, 22: 3, 23: 4, 24: 5, 25: 1}   # special event complete: its type
# Every other trophy is about something the save does not keep (photos, top speeds, distance driven, money spent,
# B-Spec drivers' class, paint colours collected, ...): "unknown", said so.
TROPHY_WORDS = {0: "every trophy", 1: "gold everywhere", 2: "A-Spec level 40", 3: "B-Spec level 40",
                4: "the ending", 5: "the long ending", 26: "a first A-Spec win", 27: "a first B-Spec win",
                36: "1,000 cars in the garage", 38: "a car from 1959 or earlier",
                39: "a car of each decade from the '60s to the '00s"}
DECADES = (1960, 1970, 1980, 1990, 2000)
BRONZE = 2   # results 0 gold / 1st, 1 silver / 2nd, 2 bronze / 3rd; the game's category prizes want 2 or better


def medals(results):
    """{gold, silver, bronze, other, none} of a list of results (-1 none; 0, 1, 2 the medals; more: a place after
    the podium, in races)."""
    c = {"gold": 0, "silver": 0, "bronze": 0, "other": 0, "none": 0}
    for r in results:
        r = -1 if r is None else r
        c["none" if r < 0 else "gold" if r == 0 else "silver" if r == 1 else "bronze" if r == 2 else "other"] += 1
    c["total"] = len(results)
    return c


def progress(a):
    tid, game, _ = se.save_folders(a.gt5, a.title_id)
    raw, spans, d = se.open_copy(game)
    ver = {0xF9: "1.00", 0xFA: "2.xx"}.get(struct.unpack_from(">I", raw, 0)[0], "other")
    try:
        try:
            lic_rows = se.licence_rows(d)
        except Fail:
            lic_rows = {}
        races = {}
        for side in ("aspec", "bspec"):
            t = "t_%s_race" % side
            races[side] = (d.rows("SELECT event_id, result FROM %s ORDER BY event_id" % t)
                           if has_cols(d, t, ("event_id", "result")) else [])
        special = (d.rows("SELECT event_type, category, category_index, result FROM t_special_event "
                          "ORDER BY event_type, category, category_index")
                   if has_cols(d, "t_special_event", ("event_type", "category", "category_index", "result")) else [])
        endings = {}
        if has_cols(d, "t_event_present", ("eventtype_id", "argument0", "get_flag")):
            for r in d.rows("SELECT argument0, get_flag FROM t_event_present WHERE eventtype_id = 5"):
                endings[r["argument0"]] = bool(r["get_flag"])
        garage = d.rows("SELECT car_code, year FROM t_garage") if has_cols(d, "t_garage", ("car_code", "year")) else []
    except sqlite3.Error as e:
        raise Fail("layout", "The save's database couldn't be read (%s)" % e)
    finally:
        d.close()

    def num(path):
        return se._num(raw, spans, P + path)

    lv = {"aspec": num("aspec_lv"), "bspec": num("bspec_lv")}
    wins = {"aspec": num("total_aspec_win"), "bspec": num("total_bspec_win")}
    done = {"aspec": num("total_aspec_race_complete"), "bspec": num("total_bspec_race_complete")}
    credits = num("cash")
    licences = []
    for c, name in enumerate(LICENCES):
        res = [lic_rows[(c, t)]["result"] for t in range(se.TESTS)] if lic_rows else []
        licences.append(dict(medals(res), lic=c, name=name))
    specials = []
    for ev in sorted(SPECIALS):
        res = [r["result"] for r in special if r["event_type"] == ev]
        specials.append(dict(medals(res), event=ev, name=SPECIALS[ev]))
    series = []
    for side in ("aspec", "bspec"):
        for cat in range(len(CATEGORIES)):
            res = [r["result"] for r in races[side] if r["event_id"] // 10000 - 1 == cat]
            events = len({r["event_id"] // 100 for r in races[side] if r["event_id"] // 10000 - 1 == cat})
            series.append(dict(medals(res), side=side, cat=cat, name=CATEGORIES[cat], events=events))

    def podium_left(side, cat):
        s = [x for x in series if x["side"] == side and x["cat"] == cat][0]
        return s["total"] - s["gold"] - s["silver"] - s["bronze"] if s["total"] else None

    years = sorted(r["year"] for r in garage if (r.get("year") or 0) > 0)
    trophies = []
    for tid_ in range(59):
        t = {"id": tid_, "state": "unknown", "kind": "unknown"}
        if tid_ == 1:
            no_win = sum(1 for r in races["aspec"] if r["result"] != 0)
            no_win_b = sum(1 for r in races["bspec"] if r["result"] != 0)
            no_gold_lic = sum(l["total"] - l["gold"] for l in licences)
            no_gold_sp = sum(s["total"] - s["gold"] for s in specials)
            if races["aspec"] and lic_rows and special:
                t.update(kind="gold", races=no_win, bspec=no_win_b, tests=no_gold_lic, special=no_gold_sp,
                         state="done" if no_win + no_gold_lic + no_gold_sp == 0 else "left")
        elif tid_ in (2, 3):
            v = lv["aspec" if tid_ == 2 else "bspec"]
            if v is not None:
                t.update(kind="level", side="aspec" if tid_ == 2 else "bspec", level=v, need=40,
                         state="done" if v >= 40 else "left")
        elif tid_ in (4, 5):
            had = endings.get("ending_01" if tid_ == 4 else "ending_02")
            if had:
                t.update(kind="ending", state="done")
        elif tid_ in SERIES:
            cat = SERIES[tid_]
            al, bl = podium_left("aspec", cat), podium_left("bspec", cat)
            if al is not None or bl is not None:
                t.update(kind="series", cat=cat, aspec=al, bspec=bl, state="done" if al == 0 else "left")
        elif tid_ in LICENCE_TROPHIES:
            l = licences[LICENCE_TROPHIES[tid_]]
            if l["total"]:
                left = l["total"] - l["gold"] - l["silver"] - l["bronze"]
                t.update(kind="licence", lic=l["lic"], left=left, tests=l["total"], state="done" if left == 0 else "left")
        elif tid_ in SPECIAL_TROPHIES:
            s = [x for x in specials if x["event"] == SPECIAL_TROPHIES[tid_]][0]
            if s["total"]:
                left = s["total"] - s["gold"] - s["silver"] - s["bronze"]
                t.update(kind="special", event=s["event"], left=left, races=s["total"], state="done" if left == 0 else "left")
        elif tid_ in (26, 27):
            side = "aspec" if tid_ == 26 else "bspec"
            w = wins[side]
            won = any(r["result"] == 0 for r in races[side])
            if w is not None:
                t.update(kind="win", side=side, wins=w, state="done" if (w > 0 or won) else "left")
        elif tid_ == 36:
            t.update(kind="garage", cars=len(garage), need=1000, state="done" if len(garage) >= 1000 else "left")
        elif tid_ == 38:
            t.update(kind="oldtimer", oldest=years[0] if years else 0,
                     state="done" if years and years[0] <= 1959 else "left")
        elif tid_ == 39:
            missing = [dec for dec in DECADES if not any(dec <= y < dec + 10 for y in years)]
            t.update(kind="decades", missing=missing, state="done" if not missing else "left")
        trophies.append(t)
    r = {"title_id": tid, "release": ver, "levels": lv, "wins": wins, "races_done": done, "credits": credits,
         "garage": len(garage), "licences": licences, "specials": specials, "series": series, "trophies": trophies,
         "judged": sum(1 for t in trophies if t["state"] != "unknown")}
    lines = ["%s (%s): A-Spec level %s, B-Spec level %s; wins A-Spec %s, B-Spec %s; credits %s"
             % (tid, ver, lv["aspec"], lv["bspec"], wins["aspec"], wins["bspec"],
                format(credits, ",") if credits is not None else "?")]
    lines.append("Licences (gold / silver / bronze / not done):")
    for l in licences:
        lines.append("  %-3s %2d / %2d / %2d / %2d" % (l["name"], l["gold"], l["silver"], l["bronze"], l["none"]))
    lines.append("Special events (gold / silver / bronze / not done):")
    for s in specials:
        lines.append("  %-22s %2d / %2d / %2d / %2d" % (s["name"], s["gold"], s["silver"], s["bronze"], s["none"]))
    lines.append("Race events (1st / 2nd / 3rd / further back / not done):")
    for s in series:
        lines.append("  %s %-13s %3d / %3d / %3d / %3d / %3d  (%d events)" % (
            "A-Spec" if s["side"] == "aspec" else "B-Spec", s["name"], s["gold"], s["silver"], s["bronze"],
            s["other"], s["none"], s["events"]))
    lines.append("Trophies, as far as the save shows (%d of 59 can be judged from it):" % r["judged"])
    for t in trophies:
        lines.append("  %2d %-8s %s" % (t["id"], t["state"], trophy_text(t)))
    return r, "\n".join(lines)


def trophy_text(t):
    k = t.get("kind")
    if k == "gold":
        return ("A-Spec races without a win: %d (B-Spec: %d); licence tests without gold: %d; special event races "
                "without gold: %d" % (t["races"], t["bspec"], t["tests"], t["special"]))
    if k == "level":
        return "%s level %d of 40" % ("A-Spec" if t["side"] == "aspec" else "B-Spec", t["level"])
    if k == "ending":
        return "the save marks it as seen"
    if k == "series":
        return "%s: races without bronze or better, A-Spec %s, B-Spec %s" % (
            CATEGORIES[t["cat"]], "-" if t["aspec"] is None else t["aspec"], "-" if t["bspec"] is None else t["bspec"])
    if k == "licence":
        return "licence %s: %d of %d tests without a medal" % (LICENCES[t["lic"]], t["left"], t["tests"])
    if k == "special":
        return "%s: %d of %d races without a medal" % (SPECIALS[t["event"]], t["left"], t["races"])
    if k == "win":
        return "%s wins: %d" % ("A-Spec" if t["side"] == "aspec" else "B-Spec", t["wins"])
    if k == "garage":
        return "%d of 1,000 cars in the garage" % t["cars"]
    if k == "oldtimer":
        return "oldest car you have: %s" % (t["oldest"] or "none with a year")
    if k == "decades":
        return "missing: %s" % (", ".join("%ds" % d for d in t["missing"]) or "none")
    w = TROPHY_WORDS.get(t["id"])
    return "can't be told from the save" + (" (%s)" % w if w else "")


def cmd_progress(a):
    return progress(a)


COMMANDS = {"cars": cmd_cars, "progress": cmd_progress}


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("what", choices=sorted(COMMANDS))
    ap.add_argument("--missing", action="store_true")
    ap.add_argument("--find")
    ap.add_argument("--days", type=int)
    ap.add_argument("--lang")
    ap.add_argument("--gt5", default=str(ROOT))
    ap.add_argument("--title-id")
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
    except Exception as e:   # a save or game file laid out unexpectedly (a NULL where a number was): one line, no traceback
        text = "The save couldn't be read as expected (%s: %s)" % (type(e).__name__, e)
        print(json.dumps({"ok": False, "why": "error", "text": text}) if a.json else text)
        return 1
    r["ok"] = True
    print(json.dumps(r) if a.json else text)
    return 0


if __name__ == "__main__":
    sys.exit(main())
