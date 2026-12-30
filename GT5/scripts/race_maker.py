#!/usr/bin/env python3
r"""race_maker.py: races of your own for GT5's A-Spec career, made from a small race description.

Run it with the install's own Python, from the GT5 folder, with the game closed:

    ..\venv\Scripts\python.exe scripts\race_maker.py tracks
    ..\venv\Scripts\python.exe scripts\race_maker.py places
    ..\venv\Scripts\python.exe scripts\race_maker.py check  my-race.gt5race
    ..\venv\Scripts\python.exe scripts\race_maker.py install my-race.gt5race --place 106
    ..\venv\Scripts\python.exe scripts\race_maker.py code   my-race.gt5race
    ..\venv\Scripts\python.exe scripts\race_maker.py open   GT5R-... --out friend.gt5race

Commands:
  tracks      The tracks a race can be held on: from the save's db\system.db (the game's own course table), else
              the Europe 1.00 list built in here. Which can be driven in reverse, in the rain, at night.
  cars        The cars the opponents can be (labels): GT5\mods\car_specs.txt (with power, weight and drive) or
              GT5\mods\car_labels.txt, both written by the game itself.
  places      The A-Spec places a race can take: place, file, level, number of races, championship or not. From
              GT5\mods_dump (the game's own list, when GT5_MODS_DUMP=1 wrote it) or the Europe 1.00 list built in.
  check FILE|CODE   Read a race and say what is wrong with it, or what it would do.
  code FILE   The race as a share code (one line of letters and digits, starting GT5R-).
  open CODE   A share code back to a race (--out FILE writes it; without, it is printed).
  xml FILE|CODE [--place N] [--mygame] [--out FILE]   The game's event file this race becomes (to look at).
  install FILE|CODE --place N   The race as a mod, GT5\mods\race-<name>, with its event file in its files folder:
              it takes the place of the game's own event at place N (the same number of races). It is on from the
              next start; untick it on the Mods page (or remove it) and the game's own event is back.
  mygame FILE|CODE   2.11 with the GT5 Master Mod only: each race of it as a new event in the Arcade's My Game
              list (USRDIR\mygame\000.xml onwards), nothing of the game's replaced.
  list        The races put in with this tool (mods and My Game files).
  remove NAME The race mod NAME, or the My Game files this tool wrote for the race NAME.

Options: --gt5 DIR (the GT5 folder, default the one this script is in), --title-id ID (which save, when there are
several), --json (one line of JSON instead of sentences: the launcher's windows read that), --replace (install over
a race mod of the same name), --force (change files although gt5.exe is running).

The race description (a .gt5race file, JSON) is the only thing that is shared: the event file is made on each PC
from it, so no file of the game goes anywhere. Its fields:

  {"format": "gt5-race", "version": 1, "name": "Muscle Sunday", "author": "", "note": "",
   "races": [{"track": "grandvalley_east", "reverse": false, "laps": 5, "minutes": 0, "time": "12:00",
              "clock": 0, "weather": "dry", "start": "grid", "prize": [270000, 148500, 108000], "experience": 0}],
   "field": {"cars": ["mustang_mach1_71", "camaro_z28_69"], "count": 12, "skill": 100, "grid": "back"},
   "rules": {"max_power": 0, "max_pp": 0, "tyres": "", "drive": "", "turbo": false, "year_from": 0,
             "year_to": 0, "countries": [], "cars": []},
   "options": {"penalty": 0, "pit": false, "damage": false, "tyre_wear": false, "fuel": false,
               "catch_up": true}}

  races     1 to 6 races (the place's own number of races). laps 1-200, or minutes 1-1440 for a race by time.
            time is the time of day (it shows on the tracks that have a night), clock 1 lets it run. weather is
            dry, changing (as the game's own wet races: rain comes and goes) or rain; the last two only on the
            tracks that have rain (their wet or day-and-night versions). start is grid or rolling. prize: credits
            for 1st, 2nd, ...; the places not given follow a curve made here from the first (x0.55, x0.40, x0.36 ...
            down to x0.12). experience: the points for 1st (0: worked out from the prize, 1 for 15 credits).
  field     the opponents: cars (labels; the game draws from them in turn), count (cars in the race with yours,
            2 to the track's grid, 12 on most), skill (the game's ai_skill, 1-100), grid: back, middle or front
            (where you start).
  rules     what your car must be: max_power (PS), max_pp (2.xx only: the 1.00 game has no PP, there the power
            limit is the one that counts), tyres (the softest allowed: comfort_hard ... racing_super_soft), drive
            (FR, FF, 4WD or MR), turbo, year_from / year_to (built from / up to), countries (JP DE GB FR IT ES BE
            SE NL US), cars (only these). 0, "", false or [] = no rule.
  options   penalty (the game's penalty level: 0 as every career race, 6, 7 or 8 as some special events; what each
            step does has not been worked out), pit, damage, tyre_wear, fuel (as the endurance races), catch_up
            (the game's own catch-up for the cars behind and in front, as the beginner races have it).

How it reaches the game (MODDING.md section 3, Files): the game reads an A-Spec event from
textdata\gt5\aspec_race\r<file>.xml, and a mod's files folder replaces that file while the mod is on. The game keeps
each place's results and its prize car in the save, by place: those stay with the place (its old results show, and
winning it all gives the place's own prize car, as before). The event file made here is never bigger than the game's
own file for that place. On 2.11 with the GT5 Master Mod, the Arcade's My Game list reads /APP_DATA_RAW/mygame/NNN.xml
(USRDIR\mygame on this port), one race each, which adds events without replacing any (found in the Master Mod's own
script; not tried in the game). Event files and their tags: the game's own files (Europe 1.00, 220 of them) and
https://nenkai.github.io/gt-modding-hub/ps3/events/ .
"""
import argparse
import binascii
import hashlib
import json
import os
import re
import sqlite3
import sys
import zlib
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
sys.path.insert(0, str(HERE))

FORMAT, VERSION = "gt5-race", 1
CODE_PREFIX = "GT5R-"
MAX_RACES, MAX_CARS, MAX_ALLOWED = 6, 40, 40
PRIZE_MAX, EXP_MAX = 5000000, 1000000
NAME_MAX, NOTE_MAX = 40, 300
LABEL = re.compile(r"[A-Za-z0-9_]{1,48}")
MOD_PREFIX = "race-"
MYGAME_RECORD = "gt5recomp_races.json"

# The tyres, by the number the game's event files use (limit_tire / need_tire 0-14; read from the event files'
# values: rally events ask for 13 and 14, the endurance races allow up to 10, the beginner races 2-5).
TYRES = ["comfort_hard", "comfort_medium", "comfort_soft", "sports_hard", "sports_medium", "sports_soft",
         "sports_super_soft", "racing_hard", "racing_medium", "racing_soft", "racing_super_soft"]
TYRE_NAMES = ["Comfort Hard", "Comfort Medium", "Comfort Soft", "Sports Hard", "Sports Medium", "Sports Soft",
              "Sports Super Soft", "Racing Hard", "Racing Medium", "Racing Soft", "Racing Super Soft"]
DRIVES = {"FR": 2, "FF": 4, "4WD": 8, "MR": 16}         # need_drivetrain, as the game's FR / FF / 4WD / MR events
TURBO = 4                                              # need_aspiration of the game's turbo event
COUNTRIES = ("JP", "DE", "GB", "FR", "IT", "ES", "BE", "SE", "NL", "US")
STARTS = {"grid": "GRID", "rolling": "ROLLING_DL"}
WEATHERS = ("dry", "changing", "rain")
PENALTIES = (0, 6, 7, 8)
GRIDS = ("back", "middle", "front")
CATCH_UP = (20, 10, 10, 20, 20, 30)                    # boost_params of the beginner races (r101)
PRIZE_CURVE = (1.0, 0.55, 0.40, 0.36, 0.34, 0.32, 0.30, 0.28, 0.26, 0.24, 0.22, 0.20, 0.18, 0.16, 0.14, 0.12)
EXP_CURVE = 0.0105                                     # experience: 1st, then about 1 % less a place (as r101)

DEFAULTS = {
    "race": {"track": "", "reverse": False, "laps": 0, "minutes": 0, "time": "12:00", "clock": 0,
             "weather": "dry", "start": "grid", "prize": [], "experience": 0},
    "field": {"cars": [], "count": 12, "skill": 100, "grid": "back"},
    "rules": {"max_power": 0, "max_pp": 0, "tyres": "", "drive": "", "turbo": False, "year_from": 0,
              "year_to": 0, "countries": [], "cars": []},
    "options": {"penalty": 0, "pit": False, "damage": False, "tyre_wear": False, "fuel": False, "catch_up": True},
}

