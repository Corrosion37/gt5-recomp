#!/usr/bin/env python3
r"""car_goals.py: goals for the garage, each with a prize.

    ..\venv\Scripts\python.exe scripts\car_goals.py show
    ..\venv\Scripts\python.exe scripts\car_goals.py claim ID

The goals are rules (GOALS below: a model, a maker's country, a year, a weight ...), and which cars they mean comes from the game's own
lists each time: the labels and numbers it wrote to GT5\mods\car_codes.txt, the names, makers, years, power and weight of
GT5\mods\car_facts.txt, all of them (db\system.db knows the maker of only 236 cars on 1.00). A car counts once however many of it are in the garage, and so do a car and its other versions (the
standard and the premium one, a race version, a special colour): "rx7_r_91" and "rx7_r_91_std".

A prize is credits, or a car as a Special Car Coupon: the strongest of the goal's cars up to 700 PS that is not in the garage yet. Both
go through save_edit.py, which keeps a backup first. What was given stands in the save itself, written with the prize.
"""
import argparse
import json
import re
import sys
import unicodedata
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import career_race as cr     # noqa: E402
import race_maker as rm      # noqa: E402
import save_edit as se       # noqa: E402
import save_tracker as st    # noqa: E402

Fail = cr.Fail

COUNTRIES = {
    "IT": "alfaromeo autobianchi cizeta ferrari fiat lamborghini lancia maserati pagani",
    "GB": "ac accars astonmartin bentley caterham ginetta jaguar jensen landrover lister lotus marcos mclaren mg mg_mini mini triumph tvr vauxhall",
    "FR": "alpine bugatti citroen hommell pescarolo peugeot renault renaultsport",
    "DE": "amgmercedes audi autounion bmw mercedes mercedesbenz opel ruf volkswagen",
    "US": "artmorrison buick cadillac callaway chaparral chevrolet chrysler dmc dodge eagle ford jayleno mercury panoz plymouth pontiac saleen shelby "
          "tesla_motors teslamotors artmorrison delorean callaway"}

# id, the rule and what it is shown as (the launcher has the words), how many (0: all of them), the credits (0: a car).
# Rules: model = the label's pattern, maker, year = from to, country, light = kg at most, strong = PS at least, race = race cars, any = every car.
GOALS = [
    ("ten", "any", "", 10, 50000), ("fifty", "any", "", 50, 250000), ("hundred", "any", "", 100, 500000), ("many", "any", "", 250, 2000000),
    ("mini", "model", ("Mini", r"^mini_"), 5, 0), ("gtr", "model", ("GT-R", r"^(?!clk|m3|bellett|celica|mclaren).*gtr"), 5, 0),
    ("silvia", "model", ("Silvia", r"silvia"), 5, 0), ("roadster", "model", ("Roadster", r"^mx5|^eunos_ro|^roadster"), 5, 0),
    ("evo", "model", ("Lancer Evolution", r"lancer_evo"), 5, 0), ("impreza", "model", ("Impreza", r"impreza"), 5, 0),
    ("corvette", "model", ("Corvette", r"corvette"), 5, 0),
    ("delta", "model", ("Delta", r"^delta_"), 0, 300000), ("supra", "model", ("Supra", r"supra"), 0, 500000),
    ("nsx", "model", ("NSX", r"^nsx|_nsx"), 0, 750000), ("rx7", "model", ("RX-7", r"rx7"), 0, 1500000),
    ("y1969", "year", (1969, 1969), 0, 1000000), ("old", "year", (0, 1959), 5, 0), ("sixties", "year", (1960, 1969), 10, 0),
    ("seventies", "year", (1970, 1979), 10, 0), ("eighties", "year", (1980, 1989), 10, 0), ("nineties", "year", (1990, 1999), 25, 0),
    ("italy", "country", "IT", 10, 0), ("britain", "country", "GB", 10, 0), ("france", "country", "FR", 10, 0), ("germany", "country", "DE", 20, 0), ("usa", "country", "US", 20, 0),
    ("ferrari", "maker", "Ferrari", 5, 0), ("lamborghini", "maker", "Lamborghini", 4, 0), ("alfa", "maker", "Alfa Romeo", 5, 0), ("lotus", "maker", "Lotus", 5, 0),
    ("racecars", "race", "", 10, 0),
    ("light", "light", 700, 5, 0), ("strong", "strong", 600, 5, 0)]
