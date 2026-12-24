#!/usr/bin/env python3
r"""Send a car from your garage to a friend, and put the cars friends send you into your garage.

Run it with the install's own Python, from the GT5 folder, with the game closed:

    ..\venv\Scripts\python.exe scripts\car_share.py list
    ..\venv\Scripts\python.exe scripts\car_share.py upload 3              (share: you keep the car)
    ..\venv\Scripts\python.exe scripts\car_share.py upload 3 --give       (give: the car leaves your garage)
    ..\venv\Scripts\python.exe scripts\car_share.py download ABCDEF
    ..\venv\Scripts\python.exe scripts\car_share.py export 3 my_car.gt5car [--give]
    ..\venv\Scripts\python.exe scripts\car_share.py import my_car.gt5car

Commands:
  list             The cars in the garage: number, name, colour, and whether each can be given away.
  export ID FILE   Write car number ID to a small .gt5car file. The car stays in your garage, unless --give.
  import FILE      Put the car of a .gt5car file into your garage, as a new car.
  info FILE        What a .gt5car file holds (nothing is changed).
  upload ID        Send car number ID to the car code service (the ghost code service keeps cars too) and
                   print its 6-letter code. --give: the car then leaves your garage, and the code works once.
  download CODE    Fetch the car with that code and put it into your garage (as import does).
  fetch CODE FILE  Only fetch the car with that code into a .gt5car file.

Options:
  --give           export/upload: the car leaves your garage once the file (or the code) is made. A copy of the
                   file is kept in GT5\cars\given, so the car is never lost if the friend doesn't take it.
  --again          import/download: put a given car in even though this PC took that same car before.
  --expect NAME    download: only if the code holds the car of that name (the launcher's pink slips).
  --gt5 DIR        The GT5 folder (default: the one this script is in).
  --title-id ID    Which save, when there is more than one release's (e.g. BCES00569).
  --server URL     Another code service (default: the GT5 Recomp one, or GT5_GHOSTS_URL).
  --force          Change the save even though gt5.exe is running.
  --json           One line of JSON instead of sentences (the launcher's window).

Every change backs the whole save up first (save_backup.py: GT5\save_backups; the launcher's Restore a backup...
puts it back), as save_edit.py does. A shared car is a copy: both of you have it. A given car leaves the sender's
garage; that, and taking a given car only once, runs on trust between friends: anyone who has the file can put the
car into a garage again with --again.

How it works (found in the save itself and in the game's scripts, GarageUtil.addCar and createInsertSql):
  * A car in the garage is one row of t_garage in the save's database: the car's code (its row in the game's car
    database), colour, the numbers the garage lists (power, weight, PP, ...) and carparameter, the car as the
    game keeps it: parts, settings, paint, mileage. carparameter is the save's block format again ({version 110,
    data: 640 bytes}); in the data, the car's garage number is at +0x24, its odometer at +0x0C, its code at +0x84
    and +0x101, its colour at +0x90 (the same in every car of every 1.00 and 2.11 save looked at).
  * A .gt5car file is a zip with one file, car.json: the whole row as the sender's save has it (the blobs in
    base64) and what the receiver needs to check it. Only the garage number changes when the car arrives: the
    game numbers cars MAX(garage_id) + 1, in the row and at +0x24 of each carparameter; the rest is copied byte
    for byte. Like the game's own addCar: favourite, online and ride count start at 0 and the date it was
    obtained is now; on 2.xx also riding_order, slot_id and invalid 0.
  * A car moves only between saves of the same kind: 1.00 to 1.00, 2.xx to 2.xx (2.xx keeps three settings
    sheets per car and other columns 1.00 doesn't have, and works out PP its own way). Europe and America saves
    of the same version take each other's cars. A car from a download (DLC) the friend doesn't have is not
    checked here: on 2.xx the game has its own "invalid" mark for such cars, which has not been tried.
  * The garage holds at most 2000 cars (the game's addCar refuses more).
  * The game draws a car's pictures in the garage itself when they are missing (USRDIR\car\L, M and S, one PNG per
    garage number). A picture left from a car that had the same number before is set aside (.removed) when a car
    arrives or leaves, so the game draws the right car.
  * The car code service keeps a shared car 90 days after it was last shared (the same car shared again gets the
    same code) and a given car 7 days, or until the friend has it. It stores the file and nothing about you.
"""
import argparse
import base64
import datetime
import hashlib
import io
import json
import os
import re
import secrets
import struct
import sys
import time
import urllib.error
import urllib.request
import zipfile
from pathlib import Path

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import save_edit as se  # noqa: E402  (same folder: the save's layout, its database, backups)