# The Europe 1.00 A-Spec places (its gamelist.xml and event files): place, file, level, races, championship, the
# file's size in bytes, and the track of each race. Numbers and track labels only.
PLACES_100 = [
    (101, 101, 0, 3, 0, 34082, "mini grandvalley_east tsukuba"),
    (102, 102, 0, 3, 0, 33109, "suzuka_east route5_club deepforest"),
    (103, 107, 1, 3, 1, 29321, "london madrid_short cape_ring_inner_periphery"),
    (104, 108, 1, 2, 0, 21168, "r_mini suzuka_east"),
    (105, 212, 2, 3, 0, 28047, "suzuka_east tsukuba grandvalley_east"),
    (106, 106, 2, 1, 0, 7985, "new_fisco"),
    (107, 302, 3, 2, 0, 16033, "r_madrid_short montecarlo"),
    (108, 109, 3, 3, 0, 25293, "sarthe2009_old eiger_short autumn"),
    (109, 103, 4, 3, 0, 31790, "grandvalley_east tsukuba trialmt"),
    (201, 201, 5, 3, 1, 33643, "tsukuba akasaka cape_ring_periphery"),
    (202, 301, 5, 2, 0, 18832, "eiger_short rome"),
    (203, 205, 6, 1, 0, 11375, "tsukuba"),
    (204, 112, 6, 2, 0, 14740, "laguna daytona"),
    (205, 303, 7, 2, 0, 20631, "tsukuba cape_ring_north"),
    (206, 305, 7, 2, 0, 18011, "sarthe2009 madrid"),
    (207, 306, 8, 2, 0, 16689, "rome london"),
    (208, 208, 8, 1, 0, 8112, "monza"),
    (209, 203, 9, 3, 0, 21112, "rome suzuka laguna"),
    (301, 304, 10, 1, 0, 7443, "madrid"),
    (302, 308, 11, 2, 0, 19177, "daytona_road laguna"),
    (303, 111, 11, 3, 0, 32777, "r_highspeedring daytona nurburgring_GP"),
    (304, 309, 12, 1, 0, 7101, "nurburgring"),
    (305, 307, 12, 2, 0, 18209, "autumn r_deepforest"),
    (306, 405, 13, 1, 0, 7549, "rome"),
    (307, 403, 13, 2, 0, 15815, "london topgear"),
    (308, 406, 14, 1, 0, 7907, "monza"),
    (309, 312, 14, 5, 1, 56931, "sarthe2009 nurburgring madrid cape_ring grandvalley"),
    (401, 209, 15, 5, 1, 46181, "suzuka daytona_road grandvalley route5 akasaka"),
    (402, 310, 15, 2, 0, 17188, "nurburgring_GP akasaka"),
    (403, 204, 16, 3, 0, 25891, "deepforest r_highspeedring sarthe2009"),
    (404, 402, 16, 2, 0, 16045, "deepforest montecarlo"),
    (405, 211, 17, 2, 0, 21091, "highspeedring monza"),
    (406, 409, 17, 1, 0, 7821, "rome"),
    (407, 507, 18, 5, 1, 56379, "tsukuba new_fisco grandvalley monza suzuka"),
    (408, 407, 19, 5, 1, 49375, "trialmt grandvalley nurburgring cape_ring akasaka"),
    (409, 412, 19, 3, 1, 25698, "r_madrid_short trialmt grandvalley"),
    (501, 502, 20, 2, 0, 16667, "cape_ring nurburgring"),
    (502, 504, 21, 2, 0, 17087, "daytona_road indianapolis"),
    (503, 505, 21, 5, 1, 44154, "indianapolis grandvalley highspeedring laguna daytona"),
    (504, 506, 22, 3, 0, 34260, "rome deepforest monza"),
    (505, 411, 22, 3, 0, 26142, "cape_ring nurburgring_dtm nurburgring"),
    (506, 404, 22, 3, 0, 26217, "suzuka_wet new_fisco akasaka"),
    (507, 509, 23, 2, 0, 16389, "indianapolis laguna"),
    (508, 511, 23, 6, 1, 46525, "new_fisco indianapolis_f1 montecarlo nurburgring_GP monza_wet suzuka_wet"),
    (509, 512, 24, 5, 1, 43000, "indianapolis monza_wet akasaka sarthe2009_daynight nurburgring_24h_daynight"),
    (601, 601, 25, 1, 0, 11507, "grandvalley"),
    (602, 603, 26, 1, 0, 11926, "tsukuba"),
    (603, 606, 27, 1, 0, 9707, "laguna"),
    (604, 608, 28, 1, 0, 7831, "indianapolis"),
    (605, 610, 30, 1, 0, 8743, "suzuka_wet"),
    (606, 612, 32, 1, 0, 9565, "nurburgring_vln"),
    (607, 613, 33, 1, 0, 9215, "tsukuba"),
    (608, 618, 35, 1, 0, 8583, "sarthe2009_daynight"),
    (609, 619, 40, 1, 0, 10117, "nurburgring_24h_daynight"),
]

# The Europe 1.00 course table, for when no save can be read: label, reverse, rain, night, cars on the grid.
# (Dirt, snow and Course Maker tracks are left out: their races are rallies, which this tool does not make.)
TRACKS_100 = [
    ("new_fisco", 0, 0, 0, 12), ("new_fisco_gt", 0, 0, 0, 12), ("suzuka", 0, 0, 0, 12), ("suzuka_east", 0, 0, 0, 12),
    ("suzuka_wet", 0, 1, 0, 12), ("daytona", 0, 0, 0, 12), ("daytona_road", 0, 0, 0, 12),
    ("highspeedring", 1, 0, 0, 12), ("highspeedring_wet", 0, 1, 0, 12), ("london", 1, 0, 0, 12),
    ("eiger_short", 1, 0, 0, 12), ("eiger_short_wet", 0, 1, 0, 12), ("tsukuba", 0, 0, 0, 12),
    ("sarthe2009", 0, 0, 0, 12), ("sarthe2009_old", 0, 0, 0, 12), ("sarthe2009_daynight", 0, 1, 1, 12),
    ("sarthe", 0, 0, 0, 12), ("sarthe_old", 0, 0, 0, 12), ("nurburgring", 0, 0, 0, 12),
    ("nurburgring_daynight", 0, 0, 1, 12), ("nurburgring_GP", 0, 0, 0, 12), ("nurburgring_24h", 0, 0, 0, 12),
    ("nurburgring_24h_daynight", 0, 1, 1, 12), ("nurburgring_dtm", 0, 0, 0, 12), ("nurburgring_vln", 0, 0, 0, 12),
    ("indianapolis", 0, 0, 0, 12), ("indianapolis_f1", 0, 0, 0, 12), ("monza", 0, 0, 0, 12),
    ("monza_no_chicane", 0, 0, 0, 12), ("monza_wet", 0, 1, 0, 12), ("topgear", 0, 0, 0, 12),
    ("cape_ring", 0, 0, 0, 12), ("cape_ring_inner_periphery", 0, 0, 0, 12), ("cape_ring_periphery", 0, 0, 0, 12),
    ("cape_ring_north", 0, 0, 0, 12), ("cape_ring_south", 0, 0, 0, 12), ("rome", 1, 0, 0, 12),
    ("madrid", 1, 0, 0, 12), ("madrid_short", 1, 0, 0, 12), ("akasaka", 1, 0, 0, 12), ("route5", 1, 0, 0, 12),
    ("route5_club", 1, 0, 0, 12), ("route7", 0, 0, 0, 12), ("laguna", 0, 0, 0, 12), ("montecarlo", 0, 0, 0, 12),
    ("autumn", 1, 0, 0, 12), ("mini", 1, 0, 0, 12), ("deepforest", 1, 0, 0, 12), ("grandvalley", 1, 0, 0, 12),
    ("grandvalley_east", 1, 0, 0, 12), ("trialmt", 1, 0, 0, 12),
]


class Fail(Exception):
    def __init__(self, text, why="race"):
        super().__init__(text)
        self.text, self.why = text, why


# ------------------------------------------------------------------ the race description
def _int(v, name, lo, hi):
    try:
        whole = not isinstance(v, bool) and isinstance(v, (int, float)) and v == int(v)
    except (OverflowError, ValueError):     # Infinity, NaN (JSON allows them)
        whole = False
    if not whole:
        raise Fail("%s has to be a whole number" % name)
    v = int(v)
    if not lo <= v <= hi:
        raise Fail("%s has to be between %s and %s" % (name, format(lo, ","), format(hi, ",")))
    return v


def _bool(v, name):
    if v in (0, 1, True, False):
        return bool(v)
    raise Fail("%s has to be true or false" % name)


