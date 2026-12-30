#!/usr/bin/env python3
r"""List, share and add GT5 ghost laps (the one-lap ghosts Time Trial saves).

Run it with the install's own Python, from the GT5 folder:

    ..\venv\Scripts\python.exe scripts\ghosts.py list
    ..\venv\Scripts\python.exe scripts\ghosts.py export 3 my_lap.gt5ghost
    ..\venv\Scripts\python.exe scripts\ghosts.py import my_lap.gt5ghost
    ..\venv\Scripts\python.exe scripts\ghosts.py upload 3
    ..\venv\Scripts\python.exe scripts\ghosts.py download ABCDEF

Commands:
  list                 Print the ghosts as JSON: slot, course, car, lap time, date, file.
  export SLOT FILE     Write one ghost to a small .gt5ghost file (the lap and what the game's list
                       needs to show it).
  import FILE          Add a ghost from such a file. Time Trial > Load Ghost Replay then offers it on that
                       course. system.db is copied to db\system.db.backup-<date>-<time> first (the newest
                       10 copies are kept). A ghost on a course this game doesn't have is refused.
  remove SLOT          Take a ghost out of the game's list. Its lap is kept as replay\replayNNNN.dat.removed
                       (until another ghost is removed from the same place).
  info FILE            Print what a .gt5ghost file holds, as JSON (nothing is changed).
  upload SLOT          Send one ghost to the ghost code service and print its share code.
  download CODE        Fetch the ghost with that code and add it (as import does).
  fetch CODE FILE      Only fetch the ghost with that code into a .gt5ghost file.

Options:
  --save DIR       The save folder: hdd0, hdd0\game, hdd0\game\<title id> or its USRDIR.
                   Default: this install's hdd0\game.
  --title-id ID    Which game folder to use when the save has more than one (e.g. BCES00569).
  --eboot FILE     The game's EBOOT.elf (save key and game version). Default: this install's
                   GT5\input\EBOOT.elf when it is needed.
  --server URL     Another ghost code service (default: the GT5 Recomp one, or GT5_GHOSTS_URL).
  --force          Change the save even though gt5.exe is running.

Close the game before import, download or remove: the game keeps its list of replays in memory and
writes it back on its own. They wait (up to 20 s) while another tool changes the same save
(course_tracks.py's lock, USRDIR\save_tools.lock).

How it works (found in the game's own scripts and files):
  * A ghost is a replay file, USRDIR\replay\replayNNNN.dat, plus a row in the game's replay list
    (db\system.db, table t_replay_files) with onelap = 1 and the course it was driven on. Time
    Trial's Load Ghost Replay lists the rows for the current course.
  * Files under USRDIR are XORed with a key stream from the game's EBOOT (see course_tracks.py,
    whose cipher and database code this tool uses). A .gt5ghost file holds the lap unencrypted,
    so a ghost can move between releases (Europe, America, Asia) of the same game version.
  * Every replay starts with the game version that wrote it (GT5_JP3009 for 1.xx, GT5_JP3010 for
    2.xx). A ghost from the other version is refused: the game could not read it.
  * A .gt5ghost file holds the lap and what the game's list says about it: course, car, lap time, the
    driver name the game showed in that race (the launcher's player name, "User" when none was set) and
    when the lap was saved; and the game it came from: its title ID (e.g. BCES00569) and version (game
    version and update). Nothing else about the player is in the file.
"""
import argparse
import datetime
import hashlib
import io
import json
import os
import re
import shutil
import sqlite3
import struct
import sys
import urllib.error
import urllib.request
import zipfile
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import course_tracks as ct  # noqa: E402  (same folder: the save key, cipher and system.db code)

Fail = ct.Fail
DEFAULT_EBOOT = os.path.normpath(os.path.join(HERE, "..", "input", "EBOOT.elf"))
DEFAULT_SERVER = "https://gt5-ghosts.lack-age-im.workers.dev"
FORMAT = "gt5-ghost"
FORMAT_VERSION = 1
MAX_REPLAY = 4 << 20          # a one-lap ghost is far smaller; anything bigger is not one
MAX_JSON = 64 << 10
MAX_DOWNLOAD = 2 << 20
GAME_RX = re.compile(rb"GT5_[A-Z]{2}\d{4}")
CODE_RX = re.compile(r"[A-Za-z]{6}")
NO_TIME = 1209599999           # the game's "no lap time" (pdiext MAX_LAPTIME1000)
JD_1970 = ct.JD_SECONDS_AT_1970

