#!/usr/bin/env python3
r"""seasonal.py: GT5's Seasonal Events again, offline: packs of races written from the rules the original seasonal
events had (2010-2014, online only, gone since the servers closed), one pack a week on a rota, your results kept on
this PC, the pack's prize car as a gift in the save.

    ..\venv\Scripts\python.exe scripts\seasonal.py list
    ..\venv\Scripts\python.exe scripts\seasonal.py week
    ..\venv\Scripts\python.exe scripts\seasonal.py install classic-muscle-500
    ..\venv\Scripts\python.exe scripts\seasonal.py results
    ..\venv\Scripts\python.exe scripts\seasonal.py mark classic-muscle-500 2 won
    ..\venv\Scripts\python.exe scripts\seasonal.py claim classic-muscle-500
    ..\venv\Scripts\python.exe scripts\seasonal.py remove classic-muscle-500
    ..\venv\Scripts\python.exe scripts\seasonal.py build my-pack.txt [--out my-pack.json]

Commands:
  list        The packs in GT5\seasonal (*.txt), with the one of this week.
  week        This week's pack: the rota goes through the packs in name order, one a week (weeks from Monday),
              the same on every PC. --date YYYY-MM-DD for another week.
  show PACK   One pack: its races, rules, prize money and prize car, its sources and what the port chose itself.
  build FILE  Read a pack's text (below) and say what is wrong with it, or print it as JSON (--out writes it).
  install PACK  Put the pack's races in the game. On 2.x with the GT5 Master Mod: on GT Mode's own Seasonal Events
              page (seasonal_page.py). Otherwise each in place of an A-Spec event (race_maker.py install): places with the
              pack's number of races, not a championship, open at your A-Spec level, as few places as can be
              (--places 106,203 picks them yourself). Untick or remove the race-... mods and the game's events are
              back.
  remove PACK Its event on the page, or its mods.
  results     Per pack you put in: each race won or not (on the page: from the save's results for it; otherwise from
              the save's A-Spec results for its place, when the
              place's result changed after the install; or your own mark), your best lap on each race's track from
              GT5\laps\laps.txt since the install (written by the game with GT5_LAP_POST), and the prize car.
  mark PACK N won|clear   Mark race N of a pack as won by you (when the save can't say).
  claim PACK  When every race of the pack is won: its prize car as a Special Car Coupon in GT Mode's Gifts
              (save_edit.py add-car; the save is backed up first). Once per pack. On the page the game gives it itself.

Options: --gt5 DIR, --title-id ID, --json (the launcher's Seasonal Events window), --force (gt5.exe running).

Results are kept in .gt5\seasonal\results.json beside the GT5 folder: nothing is sent anywhere.

A pack's text (GT5\seasonal\<pack>.txt; "#" starts a note):

    pack: classic-muscle-500                 the pack's name: a-z, 0-9 and -
    title: 500PP Classic Muscle Car Championship
    ran: 2013-11                             when the original ran (for the record)
    source: https://...                      where the rules come from (as many lines as needed)
    rules: max_pp 500, max_power 420, tyres sports_medium, year_to 1980      race_maker.py's rules
    field: count 12, skill 100, grid back    race_maker.py's field (without the cars)
    cars: mustang_mach1_71 camaro_ss_69 ...  the opponents' cars
    options: catch_up no                     race_maker.py's options
    prize-car: gt40_race_69                  for winning every race (optional)
    choice: max_power, cars, prize 2-3       what the port chose itself: not from the sources
    note: ...

    race: grandvalley_east                   one block per race: the track's label
    laps: 5                                  (or minutes: 30)
    prize: 270,725 148,899 108,290           1st, 2nd, 3rd ... (the rest follow race_maker.py's curve)
    reverse: yes | weather: rain | time: 18:00 | start: rolling | experience: 5000    (as race_maker.py)

Lines for the page only (text, picture, background, number; a race's name and text) are in seasonal_page.py. The packs in
GT5\seasonal\page were written for the page: they are listed when the game has it, and aren't part of the rota.

What a pack may hold: the rules and numbers of an event (its cars' class, tracks, laps and prize money), never text,
pictures or files of the game or of anyone's page.
"""
import argparse
import datetime
import json
import os
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
sys.path.insert(0, str(HERE))
import race_maker as rm  # noqa: E402