Fail = se.Fail
FORMAT = "gt5-car"
FORMAT_VERSION = 1
CP_VERSION = 110                 # carparameter's version in 1.00 and 2.11 saves (the only one known)
CP_SIZE = 640
CP_ID, CP_CODE, CP_COLOUR = 0x24, 0x84, 0x90
BLOBS = ("carparameter", "carparameterB", "carparameterC")
GARAGE_MAX = 2000
MAX_FILE = 64 << 10
MAX_JSON = 64 << 10
DEFAULT_SERVER = "https://gt5-ghosts.lack-age-im.workers.dev"
CODE_RX = re.compile(r"[A-Za-z]{6}")
RELEASES = {0xF9: "1.00", 0xFA: "2.xx"}
# What the game's addCar sets for a car that arrives (the rest comes from the file).
NEW_CAR = {"favorite": 0, "online": 0, "grim_car_id": 0, "ride_count": 0, "riding_order": 0, "slot_id": 0, "invalid": 0}
# Left out of a car's fingerprint: what differs between two garages holding the same car.
NOT_THE_CAR = set(NEW_CAR) | {"obtained_date"}


# ------------------------------------------------------------------ carparameter
def cp_span(blob):
    """Where the car's data is in a carparameter blob: (start, length, version), or None in another shape."""
    try:
        if not isinstance(blob, bytes) or len(blob) < 16 or blob[0] != 0x0E:
            return None
        off = struct.unpack_from(">I", blob, 1)[0]
        tab, end = se._names(blob, off)
        if end != len(blob):
            return None
        found = {}

        def walk(p, depth, key=None):
            if depth > 16:
                raise se.Layout("nested too deep")
            t = blob[p]
            p += 1
            if t in se.FMT:
                if key == "version":
                    found["version"] = struct.unpack_from(se.FMT[t], blob, p)[0]
                return p + struct.calcsize(se.FMT[t])
            if t == 5:
                return p + 4
            if t == 6:
                n = struct.unpack_from(">I", blob, p)[0]
                if key == "data" and depth == 1:
                    found["data"] = (p + 4, n)
                return p + 4 + n
            if t == 7:
                return se._index(blob, p)[1]
            if t in (8, 9):
                n = struct.unpack_from(">I", blob, p)[0]
                p += 4
                for _ in range(n):
                    if t == 8:
                        p = walk(p, depth + 1)
                    else:
                        k, p = se._decode(blob, p, tab, depth + 1)
                        p = walk(p, depth + 1, k)
                return p
            if t == 0x0A:
                return walk(p, depth, key)
            if t == 0:
                return p
            raise se.Layout("kind %#x" % t)

        if walk(5, 0) != off or "data" not in found:
            return None
        start, n = found["data"]
        return start, n, found.get("version")
    except (se.Layout, IndexError, struct.error, TypeError):
        return None


def cp_fields(blob):
    """The known numbers of a carparameter blob: {garage_id, code, colour, odometer, version}, or None."""
    s = cp_span(blob)
    if not s or s[1] != CP_SIZE:
        return None
    start, _, version = s
    u32 = lambda o: struct.unpack_from(">I", blob, start + o)[0]
    return {"garage_id": u32(CP_ID), "code": u32(CP_CODE), "colour": blob[start + CP_COLOUR], "odometer": u32(0x0C),
            "version": version}