# Names for the course labels the game keeps in its own course table (t_course_data.name).
COURSE_NAMES = {
    "highspeedring": "High Speed Ring", "deepforest": "Deep Forest Raceway", "grandvalley": "Grand Valley Speedway",
    "grandvalley_east": "Grand Valley East", "trialmt": "Trial Mountain", "autumn": "Autumn Ring",
    "mini": "Autumn Ring Mini", "cape_ring": "Cape Ring", "cape_ring_north": "Cape Ring North",
    "cape_ring_south": "Cape Ring South", "cape_ring_periphery": "Cape Ring Periphery",
    "cape_ring_inner_periphery": "Cape Ring Inside", "eiger_short": "Eiger Nordwand Short Track",
    "eiger_long": "Eiger Nordwand", "eiger_dirt_east": "Eiger Nordwand K-Trail", "eiger_dirt_west": "Eiger Nordwand G-Trail",
    "snow_2010": "Chamonix", "snow_2010_east": "Chamonix East", "snow_2010_west": "Chamonix West",
    "snow_2010_mini": "Chamonix Mini", "toscana": "Toscana", "london": "London", "rome": "Rome", "madrid": "Madrid",
    "madrid_short": "Madrid Mini", "akasaka": "Tokyo R246", "route5": "Special Stage Route 5",
    "route5_club": "Special Stage Route 5 Club", "route7": "Special Stage Route 7", "new_fisco": "Fuji Speedway F",
    "new_fisco_gt": "Fuji Speedway GT", "suzuka": "Suzuka Circuit", "suzuka_east": "Suzuka Circuit East",
    "daytona": "Daytona Superspeedway", "daytona_road": "Daytona Road Course", "tsukuba": "Tsukuba Circuit",
    "sarthe2009": "Circuit de la Sarthe 2009", "sarthe2009_old": "Circuit de la Sarthe 2009 (no chicanes)",
    "sarthe": "Circuit de la Sarthe 2005", "sarthe_old": "Circuit de la Sarthe 2005 (no chicanes)",
    "nurburgring": "Nurburgring Nordschleife", "nurburgring_GP": "Nurburgring GP/F", "nurburgring_24h": "Nurburgring 24h",
    "nurburgring_dtm": "Nurburgring GP/D", "nurburgring_vln": "Nurburgring VLN", "indianapolis": "Indianapolis Superspeedway",
    "indianapolis_f1": "Indianapolis Road Course", "monza": "Autodromo Nazionale Monza",
    "monza_no_chicane": "Monza (no chicane)", "topgear": "Top Gear Test Track", "laguna": "Mazda Raceway Laguna Seca",
    "montecarlo": "Cote d'Azur",
}


def course_title(label, reverse, own_name=""):
    if own_name:
        return own_name
    if not label:
        return ""
    if label.startswith("template"):
        name = "Course Maker track"
    else:
        name = COURSE_NAMES.get(label) or " ".join(w[:1].upper() + w[1:] for w in label.split("_"))
    return name + (" (reverse)" if reverse else "")


def lap_text(ms):
    if not isinstance(ms, int) or ms <= 0 or ms >= NO_TIME:
        return ""
    m, rest = divmod(ms, 60000)
    return "%d:%06.3f" % (m, rest / 1000.0)


def date_text(jd_seconds):
    """The replay list keeps times as Julian day x 86400; "" for a time before 2001 (an unset clock)."""
    try:
        t = datetime.datetime.fromtimestamp(int(jd_seconds) - JD_1970, datetime.timezone.utc)
    except (TypeError, ValueError, OverflowError, OSError):
        return ""
    return t.strftime("%Y-%m-%d %H:%M") if t.year > 2000 else ""


# ------------------------------------------------------------------ the save
def open_save(args):
    """The save, with the key from this install's EBOOT when the release's key is not built in."""
    try:
        return ct.Save(args.save, args.title_id, args.eboot)
    except Fail as e:
        if args.eboot or not os.path.isfile(DEFAULT_EBOOT) or "not built in" not in str(e):
            raise
        return ct.Save(args.save, args.title_id, DEFAULT_EBOOT)