FORMAT, VERSION = "gt5-seasonal", 1
PAGE_KEYS, PAGE_RACE_KEYS = {"text", "picture", "background", "number"}, {"name", "text"}
PACK_ID = re.compile(r"[a-z0-9][a-z0-9-]{0,39}")
ROTA_START = datetime.date(2026, 1, 5)          # a Monday: week 0 of the rota
TEXT_MAX = 64 << 10
PACK_KEYS = {"pack", "title", "ran", "source", "rules", "field", "cars", "options", "prize-car", "choice", "note",
             "author"}
RACE_KEYS = {"laps", "minutes", "prize", "reverse", "weather", "time", "start", "experience", "clock"}


class Fail(rm.Fail):
    pass


# ------------------------------------------------------------------ the pack's text
def _word(v, key, line):
    if v in ("yes", "on", "true"):
        return True
    if v in ("no", "off", "false"):
        return False
    try:
        return int(v.replace(",", ""))
    except ValueError:
        pass
    return v


def _pairs(v, key, line):
    """"max_pp 500, tyres sports_medium" -> {"max_pp": 500, "tyres": "sports_medium"}; lists stay lists."""
    out = {}
    for part in v.split(","):
        part = part.strip()
        if not part:
            continue
        w = part.split()
        if len(w) < 2:
            raise Fail("line %d: %s: \"%s\" needs a name and a value" % (line, key, part))
        if w[0] in ("countries", "cars"):
            out[w[0]] = w[1:]
        elif len(w) != 2:
            raise Fail("line %d: %s: \"%s\" has more than one value" % (line, key, part))
        else:
            out[w[0]] = _word(w[1], key, line)
    return out


def parse(text):
    """A pack's text -> the pack (dict), checked through race_maker's own checks."""
    if len(text) > TEXT_MAX:
        raise Fail("A pack's text is at most 64 KB")
    pack = {"sources": [], "choice": [], "races": []}
    race = None
    for n, raw in enumerate(text.lstrip("\ufeff").splitlines(), 1):
        line = re.sub(r"(^|\s)#.*$", "", raw).strip()
        if not line:
            continue
        m = re.fullmatch(r"([a-z][a-z-]*)\s*:\s*(.*)", line)
        if not m:
            raise Fail("line %d: \"%s\" is not \"name: value\"" % (n, line[:60]))
        key, v = m.group(1), m.group(2).strip()
        if key in (PAGE_KEYS if race is None else PAGE_RACE_KEYS):     # seasonal_page.py reads these
            continue
        if key == "race":
            race = {"track": v}
            pack["races"].append(race)
            continue
        if race is not None:
            if key not in RACE_KEYS:
                raise Fail("line %d: a race has no \"%s\" (it has %s)" % (n, key, ", ".join(sorted(RACE_KEYS))))
            if key in race:
                raise Fail("line %d: %s given twice for one race" % (n, key))
            if key == "prize":
                try:
                    race["prize"] = [int(x.replace(",", "")) for x in v.split()]
                except ValueError:
                    raise Fail("line %d: prize is amounts, 1st place first (270,725 148,899 ...)" % n)
            elif key in ("time", "weather", "start"):
                race[key] = v
            else:
                race[key] = _word(v, key, n)
            continue
        if key not in PACK_KEYS:
            raise Fail("line %d: a pack has no \"%s\" (it has %s)" % (n, key, ", ".join(sorted(PACK_KEYS))))
        if key == "source":
            if not re.fullmatch(r"https://[^\s\"<>]+", v):
                raise Fail("line %d: a source is one https:// address" % n)
            pack["sources"].append(v)
        elif key == "choice":
            pack["choice"] += [c.strip() for c in v.split(",") if c.strip()]
        elif key in pack:
            raise Fail("line %d: %s given twice" % (n, key))
        elif key in ("rules", "field", "options"):
            pack[key] = _pairs(v, key, n)
        elif key == "cars":
            pack["cars"] = v.split()
        else:
            pack[key] = v
    return check(pack)