def cp_with_id(blob, garage_id):
    """The blob with the car's garage number changed, nothing else."""
    start = cp_span(blob)[0]
    out = bytearray(blob)
    struct.pack_into(">I", out, start + CP_ID, garage_id)
    return bytes(out)


def car_ok(row):
    """Why this garage row can't be sent, or "": its carparameter in the known shape, agreeing with the row."""
    f = cp_fields(row.get("carparameter"))
    if not f:
        return "its data is laid out in a way this tool does not know"
    if f["version"] != CP_VERSION:
        return "its data is of a version this tool does not know (%s)" % f["version"]
    if f["garage_id"] != row.get("garage_id") or f["code"] != row.get("car_code") or f["colour"] != row.get("color"):
        return "its data does not agree with the garage's list"
    for k in BLOBS[1:]:
        b = row.get(k)
        if b is None or b == b"":
            continue
        g = cp_fields(b)
        if not g or g["version"] != CP_VERSION or g["garage_id"] != row.get("garage_id") or g["code"] != row.get("car_code"):
            return "its %s is laid out in a way this tool does not know" % k
    return ""


# ------------------------------------------------------------------ the save
def release_of(raw):
    return RELEASES.get(struct.unpack_from(">I", raw, 0)[0], "other")


def read_save(a):
    """(title id, the GAME copy's bytes, number places, its rows {id: row}, view of the garage)."""
    tid, game, _ = se.save_folders(a.gt5, a.title_id)
    raw, spans, d = se.open_copy(game)
    try:
        view = se.view(raw, spans, d)
        rows = {r["garage_id"]: r for r in d.rows("SELECT * FROM t_garage")}
    finally:
        d.close()
    return tid, raw, spans, rows, view


def usrdir(a, tid):
    return Path(a.gt5) / "hdd0" / "game" / tid / "USRDIR"


def set_pictures_aside(a, tid, garage_id):
    """The game's pictures of the car with this garage number (USRDIR\\car\\<L|M|S>\\<user>\\<id, hex>.png) become
    .removed: the game draws them again for whatever car has that number now."""
    moved = 0
    base = usrdir(a, tid) / "car"
    for size in ("L", "M", "S"):
        d = base / size
        if not d.is_dir():
            continue
        for user in d.iterdir():
            p = user / ("%08x.png" % garage_id)
            if user.is_dir() and p.is_file():
                try:
                    os.replace(p, str(p) + ".removed")
                    moved += 1
                except OSError:
                    pass
    return moved


def summary_of(row):
    name = row.get("name_EN") or row.get("name_JP") or ("car %s" % row.get("car_code"))
    return {"name": name, "name_jp": row.get("name_JP") or "", "code": row.get("car_code"), "colour": row.get("color"),
            "paint": row.get("paint_color"), "pp": row.get("pp"), "power": row.get("power"), "mass": row.get("mass"),
            "maker": row.get("tuner_label") or "", "year": row.get("year"), "odometer": row.get("odometer")}


# ------------------------------------------------------------------ the .gt5car file
def fingerprint(cols, garage_id):
    """The same car gives the same fingerprint in any garage: its columns, blobs with the garage number at 0."""
    keep = {}
    for k, v in cols.items():
        if k in NOT_THE_CAR:
            continue
        if isinstance(v, bytes):
            f = cp_fields(v) if k in BLOBS else None
            if f and f["garage_id"] == garage_id:
                v = cp_with_id(v, 0)
            v = {"b64": base64.b64encode(v).decode("ascii")}
        keep[k] = v
    return hashlib.sha256(json.dumps(keep, sort_keys=True, ensure_ascii=True).encode("ascii")).hexdigest()