def query(save, sql, params=()):
    """Rows of one SELECT on the save's system.db, as dicts."""
    db = save.db()
    tmp, p = db._copy()
    try:
        con = sqlite3.connect(p)
        try:
            cur = con.execute(sql, params)
            cols = [c[0] for c in cur.description]
            return [dict(zip(cols, r)) for r in cur.fetchall()]
        except sqlite3.OperationalError as e:
            if "no such table" in str(e):          # the game makes it when it needs it
                return []
            raise Fail("The save's system.db can't be read (%s)." % e)
        except sqlite3.DatabaseError as e:
            raise Fail("The save's system.db can't be read (%s)." % e)
        finally:
            con.close()
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


REPLAY_COLUMNS = ("id", "filename", "filesize", "onelap", "title", "game_id", "bspec_type", "subtitle", "description",
                  "datetime", "local_userid", "course_code", "course_name", "target_car_code", "target_car_color",
                  "target_name", "best_time", "total_time", "result_order", "quality_level", "snapshot_filename",
                  "favorite", "crc")


def ghost_rows(save):
    return query(save, "SELECT * FROM t_replay_files WHERE onelap = 1 ORDER BY datetime DESC, id DESC")


def local_path(save, game_name):
    """/APP_DATA/replay/replay0003.dat -> the file in the save's USRDIR (None for anything else)."""
    m = re.fullmatch(r"/APP_DATA/(replay/[A-Za-z0-9_]+\.dat)", game_name or "")
    return os.path.join(save.usrdir, *m.group(1).split("/")) if m else None


def names(save):
    """Course and car names from the game's own tables in system.db."""
    courses = {r["code"]: (r["name"], r["is_reverse"]) for r in
               query(save, "SELECT code, name, is_reverse FROM t_course_data") if isinstance(r.get("code"), int)}
    cars = {}
    for r in query(save, "SELECT car_code, name_EN FROM t_car_data"):
        if isinstance(r.get("car_code"), int) and r.get("name_EN"):
            cars[r["car_code"]] = r["name_EN"]
    return courses, cars


def describe(row, courses, cars):
    label, rev = courses.get(row.get("course_code"), ("", 0))
    car = row.get("target_car_code")
    return {"course": course_title(label, rev, row.get("course_name") or ""), "course_label": label,
            "course_code": row.get("course_code"),
            "car": cars.get(car) or ("car %s" % car if isinstance(car, int) and car >= 0 else ""),
            "car_code": car, "time": lap_text(row.get("best_time")), "time_ms": row.get("best_time"),
            "date": date_text(row.get("datetime"))}


def game_of(plain):
    """The game version a replay was written by ("GT5_JP3009"), from its header."""
    if plain[:4] != b"RPLY" or len(plain) < 0x50:
        return None
    m = GAME_RX.match(plain, 0x30)
    return m.group().decode("ascii") if m else None


def this_game(save, eboot):
    """The game version this install's game writes and reads: from its EBOOT, else from a replay in the save."""
    for path in ([eboot] if eboot else []) + [DEFAULT_EBOOT]:
        try:
            with open(path, "rb") as f:
                m = GAME_RX.search(f.read())
            if m:
                return m.group().decode("ascii")
        except OSError:
            pass
    rdir = os.path.join(save.usrdir, "replay")
    try:
        for name in sorted(os.listdir(rdir)):
            if name.startswith("replay") and name.endswith(".dat"):
                with open(os.path.join(rdir, name), "rb") as f:
                    head = ct.xcrypt(f.read(0x60), 0, save.key)
                g = game_of(head)
                if g:
                    return g
    except OSError:
        pass
    return None


def read_sfo(path):
    try:
        b = open(path, "rb").read()
        if b[:4] != b"\0PSF":
            return {}
        key_t, data_t, n = struct.unpack_from("<III", b, 8)
        out = {}
        for i in range(n):
            ko, fmt, ln, mx, off = struct.unpack_from("<HHIII", b, 20 + 16 * i)
            k = b[key_t + ko:b.index(b"\0", key_t + ko)].decode("ascii", "replace")
            v = b[data_t + off:data_t + off + ln]
            out[k] = v.rstrip(b"\0").decode("utf-8", "replace") if fmt != 0x0404 else struct.unpack("<I", v[:4])[0]
        return out
    except (OSError, ValueError, struct.error):
        return {}