def _text(v, name, most):
    if v is None:
        return ""
    if not isinstance(v, str):
        raise Fail("%s has to be text" % name)
    v = " ".join(v.split())
    if len(v) > most:
        raise Fail("%s is longer than %d letters" % (name, most))
    if any(ord(c) < 32 for c in v):
        raise Fail("%s has a character that can't be used" % name)
    return v


def _labels(v, name, most):
    if v is None:
        return []
    if not isinstance(v, list) or len(v) > most:
        raise Fail("%s has to be a list of at most %d car labels" % (name, most))
    out = []
    for x in v:
        if not isinstance(x, str) or not LABEL.fullmatch(x):
            raise Fail("%s: %r is not a car label (letters, digits and _ only)" % (name, x))
        if x.startswith("gt5_"):
            raise Fail("%s: %s is one of the game's tuned opponents, not a car label: use the car's own label" % (name, x))
        if x not in out:
            out.append(x)
    return out


def _part(obj, key):
    v = obj.get(key)
    if v is None:
        return {}
    if not isinstance(v, dict):
        raise Fail("\"%s\" has to be an object { ... }" % key)
    unknown = sorted(set(v) - set(DEFAULTS[key]))
    if unknown:
        raise Fail("\"%s\" has fields this tool does not know: %s" % (key, ", ".join(unknown)))
    return v


def normalize(obj):
    """A race description (dict) checked and with every field filled in. Fail says what is wrong."""
    if not isinstance(obj, dict):
        raise Fail("A race is a JSON object { ... }")
    if obj.get("format") != FORMAT:
        raise Fail("This is not a GT5 race (its \"format\" is not \"%s\")" % FORMAT)
    ver = obj.get("version", VERSION)
    if ver != VERSION:
        raise Fail("This race was made by a newer version of the race maker (version %r): update first" % ver)
    out = {"format": FORMAT, "version": VERSION, "name": _text(obj.get("name"), "name", NAME_MAX),
           "author": _text(obj.get("author"), "author", NAME_MAX), "note": _text(obj.get("note"), "note", NOTE_MAX)}
    if not out["name"]:
        raise Fail("The race has no name")
    races = obj.get("races")
    if not isinstance(races, list) or not 1 <= len(races) <= MAX_RACES:
        raise Fail("\"races\" has to be a list of 1 to %d races" % MAX_RACES)
    out["races"] = []
    for i, r in enumerate(races, 1):
        if not isinstance(r, dict):
            raise Fail("race %d has to be an object { ... }" % i)
        unknown = sorted(set(r) - set(DEFAULTS["race"]))
        if unknown:
            raise Fail("race %d has fields this tool does not know: %s" % (i, ", ".join(unknown)))
        d = dict(DEFAULTS["race"])
        d.update(r)
        n = "race %d: " % i
        track = d["track"]
        if not isinstance(track, str) or not LABEL.fullmatch(track) or track.startswith("r_"):
            raise Fail(n + "track has to be a track's label (as `tracks` lists it), without r_ (use reverse)")
        laps = _int(d["laps"], n + "laps", 0, 200)
        minutes = _int(d["minutes"], n + "minutes", 0, 1440)
        if (laps > 0) == (minutes > 0):
            raise Fail(n + "give either laps (1-200) or minutes (1-1440), not both")
        m = re.fullmatch(r"(\d{1,2}):(\d{2})", str(d["time"]))
        if not m or int(m.group(1)) > 23 or int(m.group(2)) > 59:
            raise Fail(n + "time has to be a time of day such as 12:00 or 21:40")
        if d["weather"] not in WEATHERS:
            raise Fail(n + "weather has to be one of " + ", ".join(WEATHERS))
        if not isinstance(d["start"], str) or d["start"] not in STARTS:
            raise Fail(n + "start has to be grid or rolling")
        prize = d["prize"]
        if isinstance(prize, (int, float)) and not isinstance(prize, bool):
            prize = [prize]
        if not isinstance(prize, list) or len(prize) > 16:
            raise Fail(n + "prize has to be a list of up to 16 amounts (1st place first)")
        prize = [_int(p, n + "prize", 0, PRIZE_MAX) for p in prize]
        out["races"].append({"track": track, "reverse": _bool(d["reverse"], n + "reverse"), "laps": laps,
                             "minutes": minutes, "time": "%d:%s" % (int(m.group(1)), m.group(2)),
                             "clock": _int(d["clock"], n + "clock", 0, 1), "weather": d["weather"],
                             "start": d["start"], "prize": prize,
                             "experience": _int(d["experience"], n + "experience", 0, EXP_MAX)})
    f = dict(DEFAULTS["field"])
    f.update(_part(obj, "field"))
    cars = _labels(f["cars"], "field cars", MAX_CARS)
    if not cars:
        raise Fail("The field has no cars: name at least one opponent car (field cars)")
    grid = f["grid"]
    if grid not in GRIDS:
        raise Fail("field grid has to be back, middle or front")
    out["field"] = {"cars": cars, "count": _int(f["count"], "field count", 2, 16),
                    "skill": _int(f["skill"], "field skill", 1, 100), "grid": grid}
    ru = dict(DEFAULTS["rules"])
    ru.update(_part(obj, "rules"))
    if ru["tyres"] not in [""] + TYRES:
        raise Fail("rules tyres has to be one of " + ", ".join(TYRES))
    if ru["drive"] not in [""] + list(DRIVES):
        raise Fail("rules drive has to be FR, FF, 4WD or MR")
    countries = ru["countries"] or []
    if not isinstance(countries, list) or any(c not in COUNTRIES for c in countries):
        raise Fail("rules countries has to be a list of " + " ".join(COUNTRIES))
    yf = _int(ru["year_from"], "rules year_from", 0, 2100)
    yt = _int(ru["year_to"], "rules year_to", 0, 2100)
    if (yf and yf < 1900) or (yt and yt < 1900) or (yf and yt and yf > yt):
        raise Fail("rules year_from / year_to have to be years (1900 on), from before to")
    out["rules"] = {"max_power": _int(ru["max_power"], "rules max_power", 0, 2000),
                    "max_pp": _int(ru["max_pp"], "rules max_pp", 0, 1000), "tyres": ru["tyres"],
                    "drive": ru["drive"], "turbo": _bool(ru["turbo"], "rules turbo"), "year_from": yf,
                    "year_to": yt, "countries": sorted(set(countries), key=COUNTRIES.index),
                    "cars": _labels(ru["cars"], "rules cars", MAX_ALLOWED)}
    o = dict(DEFAULTS["options"])
    o.update(_part(obj, "options"))
    if o["penalty"] not in PENALTIES or isinstance(o["penalty"], bool):
        raise Fail("options penalty has to be 0, 6, 7 or 8")
    out["options"] = {"penalty": int(o["penalty"])}
    for k in ("pit", "damage", "tyre_wear", "fuel", "catch_up"):
        out["options"][k] = _bool(o[k], "options " + k)
    return out


def compact(desc):
    """The description without the fields that have their default (what the share code carries)."""
    out = {"format": FORMAT, "version": VERSION, "name": desc["name"]}
    for k in ("author", "note"):
        if desc.get(k):
            out[k] = desc[k]
    out["races"] = [{k: v for k, v in r.items() if k == "track" or v != DEFAULTS["race"][k]} for r in desc["races"]]
    for part in ("field", "rules", "options"):
        p = {k: v for k, v in desc[part].items() if v != DEFAULTS[part][k]}
        if p:
            out[part] = p
    return out


def load_text(text):
    """A race from the text of a .gt5race file or a share code."""
    t = (text or "").strip().lstrip("\ufeff")
    if t[:len(CODE_PREFIX)].upper() == CODE_PREFIX:
        return decode(t)
    try:
        obj = json.loads(t)
    except (ValueError, RecursionError) as e:
        raise Fail("This is neither a race file nor a race code (%s)" % e)
    return normalize(obj)


def load_arg(arg):
    """A race from a file name or a share code given on the command line."""
    if arg.strip()[:len(CODE_PREFIX)].upper() == CODE_PREFIX:
        return decode(arg)
    try:
        with open(arg, encoding="utf-8-sig") as f:
            text = f.read(1 << 20)
    except OSError as e:
        raise Fail("%s can't be read (%s)" % (arg, e.strerror or e), "io")
    return load_text(text)


def race_json(desc):
    return json.dumps(compact(desc), ensure_ascii=False, indent=1) + "\n"