def pack_car(tid, release, row, kind):
    """The .gt5car file's bytes and its car.json (as a dict) for one garage row."""
    why = car_ok(row)
    if why:
        raise Fail("layout", "Car %s can't be sent: %s; nothing was changed" % (row.get("garage_id"), why))
    cols = {}
    for k, v in row.items():
        if k == "garage_id":
            continue
        if isinstance(v, bytes):
            cols[k] = {"b64": base64.b64encode(v).decode("ascii")}
        elif v is None or isinstance(v, (int, float, str)):
            cols[k] = v
        else:
            raise Fail("layout", "The garage has a column this tool does not know (%s); nothing was changed" % k)
    sha = fingerprint({k: v for k, v in row.items() if k != "garage_id"}, row["garage_id"])
    info = {"format": FORMAT, "version": FORMAT_VERSION, "kind": kind,
            "id": secrets.token_hex(8) if kind == "give" else sha[:16], "sha256": sha,
            "release": release, "from_title_id": tid, "garage_id": row["garage_id"],
            "made": datetime.datetime.now(datetime.timezone.utc).replace(microsecond=0).isoformat().replace("+00:00", "Z"),
            "car": summary_of(row), "columns": cols}
    text = json.dumps(info, indent=1, ensure_ascii=False).encode("utf-8")
    buf = io.BytesIO()
    with zipfile.ZipFile(buf, "w", zipfile.ZIP_DEFLATED) as z:
        zi = zipfile.ZipInfo("car.json", date_time=(1980, 1, 1, 0, 0, 0))
        zi.compress_type = zipfile.ZIP_DEFLATED
        zi.external_attr = 0o644 << 16
        z.writestr(zi, text)
    return buf.getvalue(), info


def unpack_car(data):
    """car.json of a .gt5car file, checked, with its columns as the database takes them (blobs as bytes)."""
    bad = Fail("file", "That is not a car file this tool can read (a .gt5car made by car_share.py)")
    if not data or len(data) > MAX_FILE:
        raise bad
    try:
        with zipfile.ZipFile(io.BytesIO(data)) as z:
            names = z.namelist()
            if names != ["car.json"] or z.getinfo("car.json").file_size > MAX_JSON:
                raise bad
            info = json.loads(z.read("car.json").decode("utf-8"))
    except (zipfile.BadZipFile, ValueError, KeyError, OSError, EOFError):
        raise bad
    if not isinstance(info, dict) or info.get("format") != FORMAT or not isinstance(info.get("version"), int):
        raise bad
    if info["version"] > FORMAT_VERSION:
        raise Fail("file", "That car file was made by a newer version of this tool: update the install first")
    cols_in = info.get("columns")
    gid = info.get("garage_id")
    if (info.get("kind") not in ("give", "share") or info.get("release") not in RELEASES.values()
            or not isinstance(cols_in, dict) or not isinstance(gid, int) or not isinstance(info.get("id"), str)
            or not re.fullmatch(r"[0-9a-f]{16}", info["id"])):
        raise bad
    cols = {}
    for k, v in cols_in.items():
        if not isinstance(k, str) or not re.fullmatch(r"[A-Za-z_][A-Za-z0-9_]{0,40}", k) or k == "garage_id":
            raise bad
        if isinstance(v, dict):
            try:
                v = base64.b64decode(v.get("b64", ""), validate=True)
            except (ValueError, TypeError):
                raise bad
        elif not (v is None or isinstance(v, (int, float, str))):
            raise bad
        cols[k] = v
    row = dict(cols, garage_id=gid)
    why = car_ok(row)
    if why:
        raise Fail("file", "The car in that file can't be used: %s" % why)
    if fingerprint(cols, gid) != info.get("sha256"):
        raise Fail("file", "That car file was changed after it was made (its fingerprint doesn't match)")
    info["columns"] = cols
    return info


def write_file(path, data):
    tmp = str(path) + ".part"
    try:
        os.makedirs(os.path.dirname(os.path.abspath(path)) or ".", exist_ok=True)
        with open(tmp, "wb") as f:
            f.write(data)
        os.replace(tmp, path)
    except OSError as e:
        try:
            os.remove(tmp)
        except OSError:
            pass
        raise Fail("io", "Couldn't write %s (%s)" % (path, e.strerror or e))


