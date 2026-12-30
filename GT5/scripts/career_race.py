#!/usr/bin/env python3
r"""career_race.py: races that follow one another in GT Mode: rivals, a run with one car, the Nurburgring in traffic.

    ..\venv\Scripts\python.exe scripts\career_race.py rivals show|on|off|new|claim [N]
    ..\venv\Scripts\python.exe scripts\career_race.py run show|on|off|new --car ID
    ..\venv\Scripts\python.exe scripts\career_race.py traffic show|on|off|set [--cars light|medium|heavy] [--time day|evening|night]

rivals   Twelve drivers (career_rivals.py), weak to strong, each in a car they like out of the game's own list, each with their own way
         to brake and to corner, and with a line before the race and after it (<kind>\say.txt, shown in the game). Beaten once, a
         rival's car can be claimed: a Special Car Coupon in the save's Gifts (save_edit.py add-car: it keeps a backup first).
run      Ten races with one car of the garage, each against stronger cars. Anything but a win starts the run at its first race
         again, and so does leaving a race or starting it again. The longest row of wins is kept.
traffic  One lap of the Nordschleife with 7, 11 or 15 slow cars on the way.

The race that is next stands behind the game's own races of the first A-Spec event (Sunday Cup), as long as its kind is on. The
game reads the files made here when it opens that event (src\gt5_career.cpp) and writes to GT5\career\results.txt who began and who
won; follow() below and career::next() there answer the same from that log. Nothing of the game's own files is replaced and no
result of its own races changes.

GT5\career:  events.txt (the kinds that are on), results.txt, <kind>\state.json (this ladder, run or traffic), <kind>\NN.xml,
             <kind>\say.txt (what is said in a race).
"""
import argparse
import json
import random
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import career_rivals as people   # noqa: E402
import race_maker as rm      # noqa: E402

KINDS = ("rivals", "run", "traffic")

RIVALS = people.RIVALS       # invented names, weak to strong
STRENGTH = (110, 125, 145, 165, 190, 215, 245, 280, 320, 380, 450, 550)          # PS for each 1000 kg
LIMIT_FROM = (140, 150, 170, 190, 220, 250)     # PS the player may have at least: a first garage has nothing under 100
RIVAL_TYRES = ("sports_hard",) * 7 + ("sports_soft",) * 2 + ("",) * 3            # the softest the player may have: what cars are sold with, first

RUN_TRACKS = [("autumn", 3), ("tsukuba", 4), ("suzuka_east", 4), ("grandvalley_east", 3), ("deepforest", 3), ("laguna", 3),
              ("trialmt", 3), ("rome", 3), ("monza", 2), ("grandvalley", 2), ("suzuka", 2), ("eiger_short", 3), ("madrid", 3),
              ("london", 4), ("cape_ring_north", 3), ("cape_ring_south", 3), ("highspeedring", 3), ("route5", 3), ("akasaka", 3),
              ("new_fisco", 2)]
RUN_FIELD = (0.70, 0.76, 0.82, 0.88, 0.94, 1.0, 1.05, 1.10, 1.16, 1.22)            # the opponents' strength against the car's
RUN_PRIZE = (3000, 4000, 6000, 8000, 11000, 15000, 20000, 28000, 40000, 60000)

TRAFFIC = {"light": 7, "medium": 11, "heavy": 15}
TIMES = {"day": ("nurburgring", "12:00"), "evening": ("nurburgring_daynight", "19:00"), "night": ("nurburgring_daynight", "23:30")}


class Fail(rm.Fail):
    pass


# ------------------------------------------------------------------ the log, by the same rules as gt5_career.h
def folder(gt5):
    return Path(gt5) / "career"


def entries(gt5):
    """[{"at", "kind", "gen", "step", "end", "pos", "cars", "ms", "ai", "session"}] of results.txt."""
    try:
        text = (folder(gt5) / "results.txt").read_text(encoding="utf-8", errors="replace")
    except OSError:
        return []
    out = []
    for line in text.splitlines():
        p = line.split("\t")
        if len(p) < 5 or p[1] not in KINDS or not p[2].isdigit() or not p[3].isdigit() or p[4] not in ("start", "end"):
            continue
        kv = dict(x.split("=", 1) for x in p[5:] if "=" in x)
        num = lambda k: int(kv[k]) if kv.get(k, "").isdigit() else 0
        out.append({"at": p[0], "kind": p[1], "gen": int(p[2]), "step": int(p[3]), "end": p[4] == "end", "pos": num("pos"),
                    "cars": num("cars"), "ms": num("ms"), "ai": kv.get("ai") == "1", "session": num("s")})
    return out