def check(pack):
    """A pack (from parse, or its JSON) checked: -> the pack with "race" (race_maker's normalized description)."""
    pid = pack.get("pack") or pack.get("id")
    if not isinstance(pid, str) or not PACK_ID.fullmatch(pid):
        raise Fail("The pack needs a name (pack: a-z, 0-9 and -, up to 40)")
    title = rm._text(pack.get("title"), "title", rm.NAME_MAX)
    if not title:
        raise Fail("The pack needs a title")
    if not pack.get("races"):
        raise Fail("The pack has no races (race: <track> starts one)")
    field = dict(pack.get("field") or {})
    if pack.get("cars"):
        field["cars"] = pack["cars"]
    desc = {"format": rm.FORMAT, "version": rm.VERSION, "name": title, "author": pack.get("author") or "",
            "note": pack.get("note") or "", "races": pack["races"], "field": field,
            "rules": pack.get("rules") or {}, "options": pack.get("options") or {}}
    try:
        desc = rm.normalize(desc)
    except rm.Fail as e:
        raise Fail(e.text)
    prize_car = pack.get("prize-car", pack.get("prize_car")) or ""
    if prize_car and not rm.LABEL.fullmatch(prize_car):
        raise Fail("prize-car is a car label")
    ran = rm._text(pack.get("ran"), "ran", 20)
    for s in pack.get("sources") or []:
        if not isinstance(s, str) or not s.startswith("https://"):
            raise Fail("a source is an https:// address")
    return {"format": FORMAT, "version": VERSION, "id": pid, "title": title, "ran": ran,
            "sources": list(pack.get("sources") or []), "choice": list(pack.get("choice") or []),
            "prize_car": prize_car, "race": desc}


def to_text(p):
    """A pack back to its text (the launcher's 'save as a pack' and the round trip of the tests)."""
    d = p["race"]
    L = ["pack: " + p["id"], "title: " + p["title"]]
    if p["ran"]:
        L.append("ran: " + p["ran"])
    L += ["source: " + s for s in p["sources"]]
    pairs = lambda part: ", ".join("%s %s" % (k, " ".join(v) if isinstance(v, list) else
                                              ("yes" if v is True else "no" if v is False else v))
                                   for k, v in d[part].items() if v != rm.DEFAULTS[part][k] and k != "cars")
    if pairs("rules") or d["rules"]["cars"]:
        extra = ("cars " + " ".join(d["rules"]["cars"])) if d["rules"]["cars"] else ""
        L.append("rules: " + ", ".join(x for x in (pairs("rules"), extra) if x))
    if pairs("field"):
        L.append("field: " + pairs("field"))
    L.append("cars: " + " ".join(d["field"]["cars"]))
    if pairs("options"):
        L.append("options: " + pairs("options"))
    if p["prize_car"]:
        L.append("prize-car: " + p["prize_car"])
    if p["choice"]:
        L.append("choice: " + ", ".join(p["choice"]))
    if d["note"]:
        L.append("note: " + d["note"])
    for r in d["races"]:
        L += ["", "race: " + r["track"]]
        for k in ("laps", "minutes", "reverse", "weather", "time", "clock", "start", "experience"):
            if r[k] != rm.DEFAULTS["race"][k]:
                L.append("%s: %s" % (k, "yes" if r[k] is True else r[k]))
        if r["prize"]:
            L.append("prize: " + " ".join(format(x, ",") for x in r["prize"]))
    return "\n".join(L) + "\n"


# ------------------------------------------------------------------ the packs here, the rota
def pack_dir(gt5):
    return Path(gt5) / "seasonal"


def has_page(gt5):
    """The game's own Seasonal Events page reads a folder: 2.x with the Master Mod."""
    _, version, mm, usr = rm.game_info(gt5)
    return bool(mm and usr and version >= "02")


def load_packs(gt5):
    """{id: pack} of GT5\\seasonal\\*.txt, with the page's own where the game has it, and [(file, problem)] for the
    ones that can't be read."""
    out, bad = {}, []
    d = pack_dir(gt5)
    files = sorted(d.glob("*.txt")) if d.is_dir() else []
    if files and has_page(gt5):
        files += sorted((d / "page").glob("*.txt"))
    for f in files:
        if f.name.lower() == "readme.txt":     # the folder's own words, not a pack
            continue
        try:
            if f.stat().st_size > 4 * TEXT_MAX:   # not read whole: a pack is a page of text
                raise Fail("A pack's text is at most 64 KB")
            p = parse(f.read_text(encoding="utf-8-sig"))
        except (OSError, UnicodeDecodeError) as e:
            bad.append((f.name, str(e)))
            continue
        except rm.Fail as e:
            bad.append((f.name, e.text))
            continue
        p["file"] = f.relative_to(d).as_posix()
        out.setdefault(p["id"], p)
    return out, bad