def app_version(save):
    """The game update the save's game folder has (APP_VER), else the disc's, else ""."""
    for p in (os.path.join(os.path.dirname(save.usrdir), "PARAM.SFO"),
              os.path.normpath(os.path.join(HERE, "..", "vfs", "PS3_GAME", "PARAM.SFO"))):
        v = read_sfo(p).get("APP_VER")
        if isinstance(v, str) and re.fullmatch(r"\d\d\.\d\d", v):
            return v
    return ""


# ------------------------------------------------------------------ the .gt5ghost file
ROW_KEEP = ("title", "game_id", "bspec_type", "subtitle", "description", "datetime", "course_code", "course_name",
            "target_car_code", "target_car_color", "target_name", "best_time", "total_time", "result_order",
            "quality_level", "crc")


def pack_ghost(save, slot, args):
    """(.gt5ghost bytes, its description) for the ghost in this slot."""
    rows = [r for r in ghost_rows(save) if r.get("id") == slot]
    if not rows:
        raise Fail("There is no ghost in slot %d. \"list\" shows the ghosts this save has." % slot)
    row = rows[0]
    path = local_path(save, row.get("filename"))
    try:
        raw = open(path, "rb").read() if path else None
    except OSError:
        raw = None
    if raw is None:
        raise Fail("The file of ghost %d (%s) is missing from the save." % (slot, row.get("filename")))
    plain = ct.xcrypt(raw, 0, save.key)
    game = game_of(plain)
    if not game:
        raise Fail("The file of ghost %d does not open with this save's key." % slot)
    if len(plain) > MAX_REPLAY:
        raise Fail("Ghost %d is too large to be a one-lap ghost." % slot)
    courses, cars = names(save)
    info = {"format": FORMAT, "version": FORMAT_VERSION, "game": game, "app_ver": app_version(save),
            "from_title_id": save.title_id, "size": len(plain), "sha256": hashlib.sha256(plain).hexdigest(),
            "row": {k: row.get(k) for k in ROW_KEEP}}
    info.update(describe(row, courses, cars))
    buf = io.BytesIO()
    with zipfile.ZipFile(buf, "w", zipfile.ZIP_DEFLATED) as z:
        z.writestr("ghost.json", json.dumps(info, indent=1, ensure_ascii=False))
        z.writestr("replay.dat", plain)
    return buf.getvalue(), info


def unpack_ghost(data):
    """Check a .gt5ghost file from anywhere; (description, unencrypted replay) or Fail."""
    try:
        z = zipfile.ZipFile(io.BytesIO(data))
    except (zipfile.BadZipFile, ValueError):
        raise Fail("That is not a ghost file.")
    with z:
        members = {i.filename: i for i in z.infolist()}
        if "ghost.json" not in members or "replay.dat" not in members:
            raise Fail("That is not a ghost file (ghost.json or replay.dat is missing).")
        if members["ghost.json"].file_size > MAX_JSON or members["replay.dat"].file_size > MAX_REPLAY:
            raise Fail("That file is too large to be a ghost.")
        try:
            info = json.loads(z.read("ghost.json").decode("utf-8"))
            plain = z.read("replay.dat")
        except (zipfile.BadZipFile, zlib.error, EOFError, OSError, RuntimeError, NotImplementedError, ValueError):
            raise Fail("The ghost file is damaged.")
    if not isinstance(info, dict) or info.get("format") != FORMAT or not isinstance(info.get("row"), dict):
        raise Fail("That is not a ghost file.")
    if not isinstance(info.get("version"), int) or info["version"] > FORMAT_VERSION:
        raise Fail("This ghost was made by a newer ghosts.py. Update the install, then try again.")
    if info.get("sha256") and hashlib.sha256(plain).hexdigest() != info["sha256"]:
        raise Fail("The ghost file is damaged (its lap does not match its check sum).")
    game = game_of(plain)
    if not game or game != info.get("game"):
        raise Fail("The lap in that ghost file is not a GT5 replay.")
    row = info["row"]
    for k in ("course_code", "target_car_code", "best_time"):
        if not isinstance(row.get(k), int):
            raise Fail("The ghost file does not say which course or car the lap is on.")
    return info, plain