# ------------------------------------------------------------------ the share code
# "GT5R-" + Crockford base32 of: one byte (the code's version), the compact JSON packed with raw deflate and the preset
# dictionary below, then the CRC-32 of the JSON (4 bytes, big-endian), so that a mistyped code is caught. The
# dictionary is part of version 1 for good: never change it, make a version 2 instead.
B32 = "0123456789ABCDEFGHJKMNPQRSTVWXYZ"
ZDICT_V1 = (b'"races":[{"track":"","reverse":true,"laps":5,"minutes":"time":"12:00","clock":1,"weather":"rain",'
            b'"changing","start":"rolling","prize":[],"experience":"field":{"cars":["count":12,"skill":100,"grid":'
            b'"front","middle","rules":{"max_power":"max_pp":"tyres":"sports_medium","sports_soft","sports_hard",'
            b'"racing_","comfort_","drive":"FR","4WD","turbo":true,"year_from":19"year_to":19"countries":["JP","US",'
            b'"cars":["options":{"penalty":"pit":true,"damage":true,"tyre_wear":true,"fuel":true,"catch_up":false},'
            b'"grandvalley_east","nurburgring","suzuka","tsukuba","deepforest","trialmt","autumn","mini","akasaka",'
            b'"route5","cape_ring","laguna","monza","madrid","rome","london","highspeedring","new_fisco",'
            b'{"format":"gt5-race","version":1,"name":"","author":"","note":"')


def b32(data):
    n, bits, out = 0, 0, []
    for byte in data:
        n = (n << 8) | byte
        bits += 8
        while bits >= 5:
            bits -= 5
            out.append(B32[(n >> bits) & 31])
    if bits:
        out.append(B32[(n << (5 - bits)) & 31])
    return "".join(out)


def unb32(text):
    n, bits, out = 0, 0, bytearray()
    for ch in text:
        ch = {"O": "0", "I": "1", "L": "1"}.get(ch, ch)
        v = B32.find(ch)
        if v < 0:
            raise Fail("The code has a character that isn't in race codes (%s)" % ch)
        n = (n << 5) | v
        bits += 5
        if bits >= 8:
            bits -= 8
            out.append((n >> bits) & 255)
    return bytes(out)


def encode(desc):
    raw = json.dumps(compact(desc), ensure_ascii=False, separators=(",", ":"), sort_keys=False).encode("utf-8")
    c = zlib.compressobj(9, zlib.DEFLATED, -15, 9, zlib.Z_DEFAULT_STRATEGY, ZDICT_V1)
    packed = c.compress(raw) + c.flush()
    return CODE_PREFIX + b32(bytes([VERSION]) + packed + (binascii.crc32(raw) & 0xFFFFFFFF).to_bytes(4, "big"))


def decode(code):
    t = re.sub(r"[\s\-]", "", (code or "").strip()).upper()
    if not t.startswith(CODE_PREFIX[:-1]):
        raise Fail("A race code starts with GT5R-")
    data = unb32(t[len(CODE_PREFIX) - 1:])
    if len(data) < 6:
        raise Fail("This race code is too short: part of it is missing")
    if data[0] != VERSION:
        raise Fail("This race code was made by a newer version of the race maker: update first")
    try:
        d = zlib.decompressobj(-15, ZDICT_V1)
        raw = d.decompress(data[1:-4], 1 << 20)
        if d.unconsumed_tail or not d.eof:
            raise zlib.error("incomplete")
    except zlib.error:
        raise Fail("This race code is not whole or has a mistake in it: copy it again")
    if (binascii.crc32(raw) & 0xFFFFFFFF).to_bytes(4, "big") != data[-4:]:
        raise Fail("This race code has a mistake in it: copy it again")
    try:
        obj = json.loads(raw.decode("utf-8"))
    except (ValueError, RecursionError):
        raise Fail("This race code has a mistake in it: copy it again")
    return normalize(obj)


# ------------------------------------------------------------------ the event file
def prize_table(prize):
    """16 amounts, 1st place first: the ones given, the rest from the first along PRIZE_CURVE (rounded to 10
    credits); never more for a place than for the place before it."""
    out = list(prize[:16]) or [0]
    first = out[0]
    while len(out) < 16:
        out.append(int(round(first * PRIZE_CURVE[len(out)] / 10.0)) * 10)
    for i in range(1, 16):
        out[i] = min(out[i], out[i - 1])
    return out


