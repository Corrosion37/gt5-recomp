#!/usr/bin/env python3
"""The laps the game kept for the lap comparison (GT5_LAP_LINES, src/gt5_lapline.cpp): what is there, and one more from a friend.

    python lap_lines.py list [--json]
    python lap_lines.py add <file.lap> [--json]
    python lap_lines.py drift [--json]        the best drift run of every track (GT5_HUD_DRIFT, src/menu/gt5_drift_ui.cpp)

They are files in laps/lines/<track>-<car>/: a ghost's name begins with g, a friend's with f. The names of the tracks and
cars come from the game's own list in the save, which is only read."""
import argparse
import contextlib
import json
import os
import re
import struct
import sys
import tempfile
import zlib
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
HEAD = struct.Struct("<8sIIQQQfI")
POINT = 20
MAX = 1 << 20                 # 60 km are a quarter of it
NAME = re.compile(r"([gf]?)\d{8,}-\d+\.lap")


class Fail(Exception):
    def __init__(self, why, text):
        super().__init__(text)
        self.why, self.text = why, text


def head(data):
    """What a lap's file says about itself; None: it isn't one, or isn't whole."""
    if not HEAD.size + 4 + 2 * POINT <= len(data) <= MAX:
        return None
    magic, ms, flags, course, car, when, metres, n = HEAD.unpack_from(data)
    if magic != b"GT5LAP1\n" or len(data) != HEAD.size + n * POINT + 4 or zlib.crc32(data[:-4]) != struct.unpack_from("<I", data, len(data) - 4)[0]:
        return None
    if not 5000 < ms < 30 * 60000 or not 0 < metres < 1e6:
        return None
    return {"ms": ms, "course": course, "car": car, "when": when, "ghost": bool(flags & 1), "changed": bool(flags & 2)}


def names(gt5):
    """Tracks and cars by their numbers: ({number: name}, {number: name}); empty ones where there is no save yet."""
    courses, cars = saved_names(gt5)
    # Game version 1.00 names only 236 cars in its save: the others by the label the game wrote down (mods/car_codes.txt).
    with contextlib.suppress(Exception):
        import save_tracker
        for label, code in save_tracker.car_codes(gt5).items():
            cars.setdefault(code, save_tracker.nice(label))
    return courses, cars


def saved_names(gt5):
    try:
        import ghosts
        save = ghosts.open_save(argparse.Namespace(save=str(gt5 / "hdd0" / "game"), title_id=None, eboot=None))
        courses, cars = ghosts.names(save)
        return {c: ghosts.course_title(label, rev) for c, (label, rev) in courses.items()}, cars
    except Exception:                                              # a name is all that is missing then
        return {}, {}


def laps(gt5):
    out = []
    for p in sorted((gt5 / "laps" / "lines").glob("*/*.lap")):
        m = NAME.fullmatch(p.name)
        with contextlib.suppress(OSError):
            h = head(p.read_bytes()) if m and p.stat().st_size <= MAX else None
            if h:
                out.append(dict(h, file=str(p), friend=m.group(1) == "f"))
    return out


def listed(gt5):
    all_ = laps(gt5)
    courses, cars = names(gt5) if all_ else ({}, {})
    tracks = {}
    for x in sorted(all_, key=lambda x: (x["ms"], x["when"])):
        # Numbers go out as text: some readers of JSON round ones this long.
        car, course = x.pop("car"), x.pop("course")
        tracks.setdefault(course, []).append(dict(x, car=cars.get(car) or ("%d" % (car & 0xFFFFFFFF) if car else "")))
    name = lambda c: courses.get(c) or ("%d" % (c & 0xFFFFFFFF) if c else "")
    # The track driven last comes first.
    return [{"id": "%x" % c, "name": name(c), "laps": l} for c, l in sorted(tracks.items(), key=lambda t: -max(x["when"] for x in t[1]))]


def add(gt5, file):
    try:
        if os.path.getsize(file) > MAX:
            raise Fail("notlap", "That file is no lap.")
        data = Path(file).read_bytes()
    except OSError as e:
        raise Fail("notlap", "That file can't be read (%s)." % (e.strerror or e)) from e
    h = head(data)
    if not h:
        raise Fail("notlap", "That file is no lap.")
    folder = gt5 / "laps" / "lines" / ("%x-%x" % (h["course"], h["car"]))
    to = folder / ("f%08d-%d.lap" % (h["ms"], h["when"]))
    for p in folder.glob("*.lap") if folder.is_dir() else ():
        if p.read_bytes() == data:
            return {"file": str(p), "id": "%x" % h["course"]}      # it is here already
    try:
        folder.mkdir(parents=True, exist_ok=True)
        fd, tmp = tempfile.mkstemp(suffix=".tmp", dir=folder)
        try:
            with os.fdopen(fd, "wb") as f:
                f.write(data)
            os.replace(tmp, to)
        except BaseException:
            with contextlib.suppress(OSError):
                os.unlink(tmp)
            raise
    except OSError as e:
        raise Fail("lapio", "The lap can't be written (%s)." % (e.strerror or e)) from e
    return {"file": str(to), "id": "%x" % h["course"]}


def drift(gt5):
    """laps/drift.txt: a track's number and its best run, a line each. The best first."""
    best = {}
    with contextlib.suppress(OSError, ValueError):
        for line in (gt5 / "laps" / "drift.txt").read_text(encoding="ascii", errors="replace").splitlines()[:4096]:
            w = line.split()
            if len(w) == 2 and w[0].isdigit() and re.fullmatch(r"\d{1,9}", w[1]) and int(w[1]) > 0:
                best[int(w[0])] = int(w[1])
    courses = names(gt5)[0] if best else {}
    return [{"name": courses.get(41 << 32 | c) or "%d" % c, "points": p} for c, p in sorted(best.items(), key=lambda t: -t[1])]


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("what", choices=["list", "add", "drift"])
    ap.add_argument("file", nargs="?")
    ap.add_argument("--gt5", default=str(HERE.parent), help=argparse.SUPPRESS)
    ap.add_argument("--json", action="store_true")
    a = ap.parse_args(argv)
    if (a.what == "add") != bool(a.file):
        ap.error("add takes a file")
    for x in (sys.stdout, sys.stderr):
        with contextlib.suppress(AttributeError, ValueError):
            x.reconfigure(encoding="utf-8")
    gt5 = Path(a.gt5)
    try:
        r = {"tracks": listed(gt5)} if a.what == "list" else {"runs": drift(gt5)} if a.what == "drift" else add(gt5, a.file)
    except (Fail, OSError) as e:
        why, text = (e.why, e.text) if isinstance(e, Fail) else ("lapio", str(e))
        print(json.dumps({"ok": False, "why": why, "text": text}) if a.json else text)
        return 1
    if a.json:
        print(json.dumps(dict(r, ok=True)))
    elif a.what == "add":
        print(r["file"])
    for x in r.get("runs", []) if not a.json else []:
        print("%9d  %s" % (x["points"], x["name"]))
    for t in r["tracks"] if a.what == "list" and not a.json else []:
        print(t["name"] or "?")
        for x in t["laps"]:
            print("  %d:%06.3f  %s%s" % (x["ms"] // 60000, x["ms"] % 60000 / 1000, x["car"], "  (ghost)" if x["ghost"] else "  (friend)" if x["friend"] else ""))
    return 0


if __name__ == "__main__":
    sys.exit(main())