def clean_row(row):
    """The row values from a file, with types and lengths the game's list expects."""
    out = {}
    for k in ROW_KEEP:
        v = row.get(k)
        if k in ("title", "subtitle", "description", "course_name", "target_name"):
            v = v if isinstance(v, str) else ""
            v = "".join(c for c in v if ord(c) >= 32)[:128]
        else:
            v = v if isinstance(v, int) and not isinstance(v, bool) and -(1 << 63) <= v < (1 << 63) else 0
        out[k] = v
    if not out["title"]:
        out["title"] = "TIME_ATTACK"
    return out


# ------------------------------------------------------------------ commands
def cmd_list(args):
    save = open_save(args)
    rows, courses, cars = [], {}, {}
    if os.path.isfile(os.path.join(save.usrdir, "db", "system.db")):   # none before the game's first start; any other trouble is said
        rows = ghost_rows(save)
        courses, cars = names(save)
    out = []
    for r in rows:
        path = local_path(save, r.get("filename"))
        e = {"slot": r.get("id"), "file": path, "file_exists": bool(path and os.path.isfile(path))}
        e.update(describe(r, courses, cars))
        out.append(e)
    json.dump({"save": save.usrdir, "title_id": save.title_id, "game": this_game(save, args.eboot),
               "ghosts": out}, sys.stdout, indent=1, ensure_ascii=False)
    sys.stdout.write("\n")


def cmd_courses(args):
    """The save's courses by code: {"<code>": {"label", "reverse", "name"}}. The launcher's Laps to Discord window
    names a lap's course with it (the game writes the code in GT5/laps/laps.txt)."""
    save = open_save(args)
    try:
        courses, _ = names(save)
    except Fail:
        courses = {}
    json.dump({str(code): {"label": label, "reverse": bool(rev), "name": course_title(label, rev)}
               for code, (label, rev) in courses.items() if label}, sys.stdout, ensure_ascii=False)
    sys.stdout.write("\n")


def parse_slot(text):
    m = re.fullmatch(r"(?:replay)?0*(\d{1,6})(?:\.dat)?", str(text).strip(), re.I)
    if not m or int(m.group(1)) < 1:
        raise Fail("A slot is a ghost's number from \"list\", such as 3.")
    return int(m.group(1))


def write_file(path, data):
    path = os.path.abspath(path)
    tmp = path + ".writing"
    with open(tmp, "wb") as f:
        f.write(data)
    os.replace(tmp, path)


def summary(info):
    bits = [b for b in (info.get("course"), info.get("car"), info.get("time")) if b]
    return ", ".join(bits) if bits else "a ghost lap"


def cmd_export(args):
    save = open_save(args)
    data, info = pack_ghost(save, parse_slot(args.slot), args)
    write_file(args.file, data)
    print("Exported %s to %s" % (summary(info), os.path.abspath(args.file)))


def cmd_info(args):
    try:
        data = open(args.file, "rb").read(MAX_REPLAY + MAX_JSON + 4096)
    except OSError as e:
        raise Fail("Cannot read %s (%s)." % (args.file, e.strerror))
    info, _ = unpack_ghost(data)
    info.pop("row", None)
    json.dump(info, sys.stdout, indent=1, ensure_ascii=False)
    sys.stdout.write("\n")