def exp_table(race):
    first = race["experience"] or max(1, (race["prize"][0] if race["prize"] else 0) // 15)
    return [max(1, int(round(first * (1 - EXP_CURVE * k)))) for k in range(16)]


def weather_values(w):
    """(no_precipitation, prec_rain_only, random, no_schedule, value0..3) as the game's own events have them:
    dry as every dry race; changing as the career's wet races (suzuka_wet in r404, r610); rain as the AMG special
    events' wet races (-1 = rain)."""
    if w == "changing":
        return 0, 1, 1, 1, (0, 0, 0, 0)
    if w == "rain":
        return 0, 1, 0, 0, (-1, -1, -1, -1)
    return 1, 0, 0, 0, (0, 0, 0, 0)


def player_pos(grid, count):
    return {"back": count - 1, "middle": count // 2, "front": 0}[grid]


def event_lines(desc, race, mode, version):
    """The <event> of one race. mode "career" (an A-Spec place) or "mygame" (Master Mod's My Game list)."""
    f, ru, o = desc["field"], desc["rules"], desc["options"]
    count = f["count"]
    v = lambda tag, val: '<%s value="%s" />' % (tag, val)
    L = ["<event>", "<entry_set>", "<entry_generate>", v("ai_skill", f["skill"]), v("ai_skill_breaking", f["skill"]),
         v("ai_skill_cornering", f["skill"]), "<cars>"]
    L += ['<car label="%s" />' % c for c in f["cars"]]
    L += ["</cars>", "<delays>"] + [v("delay", 0)] * 32 + ["</delays>"]
    L += [v("enemy_list_type", "SAME"), v("enemy_lv", 0), v("entry_num", count), v("generate_type", "SHUFFLE"),
          v("player_pos", player_pos(f["grid"], count)), v("race_code", "0x" + "f" * 16), v("ai_breaking", 0),
          v("ai_cornering", 0), v("enemy_bspec_lv", 0), "</entry_generate>", "</entry_set>",
          v("event_id", 0), v("event_type", "RACE"), v("game_mode", "SINGLE_RACE" if mode == "mygame" else "EVENT_RACE"),
          "<information>", "<advanced_notice />", "<description />", v("flier_other_info", ""),
          v("logo_other_info", ""), "<one_line_title />", "<title />", "</information>", v("inheritance", 0), "<race>",
          v("academy_event", 0), v("accumulation", 1), v("allow_codriver", 0), v("auto_standing_delay", 0),
          v("autostart_pitout", 1), "<boost_params>"]
    L += [v("param", p if o["catch_up"] else 0) for p in CATCH_UP]
    hh, mm = race["time"].split(":")
    L += ["</boost_params>", v("complete_type", "BYTIME" if race["minutes"] else "BYLAPS")]
    if o["fuel"]:
        L.append(v("consume_fuel", 1))
    if o["tyre_wear"]:
        L.append(v("consume_tire", 1))
    L += ['<datetime datetime="2010/4/2 %d:%s" />' % (int(hh), mm), v("disable_collision", 0),
          v("disable_recording_replay", 0)]
    if o["damage"]:
        L.append(v("enable_damage", 1))
    no_prec, rain_only, rnd, no_sched, vals = weather_values(race["weather"])
    L += [v("enable_pit", 1 if (o["pit"] or o["fuel"] or o["tyre_wear"]) else 0), v("endless", 0),
          v("entry_max", count), v("event_goal_v", -1), v("event_goal_width", -1), v("finish_type", "TARGET"),
          v("flagset", "FLAGSET_NORMAL"), v("ghost_type", "NONE"), v("grid_sort_type", "NONE"),
          v("immediate_finish", 1), v("keep_load_ghost", 0), v("lighting_mode", "AUTO"), v("pace_note", 0),
          v("penalty_level", o["penalty"]), v("race_limit_laps", race["laps"]),
          v("race_limit_minute", race["minutes"]), v("race_type", "COMPETITION"), v("racers_max", count),
          v("start_type", STARTS[race["start"]]), v("time_progress_speed", race["clock"]),
          v("time_to_finish", 3000), v("time_to_start", 6000), v("weather_accel100", 100),
          v("weather_no_precipitation", no_prec), v("weather_no_schedule", no_sched), v("weather_no_wind", 0),
          v("weather_point_num", 4), v("weather_prec_rain_only", rain_only), v("weather_prec_snow_only", 0),
          v("weather_random", rnd), v("weather_random_seed", 0), v("weather_rate_sec1", 60),
          v("weather_rate_sec2", 120), v("weather_total_sec", 180)]
    L += [v("weather_value%d" % i, x) for i, x in enumerate(vals)]
    L += [v("over_entry_max", 0), v("with_ghost", 0), "</race>", "<reward>", "<point_table>"]
    L += [v("point", p) for p in exp_table(race)]
    L += ["</point_table>", "<prize_table>"] + [v("prize", p) for p in prize_table(race["prize"])]
    L += ["</prize_table>", v("special_reward_code", 0), "</reward>", "<track>",
          '<course_code label="%s" />' % (("r_" if race["reverse"] else "") + race["track"]),
          v("course_layout_no", 0), v("goal_position", -1), v("goal_width", -1), v("use_generator", 0),
          "<course_generator_param>", v("use_random_seed", 0), v("seed", 0),
          v("course_generator_kind", "GENERATOR_CIRCUIT"), v("course_generator_length_type", "LENGTH"),
          v("lengthy", 0), v("course_name", ""), "</course_generator_param>", "</track>", "<eval_condition>",
          v("type", "NONE"), v("gold", 0), v("silver", 0), v("bronze", 0), "</eval_condition>", "<play_style>",
          v("bspec_type", "BOTH_A_AND_B"), "</play_style>"]
    tyre = TYRES.index(ru["tyres"]) if ru["tyres"] else -1
    pp = ru["max_pp"] if (ru["max_pp"] and version != "01.00") else -1
    reg = [("limit_aspec_level", -1), ("limit_bspec_level", -1), ("limit_power", ru["max_power"] or -1),
           ("limit_pp", pp), ("limit_torque", -1), ("limit_weight", -1), ("limit_tire_f", tyre),
           ("limit_tire_r", tyre), ("limit_year", ru["year_to"] or -1), ("need_aspec_level", -1),
           ("need_bspec_level", -1), ("need_power", -1), ("need_pp", -1), ("need_torque", -1), ("need_weight", -1),
           ("need_tire_f", -1), ("need_tire_r", -1), ("need_year", ru["year_from"] or -1),
           ("need_aspiration", TURBO if ru["turbo"] else -1), ("need_drivetrain", DRIVES.get(ru["drive"], -1)),
           ("need_license", -1)]
    L.append("<regulation>")
    L += [v(k, x) for k, x in reg]
    if ru["cars"]:
        L += ["<cars>"] + ['<car label="%s" />' % c for c in ru["cars"]] + ["</cars>"]
    if ru["countries"]:
        L += ["<countries>"] + [v("country", c) for c in ru["countries"]] + ["</countries>"]
    L.append("</regulation>")
    L += ["<constraint>"] + [v(k, -1) for k in ("abs", "active_steering", "asm", "driving_line")]
    L += [v("limit_tire_f", tyre), v("limit_tire_r", tyre)]
    L += [v(k, -1) for k in ("need_tire_f", "need_tire_r", "suggest_tire_f", "suggest_tire_r", "simulation", "tcs")]
    L += ["</constraint>", "<failure_condition>", "<type_list />", "</failure_condition>", "</event>"]
    return L


def event_file(desc, races, mode="career", championship=False, version="01.00"):
    """The bytes of one event file: the given races of the description, in the layout of the game's own files."""
    L = ['<?xml version="1.0" encoding="utf-8" standalone="yes"?>', "<xml>", '<GameParameter version="106">',
         '<championship value="%d" />' % (1 if championship else 0), "<events>"]
    for r in races:
        L += event_lines(desc, r, mode, version)
    L += ["</events>", '<game_id value="0" />', "</GameParameter>", "</xml>"]
    text = "\r\n".join(L) + "\r\n"
    return text.encode("utf-8")


# ------------------------------------------------------------------ this install: tracks, cars, places, version
def gt5_dir(a):
    return Path(a.gt5 if getattr(a, "gt5", None) else ROOT)


# The Master Mod by its name in USRDIR\mod_installed.txt ("mod: GT5_2.11_Master_Mod_2.0.0_(EU-BCES00569)", the zip's
# name, which install_mod.ps1 and game_version.py write), as master_mod.ps1 and the launcher's LAN page tell it.
MASTER_MOD = re.compile(r"master[ _-]?mod", re.I)


def game_info(gt5):
    """(title id, version "01.00" / "02.11" ..., the Master Mod's name or "", the save's USRDIR or None). Another mod
    of PDIPFS files (a Sound mod, a zip of one's own) gives "": My Game is the Master Mod's."""
    try:
        import game_version as gv
        g = gv.Game(str(gt5))
        usr = g.usr if g.title and os.path.isdir(g.usr) else None
        mod = g.mod() if usr else ""
        return g.title, g.version(), (mod if MASTER_MOD.search(mod) else ""), usr
    except Exception:          # a bare folder, no PARAM.SFO: the 1.00 list and no Master Mod
        return "", "01.00", "", None


def track_label(map_, name):
    """The label an event file names a course by: the map when it is a version of the course (suzuka_wet,
    sarthe2009_daynight), else the course's name (sarthe2009 for the map sarthe)."""
    return map_ if map_ and name and map_.startswith(name + "_") else (name or map_)


def track_name(label):
    base, extra = label, ""
    if label.endswith("_daynight"):
        base, extra = label[:-len("_daynight")], " (day and night)"
    elif label.endswith("_wet"):
        base, extra = label[:-len("_wet")], " (wet)"
    try:
        import ghosts
        name = ghosts.COURSE_NAMES.get(base)
    except Exception:
        name = None
    return (name or " ".join(w[:1].upper() + w[1:] for w in base.split("_"))) + extra


def tracks_from_rows(rows):
    """Track list from t_course_data rows (dicts)."""
    found, rev = {}, set()
    for r in rows:
        cat = str(r.get("category") or "")
        if cat in ("template", "snow_dirt") or r.get("kart_only"):
            continue
        lab = track_label(str(r.get("map") or ""), str(r.get("name") or ""))
        if not LABEL.fullmatch(lab or ""):
            continue
        if r.get("is_reverse"):
            rev.add(lab)
            continue
        t = found.setdefault(lab, {"label": lab, "reverse": False, "rain": False, "night": False,
                                   "grid": int(r.get("entry_max") or 12), "dlc": bool(r.get("dlc")), "rows": 0})
        t["rows"] += 1
        t["rain"] = t["rain"] or bool(r.get("rain_situation"))
        t["night"] = t["night"] or bool(r.get("night_situation"))
    out = []
    for lab, t in found.items():
        t["reverse"] = lab in rev
        if t.pop("rows") > 1:     # one label, several rows (Top Gear): its rain row can't be asked for by label
            t["rain"] = False
        t["rain"] = t["rain"] and (lab.endswith("_wet") or lab.endswith("_daynight"))
        t["name"] = track_name(lab)
        out.append(t)
    return sorted(out, key=lambda t: t["name"].lower())


def course_rows(gt5, title=None):
    """The rows of t_course_data in the save's db\\system.db (dicts), or [] when it can't be read."""
    try:
        import course_tracks as ct
        import shutil
        sdb = ct.Save(str(Path(gt5) / "hdd0" / "game"), title_id=title or None).db()
        tmp, p = sdb._copy()
        try:
            con = sqlite3.connect(p)
            try:
                cur = con.execute("SELECT * FROM t_course_data")
                cols = [c[0] for c in cur.description]
                return [dict(zip(cols, r)) for r in cur.fetchall()]
            finally:
                con.close()
        finally:
            shutil.rmtree(tmp, ignore_errors=True)
    except Exception:
        return []


def tracks(gt5, title=None):
    """(tracks, where from): the save's own course table, else the built-in 1.00 list."""
    rows = course_rows(gt5, title)
    if rows:
        return tracks_from_rows(rows), "save"
    out = [{"label": l, "reverse": bool(rv), "rain": bool(rn), "night": bool(nt), "grid": g, "dlc": False,
            "name": track_name(l)} for l, rv, rn, nt, g in TRACKS_100]
    return sorted(out, key=lambda t: t["name"].lower()), "built-in"


def cars(gt5):
    """(cars, where from): [{"label", "power", "weight", "drive"}] from mods\\car_specs.txt, else labels only."""
    mods = Path(gt5) / "mods"
    out = []
    try:
        for line in (mods / "car_specs.txt").read_text(encoding="utf-8", errors="replace").splitlines():
            p = line.split("\t")
            if line.startswith("#") or len(p) < 7 or not LABEL.fullmatch(p[0]):
                continue
            num = lambda s: int(float(s)) if re.fullmatch(r"-?\d+(\.\d+)?", s) else 0
            out.append({"label": p[0], "power": num(p[1]), "weight": num(p[4]), "drive": p[6] if p[6] != "?" else ""})
        if out:
            return out, "car_specs.txt"
    except OSError:
        pass
    try:
        for line in (mods / "car_labels.txt").read_text(encoding="utf-8", errors="replace").splitlines():
            line = line.strip()
            if line and not line.startswith("#") and LABEL.fullmatch(line):
                out.append({"label": line, "power": 0, "weight": 0, "drive": ""})
        if out:
            return out, "car_labels.txt"
    except OSError:
        pass
    return [], ""


FACTS = ("code", "name", "short", "maker", "year", "level", "price", "power", "torque", "rev", "weight", "drive", "sound", "size", "cylinders",
         "valves", "breath", "curve")


def car_facts(gt5):
    """{label: {FACTS}} from mods\\car_facts.txt, which the game writes from the player's own disc (gt5_carstats.cpp: write_facts): every car
    by its name, its maker and its figures. {} when it isn't there."""
    out = {}
    try:
        text = (Path(gt5) / "mods" / "car_facts.txt").read_text(encoding="utf-8", errors="replace")
    except OSError:
        return out
    for line in text.splitlines():
        p = line.split("\t")
        if line.startswith("#") or len(p) < 18 or not LABEL.fullmatch(p[0]):
            continue
        r = dict(zip(FACTS, p[1:] + [""]))
        for k in ("code", "year", "level", "price", "power", "rev", "weight", "sound"):
            r[k] = int(r[k]) if r[k].isdigit() else 0
        out[p[0]] = r
    return out


def car_names(gt5, title=None):
    """{label: (the game's own name, its maker)} from mods\\car_facts.txt; without it from db\\system.db (236 cars on 1.00), tied to the
    labels by mods\\car_codes.txt. {} when none of them is there: a list without names is still a list."""
    facts = {k: (r["short"] or r["name"], r["maker"]) for k, r in car_facts(gt5).items() if r["name"]}
    if facts:
        return facts
    try:
        import save_tracker as st
        codes = st.car_codes(gt5)
        if not codes:
            return {}
        db = st.system_db(gt5, title or None)
        try:
            by = {r["car_code"]: r for r in db.rows("SELECT * FROM t_car_data")}
        finally:
            db.close()
    except Exception:       # whatever is wrong with that file, the cars can be picked by their labels
        return {}
    out = {}
    for label, code in codes.items():
        r = by.get(code)
        name = r and (r.get("name_EN") or r.get("name_JP"))
        if name:
            out[label] = (name, st.maker_name(r.get("tuner_label")))
    return out


def cars_by_rule(car_list, max_power=0, drive="", min_power=0, max_weight=0, limit=MAX_CARS):
    """Opponents that fit: the strongest first under the power limit (the cars nearest the limit make a race)."""
    pick = [c for c in car_list if c["power"] and (not max_power or c["power"] <= max_power)
            and c["power"] >= min_power and (not drive or c["drive"] == drive)
            and (not max_weight or (c["weight"] and c["weight"] <= max_weight))]
    pick.sort(key=lambda c: (-c["power"], c["label"]))
    return [c["label"] for c in pick[:limit]]


def dump_places(gt5):
    """The places from GT5\\mods_dump (the game's own gamelist.xml, when the player dumped it), else None."""
    d = Path(gt5) / "mods_dump" / "textdata" / "gt5" / "aspec_race"
    try:
        text = (d / "gamelist.xml").read_text(encoding="utf-8", errors="replace")
    except OSError:
        return None
    out = []
    for g in re.findall(r"<game\s([^>]*)/>", text):
        a = dict(re.findall(r'(\w+)="([^"]*)"', g))
        try:
            pid, fid = int(a["id"]), int(a["file_id"])
            lv, n, ch = int(a.get("level", 0)), int(a["event_count"]), int(a.get("is_championship", 0))
        except (KeyError, ValueError):
            continue
        size, trk = None, ""
        try:
            t = (d / ("r%d.xml" % fid)).read_text(encoding="utf-8", errors="replace")
            size = len(t.encode("utf-8"))
            trk = " ".join(re.findall(r'<course_code label="([^"]*)"', t))
        except OSError:
            built = {p[1]: p for p in PLACES_100}.get(fid)
            if built:   # not dumped: the 1.00 file's track and size (the size limit never goes unchecked)
                trk, size = built[6], built[5]
        out.append((pid, fid, lv, n, ch, size, trk))
    return out or None


def places(gt5):
    """(places, where from). A place: {"place", "file", "level", "races", "championship", "size", "tracks"}."""
    rows, src = dump_places(gt5), "mods_dump"
    if rows is None:
        rows, src = PLACES_100, "europe-1.00"
    return [{"place": p, "file": f, "level": lv, "races": n, "championship": bool(ch), "size": size,
             "tracks": trk.split()} for p, f, lv, n, ch, size, trk in rows], src


def save_rows(gt5, title):
    """{place: number of result rows} from the save's t_aspec_race, or None when the save can't be read."""
    try:
        import save_edit
        _, game, _ = save_edit.save_folders(gt5, title or None)
        _, _, d = save_edit.open_copy(game)
        try:
            rows = d.con.execute("SELECT event_id / 100, COUNT(*) FROM t_aspec_race GROUP BY event_id / 100").fetchall()
        finally:
            d.close()
        return {int(p): int(n) for p, n in rows}
    except Exception:
        return None


# ------------------------------------------------------------------ checks against this install
def problems(desc, track_list=None, car_list=None, version="01.00"):
    """(problems that stop it, notes) for this install's tracks and cars."""
    stop, notes = [], []
    tl = {t["label"]: t for t in (track_list or [])}
    for i, r in enumerate(desc["races"], 1):
        t = tl.get(r["track"])
        if track_list is not None and t is None:
            stop.append("race %d: this game has no track %s (or it is a dirt, snow or Course Maker track)" % (i, r["track"]))
            continue
        if t:
            if r["reverse"] and not t["reverse"]:
                stop.append("race %d: %s can't be driven in reverse" % (i, t["name"]))
            if r["weather"] != "dry" and not t["rain"]:
                stop.append("race %d: %s has no rain (pick its wet or day-and-night version, if it has one)"
                            % (i, t["name"]))
            if desc["field"]["count"] > t["grid"]:
                stop.append("race %d: %s takes %d cars at most, the field has %d" % (i, t["name"], t["grid"],
                                                                                        desc["field"]["count"]))
            if r["time"] != "12:00" and not t["night"]:
                notes.append("race %d: the time of day shows on the tracks with a night only (%s has none)"
                             % (i, t["name"]))
            if t.get("dlc"):
                notes.append("race %d: %s is a download (DLC) track: only for players who have it" % (i, t["name"]))
    if car_list:
        known = {c["label"] for c in car_list}
        for c in desc["field"]["cars"] + desc["rules"]["cars"]:
            if c not in known:
                stop.append("%s is not a car of this game" % c)
    else:
        notes.append("The cars' labels were not checked: the game hasn't written its list of cars yet "
                     "(GT5\\mods\\car_labels.txt: it does at its first start). Make sure each label is right: the "
                     "event file names them as they are")
    if desc["rules"]["max_pp"] and version == "01.00":
        notes.append("PP came with update 2.0: on this 1.00 game the PP limit is left out" +
                     ("" if desc["rules"]["max_power"] else " (add a power limit for a rule that counts here)"))
    return stop, notes


# ------------------------------------------------------------------ files
def slug(name):
    s = re.sub(r"[^a-z0-9]+", "-", name.lower()).strip("-")
    s = s[:40].strip("-") or "race"
    # a name with letters a folder name here can't hold (Japanese, Russian, accents): its own mark, so that two such
    # races don't get the same folder
    return s if name.isascii() else s + "-" + hashlib.sha1(name.encode("utf-8")).hexdigest()[:6]


def write_file(path, data):
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    tmp = path.with_name(path.name + ".writing")
    with open(tmp, "wb") as f:
        f.write(data)
    os.replace(tmp, path)


def game_running():
    try:
        import save_backup
        return save_backup.game_running()
    except Exception:
        return False


def mod_files(mod_dir):
    root = Path(mod_dir) / "files"
    out = set()
    if root.is_dir():
        for p in root.rglob("*"):
            if p.is_file():
                out.add(p.relative_to(root).as_posix().lower())
    return out


def race_mods(gt5):
    """{folder: mod.json} of the mods made by this tool (they carry "custom_race")."""
    out = {}
    d = Path(gt5) / "mods"
    if d.is_dir():
        for mj in sorted(d.glob("*/mod.json")):
            try:
                m = json.loads(mj.read_text(encoding="utf-8-sig"))
            except (OSError, ValueError):
                continue
            cr = m.get("custom_race") if isinstance(m, dict) else None
            if not isinstance(cr, dict):
                continue
            place = cr.get("place")
            # a downloaded mod's mod.json is not to be trusted: the fields read below have to be what this tool writes
            if isinstance(cr.get("race") or {}, dict) and isinstance(cr.get("pack", ""), str) and \
                    (place is None or (isinstance(place, int) and not isinstance(place, bool))):
                out[mj.parent.name] = m
    return out


def install(gt5, desc, place_no, title=None, replace=False, force=False, pack=None):
    """Write GT5\\mods\\race-<name>: mod.json and files\\textdata\\gt5\\aspec_race\\r<file>.xml. -> result dict."""
    if not force and game_running():
        raise Fail("Close the game first: a new event file is read at the next start", "game")
    tid, version, mm, _ = game_info(gt5)
    plist, src = places(gt5)
    place = next((p for p in plist if p["place"] == place_no), None)
    if place is None:
        raise Fail("There is no A-Spec place %s (the list: race_maker.py places)" % place_no)
    if place["races"] != len(desc["races"]):
        raise Fail("Place %d has %d race(s) and this race has %d: pick a place with %d" % (
            place_no, place["races"], len(desc["races"]), len(desc["races"])))
    rows = save_rows(gt5, title or tid)
    want = place["races"] + (1 if place["championship"] else 0)
    if rows is not None and rows.get(place_no) not in (None, want):
        raise Fail("The save has %d result rows for place %d, not %d: this game's list differs from the one this "
                   "tool knows (start the game with GT5_MODS_DUMP=1 and open the A-Spec events once, then try again)"
                   % (rows[place_no], place_no, want))
    tl, _ = tracks(gt5, title or tid)
    cl, _ = cars(gt5)
    stop, notes = problems(desc, tl, cl or None, version)
    if stop:
        raise Fail("; ".join(stop))
    data = event_file(desc, desc["races"], "career", place["championship"], version)
    if place["size"] and len(data) > place["size"]:
        raise Fail("The event file would be %s bytes, more than the game's own file for this place (%s): use fewer "
                   "opponent cars or allowed cars, or a place with a bigger file (places lists the sizes)"
                   % (format(len(data), ","), format(place["size"], ",")))
    name = None if pack else next((f for f, m in race_mods(gt5).items() if not m["custom_race"].get("pack")
                                   and (m["custom_race"].get("race") or {}).get("name") == desc["name"]), None)
    name = name or MOD_PREFIX + slug(pack or desc["name"])     # a race put in before keeps its folder
    mods = Path(gt5) / "mods"
    folder = mods / name
    rel = "textdata/gt5/aspec_race/r%d.xml" % place["file"]
    others = []
    if mods.is_dir():
        for mj in mods.glob("*/mod.json"):
            if mj.parent.name != name and rel in mod_files(mj.parent):
                others.append(mj.parent.name)
    if others:
        raise Fail("The mod %s already replaces this place's event file: remove it or pick another place"
                   % ", ".join(sorted(others)))
    if folder.exists():
        old = race_mods(gt5).get(name)
        if old is None:
            raise Fail("There is already a mod called %s that this tool didn't make" % name)
        if not replace:
            raise Fail("There is already a race called %s: use --replace to put this one over it" % name, "exists")
        for p in mod_files(folder):
            try:
                (folder / "files" / p).unlink()
            except OSError:
                pass
    tracks_text = ", ".join(track_name(r["track"]) + (" reverse" if r["reverse"] else "") for r in desc["races"])
    mod = {"name": name, "title": "Race: " + desc["name"],
           "description": ("Your own race (race maker) in place of the A-Spec event at place %d (%s). Its old results "
                           "and its prize car stay with the place. Untick or remove this mod and the game's own event "
                           "is back." % (place_no, tracks_text)),
           "author": desc["author"], "default": True, "race": False,
           "custom_race": {"race": compact(desc), "place": place_no, "file": place["file"], "places_from": src,
                           "game": version, "made": hashlib.sha1(data).hexdigest()[:12]}}
    if pack:
        mod["custom_race"]["pack"] = pack
    write_file(folder / "files" / Path(rel), data)
    write_file(folder / "mod.json", (json.dumps(mod, ensure_ascii=False, indent=1) + "\n").encode("utf-8"))
    notes.append("Place %d of the A-Spec events now holds this race from the next start of the game. The place's "
                 "title and picture stay the game's own." % place_no)
    if src != "mods_dump" and (version != "01.00" or tid != "BCES00569"):
        notes.append("The places are the Europe 1.00 game's list, not yet checked on this game (%s %s): to use the "
                     "game's own list, start it once with GT5_MODS_DUMP=1 and open the A-Spec events" % (tid, version))
    if (mods / "shuffled-career").is_dir():
        notes.append("The career is shuffled (the shuffled-career mod): the race moves with its event, so look for "
                     "it among the places with %d race(s)" % len(desc["races"]))
    return {"mod": name, "place": place_no, "file": place["file"], "bytes": len(data), "notes": notes,
            "places_from": src, "game": version}


# ---- Master Mod My Game (2.11)
def mygame_dir(usr):
    return Path(usr) / "mygame"


def mygame_record(usr):
    try:
        r = json.loads((mygame_dir(usr) / MYGAME_RECORD).read_text(encoding="utf-8"))
        return r if isinstance(r, dict) and isinstance(r.get("files"), dict) else {"files": {}}
    except (OSError, ValueError):
        return {"files": {}}


def mygame_install(gt5, desc, force=False, pack=None):
    if not force and game_running():
        raise Fail("Close the game first", "game")
    tid, version, mm, usr = game_info(gt5)
    if not mm or not usr:
        raise Fail("My Game is part of the GT5 Master Mod (2.11): it isn't installed here (another mod of the game's "
                   "files doesn't bring it). Put the race in a place of the career instead (install --place)", "nomod")
    tl, _ = tracks(gt5, tid)
    cl, _ = cars(gt5)
    stop, notes = problems(desc, tl, cl or None, version)
    if stop:
        raise Fail("; ".join(stop))
    d = mygame_dir(usr)
    who = pack or desc["name"]
    # the same race (or pack) again takes the place of this tool's earlier files of it, not a second copy
    if any(isinstance(e, dict) and e.get("race") == who for e in mygame_record(usr)["files"].values()):
        mygame_remove(usr, who)
    rec = mygame_record(usr)
    taken = {int(m.group(1)) for m in (re.fullmatch(r"(\d{3})\.xml", p.name) for p in d.glob("*.xml")) if m} \
        if d.is_dir() else set()
    written = []
    for i, r in enumerate(desc["races"]):
        n = next((k for k in range(1000) if k not in taken), None)
        if n is None:
            raise Fail("My Game is full (000 to 999)")
        taken.add(n)
        data = event_file(desc, [r], "mygame", False, version)
        write_file(d / ("%03d.xml" % n), data)
        rec["files"]["%03d" % n] = {"race": who, "number": i + 1, "sha1": hashlib.sha1(data).hexdigest()}
        written.append("%03d.xml" % n)
    write_file(d / MYGAME_RECORD, (json.dumps(rec, indent=1) + "\n").encode("utf-8"))
    notes.append("In the Arcade's My Game list (Master Mod) from the next start: %s. Not tried in the game yet."
                 % ", ".join(written))
    return {"files": written, "notes": notes, "game": version}


def mygame_remove(usr, who):
    d = mygame_dir(usr)
    rec = mygame_record(usr)
    gone, kept = [], []
    mine = [(num, e) for num, e in sorted(rec["files"].items()) if isinstance(e, dict) and e.get("race") == who]
    if not d.is_dir() or not mine:
        return gone, kept       # nothing of this race here: no file touched, and no mygame folder made (1.00 games)
    for num, e in mine:
        p = d / (num + ".xml")
        try:
            same = hashlib.sha1(p.read_bytes()).hexdigest() == e.get("sha1")
        except OSError:
            same = None
        if same is False:
            kept.append(num + ".xml")      # changed since: the player's own now
        elif same:
            p.unlink()
            gone.append(num + ".xml")
        del rec["files"][num]
    # keep the numbers in a row: our own files from the end move into the holes
    nums = sorted(int(m.group(1)) for m in (re.fullmatch(r"(\d{3})\.xml", p.name) for p in d.glob("*.xml")) if m) \
        if d.is_dir() else []
    holes = [k for k in range(nums[-1] + 1) if k not in nums] if nums else []
    for hole in holes:
        nums = sorted(nums)
        last = nums[-1] if nums else -1
        if last < hole or "%03d" % last not in rec["files"]:
            break
        os.replace(d / ("%03d.xml" % last), d / ("%03d.xml" % hole))
        rec["files"]["%03d" % hole] = rec["files"].pop("%03d" % last)
        nums.remove(last)
        nums.append(hole)
    write_file(d / MYGAME_RECORD, (json.dumps(rec, indent=1) + "\n").encode("utf-8"))
    return gone, kept


# ------------------------------------------------------------------ commands
def cmd_tracks(a):
    tid = game_info(gt5_dir(a))[0]
    tl, src = tracks(gt5_dir(a), a.title_id or tid)
    lines = ["%d tracks (%s):" % (len(tl), "the save's course table" if src == "save" else "the Europe 1.00 list")]
    for t in tl:
        extra = [w for w, k in (("reverse", "reverse"), ("rain", "rain"), ("night", "night"), ("DLC", "dlc")) if t[k]]
        lines.append("  %-28s %-40s %2d cars %s" % (t["label"], t["name"], t["grid"], " ".join(extra)))
    return {"tracks": tl, "from": src}, "\n".join(lines)


def cmd_cars(a):
    cl, src = cars(gt5_dir(a))
    if not cl:
        raise Fail("The game hasn't written its car list yet (GT5\\mods\\car_labels.txt): start the game once", "cars")
    names = car_names(gt5_dir(a), a.title_id or game_info(gt5_dir(a))[0])
    for c in cl:
        if c["label"] in names:
            c["name"], c["maker"] = names[c["label"]]
    return {"cars": cl, "from": src}, "%d cars (%s)\n%s" % (len(cl), src, "\n".join("  " + c["label"] for c in cl))


def cmd_places(a):
    pl, src = places(gt5_dir(a))
    tid, version, mm, _ = game_info(gt5_dir(a))
    rows = save_rows(gt5_dir(a), a.title_id or tid)
    taken = {}
    for folder, m in race_mods(gt5_dir(a)).items():
        taken[m["custom_race"].get("place")] = folder
    for p in pl:
        p["save_rows"] = rows.get(p["place"]) if rows else None
        p["ok"] = rows is None or p["save_rows"] in (None, p["races"] + (1 if p["championship"] else 0))
        p["taken_by"] = taken.get(p["place"], "")
        p["names"] = [track_name(t[2:] if t.startswith("r_") else t) for t in p["tracks"]]
    lines = ["A-Spec places (%s; game %s%s):" % ("from mods_dump" if src == "mods_dump" else "the Europe 1.00 list",
                                                version, ", Master Mod" if mm else "")]
    for p in pl:
        lines.append("  %d  level %2d  %d race(s)%s  %s%s" % (p["place"], p["level"], p["races"],
                     " championship" if p["championship"] else "", " ".join(p["tracks"]),
                     ("  [" + p["taken_by"] + "]") if p["taken_by"] else ""))
    return {"places": pl, "from": src, "game": version, "master_mod": bool(mm)}, "\n".join(lines)


def cmd_check(a):
    desc = load_arg(a.race)
    gt5 = gt5_dir(a)
    tid, version, mm, _ = game_info(gt5)
    tl, _ = tracks(gt5, a.title_id or tid)
    cl, _ = cars(gt5)
    stop, notes = problems(desc, tl, cl or None, version)
    size = len(event_file(desc, desc["races"], "career", False, version))
    r = {"race": compact(desc), "problems": stop, "notes": notes, "bytes": size, "code": encode(desc),
         "game": version, "master_mod": bool(mm)}
    text = "%s: %d race(s), %d opponents' cars, event file %s bytes." % (desc["name"], len(desc["races"]),
                                                                         len(desc["field"]["cars"]), format(size, ","))
    text += "".join("\n  problem: " + s for s in stop) + "".join("\n  note: " + s for s in notes)
    return r, text


def cmd_code(a):
    desc = load_arg(a.race)
    c = encode(desc)
    return {"code": c, "name": desc["name"]}, c


def cmd_open(a):
    desc = decode(a.race)
    text = race_json(desc)
    if a.out:
        write_file(a.out, text.encode("utf-8"))
        return {"race": compact(desc), "file": str(a.out)}, "%s: written to %s" % (desc["name"], a.out)
    return {"race": compact(desc)}, text.rstrip()


def cmd_xml(a):
    desc = load_arg(a.race)
    version = game_info(gt5_dir(a))[1]
    champ = False
    if a.place:
        pl, _ = places(gt5_dir(a))
        champ = next((p["championship"] for p in pl if p["place"] == a.place), False)
    data = event_file(desc, desc["races"][:1] if a.mygame else desc["races"], "mygame" if a.mygame else "career",
                      champ, version)
    if a.out:
        write_file(a.out, data)
        return {"file": str(a.out), "bytes": len(data)}, "written to %s (%s bytes)" % (a.out, format(len(data), ","))
    return {"xml": data.decode("utf-8")}, data.decode("utf-8")


def cmd_install(a):
    if not a.place:
        raise Fail("Name the place with --place (the list: race_maker.py places)")
    desc = load_arg(a.race)
    r = install(gt5_dir(a), desc, a.place, a.title_id, a.replace, a.force)
    return r, "Saved as the mod %s (place %d).\n%s" % (r["mod"], r["place"], "\n".join("  " + n for n in r["notes"]))


def cmd_mygame(a):
    desc = load_arg(a.race)
    r = mygame_install(gt5_dir(a), desc, a.force)
    return r, "Saved: %s.\n%s" % (", ".join(r["files"]), "\n".join("  " + n for n in r["notes"]))


def cmd_list(a):
    gt5 = gt5_dir(a)
    out = []
    for folder, m in race_mods(gt5).items():
        cr = m["custom_race"]
        name = (cr.get("race") or {}).get("name", folder)
        out.append({"kind": "mod", "name": name, "mod": folder, "place": cr.get("place"), "pack": cr.get("pack", "")})
    usr = game_info(gt5)[3]
    if usr:
        seen = {}
        for num, e in sorted(mygame_record(usr)["files"].items()):
            seen.setdefault(e.get("race", ""), []).append(num + ".xml")
        for who, files in seen.items():
            out.append({"kind": "mygame", "name": who, "files": files})
    lines = ["%d race(s) put in with the race maker:" % len(out)]
    for e in out:
        lines.append("  %s: %s" % (e["name"], ("mod %s, place %s" % (e["mod"], e["place"])) if e["kind"] == "mod"
                                   else "My Game " + ", ".join(e["files"])))
    return {"races": out}, "\n".join(lines)


def cmd_remove(a):
    gt5 = gt5_dir(a)
    who = a.race
    mods = race_mods(gt5)
    folder = who if who in mods else next((f for f, m in mods.items()
                                           if (m["custom_race"].get("race") or {}).get("name") == who), None)
    if not a.force and game_running():
        raise Fail("Close the game first", "game")
    if folder:
        import shutil
        shutil.rmtree(Path(gt5) / "mods" / folder)
        return {"removed": folder}, "Removed the mod %s: the game's own event is back from the next start." % folder
    usr = game_info(gt5)[3]
    if usr:
        gone, kept = mygame_remove(usr, who)
        if gone or kept:
            return {"removed": gone, "kept": kept}, "Removed %s from My Game%s." % (
                ", ".join(gone) or "nothing", (" (kept, changed since: %s)" % ", ".join(kept)) if kept else "")
    raise Fail("No race called %s was put in with this tool" % who, "none")


COMMANDS = {"tracks": cmd_tracks, "cars": cmd_cars, "places": cmd_places, "check": cmd_check, "code": cmd_code,
            "open": cmd_open, "xml": cmd_xml, "install": cmd_install, "mygame": cmd_mygame, "list": cmd_list,
            "remove": cmd_remove}


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("what", choices=sorted(COMMANDS))
    ap.add_argument("race", nargs="?", default="", help="a .gt5race file, a share code, or a race's name (remove)")
    ap.add_argument("--place", type=int)
    ap.add_argument("--out")
    ap.add_argument("--mygame", action="store_true")
    ap.add_argument("--gt5", default=str(ROOT))
    ap.add_argument("--title-id")
    ap.add_argument("--replace", action="store_true")
    ap.add_argument("--force", action="store_true")
    ap.add_argument("--json", action="store_true")
    a = ap.parse_args(argv)
    for s in (sys.stdout, sys.stderr):
        try:
            s.reconfigure(encoding="utf-8")
        except (AttributeError, ValueError):
            pass
    if a.what in ("check", "code", "open", "xml", "install", "mygame", "remove") and not a.race:
        text = "Name the race (a .gt5race file or a GT5R- code)"
        print(json.dumps({"ok": False, "why": "nothing", "text": text}) if a.json else text)
        return 1
    try:
        r, text = COMMANDS[a.what](a)
    except Fail as e:
        print(json.dumps({"ok": False, "why": e.why, "text": e.text}) if a.json else e.text)
        return 1
    except OSError as e:
        text = "A file couldn't be read or written (%s)" % (e.strerror or e)
        print(json.dumps({"ok": False, "why": "io", "text": text}) if a.json else text)
        return 1
    except Exception as e:       # never a bare traceback for the launcher: one line it can show
        text = "Something unexpected went wrong (%s: %s)" % (type(e).__name__, e)
        print(json.dumps({"ok": False, "why": "error", "text": text}) if a.json else text)
        return 1
    r["ok"] = True
    print(json.dumps(r, ensure_ascii=False) if a.json else text)
    return 0


if __name__ == "__main__":
    sys.exit(main())