def read_car_file(path):
    try:
        with open(path, "rb") as f:
            return f.read(MAX_FILE + 1)
    except OSError as e:
        raise Fail("io", "Couldn't read %s (%s)" % (path, e.strerror or e))


def cars_dir(a):
    return Path(a.gt5) / "cars"


def safe_name(text):
    return re.sub(r"[\\/:*?\"<>|\x00-\x1f]", "", str(text)).strip()[:60] or "car"


# ------------------------------------------------------------------ changes to the save
def add_car(a, info):
    """Put the car of a checked car.json into the garage (both copies of a 2.xx save). Returns edit()'s answer."""
    tid, raw, spans, rows, _ = read_save(a)
    here = release_of(raw)
    if here != info["release"]:
        raise Fail("release", "This car comes from a %s save and yours is %s. The game keeps cars differently in each, "
                              "so it can only move between saves of the same version; nothing was changed" % (info["release"], here))
    versions = {f["version"] for f in (cp_fields(r.get("carparameter")) for r in rows.values()) if f}
    if versions and versions != {CP_VERSION}:
        raise Fail("layout", "The cars in your garage are kept in a way this tool does not know; nothing was changed")
    got = received(a)
    if info["kind"] == "give" and info["id"] in got and not a.again:
        raise Fail("again", "This PC took this car already (%s). To put it in again anyway: --again" % got[info["id"]])
    cols, old = info["columns"], info["garage_id"]
    state = {}

    def change(d, raw, spans, own):
        have = d.cols("t_garage")
        n = d.con.execute("SELECT COUNT(*) FROM t_garage").fetchone()[0]
        if n >= GARAGE_MAX:
            raise Fail("full", "The garage holds %d cars, the most the game allows; nothing was changed" % GARAGE_MAX)
        if own:
            state["id"] = (d.con.execute("SELECT MAX(garage_id) FROM t_garage").fetchone()[0] or 0) + 1
        gid = state["id"]
        if not own and d.con.execute("SELECT 1 FROM t_garage WHERE garage_id = ?", (gid,)).fetchone():
            raise Fail("id", "the second copy has another car with that number")
        row = {}
        for c in have:
            if c == "garage_id":
                row[c] = gid
            elif c == "obtained_date":
                row[c] = int(time.time()) + se.JD_1970
            elif c in NEW_CAR:
                row[c] = NEW_CAR[c]
            elif c in cols:
                v = cols[c]
                if c in BLOBS and isinstance(v, bytes):
                    f = cp_fields(v)
                    if f and f["garage_id"] == old:
                        v = cp_with_id(v, gid)
                row[c] = v
            elif c in BLOBS[1:]:
                row[c] = row.get("carparameter") or cp_with_id(cols["carparameter"], gid)   # the game's addCar: B = C = A
            elif c.startswith("cp_comment"):
                row[c] = ""
        for need in ("car_code", "color", "carparameter"):
            if need not in row:
                raise Fail("layout", "The save's garage is laid out in a way this tool does not know; nothing was changed")
        names = list(row)
        d.con.execute("INSERT INTO t_garage (%s) VALUES (%s)" % (", ".join(names), ", ".join("?" * len(names))),
                      [row[c] for c in names])
        back = d.rows("SELECT carparameter FROM t_garage WHERE garage_id = ?", (gid,))[0]["carparameter"]
        if cp_fields(back)["garage_id"] != gid:
            raise Fail("check", "The car's data did not take its new number; nothing was changed")
        return {"id": gid, "name": info["car"].get("name") or "", "kind": info["kind"]}

    r, text = se.edit(a, change, lambda i: "Saved: %s is car %d in your garage now." % (i["name"], i["id"]))
    set_pictures_aside(a, tid, r["id"])
    if info["kind"] == "give":
        note_received(a, info)
    return r, text