def add_ghost(save, args, info, plain):
    """Put the lap into the save as a new ghost; returns the slot."""
    ct.lock_save(save.usrdir)   # before the list is read: another tool's change is never written over
    target = this_game(save, args.eboot)
    if target and target != info["game"]:
        made = "2.xx" if info["game"].endswith("3010") else "1.xx" if info["game"].endswith("3009") else info["game"]
        here = "2.xx" if target.endswith("3010") else "1.xx" if target.endswith("3009") else target
        raise Fail("This ghost was driven on game version %s and this game is %s. The game can only load "
                   "ghosts from its own version." % (made, here))
    # The course must be one this game has (its own course list in system.db): a ghost on a course it lacks, from a
    # download it doesn't have for example, is refused here rather than given to the game.
    courses, _ = names(save)
    if courses and info["row"]["course_code"] not in courses:
        raise Fail("This ghost was driven on %s, a course this game doesn't have, so it can't be added."
                   % str(info.get("course") or "a course")[:80])
    db = save.db()
    all_rows = query(save, "SELECT id, filename, onelap, local_userid FROM t_replay_files")
    digest = hashlib.sha256(plain).hexdigest()
    for r in all_rows:
        p = local_path(save, r.get("filename"))
        if r.get("onelap") == 1 and p and os.path.isfile(p) and os.path.getsize(p) == len(plain):
            if hashlib.sha256(ct.xcrypt(open(p, "rb").read(), 0, save.key)).hexdigest() == digest:
                raise Fail("This ghost is already in the save (slot %d)." % r["id"])
    if not args.force and ct.game_running():
        raise Fail("GT5 is running. Close it first: the game keeps its list of replays in memory and would "
                   "write over this change.")
    used_names = {r.get("filename") for r in all_rows}
    slot = max([r["id"] for r in all_rows if isinstance(r.get("id"), int)] + [0]) + 1
    while True:
        name = "/APP_DATA/replay/replay%04d.dat" % slot
        if name not in used_names and not os.path.exists(local_path(save, name)):
            break
        slot += 1
    if slot > 99999:
        raise Fail("There is no free replay slot left.")
    users = [r.get("local_userid") for r in all_rows if isinstance(r.get("local_userid"), int)]
    row = clean_row(info["row"])
    row.update(id=slot, filename=name, filesize=len(plain), onelap=1, snapshot_filename="", favorite=0,
               local_userid=max(set(users), key=users.count) if users else 1)

    def add(con):
        cols = [c for c in REPLAY_COLUMNS if c in row]
        if "remote_race_result_id" in {r[1] for r in con.execute("PRAGMA table_info(t_replay_files)")}:
            row["remote_race_result_id"] = 0   # 2.xx saves have this column; the game gives a new replay 0
            cols.append("remote_race_result_id")
        con.execute("INSERT INTO t_replay_files (%s) VALUES (%s)" % (", ".join(cols), ", ".join("?" * len(cols))),
                    [row[c] for c in cols])

    try:
        db.change(add)
    except sqlite3.Error as e:
        raise Fail("The game's replay list could not take the ghost (%s); nothing was changed." % e)
    path = local_path(save, name)
    try:
        ct.write_file(path, ct.xcrypt(plain, 0, save.key))
    except OSError as e:
        raise Fail("Could not write the save (%s); nothing was changed." % e.strerror)
    try:
        backup = db.save(ct.stamp_now())
    except OSError as e:
        try:
            os.remove(path)
        except OSError:
            pass
        raise Fail("Could not write the save (%s); nothing was changed." % e.strerror)
    return slot, backup


def cmd_import(args):
    save = open_save(args)
    try:
        data = open(args.file, "rb").read(MAX_REPLAY + MAX_JSON + 4096)
    except OSError as e:
        raise Fail("Cannot read %s (%s)." % (args.file, e.strerror))
    info, plain = unpack_ghost(data)
    slot, backup = add_ghost(save, args, info, plain)
    print("Added %s as ghost %d. In Time Trial on that course, pick Load Ghost Replay. (The old replay list is kept in %s.)"
          % (summary(info), slot, os.path.basename(backup)))


def cmd_remove(args):
    """Take one ghost out of the game's list: its row goes (the list first), then its file is set aside as
    replayNNNN.dat.removed. Full race replays are not touched."""
    save = open_save(args)
    slot = parse_slot(args.slot)
    ct.lock_save(save.usrdir)
    rows = [r for r in ghost_rows(save) if r.get("id") == slot]
    if not rows:
        raise Fail("There is no ghost in slot %d. \"list\" shows the ghosts this save has." % slot)
    if not args.force and ct.game_running():
        raise Fail("GT5 is running. Close it first: the game keeps its list of replays in memory and would "
                   "write over this change.")
    courses, cars = names(save)
    what = describe(rows[0], courses, cars)
    db = save.db()
    try:
        db.change(lambda con: con.execute("DELETE FROM t_replay_files WHERE id = ? AND onelap = 1", (slot,)))
    except sqlite3.Error as e:
        raise Fail("The game's replay list could not let go of the ghost (%s); nothing was changed." % e)
    backup = ct.write_all([], db, ct.stamp_now())
    path = local_path(save, rows[0].get("filename"))
    kept = ""
    if path and os.path.isfile(path):
        try:
            os.replace(path, path + ".removed")
            kept = " Its lap is kept as replay\\%s.removed." % os.path.basename(path)
        except OSError:
            pass   # the list no longer names it, so the game doesn't use it either way
    print("Removed ghost %d (%s).%s (The old replay list is kept in %s.)"
          % (slot, summary(what), kept, os.path.basename(backup)))