PRIZE_TOP = 700                      # PS: no goal gives a Formula car,
FORMULA = re.compile(r"^(f10|f2007|formula|x201)")      # nor one of those with less


def base(label):
    """The car without its version: rx7_r_91_std -> rx7_r_91, gtr_black_12_t_ac -> gtr_black_12."""
    m = re.match(r"(.*?_(?:\d\d|xx))_(?=[a-z])", label)
    return m.group(1) if m and not re.search(r"_(\d\d|xx)$", label) else label


def year_of(label):
    m = re.search(r"_(\d\d)$", base(label))
    return (1900 if int(m.group(1)) >= 20 else 2000) + int(m.group(1)) if m else 0


def lists(gt5, title):
    """(title id, [{"label", "name", "maker", "year", "power", "weight", "have", "give"}]): the game's cars, one for all versions of it."""
    codes = st.car_codes(gt5)
    if len(codes) < 40:
        raise Fail("The game has not written its list of cars yet: start it once", "cars")
    try:
        tid, game, _ = se.save_folders(str(gt5), title or None)
        raw, spans, d = se.open_copy(game)
        try:
            garage = se.view(raw, spans, d)["cars"]
        finally:
            d.close()
        give = se.game_cars(str(gt5), tid)[0]
    except se.Fail as e:
        raise Fail(e.text, e.why)
    known = {r["car_code"]: r for r in data_rows(gt5, tid)}
    mine = {}
    for c in garage:
        mine[c["code"]] = c
    specs, facts = {c["label"]: c for c in rm.cars(gt5)[0]}, rm.car_facts(gt5)
    out = {}
    for label, code in sorted(codes.items()):
        if label.startswith("gt5_") or not re.search(r"_(\d\d|xx)(_|$)", label):
            continue                                                    # the game's tuned opponents, its colour sample
        have, r, s, k = mine.get(code), known.get(code) or {}, specs.get(label) or {}, facts.get(label) or {}
        if not have and label not in give:
            continue                                                    # nobody can get it
        b = base(label)
        e = out.setdefault(b, {"label": b, "name": "", "maker": "", "year": year_of(b), "power": 0, "weight": 0, "have": False, "give": "", "real": label})
        plain = label == b
        name = k.get("name") or (have or {}).get("name") or r.get("name_EN") or ""
        if plain:
            e["real"] = label
        if name and (plain or not e["name"]):
            e["name"] = name
        e["maker"] = e["maker"] or k.get("maker") or (have or {}).get("maker") or r.get("tuner_label") or ""
        e["year"] = e["year"] or k.get("year") or 0
        if s.get("power") and (plain or not e["power"]):
            e["power"], e["weight"] = s["power"], s["weight"]
        e["have"] = e["have"] or bool(have)
        if label in give and (plain or not e["give"]):
            e["give"] = label
    for e in out.values():
        e["name"] = e["name"] or st.nice(e["label"])
    return tid, list(out.values())


def data_rows(gt5, tid):
    """The game's own list of cars (its premium ones on 1.00)."""
    try:
        s = st.system_db(gt5, tid)
        try:
            return s.rows("SELECT * FROM t_car_data")
        finally:
            s.close()
    except se.Fail as e:
        raise Fail(e.text, e.why)


RACE = re.compile(r"Race Car|Racing|Touring Car|LM |GT500|SUPER GT|JGTC|Rally Car|Stealth|#\d|\bRM\b", re.I)


def slug(maker):
    return re.sub(r"[^a-z0-9]", "", unicodedata.normalize("NFKD", maker).lower())      # Citroen is written with two dots


def fits(kind, rule):
    if kind == "model":
        rx = re.compile(rule[1])
        return lambda c: bool(rx.search(c["label"]))
    if kind == "year":
        return lambda c: c["year"] and rule[0] <= c["year"] <= rule[1]
    if kind == "country":
        makers = set(COUNTRIES[rule].split())
        return lambda c: c["maker"] in makers or slug(c["maker"]) in makers
    if kind == "maker":
        return lambda c: slug(c["maker"]) == slug(rule)
    if kind == "race":
        return lambda c: bool(RACE.search(c["name"]))
    if kind == "light":
        return lambda c: 0 < c["weight"] < rule
    if kind == "strong":
        return lambda c: c["power"] > rule
    return lambda c: True