def remove_car(a, gid, blob):
    """Take the car that was just packed out of the garage (the same data, or nothing changes)."""
    tid, _, _, _, _ = read_save(a)

    def change(d, raw, spans, own):
        rows = d.rows("SELECT * FROM t_garage WHERE garage_id = ?", (gid,))
        if not rows:
            raise Fail("id", "There's no car %d in the garage any more; nothing was changed" % gid)
        row = rows[0]
        if own and row.get("carparameter") != blob:
            raise Fail("changed", "Car %d changed since it was packed; nothing was changed" % gid)
        if not own and row.get("car_code") != struct.unpack_from(">I", blob, cp_span(blob)[0] + CP_CODE)[0]:
            raise Fail("id", "the second copy has another car there")
        if gid == se._num(raw, spans, se.RIDING, -1):
            raise Fail("in_use", "Car %d is the car you drive: pick another car in the game first; nothing was changed" % gid)
        if gid == se._num(raw, spans, se.FRIEND, -1):
            raise Fail("in_use", "Car %d is the car you lend to your friends online: pick another one in the game first; "
                                 "nothing was changed" % gid)
        if d.con.execute("SELECT COUNT(*) FROM t_garage").fetchone()[0] <= 1:
            raise Fail("last", "That is the last car in the garage; nothing was changed")
        d.con.execute("DELETE FROM t_garage WHERE garage_id = ?", (gid,))
        return {"removed": gid, "name": row.get("name_EN") or row.get("name_JP") or ""}

    r, text = se.edit(a, change, lambda i: "Car %d (%s) has left your garage." % (i["removed"], i["name"]))
    set_pictures_aside(a, tid, gid)
    return r, text


def received(a):
    """{give id: when} of the given cars this PC took (GT5\\cars\\received.txt)."""
    out = {}
    try:
        for line in open(cars_dir(a) / "received.txt", encoding="utf-8"):
            p = line.split("\t")
            if len(p) >= 2 and re.fullmatch(r"[0-9a-f]{16}", p[0]):
                out[p[0]] = p[1].strip()
    except OSError:
        pass
    return out


def note_received(a, info):
    try:
        os.makedirs(cars_dir(a), exist_ok=True)
        with open(cars_dir(a) / "received.txt", "a", encoding="utf-8") as f:
            f.write("%s\t%s\t%s\n" % (info["id"], time.strftime("%Y-%m-%d %H:%M"), safe_name(info["car"].get("name"))))
    except OSError:
        pass


def keep_given(a, data, info, code):
    """The sender's own copy of a given car (GT5\\cars\\given): the car is never only on the server."""
    name = "%s %s%s.gt5car" % (time.strftime("%Y%m%d-%H%M%S"), (code + " ") if code else "", safe_name(info["car"].get("name")))
    path = cars_dir(a) / "given" / name
    write_file(path, data)
    return str(path)


def pick_row(a, gid, give):
    if gid is None:
        raise Fail("nothing", "Name the car by its number in the garage (car_share.py list)")
    tid, raw, spans, rows, view = read_save(a)
    row = rows.get(gid)
    if row is None:
        raise Fail("id", "There's no car %d in the garage; nothing was changed" % gid)
    if give:
        if gid == view.get("in_use"):
            raise Fail("in_use", "Car %d is the car you drive: pick another car in the game first; nothing was changed" % gid)
        if gid == se._num(raw, spans, se.FRIEND, -1):
            raise Fail("in_use", "Car %d is the car you lend to your friends online: pick another one in the game first; "
                                 "nothing was changed" % gid)
        if len(rows) <= 1:
            raise Fail("last", "That is the last car in the garage; nothing was changed")
        import save_backup
        if save_backup.game_running() and not a.force:
            raise Fail("game", "Close the game first: it keeps the save in memory and writes it back")
    return tid, release_of(raw), row