def week_of(day):
    return (day - ROTA_START).days // 7


def week_pack(packs, day):
    """(pack id, the week's Monday, the next Monday) of the rota for that day; None without packs."""
    ids = sorted(k for k, p in packs.items() if not p.get("file", "").startswith("page/"))
    if not ids:
        return None
    w = week_of(day)
    monday = ROTA_START + datetime.timedelta(days=7 * w)
    return ids[w % len(ids)], monday, monday + datetime.timedelta(days=7)


def get_pack(gt5, pid):
    packs, _ = load_packs(gt5)
    if pid in packs:
        return packs[pid]
    p = Path(pid)
    if p.suffix.lower() == ".txt" and p.is_file():
        return parse(p.read_text(encoding="utf-8-sig"))
    raise Fail("There is no pack %s in GT5\\seasonal (the list: seasonal.py list)" % pid, "none")


# ------------------------------------------------------------------ results on this PC
def results_path(gt5):
    return Path(gt5).resolve().parent / ".gt5" / "seasonal" / "results.json"


def load_results(gt5):
    try:
        r = json.loads(results_path(gt5).read_text(encoding="utf-8"))
        if isinstance(r, dict) and isinstance(r.get("packs"), dict):
            return r
    except (OSError, ValueError):
        pass
    return {"format": "gt5-seasonal-results", "packs": {}}


def save_results(gt5, r):
    rm.write_file(results_path(gt5), (json.dumps(r, indent=1, ensure_ascii=False) + "\n").encode("utf-8"))


