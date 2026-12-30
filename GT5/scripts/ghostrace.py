#!/usr/bin/env python3
r"""The laps "Race the ghosts" shows (GT5_GHOST_RACE): files in GT5\ghostrace, one for each ghost lap.

Run it with the install's own Python, from the GT5 folder:

    ..\venv\Scripts\python.exe scripts\ghostrace.py list
    ..\venv\Scripts\python.exe scripts\ghostrace.py add slot 3
    ..\venv\Scripts\python.exe scripts\ghostrace.py add file my_lap.gt5ghost
    ..\venv\Scripts\python.exe scripts\ghostrace.py add code ABCDEF
    ..\venv\Scripts\python.exe scripts\ghostrace.py remove 700-1a2b3c4d

Commands:
  list             Print the laps as JSON: id, driver, car, track, time; "drives" is false for a lap that stays out because
                   seven faster ones are there for its track.
  add slot SLOT    Take one of the save's own ghosts ("ghosts.py list" shows them). The save is only read.
  add file FILE    Take the lap of a .gt5ghost file.
  add code CODE    Fetch the ghost with that share code. It isn't added to the save.
  remove ID        Delete one lap's file.

Options: --save, --title-id, --eboot, --server as for ghosts.py; --folder DIR another folder than GT5\ghostrace.

The game reads the folder when a drive begins, so laps can be added while it runs. A lap file is the line "GT5LAP 1", lines
"name=value", an empty line and the replay (src/gt5_ghostlap.h reads it). It holds no more about anybody than the .gt5ghost file.
"""
import argparse
import hashlib
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import ghosts as gh  # noqa: E402  (same folder)

Fail = gh.Fail
FOLDER = os.path.normpath(os.path.join(HERE, "..", "ghostrace"))
FIRST = b"GT5LAP 1\n"
MOST = 7                      # src/gt5_ghostlap.h, kMost: the fastest seven of a track drive
FILES = 200                   # src/gt5_ghostrace.cpp, kFiles
ID_RX = re.compile(r"\d{1,10}-[0-9a-f]{8}")


def one_line(text, most=48):
    """A header's value: one line, at most that many bytes."""
    text = "".join(c for c in text if c.isprintable()).strip() if isinstance(text, str) else ""
    return text.encode("utf-8", "ignore")[:most].decode("utf-8", "ignore").strip()


def lap_file(info, plain):
    """(id, the lap file's bytes) of an opened ghost."""
    row = info["row"]
    course, time = row["course_code"], row["best_time"]
    if not 0 < course < 1 << 63 or not 0 < time < 3600000:
        raise Fail("That ghost file has no lap time or no track.")
    name = one_line(row.get("target_name"))
    if name.lower() == "user":           # the game's name for a driver who has given none
        name = ""
    head = "course=%d\ntime=%d\nname=%s\ncar=%s\ntrack=%s\n\n" % (
        course, time, name, one_line(info.get("car")), one_line(info.get("course"), 80))
    return "%d-%s" % (course & 0xFFFFFFFF, hashlib.sha256(plain).hexdigest()[:8]), FIRST + head.encode("utf-8") + plain


def read_head(path):
    """The header of a lap file as a dict, or None."""
    try:
        with open(path, "rb") as f:
            data = f.read(4096)
    except OSError:
        return None
    end = data.find(b"\n\n")
    if not data.startswith(FIRST) or end < 0:
        return None
    out = {}
    for line in data[len(FIRST):end].decode("utf-8", "replace").split("\n"):
        k, eq, v = line.partition("=")
        if eq:
            out.setdefault(k, v)
    if not (out.get("course", "").isdigit() and out.get("time", "").isdigit()):
        return None
    return out


def laps(folder):
    """The laps in the folder, by track, the fastest first."""
    try:
        names = os.listdir(folder)
    except OSError:
        names = []
    out = []
    for n in names:
        ident, ext = os.path.splitext(n)
        head = read_head(os.path.join(folder, n)) if ext == ".lap" and ID_RX.fullmatch(ident) else None
        if head:
            out.append({"id": ident, "name": head.get("name", ""), "car": head.get("car", ""),
                        "course": head.get("track", ""), "course_code": int(head["course"]),
                        "time": gh.lap_text(int(head["time"])), "time_ms": int(head["time"])})
    out.sort(key=lambda e: (e["course"].lower(), e["course_code"], e["time_ms"], e["id"]))
    seen = {}
    for e in out:
        k = e["course_code"] & 0xFFFFFFFF
        seen[k] = seen.get(k, 0) + 1
        e["drives"] = seen[k] <= MOST
    return out


def cmd_list(args):
    json.dump({"folder": args.folder, "most": MOST, "laps": laps(args.folder)}, sys.stdout, indent=1, ensure_ascii=False)
    sys.stdout.write("\n")


def cmd_add(args):
    if args.kind == "slot":
        data = gh.pack_ghost(gh.open_save(args), gh.parse_slot(args.what), args)[0]
    elif args.kind == "code":
        data = gh.fetch(args, args.what)
    else:
        try:
            with open(args.what, "rb") as f:
                data = f.read(gh.MAX_REPLAY + gh.MAX_JSON + 4096)
        except OSError as e:
            raise Fail("Cannot read %s (%s)." % (args.what, e.strerror))
    info, plain = gh.unpack_ghost(data)
    ident, lap = lap_file(info, plain)
    path = os.path.join(args.folder, ident + ".lap")
    new = not os.path.exists(path)
    if new and len(laps(args.folder)) >= FILES:
        raise Fail("There are %d laps already. Take one out first." % FILES)
    try:
        os.makedirs(args.folder, exist_ok=True)
        gh.write_file(path, lap)
    except OSError as e:
        raise Fail("The lap can't be written (%s)." % e.strerror)
    json.dump({"id": ident, "new": new, "text": gh.summary(info)}, sys.stdout, ensure_ascii=False)
    sys.stdout.write("\n")


def cmd_remove(args):
    if not ID_RX.fullmatch(args.id):
        raise Fail("That is not a lap's id. \"list\" shows them.")
    try:
        os.remove(os.path.join(args.folder, args.id + ".lap"))
    except FileNotFoundError:
        raise Fail("That lap is gone already.")
    except OSError as e:
        raise Fail("The lap can't be deleted (%s)." % e.strerror)
    print("Removed.")


def main(argv=None):
    ap = argparse.ArgumentParser(prog="ghostrace.py", description="The laps \"Race the ghosts\" shows.")
    sub = ap.add_subparsers(dest="cmd", required=True)
    sub.add_parser("list").set_defaults(fn=cmd_list)
    p = sub.add_parser("add")
    p.add_argument("kind", choices=("slot", "file", "code"))
    p.add_argument("what")
    p.set_defaults(fn=cmd_add)
    p = sub.add_parser("remove")
    p.add_argument("id")
    p.set_defaults(fn=cmd_remove)
    pre = argparse.ArgumentParser(add_help=False)          # options are accepted before or after the command
    for a in ("--save", "--title-id", "--eboot", "--server", "--folder"):
        pre.add_argument(a)
    known, rest = pre.parse_known_args(argv)
    args = ap.parse_args(rest)
    for k, v in vars(known).items():
        setattr(args, k, v)
    args.folder = os.path.abspath(args.folder or FOLDER)
    try:
        args.fn(args)
    except Fail as e:
        sys.stderr.write("ghostrace: %s\n" % e)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