def won(e):
    return e["end"] and e["pos"] == 1 and not e["ai"]


def follow(kind, gen, steps, log, session=0):
    """What the log says of one ladder or run: {"next" (0 = none left), "won": {step}, "best": the longest row of wins}. session:
    the running game's, whose race begun and not ended is lost (the game asks with it; here it isn't running)."""
    wins, step, best, is_open = set(), 1, 0, None
    for e in log:
        if e["kind"] != kind or e["gen"] != gen or not 1 <= e["step"] <= steps:
            continue
        if won(e):
            wins.add(e["step"])
        if kind == "rivals":
            continue
        if is_open == e["session"] and (not e["end"] or e["step"] != step):       # that one was left
            step, is_open = 1, None
        if e["step"] != step:
            continue
        if not e["end"]:
            is_open = e["session"]
        else:
            is_open = None
            if won(e):
                best = max(best, step)
                step = 1 if step == steps else step + 1
            else:
                step = 1
    if kind == "rivals":
        step = next((i for i in range(1, steps + 1) if i not in wins), 0)
    elif kind == "traffic" or is_open == session:
        step = 1
    return {"next": step, "won": wins, "best": best}


# ------------------------------------------------------------------ what is on
def load(gt5, kind):
    try:
        s = json.loads((folder(gt5) / kind / "state.json").read_text(encoding="utf-8"))
        return s if isinstance(s, dict) and isinstance(s.get("gen"), int) else None
    except (OSError, ValueError):
        return None


def save(gt5, kind, state):
    rm.write_file(folder(gt5) / kind / "state.json", (json.dumps(state, indent=1, ensure_ascii=False) + "\n").encode("utf-8"))


def kinds_on(gt5):
    """{kind: (gen, races)} of events.txt."""
    out = {}
    try:
        for line in (folder(gt5) / "events.txt").read_text(encoding="utf-8", errors="replace").splitlines():
            p = line.split()
            if len(p) >= 3 and p[0] in KINDS and p[1].isdigit() and p[2].isdigit():
                out[p[0]] = (int(p[1]), int(p[2]))
    except OSError:
        pass
    return out


def switch(gt5, kind, gen=0, steps=0):
    on = kinds_on(gt5)
    on.pop(kind, None)
    if gen:
        on[kind] = (gen, steps)
    path = folder(gt5) / "events.txt"
    if not on:
        if path.exists():
            path.unlink()
        return
    text = "".join("%s %d %d\n" % (k, *on[k]) for k in KINDS if k in on)
    rm.write_file(path, text.encode("ascii"))


# ------------------------------------------------------------------ the cars
def strength(c):
    return c["power"] * 1000.0 / c["weight"]


def car_list(gt5, title, prizes=False):
    """The cars with power and weight, weakest first; prizes: only the ones a coupon can give."""
    cars, _ = rm.cars(gt5)
    cars = [c for c in cars if c["power"] > 0 and c["weight"] > 300 and not c["label"].startswith("gt5_") and "kart" not in c["label"]]
    if prizes and cars:
        import save_edit
        try:
            tid, _, _ = save_edit.save_folders(str(gt5), title or None)
            can = save_edit.game_cars(str(gt5), tid)[0]
        except save_edit.Fail as e:
            raise Fail(e.text, e.why)
        cars = [c for c in cars if c["label"] in can]
    if len(cars) < 40:
        raise Fail("The game has not written its list of cars yet: start it once", "cars")
    return sorted(cars, key=lambda c: (strength(c), c["label"]))


def near(cars, want, most=1.12, least=8):
    """The cars about as strong as `want`: within `most`, else the `least` nearest."""
    pick = [c for c in cars if want / most <= strength(c) <= want * most]
    return pick if len(pick) >= least else sorted(cars, key=lambda c: abs(strength(c) - want))[:least]