# ------------------------------------------------------------------ commands
def cmd_list(a):
    tid, raw, spans, rows, view = read_save(a)
    friend = se._num(raw, spans, se.FRIEND, -1)
    cars = []
    for c in view["cars"]:
        why = car_ok(rows[c["id"]])
        give = not why and not c["in_use"] and c["id"] != friend and len(rows) > 1
        cars.append({"id": c["id"], "name": c["name"] or c["name_jp"] or str(c["code"]), "colour": c["colour"], "pp": c["pp"],
                     "in_use": c["in_use"], "friend": c["friend"], "can_share": not why, "can_give": give, "why": why})
    r = {"title_id": tid, "release": release_of(raw), "cars": cars, "max": GARAGE_MAX}
    lines = ["%s (%s): %d car(s) in the garage" % (tid, r["release"], len(cars))]
    for c in cars:
        lines.append("  car %-5s %-44s colour %-3s%s" % (c["id"], c["name"], c["colour"],
                     "  (the car you drive)" if c["in_use"] else "  (can't be sent: %s)" % c["why"] if c["why"] else ""))
    return r, "\n".join(lines)


def cmd_export(a):
    tid, release, row = pick_row(a, a.id, a.give)
    data, info = pack_car(tid, release, row, "give" if a.give else "share")
    write_file(a.file, data)
    r = {"file": os.path.abspath(a.file), "car": info["car"], "kind": info["kind"], "given": False}
    text = "Wrote %s to %s." % (info["car"]["name"], os.path.abspath(a.file))
    if a.give:
        r["kept"] = keep_given(a, data, info, "")
        rr, t = remove_car(a, row["garage_id"], row["carparameter"])
        r.update(given=True, backup=rr.get("backup", ""), second_copy=rr.get("second_copy", ""))
        text += " " + t
    return r, text


def cmd_info(a):
    info = unpack_car(read_car_file(a.file))
    info.pop("columns", None)
    return info, json.dumps(info, indent=1, ensure_ascii=False)


def cmd_import(a):
    info = unpack_car(read_car_file(a.file))
    r, text = add_car(a, info)
    r["car"] = info["car"]
    return r, text


def server(a):
    return (a.server or os.environ.get("GT5_GHOSTS_URL") or DEFAULT_SERVER).rstrip("/")


def http(a, method, path, body=None, ctype="application/octet-stream"):
    req = urllib.request.Request(server(a) + path, data=body, method=method,
                                 headers={"User-Agent": "GT5Recomp-cars/1", "Accept": "application/json, */*"})
    if body is not None:
        req.add_header("Content-Type", ctype)
    try:
        with urllib.request.urlopen(req, timeout=45) as resp:
            return resp.read(MAX_FILE + 1)
    except urllib.error.HTTPError as e:
        try:
            msg = json.loads(e.read(4096).decode("utf-8")).get("error")
        except (ValueError, AttributeError, OSError):
            msg = None
        if e.code in (404, 410) and method == "GET":
            raise Fail("code", "No car has this code")
        raise Fail("refused", msg or "The car code service answered %d" % e.code)
    except (urllib.error.URLError, OSError) as e:
        raise Fail("server", "Couldn't reach the car code service (%s). Check the internet connection and try again"
                   % getattr(e, "reason", e))


def code_of(text):
    c = (text or "").strip()
    if not CODE_RX.fullmatch(c):
        raise Fail("code", "A car code is 6 letters")
    return c.upper()