def goals(gt5, title):
    tid, cars = lists(gt5, title)
    done = {i[5:]: p for i, p in se.prizes_in(gt5, tid).items() if i.startswith("goal:")}
    out = []
    for gid, kind, rule, n, credits in GOALS:
        ok = fits(kind, rule)
        mean = sorted((c for c in cars if ok(c)), key=lambda c: c["name"].lower())
        if len(mean) < 2:
            continue
        need = min(n, len(mean)) if n else len(mean)
        have = sum(c["have"] for c in mean)
        g = {"id": gid, "kind": kind, "all": n == 0, "need": need, "have": min(have, need), "done": have >= need, "given": gid in done, "credits": credits, "car": "",
             "car_name": "", "what": rule[0] if kind == "model" else "%d-%d" % rule if kind == "year" else str(rule),
             "cars": [{"name": c["name"], "label": c["real"], "have": c["have"]} for c in mean if kind != "any" or c["have"]]}
        if gid in done:
            g["credits"], g["car"] = done[gid]["credits"] or 0, done[gid]["label"] or ""
            g["car_name"] = next((c["name"] for c in cars if g["car"] in (c["label"], c["give"])), "") if g["car"] else ""
        elif not credits:
            open_ = [c for c in mean if c["give"] and not c["have"] and 0 < c["power"] <= PRIZE_TOP and not FORMULA.match(c["label"])]
            if open_:
                best = max(open_, key=lambda c: (c["power"], c["label"]))
                g["car"], g["car_name"] = best["give"], best["name"]
            else:
                g["credits"] = 250000                                   # nothing of it is left to give
        out.append(g)
    return tid, out


def show(gt5, title):
    _, g = goals(gt5, title)
    return {"goals": g, "done": sum(x["done"] or x["given"] for x in g)}


def claim(gt5, title, gid, force):
    tid, all_ = goals(gt5, title)
    g = next((x for x in all_ if x["id"] == gid), None)
    if g is None:
        raise Fail("There is no such goal", "nothere")
    if g["given"]:
        raise Fail("This prize has been given already", "again")
    if not g["done"]:
        raise Fail("%d of %d so far" % (g["have"], g["need"]), "notyet")
    if g["car"]:
        r = cr.give(gt5, tid, g["car"], force, "goal:" + gid)
    else:
        try:
            ns = argparse.Namespace(gt5=str(gt5), title_id=tid, force=force)
            r = {"credits": g["credits"], "backup": se.give_credits(ns, g["credits"], "goal:" + gid)[0].get("backup", "")}
        except se.Fail as e:
            raise Fail("The credits couldn't be given: %s" % e.text, e.why)
    r.update(show(gt5, title))
    r["gave"] = "car" if g["car"] else "credits"
    return r


def words(r):
    L = []
    for g in r["goals"]:
        L.append("  %-9s %-9s %-18s %3d of %-3d  %-9s %s" % (g["id"], g["kind"], ("all " if g["all"] else "") + g["what"], g["have"], g["need"],
                                                          "given" if g["given"] else "done" if g["done"] else "", g["car_name"] or format(g["credits"], ",") + " Cr."))
    return "\n".join(L)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("what", choices=["show", "claim"])
    ap.add_argument("goal", nargs="?", default="")
    ap.add_argument("--gt5", default=str(rm.ROOT))
    ap.add_argument("--title-id")
    ap.add_argument("--force", action="store_true")
    ap.add_argument("--json", action="store_true")
    a = ap.parse_args(argv)
    for s in (sys.stdout, sys.stderr):
        try:
            s.reconfigure(encoding="utf-8")
        except (AttributeError, ValueError):
            pass
    try:
        r = show(Path(a.gt5), a.title_id) if a.what == "show" else claim(Path(a.gt5), a.title_id, a.goal, a.force)
    except rm.Fail as e:
        print(json.dumps({"ok": False, "why": e.why, "text": e.text}) if a.json else e.text)
        return 1
    except Exception as e:       # never a bare traceback for the launcher: one line it can show
        text = "Something unexpected went wrong (%s: %s)" % (type(e).__name__, e)
        print(json.dumps({"ok": False, "why": "error", "text": text}) if a.json else text)
        return 1
    r["ok"] = True
    print(json.dumps(r, ensure_ascii=False) if a.json else words(r))
    return 0


if __name__ == "__main__":
    sys.exit(main())