# ------------------------------------------------------------------ share codes
def server(args):
    return (args.server or os.environ.get("GT5_GHOSTS_URL") or DEFAULT_SERVER).rstrip("/")


def http(args, method, path, body=None):
    req = urllib.request.Request(server(args) + path, data=body, method=method,
                                 headers={"User-Agent": "GT5Recomp-ghosts/1", "Accept": "application/json, */*"})
    if body is not None:
        req.add_header("Content-Type", "application/octet-stream")
    try:
        with urllib.request.urlopen(req, timeout=45) as r:
            return r.read(MAX_DOWNLOAD + 1)
    except urllib.error.HTTPError as e:
        try:
            msg = json.loads(e.read(4096).decode("utf-8")).get("error")
        except (ValueError, AttributeError, OSError):
            msg = None
        if e.code in (404, 410) and method == "GET":
            raise Fail("No ghost has this code.")
        raise Fail("The ghost code service answered %d%s" % (e.code, ": " + msg if msg else "."))
    except (urllib.error.URLError, OSError) as e:
        raise Fail("Could not reach the ghost code service (%s). Check the internet connection and try again."
                   % getattr(e, "reason", e))


def cmd_upload(args):
    save = open_save(args)
    data, info = pack_ghost(save, parse_slot(args.slot), args)
    try:
        ans = json.loads(http(args, "POST", "/api/ghosts", data).decode("utf-8"))
    except ValueError:
        raise Fail("The ghost code service gave an answer this tool does not understand.")
    code = ans.get("code") if isinstance(ans, dict) else None
    if not isinstance(code, str) or not CODE_RX.fullmatch(code):
        raise Fail("The ghost code service gave no code.")
    out = {"code": code, "expires": ans.get("expires", ""), "course": info.get("course"), "car": info.get("car"),
           "time": info.get("time"), "game": info.get("game"),
           "line": "GT5 ghost: %s. Code %s (GT5 launcher: Mods > Ghost laps > Ghosts...)" % (summary(info), code)}
    json.dump(out, sys.stdout, indent=1, ensure_ascii=False)
    sys.stdout.write("\n")


def fetch(args, code):
    code = (code or "").strip()
    if not CODE_RX.fullmatch(code):
        raise Fail("A ghost code is 6 letters, such as KTRWXA.")
    data = http(args, "GET", "/api/ghosts/" + code.upper())
    if len(data) > MAX_DOWNLOAD:
        raise Fail("The ghost code service sent more than a ghost.")
    return data


def cmd_fetch(args):
    data = fetch(args, args.code)
    info, _ = unpack_ghost(data)
    write_file(args.file, data)
    print("Fetched %s into %s" % (summary(info), os.path.abspath(args.file)))


def cmd_download(args):
    save = open_save(args)
    data = fetch(args, args.code)
    info, plain = unpack_ghost(data)
    slot, backup = add_ghost(save, args, info, plain)
    print("Added %s as ghost %d. In Time Trial on that course, pick Load Ghost Replay. (The old replay list is kept in %s.)"
          % (summary(info), slot, os.path.basename(backup)))


def main(argv=None):
    ap = argparse.ArgumentParser(prog="ghosts.py", description="List, share and add GT5 ghost laps.")
    sub = ap.add_subparsers(dest="cmd", required=True)
    for name, fn, params in (("list", cmd_list, ()), ("courses", cmd_courses, ()), ("export", cmd_export, ("slot", "file")),
                             ("import", cmd_import, ("file",)), ("remove", cmd_remove, ("slot",)),
                             ("info", cmd_info, ("file",)),
                             ("upload", cmd_upload, ("slot",)), ("download", cmd_download, ("code",)),
                             ("fetch", cmd_fetch, ("code", "file"))):
        p = sub.add_parser(name)
        for a in params:
            p.add_argument(a)
        p.set_defaults(fn=fn)
    # options are accepted before or after the command
    pre = argparse.ArgumentParser(add_help=False)
    for a in ("--save", "--title-id", "--eboot", "--server"):
        pre.add_argument(a)
    pre.add_argument("--force", action="store_true")
    known, rest = pre.parse_known_args(argv)
    args = ap.parse_args(rest)
    for k in ("save", "title_id", "eboot", "server", "force"):
        setattr(args, k, getattr(known, k))
    try:
        args.fn(args)
    except Fail as e:
        sys.stderr.write("ghosts: %s\n" % e)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