def place_results(gt5, title):
    """{place: {race: result}} of the save's t_aspec_race (result -1 = not done), or None."""
    try:
        import save_edit
        _, game, _ = save_edit.save_folders(gt5, title or None)
        _, _, d = save_edit.open_copy(game)
        try:
            rows = d.con.execute("SELECT event_id, result FROM t_aspec_race").fetchall()
        finally:
            d.close()
    except Exception:
        return None
    out = {}
    for eid, res in rows:
        out.setdefault(str(int(eid) // 100), {})[str(int(eid) % 100)] = int(res if res is not None else -1)
    return out


def page_results(gt5, title):
    """{event id: result} of the save's t_seasonal_event (the events of the game's own page; 0 = won), or {}."""
    try:
        import save_edit
        _, game, _ = save_edit.save_folders(gt5, title or None)
        _, _, d = save_edit.open_copy(game)
        try:
            return {int(k): int(v if v is not None else -1)
                    for k, v in d.con.execute("SELECT event_id, result FROM t_seasonal_event")}
        finally:
            d.close()
    except Exception:
        return {}


def aspec_level(gt5, title):
    try:
        import save_edit
        _, game, _ = save_edit.save_folders(gt5, title or None)
        raw, spans = save_edit.read_file(game)
        return int(save_edit.values(raw, spans)["aspec_level"])
    except Exception:
        return None


def laps(gt5):
    """[(utc time text, ms, course code)] of GT5\\laps\\laps.txt (the game writes it with GT5_LAP_POST)."""
    out = []
    try:
        text = (Path(gt5) / "laps" / "laps.txt").read_text(encoding="utf-8", errors="replace")
    except OSError:
        return out
    for line in text.splitlines():
        p = line.split("\t")
        if len(p) < 3 or not p[1].isdigit():
            continue
        kv = dict(x.split("=", 1) for x in p[2:] if "=" in x)
        if kv.get("ai") == "1":        # the autopilot drove part of it: not the player's lap
            continue
        if kv.get("course", "").lstrip("-").isdigit():
            out.append((p[0], int(p[1]), int(kv["course"])))
    return out


def course_codes(gt5, title):
    """{course code: (label, reverse)} from the save's course table."""
    out = {}
    for r in rm.course_rows(gt5, title):
        if isinstance(r.get("code"), int):
            out[r["code"]] = (rm.track_label(str(r.get("map") or ""), str(r.get("name") or "")), bool(r.get("is_reverse")))
    return out


# ------------------------------------------------------------------ putting a pack in the game
def plan_places(n, place_list, level, taken):
    """Group sizes for n races over the free, non-championship places open at this level: the fewest places, the
    lowest levels first. -> [place, ...] (their race counts add up to n) or None."""
    free = [p for p in place_list if not p["championship"] and p["place"] not in taken
            and (level is None or p["level"] <= level)]
    free.sort(key=lambda p: (p["level"], p["place"]))
    best = None

    def go(left, start, chosen):
        nonlocal best
        if left == 0:
            if best is None or len(chosen) < len(best) or (len(chosen) == len(best) and
                                                           sum(p["level"] for p in chosen) < sum(p["level"] for p in best)):
                best = list(chosen)
            return
        if best is not None and len(chosen) + 1 > len(best):
            return
        for i in range(start, len(free)):
            p = free[i]
            if p["races"] <= left:
                chosen.append(p)
                go(left - p["races"], i + 1, chosen)
                chosen.pop()

    go(n, 0, [])
    return best


def of_pack(pk, pid, others=()):
    """A race mod's "pack" belongs to pack pid: pid itself (one place) or pid-1, pid-2 ... (several places); not
    another pack's own id that happens to look like that (packs "gt" and "gt-500")."""
    pk = pk if isinstance(pk, str) else ""
    return pk == pid or (pk not in others and re.fullmatch(re.escape(pid) + r"-\d+", pk) is not None)


def install(gt5, pid, places_wanted=None, title=None, force=False):
    p = get_pack(gt5, pid)
    if not force and rm.game_running():
        raise Fail("Close the game first: a new event file is read at the next start", "game")
    d = p["race"]
    tid, version, mm, usr = rm.game_info(gt5)
    res = load_results(gt5)
    entry = {"title": p["title"], "races": len(d["races"]), "installed": datetime.datetime.now().strftime("%Y-%m-%d %H:%M"),
             "where": [], "won": {}, "claimed": False, "laps_from": datetime.datetime.now(datetime.timezone.utc).strftime("%Y-%m-%dT%H:%M:%SZ")}
    old = res["packs"].get(p["id"])
    if old:
        entry["won"], entry["claimed"] = old.get("won", {}), old.get("claimed", False)
    notes = []
    others = set(res["packs"]) - {p["id"]}
    if not places_wanted and has_page(gt5):
        import seasonal_page
        r, _ = seasonal_page.add(gt5, str(pack_dir(gt5) / p["file"]) if p.get("file") else pid, force=force)
        take_out(gt5, p["id"], others)               # an earlier version put it in My Game or in A-Spec places
        entry["where"] = [{"page": seasonal_page.race_id(r["number"], i), "race": i} for i in range(1, len(d["races"]) + 1)]
        notes += r["notes"]
    else:
        plist, _ = rm.places(gt5)
        byno = {x["place"]: x for x in plist}
        mods = rm.race_mods(gt5)
        own = {f for f, m in mods.items() if of_pack(m["custom_race"].get("pack", ""), p["id"], others)}
        # free: not another race's place (this pack's own places are free again: it is put in anew), and not a
        # place whose event file another mod's files folder replaces (rm.install would refuse it half-way)
        taken = {m["custom_race"].get("place") for f, m in mods.items() if f not in own}
        replaced = set()
        md = Path(gt5) / "mods"
        for mj in (md.glob("*/mod.json") if md.is_dir() else []):
            if mj.parent.name not in own:
                replaced |= rm.mod_files(mj.parent)
        taken |= {x["place"] for x in plist if "textdata/gt5/aspec_race/r%d.xml" % x["file"] in replaced}
        if places_wanted:
            chosen = []
            for no in places_wanted:
                if no not in byno:
                    raise Fail("There is no A-Spec place %s" % no)
                chosen.append(byno[no])
            if sum(x["races"] for x in chosen) != len(d["races"]):
                raise Fail("Those places have %d races together; the pack has %d" % (
                    sum(x["races"] for x in chosen), len(d["races"])))
        else:
            level = aspec_level(gt5, title or tid)
            chosen = plan_places(len(d["races"]), plist, level, taken)
            if not chosen:
                raise Fail("No free A-Spec places at your level add up to %d races: pick them with --places, or "
                           "remove another race first" % len(d["races"]), "places")
        remove(gt5, p["id"], force, keep_results=True)
        rows = place_results(gt5, title or tid) or {}
        k = 0
        try:
            for i, pl in enumerate(chosen, 1):
                part = dict(d)
                part["races"] = d["races"][k:k + pl["races"]]
                part["name"] = p["title"] if len(chosen) == 1 else "%s %d" % (p["title"][:rm.NAME_MAX - 3], i)
                r = rm.install(gt5, part, pl["place"], title, True, force, pack="%s-%d" % (p["id"], i)
                               if len(chosen) > 1 else p["id"])
                for j in range(pl["races"]):
                    entry["where"].append({"place": pl["place"], "place_race": j + 1, "race": k + j + 1,
                                           "mod": r["mod"], "before": rows.get(str(pl["place"]), {}).get(str(j + 1))})
                notes += [n for n in r["notes"] if n not in notes]
                k += pl["races"]
        except Exception:
            # a place refused half-way: the places already written come out again, so no part of the pack stays
            # in the game without the window knowing (its "Take it out" goes by results.json)
            try:
                remove(gt5, p["id"], True)
            except Exception:
                pass
            raise
    res["packs"][p["id"]] = entry
    save_results(gt5, res)
    return {"pack": p["id"], "where": entry["where"], "notes": notes}


def take_out(gt5, pid, others):
    """A pack's race mods and My Game files. -> what went."""
    import shutil
    gone = []
    for folder, m in rm.race_mods(gt5).items():
        if of_pack(m["custom_race"].get("pack", ""), pid, others):
            shutil.rmtree(Path(gt5) / "mods" / folder)
            gone.append(folder)
    usr = rm.game_info(gt5)[3]
    if usr:
        g, _ = rm.mygame_remove(usr, pid)
        gone += g
    return gone


def remove(gt5, pid, force=False, keep_results=False):
    """Take a pack out: off the page, its mods, My Game files. -> what went."""
    import seasonal_page
    if not force and rm.game_running():        # before any file goes
        raise Fail("Close the game first", "game")
    gone = take_out(gt5, pid, set(load_results(gt5)["packs"]) - {pid}) + seasonal_page.take_off(gt5, pid)
    if not keep_results:
        res = load_results(gt5)
        if pid in res["packs"]:
            res["packs"][pid]["where"] = []
            save_results(gt5, res)
    return gone


def status(gt5, title=None):
    """Every pack put in: per race won or not, and the best lap on its track since the install."""
    packs, _ = load_packs(gt5)
    res = load_results(gt5)
    tid = rm.game_info(gt5)[0]
    rows = place_results(gt5, title or tid)
    page = page_results(gt5, title or tid)
    codes = course_codes(gt5, title or tid)
    lap_list = laps(gt5)
    out = []
    for pid, e in sorted(res["packs"].items()):
        p = packs.get(pid)
        races = p["race"]["races"] if p else []
        won = dict(e.get("won") or {})
        for w in e.get("where", []):
            if page.get(w.get("page")) == 0:
                won[str(w["race"])] = "save"
            if "place" in w and rows is not None:
                now = rows.get(str(w["place"]), {}).get(str(w["place_race"]))
                if now is not None and now != w.get("before") and now == 0:
                    won[str(w["race"])] = "save"
        lst = []
        for i, r in enumerate(races, 1):
            label = ("r_" if r["reverse"] else "") + r["track"]
            best = None
            for when, ms, code in lap_list:
                lab, rev = codes.get(code, ("", False))
                if (("r_" if rev else "") + lab) == label and when >= e.get("laps_from", ""):
                    best = ms if best is None else min(best, ms)
            lst.append({"race": i, "track": r["track"], "reverse": r["reverse"], "name": rm.track_name(r["track"]),
                        "won": str(i) in won, "won_by": won.get(str(i), ""), "best_lap_ms": best})
        all_won = bool(lst) and all(x["won"] for x in lst)
        out.append({"pack": pid, "title": e.get("title", pid), "in_game": bool(e.get("where")), "races": lst,
                    "page": any("page" in w for w in e.get("where", [])),
                    "all_won": all_won, "prize_car": p["prize_car"] if p else "", "claimed": e.get("claimed", False)})
    return out


def lap_text(ms):
    if not ms:
        return "-"
    m, s = divmod(ms, 60000)
    return "%d:%06.3f" % (m, s / 1000.0)


# ------------------------------------------------------------------ commands
def gt5_dir(a):
    return Path(a.gt5 if a.gt5 else ROOT)


def pack_summary(p, this_week=""):
    d = p["race"]
    return {"id": p["id"], "title": p["title"], "ran": p["ran"], "races": len(d["races"]),
            "tracks": [rm.track_name(r["track"]) + (" (reverse)" if r["reverse"] else "") for r in d["races"]],
            "prize_car": p["prize_car"], "this_week": p["id"] == this_week, "file": p.get("file", ""),
            "rules": {k: v for k, v in d["rules"].items() if v != rm.DEFAULTS["rules"][k]}, "cars": d["field"]["cars"], "count": d["field"]["count"],
            "list": [{"track": r["track"], "name": rm.track_name(r["track"]), "reverse": r["reverse"], "laps": r["laps"], "minutes": r["minutes"],
                      "rain": r["weather"] == "rain", "prize": r["prize"][0] if r["prize"] else 0} for r in d["races"]]}


def cmd_list(a):
    packs, bad = load_packs(gt5_dir(a))
    wk = week_pack(packs, datetime.date.today())
    this = wk[0] if wk else ""
    r = {"packs": [pack_summary(p, this) for _, p in sorted(packs.items())], "problems": [{"file": f, "text": t} for f, t in bad],
         "this_week": this, "until": wk[2].isoformat() if wk else ""}
    lines = ["%d pack(s) in GT5\\seasonal:" % len(packs)]
    for s in r["packs"]:
        lines.append("  %s%s: %s (%d races)" % ("* " if s["this_week"] else "  ", s["id"], s["title"], s["races"]))
    lines += ["  %s can't be read: %s" % (f, t) for f, t in bad]
    return r, "\n".join(lines)


def cmd_week(a):
    packs, _ = load_packs(gt5_dir(a))
    day = datetime.date.fromisoformat(a.date) if a.date else datetime.date.today()
    wk = week_pack(packs, day)
    if not wk:
        raise Fail("There are no packs in GT5\\seasonal", "none")
    pid, mon, nxt = wk
    return ({"pack": pack_summary(packs[pid], pid), "from": mon.isoformat(), "until": nxt.isoformat(),
             "week": week_of(day)},
            "This week (%s to %s): %s" % (mon.isoformat(), (nxt - datetime.timedelta(days=1)).isoformat(),
                                          packs[pid]["title"]))


def cmd_show(a):
    p = get_pack(gt5_dir(a), a.pack)
    d = p["race"]
    lines = [p["title"] + (" (first ran %s)" % p["ran"] if p["ran"] else "")]
    for i, r in enumerate(d["races"], 1):
        lines.append("  %d. %s%s, %s; 1st %s Cr." % (i, rm.track_name(r["track"]), " reverse" if r["reverse"] else "",
                     ("%d laps" % r["laps"]) if r["laps"] else ("%d minutes" % r["minutes"]),
                     format(r["prize"][0], ",") if r["prize"] else "-"))
    lines.append("  rules: " + ", ".join("%s %s" % (k, v) for k, v in d["rules"].items() if v != rm.DEFAULTS["rules"][k]))
    if p["prize_car"]:
        lines.append("  prize car for winning every race: " + p["prize_car"])
    lines += ["  source: " + s for s in p["sources"]]
    if p["choice"]:
        lines.append("  chosen by the port (not from the sources): " + ", ".join(p["choice"]))
    out = dict(p)
    out["race"] = rm.compact(d)
    return out, "\n".join(lines)


def cmd_build(a):
    text = Path(a.pack).read_text(encoding="utf-8-sig")
    p = parse(text)
    if a.out:
        rm.write_file(a.out, (json.dumps(p, indent=1, ensure_ascii=False) + "\n").encode("utf-8"))
        return {"pack": p["id"], "file": a.out}, "%s: fine, written to %s" % (p["id"], a.out)
    return p, json.dumps(p, indent=1, ensure_ascii=False)


def cmd_install(a):
    wanted = [int(x) for x in re.findall(r"\d+", a.places)] if a.places else None
    r = install(gt5_dir(a), a.pack, wanted, a.title_id, a.force)
    where = ", ".join("place %d" % w["place"] for w in r["where"] if "place" in w) or "GT Mode > Seasonal Events"
    return r, "%s is in the game from the next start (%s).\n%s" % (a.pack, where, "\n".join("  " + n for n in r["notes"]))


def cmd_remove(a):
    gone = remove(gt5_dir(a), a.pack, a.force)
    if not gone:
        raise Fail("%s isn't in the game" % a.pack, "none")
    return {"removed": gone}, "Removed: %s. The game's own events are back from the next start." % ", ".join(gone)


def cmd_results(a):
    st = status(gt5_dir(a), a.title_id)
    lines = []
    for s in st:
        lines.append("%s%s" % (s["title"], "" if s["in_game"] else " (not in the game now)"))
        for r in s["races"]:
            lines.append("  %d. %-32s %-4s best lap %s" % (r["race"], r["name"] + (" reverse" if r["reverse"] else ""),
                                                          "won" if r["won"] else "", lap_text(r["best_lap_ms"])))
        if s["prize_car"]:
            lines.append("  prize car %s: %s" % (s["prize_car"], "given" if s["claimed"] else
                                                 "yours to claim" if s["all_won"] else "win every race first"))
    return {"packs": st}, "\n".join(lines) or "No pack has been put in the game yet."


def cmd_mark(a):
    gt5 = gt5_dir(a)
    res = load_results(gt5)
    e = res["packs"].get(a.pack)
    if e is None:
        raise Fail("%s hasn't been put in the game" % a.pack, "none")
    if not a.race.isdigit() or not 1 <= int(a.race) <= int(e.get("races", 0)):
        raise Fail("Race is a number from 1 to %s" % e.get("races", 0))
    won = e.setdefault("won", {})
    if a.state == "won":
        won[a.race] = "you"
    else:
        won.pop(a.race, None)
    save_results(gt5, res)
    return {"pack": a.pack, "race": int(a.race), "won": a.state == "won"}, "Saved."


def cmd_claim(a):
    gt5 = gt5_dir(a)
    st = {s["pack"]: s for s in status(gt5, a.title_id)}
    s = st.get(a.pack)
    if s is None:
        raise Fail("%s hasn't been put in the game" % a.pack, "none")
    if not s["prize_car"]:
        raise Fail("%s has no prize car" % a.pack, "nocar")
    if s["claimed"]:
        raise Fail("The prize car of %s has been given already" % a.pack, "claimed")
    if s["page"]:
        raise Fail("The game gives this one itself, once every race is won", "page")
    if not s["all_won"]:
        raise Fail("Win every race of %s first" % a.pack, "notyet")
    import save_edit
    ns = argparse.Namespace(label=s["prize_car"], count=1, gt5=str(gt5), title_id=a.title_id, force=a.force)
    try:
        r, text = save_edit.cmd_add_car(ns)
    except save_edit.Fail as e:
        raise Fail("The prize car couldn't be given: %s" % e.text, e.why)
    res = load_results(gt5)
    res["packs"][a.pack]["claimed"] = True
    save_results(gt5, res)
    return {"pack": a.pack, "car": s["prize_car"], "backup": r.get("backup", "")}, text


COMMANDS = {"list": cmd_list, "week": cmd_week, "show": cmd_show, "build": cmd_build, "install": cmd_install,
            "remove": cmd_remove, "results": cmd_results, "mark": cmd_mark, "claim": cmd_claim}


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("what", choices=sorted(COMMANDS))
    ap.add_argument("pack", nargs="?", default="")
    ap.add_argument("race", nargs="?", default="")
    ap.add_argument("state", nargs="?", default="", choices=["", "won", "clear"])
    ap.add_argument("--places")
    ap.add_argument("--date")
    ap.add_argument("--out")
    ap.add_argument("--gt5", default=str(ROOT))
    ap.add_argument("--title-id")
    ap.add_argument("--force", action="store_true")
    ap.add_argument("--json", action="store_true")
    a = ap.parse_args(argv)
    for s in (sys.stdout, sys.stderr):
        try:
            s.reconfigure(encoding="utf-8")
        except (AttributeError, ValueError):
            pass
    if a.what in ("show", "build", "install", "remove", "mark", "claim") and not a.pack:
        text = "Name the pack"
        print(json.dumps({"ok": False, "why": "nothing", "text": text}) if a.json else text)
        return 1
    if a.what == "mark" and (not a.race or not a.state):
        text = "mark PACK N won|clear"
        print(json.dumps({"ok": False, "why": "nothing", "text": text}) if a.json else text)
        return 1
    try:
        r, text = COMMANDS[a.what](a)
    except rm.Fail as e:
        print(json.dumps({"ok": False, "why": e.why, "text": e.text}) if a.json else e.text)
        return 1
    except (OSError, ValueError) as e:
        text = "That didn't work (%s)" % (getattr(e, "strerror", None) or e)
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