def known_tracks(gt5, title, wanted):
    have = {t["label"] for t in rm.tracks(gt5, title)[0]}
    return [w for w in wanted if w[0] in have]


# ------------------------------------------------------------------ the race files
def event(name, track, laps, cars, count, skill, prize, mark, time="12:00", rules=None, entries=None, start=None, catch_up=False, grid=None):
    """One <event> as text. entries: the grid's own <entry> blocks instead of a field the game draws from `cars`."""
    desc = rm.normalize({"format": rm.FORMAT, "version": rm.VERSION, "name": name,
                         "races": [{"track": track, "laps": laps, "time": time, "prize": prize}],
                         "field": {"cars": cars[:rm.MAX_CARS], "count": min(count, 12), "skill": skill},
                         "rules": rules or {}, "options": {"catch_up": catch_up}})
    L = rm.event_lines(desc, desc["races"][0], "career", "01.00")

    def put(tag, value):
        at = [i for i, x in enumerate(L) if x.startswith("<%s value=" % tag) and i > L.index("<race>")]
        if len(at) != 1:
            raise Fail("the race could not be made (%s)" % tag, "error")
        L[at[0]] = '<%s value="%s" />' % (tag, value)
    for tag, sec in zip(("weather_total_sec", "weather_rate_sec1", "weather_rate_sec2"), mark):
        put(tag, sec)
    put("bspec_type", "ONLY_A")
    if entries:
        a, b = L.index("<entry_set>"), L.index("</entry_set>")
        L[a + 1:b] = ["<entry_generate>"] + ['<%s value="%d" />' % (t, skill) for t in ("ai_skill", "ai_skill_breaking", "ai_skill_cornering")] + \
                     ['<entry_num value="0" />', '<generate_type value="NONE" />', "</entry_generate>"] + entries
        put("entry_max", count)
        put("racers_max", count)
    if start:
        put("start_type", start)
    if grid:                                                             # the entries' numbers, from the first place on
        i = next(i for i, x in enumerate(L) if x.startswith("<grid_sort_type "))
        L[i:i] = ["<grid_list>"] + ['<grid value="%d" />' % n for n in grid] + ["</grid_list>"]
    return "\r\n".join(L) + "\r\n"


def entry(player, car="", at=None, speed=0, driver=None, group=0):
    """driver: (name, how well it brakes, how well it corners) of one of our own; without it the game draws one, with entry_generate's skill. (The game takes the name from
    driver_parameter; driver_name alone does nothing for a computer driver.) The player's entry has to be the FIRST of a grid: the game's script
    (execute_common) goes through the entries for the player's car, takes the first other one for proof that there is one, and the race
    then stops with "Array index out of range" (seen on 2.11). Who stands where is grid= of event()."""
    L = ["<entry>"]
    if car:
        L.append('<car label="%s" />' % car)
    L += ['<delay value="0" />', '<driver_name value="%s" />' % (driver[0] if driver else "Player" if player else "Enemy")]
    if driver:
        name, brakes, corners = driver
        L += ["<driver_parameter>", '<type value="AI" />', '<display_name value="%s" />' % name]
        L += ['<braking_skill value="%d" />' % brakes, '<cornering_skill value="%d" />' % corners, "</driver_parameter>"]      # (the two the game reads)
    if at is not None:
        L.append('<initial_position value="%d" />' % at)
    return L + ['<initial_velocity value="%d" />' % speed, '<player_no value="%d" />' % (0 if player else -1),
                '<proxy_driver_model value="-1" />', '<race_class_id value="%d" />' % group, '<start_type value="NONE" />', "</entry>"]


def short(name):
    """As the game writes its drivers, "N.Vance": its lists cut a name after nine letters."""
    first, last = name.split(" ", 1)
    return first[0] + "." + last


def mark(kind, gen, step):
    """How the port knows the race again: the times of its weather, which stays dry (gt5_career.h: pack())."""
    return (128 + 32 * (KINDS.index(kind) + 1) + (gen >> 7 & 31)) * 8, 128 + step, (128 + (gen & 127)) * 4