def cmd_upload(a):
    tid, release, row = pick_row(a, a.id, a.give)
    data, info = pack_car(tid, release, row, "give" if a.give else "share")
    try:
        ans = json.loads(http(a, "POST", "/api/cars", data).decode("utf-8"))
    except ValueError:
        raise Fail("server", "The car code service gave an answer this tool doesn't understand")
    code = ans.get("code") if isinstance(ans, dict) else None
    if not isinstance(code, str) or not CODE_RX.fullmatch(code):
        raise Fail("server", "The car code service gave no code")
    r = {"code": code, "expires": ans.get("expires", ""), "kind": info["kind"], "car": info["car"], "given": False}
    text = "Code %s: %s (%s). Valid until %s." % (code, info["car"]["name"], "given: it works once" if a.give else "shared",
                                                   r["expires"] or "?")
    if a.give:
        r["kept"] = keep_given(a, data, info, code)
        try:
            rr, t = remove_car(a, row["garage_id"], row["carparameter"])
        except Fail as e:
            # The code is out already: the friend can take the car, and it stays here too.
            r.update(not_removed=e.text, why_kept=e.why)
            return r, text + " But the car couldn't leave your garage (%s): you keep it too." % e.text
        r.update(given=True, backup=rr.get("backup", ""), second_copy=rr.get("second_copy", ""))
        text += " " + t
    return r, text


def fetch(a, code):
    data = http(a, "GET", "/api/cars/" + code)
    if len(data) > MAX_FILE:
        raise Fail("server", "The car code service sent something too large to be a car")
    return data


def cmd_fetch(a):
    data = fetch(a, code_of(a.code))
    info = unpack_car(data)
    write_file(a.file, data)
    return {"file": os.path.abspath(a.file), "car": info["car"], "kind": info["kind"]}, "Fetched %s into %s." % (
        info["car"]["name"], os.path.abspath(a.file))


def cmd_download(a):
    code = code_of(a.code)
    data = fetch(a, code)
    info = unpack_car(data)
    if a.expect:
        # A pink slip race: the car the code holds must be the one that was put up (by the name the launcher listed,
        # as the party lobby keeps it: no control characters or <>, at most 60 characters). Else nothing is added
        # and the code stays.
        def norm(s):
            return re.sub(r"[\x00-\x1f\x7f<>]", "", str(s or "")).strip()[:60]
        car = info["car"]
        names = {norm(car.get("name")), norm(car.get("name_jp")), norm(car.get("code")), norm("car %s" % car.get("code"))}
        if norm(a.expect) not in names:
            raise Fail("other_car", "That code holds %s, not %s, the car that was put up; nothing was changed"
                       % (car.get("name") or "another car", a.expect))
    r, text = add_car(a, info)
    r.update(car=info["car"], code=code)
    if info["kind"] == "give":
        # The friend has it: the code is used up (if the service can't be told, it ends by itself after 7 days).
        try:
            http(a, "POST", "/api/cars/%s/taken" % code, json.dumps({"id": info["id"]}).encode("ascii"), "application/json")
            r["taken"] = True
        except Fail:
            r["taken"] = False
    return r, text


COMMANDS = {"list": cmd_list, "export": cmd_export, "import": cmd_import, "info": cmd_info, "upload": cmd_upload,
            "download": cmd_download, "fetch": cmd_fetch}


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    sub = ap.add_subparsers(dest="what", required=True)
    for name in COMMANDS:
        p = sub.add_parser(name)
        if name in ("export", "upload"):
            p.add_argument("id", type=int)
            p.add_argument("--give", action="store_true")
        if name == "export":
            p.add_argument("file")
        if name in ("import", "info"):
            p.add_argument("file")
        if name in ("download", "fetch"):
            p.add_argument("code")
        if name == "fetch":
            p.add_argument("file")
        if name in ("import", "download"):
            p.add_argument("--again", action="store_true")
        if name == "download":
            p.add_argument("--expect", default="", help="the car's name as it was put up (pink slips): another car is refused")
        p.add_argument("--gt5", default=str(se.ROOT))
        p.add_argument("--title-id")
        p.add_argument("--server")
        p.add_argument("--force", action="store_true")
        p.add_argument("--json", action="store_true")
    a = ap.parse_args(argv)
    for k in ("give", "again"):
        if not hasattr(a, k):
            setattr(a, k, False)
    if not hasattr(a, "expect"):
        a.expect = ""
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
    print(json.dumps(r, ensure_ascii=False) if a.json else text)
    return 0


if __name__ == "__main__":
    sys.exit(main())