def write_events(gt5, kind, events):
    for i, text in enumerate(events, 1):
        rm.write_file(folder(gt5) / kind / ("%02d.xml" % i), text.encode("utf-8"))
    for f in (folder(gt5) / kind).glob("*.xml"):
        if f.stem.isdigit() and int(f.stem) > len(events):
            f.unlink()


def next_gen(gt5, kind):
    """A number of its own for each ladder or run: the log knows them apart by it."""
    used = [e["gen"] for e in entries(gt5) if e["kind"] == kind]
    old = load(gt5, kind)
    n = max(used + ([old["gen"]] if old else []) + [0]) + 1
    if n > 0xFFF:
        raise Fail("GT5\\career\\results.txt is full: delete it to start afresh", "full")
    return n


def named(gt5, title, labels):
    """{label: name}: the game's own names where they are known, else the label made readable."""
    names = rm.car_names(gt5, title)
    import save_tracker
    return {l: names[l][0] if l in names else save_tracker.nice(l) for l in labels}


def lang_of(lang):
    return lang if lang in people.LANGS else "en"


def write_say(gt5, kind, lang):
    """What is said before a race and after it, for the game to show: "race <tab> start|won|lost <tab> name <tab> line"."""
    s, lang, L = load(gt5, kind), lang_of(lang), []
    if not s or kind == "traffic":
        return
    if kind == "rivals":
        for i, r in enumerate(s["rivals"], 1):
            k = next((n for n, p in enumerate(RIVALS) if p["name"] == r["name"]), None)
            if k is not None:
                L += ["%d\t%s\t%s\t%s\n" % (i, when, r["name"], line) for when, line in zip(("start", "won", "lost"), people.SAYS[lang][k])]
    else:
        n = len(s["races"])
        before, one, every, lost = people.RUN[lang]
        for i in range(1, n + 1):
            for when, line in (("start", before), ("won", every if i == n else one), ("lost", lost)):
                L.append("%d\t%s\t\t%s\n" % (i, when, line.format(i, n)))
    path, new = folder(gt5) / kind / "say.txt", "".join(L).encode("utf-8")
    try:
        if path.read_bytes() == new:
            return
    except OSError:
        pass
    rm.write_file(path, new)


# ------------------------------------------------------------------ rivals
def likes(p, facts):
    """Whether a car is one of those a rival likes."""
    a, b = p["years"]
    return bool(facts) and facts["maker"] in p["makers"] and (not b or a <= facts["year"] <= b) and (not p["drive"] or facts["drive"] in p["drive"].split())


def make_rivals(gt5, title, seed=None):
    cars = car_list(gt5, title, prizes=True)
    gen = next_gen(gt5, "rivals")
    seed = random.SystemRandom().randrange(1, 1 << 30) if seed is None else seed
    rnd = random.Random(seed)
    have = {t["label"] for t in rm.tracks(gt5, title)[0]}
    ladder, events, used, makers, names, facts = [], [], set(), [], rm.car_names(gt5, title), rm.car_facts(gt5)
    maker = lambda c: names[c["label"]][1] if c["label"] in names else c["label"].strip("_").split("_")[0]
    for i, (p, want) in enumerate(zip(RIVALS, STRENGTH), 1):
        name, track, laps, prize = p["name"], p["track"], p["laps"], p["prize"]
        pick = [c for c in near(cars, want, 1.07, 4) if c["label"] not in used]
        fond = [c for c in cars if c["label"] not in used and want / 1.13 <= strength(c) <= want * 1.13 and likes(p, facts.get(c["label"]))]
        pick = [c for c in fond if maker(c) not in makers] or fond or [c for c in pick if maker(c) not in makers] or pick or [c for c in cars if c["label"] not in used]
        car = rnd.choice(pick)
        used.add(car["label"])
        makers.append(maker(car))
        track = track if track in have else "tsukuba"
        limit = int(-(-car["power"] * 1.08 // 5) * 5)                    # a little more than the rival has, to the next 5 PS
        limit = max((limit,) + LIMIT_FROM[i - 1:i])
        skill = 78 + 2 * (i - 1)
        brakes, corners = min(100, skill + p["brakes"]), min(100, skill + p["corners"])
        ladder.append({"name": name, "car": car["label"], "track": track, "laps": laps, "power": car["power"], "limit": limit,
                       "tyres": RIVAL_TYRES[i - 1], "prize": prize, "brakes": brakes, "corners": corners})
        events.append(event(name, track, laps, [car["label"]], 2, skill, [prize, 0], mark("rivals", gen, i),
                            rules={"max_power": limit, "tyres": RIVAL_TYRES[i - 1]},
                            entries=entry(True) + entry(False, car["label"], driver=(short(name), brakes, corners)), grid=(1, 0)))
    write_events(gt5, "rivals", events)
    state = {"gen": gen, "seed": seed, "rivals": ladder}
    save(gt5, "rivals", state)
    return state


def prize_id(s, n, kind="rival"):
    """A rival's car, or a run's, in the save's own list of what was given (save_edit.py)."""
    return "%s:%d-%d-%d" % (kind, s["gen"], s["seed"], n)


def tries(gt5, kind, gen):
    """{race: {"starts": how often it was begun up to the first win, "ms": the quickest win}}"""
    out = {}
    for e in entries(gt5):
        if e["kind"] != kind or e["gen"] != gen:
            continue
        t = out.setdefault(e["step"], {"starts": 0, "ms": 0})
        if won(e):
            t["ms"] = min(t["ms"] or e["ms"], e["ms"])
        elif not e["end"] and not t["ms"]:
            t["starts"] += 1
    return out


def show_rivals(gt5, title, lang=""):
    s = load(gt5, "rivals")
    if not s:                                                            # who is waiting, before there are races
        rows = [{"n": i, "name": p["name"], "says": people.SAYS[lang_of(lang)][i - 1][0], "track": rm.track_name(p["track"]), "track_label": p["track"],
                 "laps": p["laps"], "prize": p["prize"], "won": False, "given": False} for i, p in enumerate(RIVALS, 1)]
        return {"on": False, "there": False, "rivals": rows, "next": 1, "won": 0}
    import save_edit
    given = save_edit.prizes_in(gt5, title)
    f = follow("rivals", s["gen"], len(s["rivals"]), entries(gt5))
    names, all_facts, done = named(gt5, title, [r["car"] for r in s["rivals"]]), rm.car_facts(gt5), tries(gt5, "rivals", s["gen"])
    rows = []
    for i, r in enumerate(s["rivals"], 1):
        rows.append({"n": i, "name": r["name"], "car": r["car"], "car_name": names[r["car"]], "track": rm.track_name(r["track"]),
                     "track_label": r["track"], "laps": r["laps"], "limit": r["limit"], "won": i in f["won"], "given": prize_id(s, i) in given,
                     "prize": r.get("prize", 0), "brakes": r.get("brakes", 0), "corners": r.get("corners", 0), "tries": done.get(i, {}).get("starts", 0),
                     "ms": done.get(i, {}).get("ms", 0)})
        k = next((n for n, p in enumerate(RIVALS) if p["name"] == r["name"]), None)
        if k is not None:
            rows[-1]["says"] = people.SAYS[lang_of(lang)][k][1 if i in f["won"] else 0]
        if r["car"] in all_facts:
            rows[-1]["car_name"] = all_facts[r["car"]]["name"]
    return {"on": "rivals" in kinds_on(gt5), "there": True, "rivals": rows, "next": f["next"], "won": len(f["won"])}


def claim(gt5, title, n, force):
    s = load(gt5, "rivals")
    if not s or not 1 <= n <= len(s["rivals"]):
        raise Fail("There is no such rival", "none")
    if n not in follow("rivals", s["gen"], len(s["rivals"]), entries(gt5))["won"]:
        raise Fail("Beat %s first" % s["rivals"][n - 1]["name"], "notyet")
    return give(gt5, title, s["rivals"][n - 1]["car"], force, prize_id(s, n))


def claim_run(gt5, title, force):
    s = load(gt5, "run")
    if not s or not s.get("prize"):
        raise Fail("There is no prize to give", "none")
    if follow("run", s["gen"], len(s["races"]), entries(gt5))["best"] < len(s["races"]):
        raise Fail("Win all of the run first", "notyet")
    return give(gt5, title, s["prize"], force, prize_id(s, 10, "run"))


def give(gt5, title, label, force, prize):
    """A car as a prize: in the save once under this name (save_edit.py)."""
    import save_edit
    ns = argparse.Namespace(label=label, count=1, gt5=str(gt5), title_id=title, force=force)
    try:
        r, _ = save_edit.cmd_add_car(ns, prize)
    except save_edit.Fail as e:
        raise Fail("The car couldn't be given: %s" % e.text, e.why)
    return {"car": label, "backup": r.get("backup", "")}


# ------------------------------------------------------------------ a run with one car
def garage(gt5, title):
    import save_edit
    try:
        _, game, _ = save_edit.save_folders(str(gt5), title or None)
        raw, spans, d = save_edit.open_copy(game)
        try:
            return save_edit.view(raw, spans, d)["cars"]
        finally:
            d.close()
    except save_edit.Fail as e:
        raise Fail(e.text, e.why)


def make_run(gt5, title, car_id, seed=None):
    import save_tracker
    labels = {n: l for l, n in save_tracker.car_codes(gt5).items()}
    mine = next((c for c in garage(gt5, title) if c["id"] == car_id), None)
    if mine is None:
        raise Fail("This car is not in the garage", "nothere")
    label = labels.get(mine["code"])
    cars = car_list(gt5, title)
    stock = next((c for c in cars if c["label"] == label), None)
    if stock is None:
        raise Fail("This car can't be used", "nothere")
    power = int(mine["power"] or stock["power"])
    weight = int(mine["mass"] or stock["weight"])
    gen = next_gen(gt5, "run")
    seed = random.SystemRandom().randrange(1, 1 << 30) if seed is None else seed
    rnd = random.Random(seed)
    tracks = known_tracks(gt5, title, RUN_TRACKS)
    tracks = rnd.sample(tracks, min(10, len(tracks)))
    if len(tracks) < 10:
        raise Fail("The game's list of tracks is too short", "tracks")
    limit = int(-(-power * 1.03 // 1))                                   # an oil change more, not a tuned car
    races, events = [], []
    for i, (track, laps) in enumerate(tracks, 1):
        want = power * 1000.0 / weight * RUN_FIELD[i - 1]
        field = [c["label"] for c in near([c for c in cars if c["label"] != label], want, least=11)]
        field = rnd.sample(field, min(11, len(field)))
        races.append({"track": track, "laps": laps})
        events.append(event("Race %d" % i, track, laps, field, 12, 70 + (30 * (i - 1) + 4) // 9, [RUN_PRIZE[i - 1], 0],
                            mark("run", gen, i), rules={"cars": [label], "max_power": limit}))
    # All ten won: another car, a good deal stronger than this one.
    facts, own = rm.car_facts(gt5), power * 1000.0 / weight
    better = [c for c in car_list(gt5, title, prizes=True) if c["label"] != label and own * 1.2 <= strength(c) <= own * 2]
    better = [c for c in better if 30000 <= facts.get(c["label"], {}).get("price", 0) <= 3000000] or better or near(car_list(gt5, title, prizes=True), own * 1.5)
    write_events(gt5, "run", events)
    state = {"gen": gen, "seed": seed, "car": label, "name": mine["name"], "races": races, "limit": limit, "prize": rnd.choice(better)["label"]}
    save(gt5, "run", state)
    keep_run(gt5, state)
    return state


def keep_run(gt5, state):
    """Which car each run was driven with, for the list of the best ones."""
    path = folder(gt5) / "run" / "runs.json"
    try:
        runs = json.loads(path.read_text(encoding="utf-8"))
    except (OSError, ValueError):
        runs = {}
    runs[str(state["gen"])] = {"car": state["car"], "name": state["name"]}
    rm.write_file(path, (json.dumps(runs, indent=1, ensure_ascii=False) + "\n").encode("utf-8"))


def show_run(gt5, title, lang=""):
    log = entries(gt5)
    try:
        runs = json.loads((folder(gt5) / "run" / "runs.json").read_text(encoding="utf-8"))
    except (OSError, ValueError):
        runs = {}
    best = []
    for gen, r in runs.items():
        n = follow("run", int(gen), 10, log)["best"]
        if n:
            best.append({"wins": n, "car": r["car"], "name": r["name"]})
    best.sort(key=lambda b: -b["wins"])
    s = load(gt5, "run")
    if not s:
        return {"on": False, "there": False, "races": [], "next": 1, "best": best[:5]}
    f = follow("run", s["gen"], len(s["races"]), log)
    rows = [{"n": i, "track": rm.track_name(r["track"]), "track_label": r["track"], "laps": r["laps"], "won": i < f["next"], "prize": RUN_PRIZE[i - 1],
             "field": int(round(RUN_FIELD[i - 1] * 100))} for i, r in enumerate(s["races"], 1)]
    r = {"on": "run" in kinds_on(gt5), "there": True, "car": s["car"], "name": s["name"], "limit": s.get("limit", 0), "races": rows, "next": f["next"], "best": best[:5],
         "done": f["best"] >= len(rows)}
    if s.get("prize"):
        import save_edit
        r.update({"prize": s["prize"], "prize_name": rm.car_facts(gt5).get(s["prize"], {}).get("name") or named(gt5, title, [s["prize"]])[s["prize"]],
                  "given": prize_id(s, 10, "run") in save_edit.prizes_in(gt5, title)})
    return r


# ------------------------------------------------------------------ traffic
def make_traffic(gt5, title, amount, time, seed=None):
    n = TRAFFIC[amount]
    slow = [c for c in car_list(gt5, title) if 40 <= strength(c) <= 95]
    if len(slow) < n:
        slow = car_list(gt5, title)[:max(n, 30)]
    gen = next_gen(gt5, "traffic")
    seed = random.SystemRandom().randrange(1, 1 << 30) if seed is None else seed
    rnd = random.Random(seed)
    cars = rnd.sample(slow, n)
    # The first car 250 m on, the last one 4.7 km: a car that laps in under nine minutes can catch them all.
    gap = (4700 - 250) / max(1, n - 1)
    at = [int(250 + gap * i + rnd.uniform(-0.3, 0.3) * gap * (0 < i < n - 1)) for i in range(n)]
    grid = entry(True, at=-150, speed=100)
    for c, p in zip(cars, at):
        grid += entry(False, c["label"], at=p, speed=80, group=1)
    track, clock = TIMES[time]
    text = event("Traffic", track, 1, [c["label"] for c in cars], n + 1, 50, [20000, 15000, 12000, 10000], mark("traffic", gen, 1),
                 time=clock, entries=grid, start="ROLLING_NOLIMIT")
    write_events(gt5, "traffic", [text])
    state = {"gen": gen, "seed": seed, "cars": amount, "time": time}
    save(gt5, "traffic", state)
    return state


def show_traffic(gt5, title, lang=""):
    s = load(gt5, "traffic") or {"cars": "medium", "time": "day"}
    done = [e for e in entries(gt5) if e["kind"] == "traffic" and e["end"] and not e["ai"] and e["ms"]]
    by = {}
    for e in done:                                       # one best time for each amount of traffic: the number of cars tells it
        k = next((k for k, n in TRAFFIC.items() if n + 1 == e["cars"]), None)
        if k and (k not in by or e["ms"] < by[k]["ms"]):
            by[k] = {"ms": e["ms"], "pos": e["pos"], "cars": e["cars"], "at": e["at"][:10]}
    return {"on": "traffic" in kinds_on(gt5), "cars": s["cars"], "time": s["time"], "best": by}


# ------------------------------------------------------------------ the commands
SHOW = {"rivals": show_rivals, "run": show_run, "traffic": show_traffic}


def act(a):
    gt5, title, kind = Path(a.gt5), a.title_id, a.kind
    s = load(gt5, kind)
    if a.what == "set":                                    # other choices for the traffic; the switch stays as it is
        if kind != "traffic":
            raise Fail("set is for the traffic", "nothing")
        was = s or {"gen": 0, "cars": "medium", "time": "day"}
        if "traffic" not in kinds_on(gt5):
            was.update({"cars": a.cars or was["cars"], "time": a.time or was["time"]})
            save(gt5, kind, was)
            return SHOW[kind](gt5, title, a.lang)
        a.what = "on"
    if a.what in ("on", "new"):
        tid, version, _, _ = rm.game_info(gt5)
        if tid.startswith("BCAS") and version.startswith("02"):
            raise Fail("Not on this release of the game: it can't be read who wins", "notgame")
    extra = {}
    if a.what == "off":
        switch(gt5, kind)
    elif a.what == "claim":
        if kind == "traffic" or kind == "rivals" and not a.n.isdigit():
            raise Fail("claim is for a rival (rivals claim N) or the run (run claim)", "nothing")
        extra = claim(gt5, title, int(a.n), a.force) if kind == "rivals" else claim_run(gt5, title, a.force)
    elif a.what in ("on", "new"):
        if kind == "traffic":
            s = make_traffic(gt5, title, a.cars or (s or {}).get("cars") or "medium", a.time or (s or {}).get("time") or "day")
            switch(gt5, kind, s["gen"], 1)
        elif kind == "rivals":
            s = s if s and a.what == "on" else make_rivals(gt5, title)
            switch(gt5, kind, s["gen"], len(s["rivals"]))
        else:
            if a.what == "new" or not s:
                if a.car is None:
                    raise Fail("Pick a car of the garage first (--car)", "nothing")
                s = make_run(gt5, title, a.car)
            switch(gt5, kind, s["gen"], len(s["races"]))
    write_say(gt5, kind, a.lang)
    r = SHOW[kind](gt5, title, a.lang)
    r.update(extra)
    return r


def words(kind, r):
    L = ["%s: %s" % (kind, "on" if r["on"] else "off")]
    for x in r.get("rivals", []) if r.get("there") else []:
        L.append("  %2d. %-14s %-40s %-28s %d laps, up to %d PS  %s" % (x["n"], x["name"], x["car_name"][:40], x["track"], x["laps"], x["limit"],
                                                                      "car given" if x["given"] else "beaten" if x["won"] else "next" if x["n"] == r["next"] else ""))
    for x in r.get("races", []):
        L.append("  %2d. %-28s %d laps  %s" % (x["n"], x["track"], x["laps"], "won" if x["won"] else "next" if x["n"] == r["next"] else ""))
    if kind == "run":
        L += ["  best: %d wins, %s" % (b["wins"], b["name"]) for b in r["best"]]
    if kind == "traffic":
        L += ["  %s: %d of %d, %d ms" % (k, b["pos"], b["cars"], b["ms"]) for k, b in r["best"].items()]
    return "\n".join(L)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("kind", choices=KINDS)
    ap.add_argument("what", choices=["show", "on", "off", "new", "claim", "set"])
    ap.add_argument("n", nargs="?", default="")
    ap.add_argument("--car", type=int)
    ap.add_argument("--cars", choices=sorted(TRAFFIC))
    ap.add_argument("--time", choices=sorted(TIMES))
    ap.add_argument("--gt5", default=str(rm.ROOT))
    ap.add_argument("--title-id")
    ap.add_argument("--lang", default="en", help="what the rivals speak: %s" % ", ".join(people.LANGS))
    ap.add_argument("--force", action="store_true")
    ap.add_argument("--json", action="store_true")
    a = ap.parse_args(argv)
    for s in (sys.stdout, sys.stderr):
        try:
            s.reconfigure(encoding="utf-8")
        except (AttributeError, ValueError):
            pass
    try:
        r = act(a)
    except rm.Fail as e:
        print(json.dumps({"ok": False, "why": e.why, "text": e.text}) if a.json else e.text)
        return 1
    except Exception as e:       # never a bare traceback for the launcher: one line it can show
        text = "Something unexpected went wrong (%s: %s)" % (type(e).__name__, e)
        print(json.dumps({"ok": False, "why": "io" if isinstance(e, OSError) else "error", "text": text}) if a.json else text)
        return 1
    r["ok"] = True
    print(json.dumps(r, ensure_ascii=False) if a.json else words(a.kind, r))
    return 0


if __name__ == "__main__":
    sys.exit(main())
