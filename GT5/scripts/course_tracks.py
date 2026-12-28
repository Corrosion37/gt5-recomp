#!/usr/bin/env python3
r"""List, share and edit the tracks made in GT5's Course Maker.

Run it with the install's own Python, from the GT5 folder:

    ..\venv\Scripts\python.exe scripts\course_tracks.py list
    ..\venv\Scripts\python.exe scripts\course_tracks.py export 1 my_track.zip
    ..\venv\Scripts\python.exe scripts\course_tracks.py import my_track.zip
    ..\venv\Scripts\python.exe scripts\course_tracks.py set-title 1 "Sunday Loop"
    ..\venv\Scripts\python.exe scripts\course_tracks.py read 1 track.json
    ..\venv\Scripts\python.exe scripts\course_tracks.py write 1 track.json
    ..\venv\Scripts\python.exe scripts\course_tracks.py circuits
    ..\venv\Scripts\python.exe scripts\course_tracks.py circuit silverstone 1

Commands:
  list [SAVE]          Print the tracks as JSON: slot, title, author, length (metres), corners, file,
                       thumbnails, in_list (true when the game's track list has it).
  export SLOT ZIP      Pack one track into a zip: course.pwy, thumb_M.png, thumb_L.png, course.json.
  import ZIP           Put a shared track into the next free slot and add it to the game's track list.
                       system.db is copied to db\system.db.backup-<date>-<time> first (the newest 10
                       copies are kept). Title and author are cut to 64 bytes, the comment to 140
                       characters; pictures that aren't 384x216 and 192x108 are drawn from the track.
  set-title SLOT TEXT  Rename a track (the file and the track list).
  read SLOT JSON       Write the whole track (road points, sections, settings) to a JSON file.
  write SLOT JSON      Put a JSON file from "read" (edited) back into that slot.
  circuits             Print the real circuits that come with the install (coursemaker\circuits) as JSON.
  circuit ID SLOT      Build a real circuit on the track in SLOT (one you made, a circuit layout) and add it
                       as a new track, like "import": the base track stays as it is. The new track keeps
                       the base's scenery and settings, and its start and pit area (the first 800 m) as
                       the game made it; the circuit's straightest stretch runs through it. ID is a
                       circuit id or name from "circuits", or a circuit .json file.
                       Map data (c) OpenStreetMap contributors, Open Database License 1.0
                       (https://www.openstreetmap.org/copyright).

Options:
  --save DIR       The save folder: hdd0, hdd0\game, hdd0\game\<title id> or its USRDIR.
                   Default: this install's hdd0\game.
  --title-id ID    Which game folder to use when the save has more than one (e.g. BCES00569).
  --eboot FILE     Take the save key from this EBOOT.elf. Needed for releases whose key is not built in.
  --no-favorite    import: do not mark the track as a favourite. The game marks a track it saves as a
                   favourite, and Arcade only offers favourites, so import does the same by default.
  --genre NAME     import: the track's theme name in the list (normally found by itself).
  --title TEXT     circuit: the new track's name (default: the circuit's).
  --circuits DIR   circuit, circuits: look for circuit files in this folder first.
  --force          Change the save even though gt5.exe is running.

Close the game before import, set-title or write: the game keeps the track list in memory and
writes it back on its own. import, set-title and write wait (up to 20 s) while another tool (GT5 Course
Maker, ghosts.py) is changing the same save: they share USRDIR\save_tools.lock.

How the files work (found in the game's own code):
  * Everything under the save's USRDIR (the game calls it /APP_DATA) is XORed with a repeating
    key stream made from a key string and four numbers built into the EBOOT. The European release
    (BCES00569) and the Asian one (BCAS20108) are built in; other releases need --eboot.
  * course\courseNNNN.pwy is a small archive around the track: the road as rows of 5 points
    (verge, edge, centre, edge, verge), the straights and corners, the scenery zones and the
    Course Maker settings.
  * course\M and course\L hold the two thumbnails (192x108 and 384x216 PNG).
  * db\system.db is a 512-byte header followed by an SQLite database; the track list is the table
    t_course_files. The header says how many bytes of SQLite follow; the rest of the file is zeros.
"""
import argparse
import calendar
import datetime
import json
import math
import os
import re
import shutil
import sqlite3
import struct
import subprocess
import sys
import tempfile
import time
import zipfile
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
DEFAULT_SAVE = os.path.normpath(os.path.join(HERE, "..", "hdd0", "game"))
M32 = 0xFFFFFFFF


class Fail(Exception):
    """A plain message for the player; the command stops and nothing more is written."""


# ------------------------------------------------------------------ save key and cipher
# Key string and four numbers per release, as the EBOOT sets them up for /APP_DATA.
BUILT_IN_KEYS = {
    "BCES00569": ("KALAHARI-37863889", (0x2DEE26A7, 0x412D99F5, 0x883C94E9, 0x0F1A7069)),   # Europe 1.00-2.17
    "BCAS20108": ("TAKLAMAKAN-63706075", (0x93783D89, 0x33D56FB5, 0xE7701B43, 0x6032AD93)),  # Asia
}
TABLE_LENGTHS = (17, 19, 23, 29)
TABLE_MASKS = (0x1FFFF, 0x7FFFF, 0x7FFFFF, 0x1FFFFFFF)


def _crc_table():
    table = []
    for i in range(256):
        c = i << 24
        for _ in range(8):
            c = ((c << 1) ^ 0x04C11DB7) & M32 if c & 0x80000000 else (c << 1) & M32
        table.append(c)
    return table


_CRC = _crc_table()


def _crc(c, data):
    for b in data:
        c = ((c << 8) & M32) ^ _CRC[(c >> 24) ^ b]
    return c


def _mulx(x, poly):
    for _ in range(32):
        top = x & 0x80000000
        x = (x << 1) & M32
        if top:
            x ^= poly
    return x


_STREAMS = {}


def key_stream(key):
    """One period (17*19*23*29 bytes) of the key stream for this key."""
    k = (key[0], tuple(key[1]))
    if k not in _STREAMS:
        h = (~_crc(0, key[0].encode("ascii"))) & M32
        tables = []
        for word, mask, n in zip(key[1], TABLE_MASKS, TABLE_LENGTHS):
            h = (~_mulx(h, word)) & M32
            x, t = h & mask, []
            for _ in range(n):  # low byte out, then turn the n-bit value right by 8
                t.append(x & 0xFF)
                x = ((x & 0xFF) << (n - 8)) | (x >> 8)
            tables.append(t)
        t17, t19, t23, t29 = tables
        _STREAMS[k] = bytes(t17[p % 17] ^ t19[p % 19] ^ t23[p % 23] ^ t29[p % 29]
                            for p in range(17 * 19 * 23 * 29))
    return _STREAMS[k]


def xcrypt(data, offset, key):
    """Encrypt or decrypt (the same XOR). offset = where data starts in the file."""
    n = len(data)
    if not n:
        return b""
    ks = key_stream(key)
    start = offset % len(ks)
    stream = (ks * ((start + n) // len(ks) + 1))[start:start + n]
    return (int.from_bytes(data, "big") ^ int.from_bytes(stream, "big")).to_bytes(n, "big")


def key_from_eboot(path):
    """Read the save key and the title id from a decrypted EBOOT.elf. The EBOOT has a small table
    {key*, "XXXX-00000", "XXXX00000", "GT.VOL", ...}; it is found through the "GT.VOL" string."""
    try:
        d = open(path, "rb").read()
    except OSError as e:
        raise Fail("Cannot read %s (%s)." % (path, e.strerror))
    if d[:4] != b"\x7fELF" or d[4] != 2:
        raise Fail("%s is not a decrypted EBOOT.elf." % path)
    phoff = struct.unpack(">Q", d[0x20:0x28])[0]
    size, count = struct.unpack(">HH", d[0x36:0x3A])
    segs = []
    for i in range(count):
        t, _, off, va, _, fs, _ = struct.unpack(">IIQQQQQ", d[phoff + i * size:phoff + i * size + 48])
        if t == 1:
            segs.append((va, off, fs))

    def rd(a, k):
        for va, off, fs in segs:
            if va <= a and a + k <= va + fs:
                return d[off + a - va:off + a - va + k]

    def va_of(o):
        for va, off, fs in segs:
            if off <= o < off + fs:
                return va + o - off

    def cstr(a, k=64):
        b = rd(a, k)
        return b.split(b"\0")[0].decode("ascii", "replace") if b else ""

    i = d.find(b"\0GT.VOL\0")
    while i >= 0:
        va = va_of(i + 1)
        if va is not None:
            pat = struct.pack(">I", va)
            j = d.find(pat)
            while j >= 0:
                vj = va_of(j)
                if j % 4 == 0 and vj is not None:
                    kp, _, tp = struct.unpack(">III", rd(vj - 12, 12) or b"\0" * 12)
                    ko = rd(kp, 8)
                    if ko:
                        sp, wp = struct.unpack(">II", ko)
                        s, w = cstr(sp), rd(wp, 16)
                        if s and w and re.fullmatch(r"[A-Z]+-\d+", s):
                            tid = cstr(tp, 16)
                            return (s, struct.unpack(">4I", w)), (tid if re.fullmatch(r"[A-Z]{4}\d{5}", tid) else None)
                j = d.find(pat, j + 1)
        i = d.find(b"\0GT.VOL\0", i + 1)
    raise Fail("No save key found in %s. Is it a GT5 EBOOT.elf?" % path)


# ------------------------------------------------------------------ the track file (.pwy)
PATHWAY_MAGIC = 0x35595750   # '5YWP'
GENPARAM_MAGIC = 0x35504743  # '5PGC'
NEWEST_VERSION = 0x00050000  # the game refuses tracks newer than this


def unpack_time(v):
    """The game's packed date: years since 1970 (6 bits), month 4, day 5, hour 5, minute 6, second 6."""
    return {"raw": v, "year": 1970 + (v >> 26), "month": (v >> 22) & 15, "day": (v >> 17) & 31,
            "hour": (v >> 12) & 31, "minute": (v >> 6) & 63, "second": v & 63}


def pack_time(t):
    if isinstance(t, int):
        return t & M32
    if "year" in t:
        return (((t["year"] - 1970) & 63) << 26 | (t["month"] & 15) << 22 | (t["day"] & 31) << 17 |
                (t["hour"] & 31) << 12 | (t["minute"] & 63) << 6 | (t["second"] & 63))
    return t["raw"] & M32


def unframe(plain):
    """The archive around the track: 0x0E, u32 size, two tag bytes, u32 n, n bytes of track, end byte."""
    if len(plain) < 12 or plain[0] != 0x0E:
        raise ValueError("not a track archive")
    if struct.unpack_from(">I", plain, 1)[0] != len(plain) - 1:
        raise ValueError("the archive size does not match the file")
    n = struct.unpack_from(">I", plain, 7)[0]
    payload = plain[11:11 + n]
    if len(payload) != n:
        raise ValueError("the track data runs past the end of the file")
    return payload, {"tag": plain[5], "sub": plain[6], "tail": plain[11 + n:].hex()}


def frame(payload, fr=None):
    fr = fr or {"tag": 0x0A, "sub": 0x06, "tail": "00"}
    body = bytes([fr["tag"] & 0xFF, fr["sub"] & 0xFF]) + struct.pack(">I", len(payload)) + payload + bytes.fromhex(fr["tail"])
    return b"\x0e" + struct.pack(">I", len(body) + 4) + body


class _Reader:
    def __init__(self, b):
        self.b, self.o = b, 0

    def u32(self):
        v = struct.unpack_from(">I", self.b, self.o)[0]
        self.o += 4
        return v

    def u64(self):
        v = struct.unpack_from(">Q", self.b, self.o)[0]
        self.o += 8
        return v

    def f32(self, n=None):
        if n is None:
            v = struct.unpack_from(">f", self.b, self.o)[0]
            self.o += 4
            return v
        v = list(struct.unpack_from(">%df" % n, self.b, self.o))
        self.o += 4 * n
        return v

    def count(self, item_size):
        n = self.u32()
        if n * item_size > len(self.b) - self.o:
            raise ValueError("a list count runs past the end of the track")
        return n

    def text(self):
        n = self.count(1)
        s = self.b[self.o:self.o + n]
        self.o += n + ((-n) & 3)
        return s.decode("utf-8", "surrogateescape")


def parse_pathway(buf):
    r = _Reader(buf)
    pw = {"magic": r.u32()}
    if pw["magic"] != PATHWAY_MAGIC:
        raise ValueError("this is not a Course Maker track")
    pw["version"] = r.u32()
    pw["flags"] = r.u32()                                # bit 0: the track is a closed loop
    pw["template_course_code"] = "0x%016X" % r.u64()     # the scenery the track was made in
    pw["length"] = r.f32()
    pw["title"] = r.text()
    pw["author"] = r.text()
    pw["unknown_dc"] = r.u32()
    pw["datetime"] = unpack_time(r.u32())                # race start date and time
    pw["start_distance"] = r.f32()
    pw["goal_distance"] = r.f32()
    pw["cross_sections"] = [r.f32(15) for _ in range(r.count(60))]   # 5 points (x, y, z) per row; [2] = centre
    pw["segments"] = [dict(zip(("points", "start_index", "radius"), (r.u32(), r.u32(), r.f32())))
                      for _ in range(r.count(12))]       # radius 0 = straight
    pw["vec94"] = [r.f32(4) for _ in range(r.count(16))]
    n = r.count(4)
    pw["section_boundaries"] = r.f32(n) if n else []
    pw["zones"] = [dict(zip(("kind", "start", "end"), (r.u32(), r.f32(), r.f32())))
                   for _ in range(r.count(12))]
    m = r.u32()
    if m == 0:
        pw["generate_param"] = None
    elif m != GENPARAM_MAGIC:
        raise ValueError("the Course Maker settings in this track are damaged")
    else:
        gp = {"magic": m, "version": r.u32(), "kind": r.u32(), "seed": r.u32(), "lengthType": r.u32(),
              "lengthy": r.f32(), "useRandomSeed": r.u32(), "weather": r.u32(),
              "startDateTime": unpack_time(r.u32())}
        gp["sections"] = [dict(zip(("width", "curvy", "sharpness", "bank_angularity"), r.f32(4)))
                          for _ in range(r.count(16))]
        pw["generate_param"] = gp
    rest = buf[r.o:]
    if rest.strip(b"\0"):
        pw["payload_tail"] = rest.hex()
    return pw


def _pad4(n):
    return n + ((-n) & 3)


def game_buffer_size(pw):
    """The buffer size the game itself uses when it saves a track (the end is zero-filled)."""
    t = len(pw["title"].encode("utf-8", "surrogateescape"))
    a = len(pw["author"].encode("utf-8", "surrogateescape"))
    gp = pw.get("generate_param")
    gps = ((0x28 + 16 * len(gp["sections"])) & ~7) if gp else 0
    return (4 * len(pw["section_boundaries"]) + 0xE8 + 12 * len(pw["segments"]) + _pad4(t) + 4 + gps +
            _pad4(a) + 60 * len(pw["cross_sections"]) + 16 * len(pw["vec94"]) + 20 * len(pw["zones"]) + 0xC)


def build_pathway(pw):
    out = bytearray()

    def u32(v):
        out.extend(struct.pack(">I", int(v) & M32))

    def f32(v):
        out.extend(struct.pack(">f", float(v)))

    def text(s):
        b = s.encode("utf-8", "surrogateescape")
        u32(len(b))
        out.extend(b + b"\0" * ((-len(b)) & 3))

    u32(pw.get("magic", PATHWAY_MAGIC))
    u32(pw.get("version", NEWEST_VERSION))
    u32(pw["flags"])
    out.extend(struct.pack(">Q", int(pw["template_course_code"], 0)))
    f32(pw["length"])
    text(pw["title"])
    text(pw["author"])
    u32(pw["unknown_dc"])
    u32(pack_time(pw["datetime"]))
    f32(pw["start_distance"])
    f32(pw["goal_distance"])
    u32(len(pw["cross_sections"]))
    for row in pw["cross_sections"]:
        if len(row) != 15:
            raise ValueError("every cross_sections row needs 15 numbers (5 points x, y, z)")
        for v in row:
            f32(v)
    u32(len(pw["segments"]))
    for s in pw["segments"]:
        u32(s["points"])
        u32(s["start_index"])
        f32(s["radius"])
    u32(len(pw["vec94"]))
    for q in pw["vec94"]:
        if len(q) != 4:
            raise ValueError("every vec94 entry needs 4 numbers")
        for v in q:
            f32(v)
    u32(len(pw["section_boundaries"]))
    for v in pw["section_boundaries"]:
        f32(v)
    u32(len(pw["zones"]))
    for z in pw["zones"]:
        u32(int(z["kind"]) & 0xFF)
        f32(z["start"])
        f32(z["end"])
    gp = pw.get("generate_param")
    if not gp:
        u32(0)
    else:
        u32(gp.get("magic", GENPARAM_MAGIC))
        u32(gp.get("version", NEWEST_VERSION))
        u32(gp["kind"])
        u32(gp["seed"])
        u32(gp["lengthType"])
        f32(gp["lengthy"])
        u32(int(gp["useRandomSeed"]) & 0xFF)
        u32(gp["weather"])
        u32(pack_time(gp["startDateTime"]))
        u32(len(gp["sections"]))
        for s in gp["sections"]:
            f32(s["width"])
            f32(s["curvy"])
            f32(s["sharpness"])
            f32(s["bank_angularity"])
    if "payload_tail" in pw:
        out.extend(bytes.fromhex(pw["payload_tail"]))
    size = max(game_buffer_size(pw), len(out))
    return bytes(out) + b"\0" * (size - len(out))


def check_pathway(pw):
    """Refuse tracks the game would not load or that point outside their own road."""
    if pw.get("version", 0) > NEWEST_VERSION:
        raise ValueError("the track was made by a newer version of the game")
    rows = len(pw["cross_sections"])
    if rows < 2:
        raise ValueError("the track has no road")
    for s in pw["segments"]:
        if s["start_index"] + s["points"] > rows:
            raise ValueError("a straight or corner points past the end of the road")
    for v in pw["cross_sections"]:
        if not all(math.isfinite(x) for x in v):
            raise ValueError("the road has a point that is not a number")


START_ROOM = 30.0            # metres the first piece goes on behind the start line
JOIN_FOR = ("BCUS98114", "BCJS30001")      # discs whose version 1.00 the port has no help for (src/gt5_courseroom.cpp course_strip)


def start_in_first_piece(pw):
    """Join a loop's pieces up to the start line into one when the line lies behind the first.

    The game lays a path once round the road, from the line to the end of the first piece and on, and puts the cars
    on the grid by it. Its own tracks have the line in the first piece. With the line behind it the cars stand beside
    the road, and with more than 100 m between them the game stops while loading the track. The port sees to that
    while the game runs, for every version whose code it knows. This is for the others. The road's shape stays as it
    is. True when something was joined.
    """
    segs, c, line = pw["segments"], [r[6:9] for r in pw["cross_sections"]], pw["start_distance"]
    if not pw["flags"] & 1 or len(segs) < 2 or not c:
        return False
    run = [0.0]
    for i in range(len(c) - 1):
        run.append(run[-1] + math.dist(c[i], c[i + 1]))

    def end():
        return run[max(0, min(len(run) - 1, segs[0]["start_index"] + segs[0]["points"] - 1))]
    if end() >= line:
        return False
    while len(segs) > 1 and end() < line + START_ROOM:
        segs[0:2] = [{"points": segs[0]["points"] + segs[1]["points"] - 1, "start_index": segs[0]["start_index"], "radius": 0.0}]
    return True


def f32r(v):
    return struct.unpack(">f", struct.pack(">f", v))[0]


def list_values(pw):
    """What the game's track list shows: length, height difference, longest straight, corners."""
    c = [r[6:9] for r in pw["cross_sections"]]
    run = [0.0]
    for i in range(len(c) - 1):
        run.append(run[-1] + math.dist(c[i], c[i + 1]))
    ys = [p[1] for p in c] or [0.0]
    straights = []
    for s in pw["segments"] if c else []:
        a, b = min(s["start_index"], len(c) - 1), min(s["start_index"] + s["points"] - 1, len(c) - 1)
        if s["radius"] == 0.0 and math.dist(c[a], c[b]) >= 0.98 * (run[b] - run[a]):      # not pieces joined into one
            straights.append(run[b] - run[a])
    gp = pw.get("generate_param") or {}
    return {"length": f32r(pw["length"]), "elevation": f32r(max(ys) - min(ys)),
            "straight": f32r(max(straights) if straights else 0.0),
            "corner": sum(1 for s in pw["segments"] if s["radius"] != 0.0),
            "weather": int(gp.get("weather", 0))}


# ------------------------------------------------------------------ thumbnails
# The game's own Course Maker draws course\L and course\M when it saves a track, and nothing redraws them
# from the .pwy: Arcade > My Tracks shows the L picture, the track list's icon is the M one. When "write"
# changes a track's shape they are drawn again here the way the game draws them (measured on a picture the
# game made): the centre line (point 2 of each row) from above, x to the right and z down, centred on its
# bounding box, scaled so the box's half diagonal is 0.86 of half the picture's height.
#   L (384x216): a black band (alpha 153, about 12 px wide) with a 2 px yellow line (255,220,36) at alpha 178.
#   M (192x108): an opaque yellow line (230,216,36) about 3 px wide in a soft black edge (alpha up to 175).
# Plain zlib PNG, so no image library is needed. GT5 Course Maker (Thumbs in GameStore.cs) draws the same.
THUMB_SIZES = (("L", 384, 216), ("M", 192, 108))


def _clamp01(v):
    return 0.0 if v < 0.0 else 1.0 if v > 1.0 else v


def centre_line(pw):
    return [(r[6], r[8]) for r in pw["cross_sections"]]


def render_thumb(points, closed, w, h):
    """The picture as w*h RGBA bytes (straight alpha)."""
    px = bytearray(w * h * 4)
    if len(points) < 2:
        return px
    small = h <= (108 + 216) // 2
    k = h / (108.0 if small else 216.0)
    xs = [p[0] for p in points]
    zs = [p[1] for p in points]
    x0, x1, z0, z1 = min(xs), max(xs), min(zs), max(zs)
    s = 0.86 * (h / 2.0) / max(1.0, 0.5 * math.hypot(x1 - x0, z1 - z0))
    cx, cz = (x0 + x1) / 2.0, (z0 + z1) / 2.0
    line = []
    for i, (x, z) in enumerate(points):
        q = ((x - cx) * s + w / 2.0, (z - cz) * s + h / 2.0)
        if line and i < len(points) - 1 and abs(q[0] - line[-1][0]) + abs(q[1] - line[-1][1]) < 0.33:
            continue
        line.append(q)
    if closed and len(line) > 2 and line[0] != line[-1]:
        line.append(line[0])
    reach = (4.0 if small else 6.2) * k + 1.0
    far = reach * reach
    dist = [far] * (w * h)          # squared distance to the line, near the line only
    for (ax, ay), (bx, by) in zip(line, line[1:]):
        vx, vy = bx - ax, by - ay
        vv = vx * vx + vy * vy
        xa, xb = max(0, int(math.floor(min(ax, bx) - reach))), min(w - 1, int(math.ceil(max(ax, bx) + reach)))
        ya, yb = max(0, int(math.floor(min(ay, by) - reach))), min(h - 1, int(math.ceil(max(ay, by) + reach)))
        for y in range(ya, yb + 1):
            uy = y + 0.5 - ay
            row = y * w
            for x in range(xa, xb + 1):
                ux = x + 0.5 - ax
                t = (ux * vx + uy * vy) / vv if vv > 1e-12 else 0.0
                t = 0.0 if t < 0.0 else 1.0 if t > 1.0 else t
                dx, dy = ux - t * vx, uy - t * vy
                d = dx * dx + dy * dy
                if d < dist[row + x]:
                    dist[row + x] = d
    if small:
        colour, top = (230, 216, 36), 255
    else:
        colour, top = (255, 220, 36), 178
    for i, d2 in enumerate(dist):
        if d2 >= far:
            continue
        d = math.sqrt(d2)
        if small:
            edge, cover = 175.0 * _clamp01((4.0 * k - d) / (1.6 * k)), _clamp01(2.1 * k - d)
        else:
            edge, cover = 153.0 * _clamp01(6.2 * k - d), _clamp01(1.5 * k - d)
        a = int(round(edge * (1.0 - cover) + top * cover))
        if a <= 0:
            continue
        px[4 * i:4 * i + 4] = bytes((int(round(colour[0] * cover)), int(round(colour[1] * cover)),
                                     int(round(colour[2] * cover)), a))
    return px


def png_bytes(w, h, rgba):
    import zlib
    raw = bytearray()
    for y in range(h):
        raw.append(0)
        raw += rgba[y * w * 4:(y + 1) * w * 4]

    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data) & M32)
    return (b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0))
            + chunk(b"IDAT", zlib.compress(bytes(raw), 9)) + chunk(b"IEND", b""))


def track_thumbs(pw):
    """{"L": png bytes, "M": png bytes} drawn from the track's centre line."""
    pts, closed = centre_line(pw), bool(pw["flags"] & 1)
    return {size: png_bytes(w, h, render_thumb(pts, closed, w, h)) for size, w, h in THUMB_SIZES}


def decode_track(raw, key):
    """Encrypted or plain .pwy bytes -> (frame, pathway)."""
    plain = raw if raw[:1] == b"\x0e" else xcrypt(raw, 0, key)
    payload, fr = unframe(plain)
    pw = parse_pathway(payload)
    return fr, pw


def encode_track(fr, pw, key):
    return xcrypt(frame(build_pathway(pw), fr), 0, key)


# ------------------------------------------------------------------ system.db
DB_HEADER = 0x200
JD_SECONDS_AT_1970 = 210866760000   # the track list keeps times as Julian day x 86400


def db_time_now():
    return int(time.time()) + JD_SECONDS_AT_1970


def db_time_from_packed(t):
    t = unpack_time(pack_time(t))
    try:
        return calendar.timegm((t["year"], t["month"], t["day"], t["hour"], t["minute"], t["second"])) + JD_SECONDS_AT_1970
    except (ValueError, OverflowError):
        return JD_SECONDS_AT_1970


class SystemDb:
    def __init__(self, path, key):
        self.path, self.key = path, key
        try:
            self.raw = open(path, "rb").read()
        except OSError:
            raise Fail("The save has no db\\system.db yet. Start the game once with this save, then try again.")
        head = xcrypt(self.raw[:DB_HEADER], 0, key)
        if head[:8] != b"PDIPREAL":
            raise Fail("The save key does not open this save's system.db (another release's save?).")
        self.head = head
        self.capacity = struct.unpack_from(">I", head, 0x0C)[0]
        used = struct.unpack_from(">I", head, 0x14)[0]
        if len(self.raw) < DB_HEADER + used or used > self.capacity or used % 512:
            raise Fail("system.db is laid out in a way this tool does not know; nothing was changed.")
        self.sqlite = xcrypt(self.raw[DB_HEADER:DB_HEADER + used], DB_HEADER, key)
        if self.sqlite[:16] != b"SQLite format 3\0":
            raise Fail("system.db does not open with this save key; nothing was changed.")

    def _copy(self):
        tmp = tempfile.mkdtemp(prefix="gt5_tracks_")
        p = os.path.join(tmp, "system.sqlite")
        with open(p, "wb") as f:
            f.write(self.sqlite)
        return tmp, p

    def rows(self):
        tmp, p = self._copy()
        try:
            con = sqlite3.connect(p)
            try:
                cur = con.execute("SELECT * FROM t_course_files ORDER BY id")
                cols = [c[0] for c in cur.description]
                return [dict(zip(cols, r)) for r in cur.fetchall()]
            except sqlite3.OperationalError:
                return []
            finally:
                con.close()
        finally:
            shutil.rmtree(tmp, ignore_errors=True)

    def columns(self):
        """The track list's columns: 2.xx has five more, online_race among them."""
        tmp, p = self._copy()
        try:
            con = sqlite3.connect(p)
            try:
                return {r[1] for r in con.execute("PRAGMA table_info(t_course_files)")}
            finally:
                con.close()
        finally:
            shutil.rmtree(tmp, ignore_errors=True)

    def change(self, fn):
        """Run fn(connection) on a copy, check it, and keep the new SQLite bytes (not yet saved)."""
        tmp, p = self._copy()
        try:
            con = sqlite3.connect(p)
            try:
                fn(con)
                con.commit()
                ok = con.execute("PRAGMA integrity_check").fetchone()[0]
            finally:
                con.close()
            if ok != "ok":
                raise Fail("The changed track list failed SQLite's own check; nothing was changed.")
            with open(p, "rb") as f:
                new = f.read()
        finally:
            shutil.rmtree(tmp, ignore_errors=True)
        if len(new) > self.capacity or len(new) % 512:
            raise Fail("The game's database is full; nothing was changed.")
        self.sqlite = new

    def save(self, stamp):
        backup = keep_backup(self.path, stamp)
        head = bytearray(self.head)
        struct.pack_into(">I", head, 0x14, len(self.sqlite))
        body = xcrypt(bytes(head) + self.sqlite, 0, self.key)
        out = body + self.raw[len(body):]
        if len(out) < DB_HEADER + self.capacity:
            out += b"\0" * (DB_HEADER + self.capacity - len(out))
        write_file(self.path, out)
        return backup


# ------------------------------------------------------------------ the save folder
class Save:
    def __init__(self, folder, title_id=None, eboot=None, lock=False):
        folder = os.path.abspath(folder or DEFAULT_SAVE)
        if not os.path.isdir(folder):
            raise Fail("There is no save folder at %s." % folder)
        ekey = etid = None
        if eboot:
            ekey, etid = key_from_eboot(eboot)
        cands = []
        if os.path.basename(folder).upper() == "USRDIR":
            cands = [folder]
        elif os.path.isdir(os.path.join(folder, "USRDIR")):
            cands = [os.path.join(folder, "USRDIR")]
        else:
            base = os.path.join(folder, "game") if os.path.isdir(os.path.join(folder, "game")) else folder
            for name in sorted(os.listdir(base)):
                u = os.path.join(base, name, "USRDIR")
                if re.fullmatch(r"[A-Z]{4}\d{5}", name) and (os.path.isfile(os.path.join(u, "db", "system.db"))
                                                             or os.path.isdir(os.path.join(u, "course"))):
                    cands.append(u)
        want = title_id or etid
        if want:
            cands = [u for u in cands if os.path.basename(os.path.dirname(u)) == want] or cands
        if not cands:
            raise Fail("No GT5 save found in %s." % folder)
        if len(cands) > 1:
            ids = ", ".join(os.path.basename(os.path.dirname(u)) for u in cands)
            raise Fail("This save has more than one GT5 game folder (%s). Pick one with --title-id." % ids)
        self.usrdir = cands[0]
        self.title_id = os.path.basename(os.path.dirname(self.usrdir))
        if eboot:
            if etid and etid != self.title_id:
                raise Fail("That EBOOT.elf is for %s but the save folder is %s." % (etid, self.title_id))
            self.key = ekey
        elif self.title_id in BUILT_IN_KEYS:
            self.key = BUILT_IN_KEYS[self.title_id]
        else:
            # Other releases (the American one, for example): the install's own decrypted EBOOT.elf
            # (GT5\input, next to this scripts folder) holds the key.
            own = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "input", "EBOOT.elf")
            okey = None
            if os.path.isfile(own):
                try:
                    okey, otid = key_from_eboot(own)
                except Fail:
                    okey, otid = None, None
                if otid and otid != self.title_id:
                    okey = None
            if okey is None:
                raise Fail("The save key for %s is not built in. Run again with --eboot and that release's "
                           "EBOOT.elf (the decrypted one in the GT5\\input folder)." % self.title_id)
            self.key = okey
        self._db = None
        if lock:   # before anything of the save is read, so another tool's change can't be written over
            lock_save(self.usrdir)

    def db(self):
        if self._db is None:
            self._db = SystemDb(os.path.join(self.usrdir, "db", "system.db"), self.key)
        return self._db

    def track_path(self, slot):
        return os.path.join(self.usrdir, "course", "course%04d.pwy" % slot)

    def thumb_path(self, slot, size):
        return os.path.join(self.usrdir, "course", size, "course%04d.png" % slot)

    @staticmethod
    def game_names(slot):
        n = "course%04d" % slot
        return ("/APP_DATA/course/%s.pwy" % n, "/APP_DATA_RAW/course/M/%s.png" % n,
                "/APP_DATA_RAW/course/L/%s.png" % n)

    def row_for(self, slot, rows=None):
        name = self.game_names(slot)[0]
        for r in (self.db().rows() if rows is None else rows):
            if r.get("filename") == name:
                return r
        return None

    def read_track(self, slot):
        p = self.track_path(slot)
        try:
            raw = open(p, "rb").read()
        except OSError:
            raise Fail("There is no track in slot %d." % slot)
        try:
            return decode_track(raw, self.key)
        except (ValueError, struct.error) as e:
            raise Fail("The track in slot %d cannot be read: %s." % (slot, e))


def slot_of_name(name):
    m = re.search(r"course(\d+)\.pwy$", name or "")
    return int(m.group(1)) if m else None


def parse_slot(text):
    m = re.fullmatch(r"(?:course)?0*(\d{1,4})(?:\.pwy)?", str(text).strip(), re.I)
    if not m or int(m.group(1)) < 1:
        raise Fail("A slot is a track number such as 1 or course0001.")
    return int(m.group(1))


def stamp_now():
    return datetime.datetime.now().strftime("%Y%m%d-%H%M%S")


def write_file(path, data):
    """Write through a temporary file so a cut-off write never leaves half a file."""
    os.makedirs(os.path.dirname(path), exist_ok=True)
    tmp = path + ".writing"
    with open(tmp, "wb") as f:
        f.write(data)
        f.flush()
        os.fsync(f.fileno())
    os.replace(tmp, path)


KEEP_BACKUPS = 10   # copies kept of each file: system.db is 8 MB, and every change makes one


def keep_backup(path, stamp):
    """Copy path to path.backup-<stamp> (a new name even within the same second) and delete the oldest
    copies of that file beyond KEEP_BACKUPS. Returns the copy's name."""
    backup = "%s.backup-%s" % (path, stamp)
    n = 2
    while os.path.exists(backup):
        backup = "%s.backup-%s-%d" % (path, stamp, n)
        n += 1
    shutil.copy2(path, backup)
    folder, name = os.path.split(path)
    mine = re.compile(re.escape(name) + r"\.backup-(\d{8}-\d{6})(?:-(\d+))?$")
    old = []
    for f in os.listdir(folder):
        m = mine.match(f)
        if m:
            old.append((m.group(1), int(m.group(2) or 1), f))
    for _, _, f in sorted(old)[:-KEEP_BACKUPS]:
        try:
            os.remove(os.path.join(folder, f))
        except OSError:
            pass
    return backup


def write_all(files, db, stamp):
    """Write the files [(path, data, keep a copy of the old one)] and then the track list's staged change (db, or
    None), all or nothing: if a write fails, the files already written are put back and the list is left as it
    was. Returns the list's backup name (None without db)."""
    done = []
    try:
        for path, data, keep in files:
            old = None
            if os.path.isfile(path):
                with open(path, "rb") as f:
                    old = f.read()
                if keep:
                    keep_backup(path, stamp)
            write_file(path, data)
            done.append((path, old))
        return db.save(stamp) if db is not None else None
    except OSError as e:
        why = e.strerror or str(e)
        try:
            for path, old in reversed(done):
                if old is None:
                    os.remove(path)
                else:
                    write_file(path, old)
        except OSError:
            raise Fail("Could not write the save (%s). The track may be half changed: the .backup copies next to "
                       "its files are the old ones." % why)
        raise Fail("Could not write the save (%s); nothing was changed." % why)


# ------------------------------------------------------------------ one tool at a time
# course_tracks.py, ghosts.py and GT5 Course Maker change the same files (system.db above all): each takes a lock on
# the first byte of USRDIR\save_tools.lock before it reads what it is going to change, so two of them never write
# over each other. The system lets go of the lock when the program ends, however it ends. A program that holds the
# lock and runs this script for that same save says so with GT5_SAVE_LOCK_HELD (the lock file's path).
LOCK_FILE = "save_tools.lock"
LOCK_WAIT = 20   # seconds
_held_locks = {}


def lock_save(usrdir):
    path = os.path.abspath(os.path.join(usrdir, LOCK_FILE))
    key = os.path.normcase(path)
    if key in _held_locks:
        return
    held = os.environ.get("GT5_SAVE_LOCK_HELD", "")
    if held and os.path.normcase(os.path.abspath(held)) == key:
        _held_locks[key] = None
        return
    try:
        fd = os.open(path, os.O_RDWR | os.O_CREAT, 0o644)
    except OSError as e:
        raise Fail("Cannot use the save folder (%s)." % (e.strerror or e))
    until = time.monotonic() + LOCK_WAIT
    while True:
        try:
            if os.name == "nt":
                import msvcrt
                os.lseek(fd, 0, os.SEEK_SET)
                msvcrt.locking(fd, msvcrt.LK_NBLCK, 1)
            else:
                import fcntl
                fcntl.flock(fd, fcntl.LOCK_EX | fcntl.LOCK_NB)
            break
        except OSError:
            if time.monotonic() >= until:
                os.close(fd)
                raise Fail("Another tool is changing this save right now (GT5 Course Maker, or the launcher's "
                           "Tracks or Ghosts window). Try again once it has finished; nothing was changed.")
            time.sleep(0.25)
    _held_locks[key] = fd   # kept until the program ends


def game_running():
    try:
        if os.name == "nt":
            # bytes: tasklist answers in the console's code page, which Python's own can't always read
            out = subprocess.run(["tasklist", "/FI", "IMAGENAME eq gt5.exe", "/FO", "CSV", "/NH"],
                                 capture_output=True, timeout=30).stdout or b""
            return b"gt5.exe" in out.lower()
        return subprocess.run(["pgrep", "-x", "gt5"], capture_output=True, timeout=30).returncode == 0
    except (OSError, subprocess.SubprocessError):
        return False


def must_not_run(args):
    if not args.force and game_running():
        raise Fail("GT5 is running. Close it first: the game keeps the track list in memory and would "
                   "write over this change.")


# ------------------------------------------------------------------ commands
def cmd_list(args):
    save = Save(args.dir or args.save, args.title_id, args.eboot)
    try:
        rows = save.db().rows()
    except Fail:
        rows = []
    seen, out = set(), []
    for r in rows:
        slot = slot_of_name(r.get("filename"))
        if slot is None or slot in seen:
            continue
        seen.add(slot)
        out.append(track_entry(save, slot, r))
    cdir = os.path.join(save.usrdir, "course")
    if os.path.isdir(cdir):
        for name in sorted(os.listdir(cdir)):
            slot = slot_of_name(name) if name.endswith(".pwy") else None
            if slot is not None and slot not in seen:
                seen.add(slot)
                out.append(track_entry(save, slot, None))
    out.sort(key=lambda e: e["slot"])
    json.dump({"save": save.usrdir, "title_id": save.title_id, "tracks": out}, sys.stdout, indent=1,
              ensure_ascii=False)
    sys.stdout.write("\n")


def track_entry(save, slot, row):
    e = {"slot": slot, "title": None, "author": None, "length": None, "corners": None,
         "file": save.track_path(slot), "file_exists": os.path.isfile(save.track_path(slot)),
         "thumbnails": {s: (save.thumb_path(slot, s) if os.path.isfile(save.thumb_path(slot, s)) else None)
                        for s in ("M", "L")},
         "in_list": row is not None}
    if row is not None:
        e.update(title=row.get("title"), author=row.get("author"), length=row.get("length"),
                 corners=row.get("corner"), genre=row.get("genre"), favorite=bool(row.get("favorite")))
        e["scenery"] = SCENERY_NAMES.get(row.get("genre"))
    if e["file_exists"]:
        try:
            _, pw = save.read_track(slot)
            v = list_values(pw)
            if row is None:
                e.update(title=pw["title"], author=pw["author"], length=v["length"], corners=v["corner"])
                e["scenery"] = SCENERY_NAMES.get(KNOWN_GENRES.get(pw["template_course_code"]))
        except Fail as err:
            e["error"] = str(err)
    return e


def cmd_export(args):
    save = Save(args.save, args.title_id, args.eboot)
    slot = parse_slot(args.slot)
    fr, pw = save.read_track(slot)
    plain = xcrypt(open(save.track_path(slot), "rb").read(), 0, save.key)  # the game's bytes, unencrypted
    thumbs = {}
    for s in ("M", "L"):
        try:
            thumbs[s] = open(save.thumb_path(slot, s), "rb").read()
        except OSError:
            raise Fail("Track %d has no %s thumbnail (course\\%s\\course%04d.png)." % (slot, s, s, slot))
    try:
        row = save.row_for(slot)
    except Fail:
        row = None
    v = list_values(pw)
    info = {"format": "gt5-course-track", "version": 1, "pwy": "plain",
            "title": pw["title"], "author": pw["author"],
            "template_course_code": pw["template_course_code"],
            "genre": (row or {}).get("genre") or genre_for(save, pw),
            "length": (row or {}).get("length", v["length"]),
            "elevation": (row or {}).get("elevation", v["elevation"]),
            "straight": (row or {}).get("straight", v["straight"]),
            "corner": (row or {}).get("corner", v["corner"]),
            "weather": (row or {}).get("weather", v["weather"]),
            "start_datetime": (row or {}).get("start_datetime", db_time_from_packed(pw["datetime"])),
            "comment": (row or {}).get("comment") or "",
            "from_title_id": save.title_id}
    for k in ("online_race", "weather_value0", "initial_retention", "weather_accel", "time_progress_speed"):
        if isinstance((row or {}).get(k), (int, float)):   # 2.xx saves only
            info[k] = row[k]
    out = os.path.abspath(args.zip)
    tmp = out + ".writing"
    with zipfile.ZipFile(tmp, "w", zipfile.ZIP_DEFLATED) as z:
        z.writestr("course.json", json.dumps(info, indent=1, ensure_ascii=False))
        z.writestr("course.pwy", plain)
        z.writestr("thumb_M.png", thumbs["M"])
        z.writestr("thumb_L.png", thumbs["L"])
    os.replace(tmp, out)
    print("Exported track %d \"%s\" to %s" % (slot, pw["title"], out))


# The track list groups tracks by the course label of the scenery they were made in
# (t_course_files.genre). A template code is 0x29 (the SpecDB COURSE table) << 32 | the row id;
# labels and ids from the 1.00 SpecDB's COURSE label file, names as Arcade > My Tracks shows them
# (in capitals). The game shows no name for template02-04 (it prints the label). template12-20 are
# themes the 2.11 Course Maker offers with the Master Mod (2.11 SpecDB labels; names from its
# Arcade text, CourseNameI18n; template15 is not offered).
KNOWN_THEMES = {
    "0x00000029000000F1": ("template01", "LI\u00c8GE GRAVEL"),
    "0x00000029000000F2": ("template02", None),
    "0x00000029000000F5": ("template03", None),
    "0x00000029000000F6": ("template04", None),
    "0x0000002900000100": ("template05", "EIFEL CIRCUIT"),
    "0x0000002900000101": ("template06", "TOSCANA TARMAC"),
    "0x0000002900000102": ("template07", "MT ASO TARMAC"),
    "0x0000002900000103": ("template08", "ALASKA SNOW"),
    "0x0000002900000105": ("template10", "EIFEL KART TRACK"),
    "0x0000002900000106": ("template11", "TOKYO BAY KART TRACK"),
    "0x0000002900000168": ("template12", "LIÈGE ALTERNATE GRAVEL"),
    "0x000000290000016A": ("template13", "LIÈGE GRAVEL UK1609"),
    "0x000000290000016B": ("template14", "LIÈGE ALTERNATE GRAVEL UK1609"),
    "0x000000290000016D": ("template16", "EIFEL ALTERNATE CIRCUIT UK1609"),
    "0x000000290000016E": ("template17", "EIFEL CIRCUIT UK1609"),
    "0x000000290000016F": ("template18", "TOSCANA TARMAC UK1609"),
    "0x0000002900000170": ("template19", "EIFEL KART UK1609"),
    "0x0000002900000171": ("template20", "EIFEL KART 2 UK1609"),
}
KNOWN_GENRES = {code: label for code, (label, _) in KNOWN_THEMES.items()}
SCENERY_NAMES = {label: name for label, name in KNOWN_THEMES.values() if name}


def genre_for(save, pw):
    code = pw["template_course_code"]
    try:
        rows = save.db().rows()
    except Fail:
        rows = []
    for r in rows:
        slot = slot_of_name(r.get("filename"))
        if slot is None or not r.get("genre"):
            continue
        try:
            _, other = save.read_track(slot)
        except Fail:
            continue
        if other["template_course_code"] == code:
            return r["genre"]
    return KNOWN_GENRES.get(code)


ZIP_LIMITS = {"course.json": 1 << 20, "course.pwy": 16 << 20, "thumb_M.png": 4 << 20, "thumb_L.png": 4 << 20}


def read_zip(path):
    try:
        z = zipfile.ZipFile(path)
    except (OSError, zipfile.BadZipFile):
        raise Fail("%s is not a track zip." % path)
    with z:
        names = {i.filename: i for i in z.infolist()}
        missing = [n for n in ZIP_LIMITS if n not in names]
        if missing:
            raise Fail("The zip is missing %s, so it is not a track made by export." % ", ".join(missing))
        files = {}
        for n, limit in ZIP_LIMITS.items():
            if names[n].file_size > limit:
                raise Fail("%s in the zip is too large to be a track." % n)
            try:
                files[n] = z.read(n)
            except (zipfile.BadZipFile, zlib.error, EOFError, OSError, RuntimeError, NotImplementedError, ValueError):
                raise Fail("%s in the zip is damaged." % n)
    try:
        info = json.loads(files["course.json"].decode("utf-8"))
        if not isinstance(info, dict) or info.get("format") != "gt5-course-track":
            raise ValueError
    except ValueError:
        raise Fail("course.json in the zip is not a track description.")
    return info, files


# What the game's own dialogs take: a track title of up to 24 characters and a comment of up to 140
# (race_course_edit SaveAsDialog, gtmode SettingCommentDialog). Titles and authors are kept to 64 bytes, as set-title,
# GT5 Course Maker and the real circuits allow (so their names aren't cut), comments to the game's 140 characters.
TITLE_MAX, AUTHOR_MAX, COMMENT_MAX = 64, 64, 140


def clean_text(s, max_bytes=None, max_chars=None):
    """Text from a file for the game's list: valid UTF-8, no control characters, cut to the limit."""
    s = s if isinstance(s, str) else ""
    s = s.encode("utf-8", "surrogateescape").decode("utf-8", "replace")
    s = "".join(c for c in s if ord(c) >= 32 and ord(c) != 127).strip()
    if max_chars is not None:
        s = s[:max_chars]
    if max_bytes is not None:
        s = s.encode("utf-8")[:max_bytes].decode("utf-8", "ignore")
    return s


def png_size(data):
    """(width, height) of a PNG picture, None when it isn't one."""
    if len(data) < 24 or data[:8] != b"\x89PNG\r\n\x1a\n" or data[12:16] != b"IHDR":
        return None
    return struct.unpack(">II", data[16:24])


def cmd_import(args):
    save = Save(args.save, args.title_id, args.eboot, lock=True)
    info, files = read_zip(args.zip)
    try:
        fr, pw = decode_track(files["course.pwy"], save.key)
        check_pathway(pw)
    except (ValueError, struct.error) as e:
        raise Fail("The track in the zip cannot be used: %s." % e)
    # A shared zip can say anything: the title and author (in the track file and the list) and the comment are cut to
    # the limits above, and a picture that isn't the game's size (L 384x216, M 192x108) is drawn from the track.
    pw["title"] = clean_text(pw["title"], TITLE_MAX) or "Shared track"
    pw["author"] = clean_text(pw["author"], AUTHOR_MAX)
    comment = clean_text(info.get("comment"), max_chars=COMMENT_MAX)
    drawn = None
    for size, w, h in THUMB_SIZES:
        n = "thumb_%s.png" % size
        if png_size(files[n]) != (w, h):
            drawn = drawn or track_thumbs(pw)
            files[n] = drawn[size]
    db = save.db()
    rows = db.rows()
    genre = args.genre or info.get("genre") or genre_for(save, pw)
    if not genre or not re.fullmatch(r"[A-Za-z0-9_]{1,64}", str(genre)):
        raise Fail("Cannot tell which scenery this track uses for the track list. Run again with --genre "
                   "and the name another track of the same scenery has in \"list\" (e.g. template06).")
    must_not_run(args)
    used = {slot_of_name(r.get("filename")) for r in rows}
    slot = 1
    while (slot in used or os.path.exists(save.track_path(slot)) or os.path.exists(save.thumb_path(slot, "M"))
           or os.path.exists(save.thumb_path(slot, "L"))):
        slot += 1
    if slot > 9999:
        raise Fail("There is no free track slot left.")
    v = list_values(pw)          # as the player made it; then what the game needs
    if joins(save, db):
        start_in_first_piece(pw)

    def num(name, default):
        x = info.get(name, default)
        return x if isinstance(x, (int, float)) and math.isfinite(x) else default

    local_users = [r.get("local_userid") for r in rows if isinstance(r.get("local_userid"), int)]
    fname, mname, lname = Save.game_names(slot)
    row = {"filename": fname, "title": pw["title"], "genre": genre, "length": f32r(pw["length"]),
           "favorite": 0 if args.no_favorite else 1, "online": 0,
           "comment": comment, "datetime": db_time_now(), "grim_course_id": 0,
           "local_userid": max(set(local_users), key=local_users.count) if local_users else 1,
           "thumbnail_filename": mname, "elevation": float(num("elevation", v["elevation"])),
           "straight": float(num("straight", v["straight"])), "corner": int(num("corner", v["corner"])),
           "thumbnail_L_filename": lname, "author": pw["author"], "weather": int(num("weather", v["weather"])),
           "start_datetime": int(num("start_datetime", db_time_from_packed(pw["datetime"])))}
    # 2.xx saves have five more columns: the zip's values if it came from a 2.xx save, else what the game's own
    # table upgrade gives a 1.xx track (CourseFileUtil.initialize, 2.11).
    w = row["weather"]
    more = {"online_race": int(num("online_race", 0)),
            "weather_value0": float(num("weather_value0", -1.0 if w in (2, 3) else 1.0)),
            "initial_retention": int(num("initial_retention", 10 if w == 2 else 0)),
            "weather_accel": int(num("weather_accel", 0)), "time_progress_speed": int(num("time_progress_speed", 1))}

    def add(con):
        have = {r[1] for r in con.execute("PRAGMA table_info(t_course_files)")}
        full = dict(row, **{k: x for k, x in more.items() if k in have})
        nid = (con.execute("SELECT MAX(id) FROM t_course_files").fetchone()[0] or 0) + 1
        cols = ["id"] + list(full)
        con.execute("INSERT INTO t_course_files (%s) VALUES (%s)" % (", ".join(cols), ", ".join("?" * len(cols))),
                    [nid] + list(full.values()))

    try:
        db.change(add)
    except sqlite3.Error as e:
        raise Fail("The game's track list could not take the track (%s); nothing was changed." % e)
    backup = write_all([(save.track_path(slot), encode_track(fr, pw, save.key), False),
                        (save.thumb_path(slot, "M"), files["thumb_M.png"], False),
                        (save.thumb_path(slot, "L"), files["thumb_L.png"], False)], db, stamp_now())
    print("Imported \"%s\" as track %d (course%04d.pwy). The old track list is kept in %s"
          % (pw["title"], slot, slot, os.path.basename(backup)))


def stage_row(save, slot, values):
    """Change the list entry of a slot in memory, if the list has one (write_all saves it after the files).
    Returns the changed list, or None when the list has no entry for the slot."""
    db = save.db()
    if save.row_for(slot, db.rows()) is None:
        return None
    name = Save.game_names(slot)[0]
    sets = ", ".join("%s = ?" % k for k in values)
    try:
        db.change(lambda con: con.execute("UPDATE t_course_files SET %s WHERE filename = ?" % sets,
                                          list(values.values()) + [name]))
    except sqlite3.Error as e:
        raise Fail("The game's track list could not take the change (%s); nothing was changed." % e)
    return db


def joins(save, db):
    """Whether this save is of a game version that needs start_in_first_piece."""
    return save.title_id in JOIN_FOR and "online_race" not in db.columns()


def track_data(save, fr, pw):
    """The track file's bytes, checked to read back."""
    data = encode_track(fr, pw, save.key)
    decode_track(data, save.key)
    return data


def cmd_set_title(args):
    save = Save(args.save, args.title_id, args.eboot, lock=True)
    slot = parse_slot(args.slot)
    title = args.title.strip()
    if not title or len(title.encode("utf-8")) > TITLE_MAX or any(ord(c) < 32 for c in title):
        raise Fail("A title needs 1 to 64 bytes of text with no line breaks.")
    fr, pw = save.read_track(slot)
    must_not_run(args)
    pw["title"] = title
    data = track_data(save, fr, pw)
    # The list's change is made (in memory) before anything is written: if the list can't take it, nothing changes;
    # if a write fails, write_all puts the track file back.
    db = stage_row(save, slot, {"title": title})
    write_all([(save.track_path(slot), data, True)], db, stamp_now())
    print("Track %d is now called \"%s\"%s" % (slot, title, "" if db else " (it is not in the game's list)"))


def cmd_read(args):
    save = Save(args.save, args.title_id, args.eboot)
    slot = parse_slot(args.slot)
    fr, pw = save.read_track(slot)
    doc = {"format": "gt5-pwy", "frame": fr, "pathway": pw}
    with open(args.json, "w", encoding="utf-8") as f:
        json.dump(doc, f, indent=1, ensure_ascii=False)
    print("Wrote track %d \"%s\" to %s" % (slot, pw["title"], args.json))


def cmd_write(args):
    save = Save(args.save, args.title_id, args.eboot, lock=True)
    slot = parse_slot(args.slot)
    try:
        with open(args.json, encoding="utf-8") as f:
            doc = json.load(f)
    except (OSError, ValueError) as e:
        raise Fail("Cannot read %s as JSON (%s)." % (args.json, e))
    pw = doc.get("pathway", doc) if isinstance(doc, dict) else None
    fr = doc.get("frame") if isinstance(doc, dict) and "pathway" in doc else None
    try:
        data = frame(build_pathway(pw), fr)
        fr2, pw2 = decode_track(data, save.key)
        check_pathway(pw2)
    except (ValueError, KeyError, TypeError, AttributeError, struct.error) as e:
        raise Fail("The JSON is not a complete track (%s: %s)." % (type(e).__name__, e))
    exists = os.path.isfile(save.track_path(slot))
    in_list = save.row_for(slot) is not None
    if not exists and not in_list:
        raise Fail("Slot %d is empty. Make or import a track there first." % slot)
    must_not_run(args)
    # The game never redraws a track's pictures, so a changed shape gets new ones (the old ones are kept as
    # .backup files next to them); the same shape keeps the pictures it has.
    try:
        old = save.read_track(slot)[1] if exists else None
    except Fail:
        old = None
    reshaped = (old is None or centre_line(old) != centre_line(pw2) or (old["flags"] & 1) != (pw2["flags"] & 1)
                or not all(os.path.isfile(save.thumb_path(slot, s)) for s, _, _ in THUMB_SIZES))
    pictures = track_thumbs(pw2) if reshaped else None
    v = list_values(pw2)         # as the player made it; then what the game needs
    if joins(save, save.db()):
        start_in_first_piece(pw2)
    files = [(save.track_path(slot), track_data(save, fr2, pw2), True)]
    if pictures:
        files += [(save.thumb_path(slot, size), png, True) for size, png in pictures.items()]
    # The list's change first (in memory), then the files, then the list: write_all keeps that all or nothing.
    db = stage_row(save, slot, {"title": clean_text(pw2["title"]), "author": clean_text(pw2["author"]),
                                "length": v["length"], "elevation": v["elevation"], "straight": v["straight"],
                                "corner": v["corner"], "start_datetime": db_time_from_packed(pw2["datetime"])})
    write_all(files, db, stamp_now())
    print("Wrote \"%s\" into track %d%s%s" % (pw2["title"], slot, " with new pictures of its shape" if pictures else "",
                                             "" if db else " (it is not in the game's list)"))


# ------------------------------------------------------------------ real circuits
# Real-world circuits from other Gran Turismo games, as small JSON files (coursemaker\circuits\<id>.json):
# the centre line from OpenStreetMap (map data (c) OpenStreetMap contributors, Open Database License 1.0,
# https://www.openstreetmap.org/copyright), road widths and heights. No game data is in them. "circuit" lays
# one on a track the player made (a loop) the same way GT5 Course Maker's "New from a real circuit" does,
# and adds the result as a new track. The track's start area (grid, gantry, pits) stays exactly as the game made
# it; the circuit's straightest stretch runs through it.
CIRCUIT_VERGE = 3.0
CIRCUIT_JOIN = 300.0         # metres of the circuit used to join it onto the start area, at each end
CIRCUIT_JOIN_H = 120.0       # the same for matching the slope there
CIRCUIT_NEAR_REAL = 0.003    # metres of change accepted per metre nearer the real start/finish line
CIRCUIT_CORNER_COST = 5.0    # metres of change accepted to keep a gentle bend (the start area straightens what it covers)
CIRCUIT_KEEP_RADIUS = 150.0  # corners tighter than this (metres) are never straightened away
CIRCUIT_MAX_CHANGE = 40.0    # a circuit that would change by more than this (metres) is not built
START_RATIO = 0.37375        # the game's start line: 299 m into its 800 m start/finish unit
OSM_COMMENT = "Map data (c) OpenStreetMap contributors, ODbL"


def circuit_folders(extra=None):
    tries = ([extra] if extra else []) + [os.path.join(HERE, "..", "..", "coursemaker", "circuits"),
                                           os.path.join(HERE, "..", "..", "share_docs", "coursemaker", "circuits")]
    out = []
    for t in tries:
        t = os.path.normpath(os.path.abspath(t))
        if os.path.isdir(t) and t not in out:
            out.append(t)
    return out


def load_circuit(path):
    try:
        with open(path, encoding="utf-8") as f:
            c = json.load(f)
    except (OSError, ValueError):
        raise Fail("%s cannot be read as a circuit." % path)
    if not isinstance(c, dict) or c.get("format") != "gt5-real-circuit" or c.get("closed") is False:
        raise Fail("%s is not a circuit file." % path)
    pts = c.get("points")
    try:
        pts = [(float(p[0]), float(p[1]), float(p[2]), float(p[3])) for p in pts]
    except (TypeError, ValueError, IndexError):
        raise Fail("%s has damaged points." % path)
    if len(pts) < 50 or not all(math.isfinite(sum(p)) and 2 <= p[3] <= 40 for p in pts):
        raise Fail("%s has damaged points." % path)
    c["points"] = pts
    runs = []
    for r in c.get("corner_runs") or []:
        try:
            a, n, rad = int(r[0]), int(r[1]), float(r[2])
        except (TypeError, ValueError, IndexError):
            continue
        if 0 <= a < len(pts) and 1 <= n < len(pts) and rad != 0 and math.isfinite(rad):
            runs.append((a, n, rad))
    c["corner_runs"] = runs
    c["id"] = str(c.get("id") or os.path.splitext(os.path.basename(path))[0])
    c["name"] = str(c.get("name") or c["id"])
    return c


def all_circuits(extra=None):
    found = {}
    for d in circuit_folders(extra):
        for n in sorted(os.listdir(d)):
            if n.lower().endswith(".json"):
                try:
                    c = load_circuit(os.path.join(d, n))
                except Fail:
                    continue
                found.setdefault(c["id"], c)
    return sorted(found.values(), key=lambda c: c["name"].lower())


def find_circuit(name, extra=None):
    if name.lower().endswith(".json") and os.path.isfile(name):
        return load_circuit(name)
    want = name.strip().lower()
    cs = all_circuits(extra)
    for c in cs:
        if want in (c["id"].lower(), c["name"].lower()):
            return c
    if not cs:
        raise Fail("No circuit files were found (coursemaker\\circuits next to the GT5 folder).")
    raise Fail("There is no circuit \"%s\". The circuits: %s." % (name, ", ".join(c["id"] for c in cs)))


def _wrap(m, L):
    m %= L
    return m + L if m < 0 else m


def _centre_cum(rows):
    cum = [0.0]
    for i in range(1, len(rows)):
        cum.append(cum[-1] + math.dist(rows[i - 1][6:9], rows[i][6:9]))
    return cum


def _row_at(rows, cum, m, closed=True):
    L = cum[-1]
    m = _wrap(m, L) if closed else max(0.0, min(L, m))
    lo, hi = 0, len(rows) - 1
    while hi - lo > 1:
        mid = (lo + hi) // 2
        if cum[mid] <= m:
            lo = mid
        else:
            hi = mid
    f = (m - cum[lo]) / (cum[hi] - cum[lo]) if cum[hi] > cum[lo] else 0.0
    return [a + f * (b - a) for a, b in zip(rows[lo], rows[hi])]


def _smooth_off(x):
    """1 at 0, falling to 0 at 1 and staying there, flat at both ends."""
    if x >= 1:
        return 0.0
    if x <= 0:
        return 1.0
    return 1 - x * x * (3 - 2 * x)


def circuit_start_area(base):
    """The base's start area: its kind-9 zone (the start/finish unit: grid, gantry, pits and the guardrails along
    them), from row 0, with the start line where the game puts it. The game places that unit's objects as one
    rigid set, so the rows through it are kept exactly as they are (FORMAT.md, editing rule 11).
    Returns the zone's end and the last row kept."""
    if not base["flags"] & 1:
        raise Fail("That track is point to point. Pick a circuit (a loop) to build on.")
    rows = base["cross_sections"]
    if len(rows) < 3:
        raise Fail("That track has no road to build on.")
    cb = _centre_cum(rows)
    Lb = cb[-1]
    z9 = [z for z in base["zones"] if z["kind"] == 9]
    if len(z9) != 1 or abs(z9[0]["start"]) > 0.5 or not 100 < z9[0]["end"] < 0.6 * Lb:
        raise Fail("That track's start area isn't one the game made. Pick a track made in the game's Course Maker.")
    Z1 = z9[0]["end"]
    if abs(base["start_distance"] - START_RATIO * Z1) > 2:
        raise Fail("That track's start area isn't one the game made. Pick a track made in the game's Course Maker.")
    K = next(i for i in range(len(cb)) if cb[i] >= Z1 - 0.01)
    return Z1, K


def circuit_road(c, base):
    """The circuit on a copy of base (a loop). The base's start area (rows 0..K) stays exactly as it is; the
    circuit's straightest stretch of the same length is laid along it, and the rest of the circuit is joined on
    at both ends (position and direction blended over CIRCUIT_JOIN metres), with its heights ramped over the rest
    of the lap so they meet the base's at both joins. Returns (pathway, fit): fit says how far the circuit's
    shape had to change ("change", metres) and how far the start line is from the real one ("line_off")."""
    Z1, K = circuit_start_area(base)
    brows = base["cross_sections"]
    cb = _centre_cum(brows)
    Lb = cb[-1]
    ZK = cb[K]
    sdb = base["start_distance"]

    def bpt(i):
        r = brows[i]
        return r[6], -r[8], r[7]                         # map x, map y (= -z), height

    pts = c["points"]
    m = len(pts)
    cc = [0.0]
    for i in range(m):
        cc.append(cc[-1] + math.dist(pts[i][:3], pts[(i + 1) % m][:3]))
    Lc = cc[m]
    R = Lc - ZK                                          # the rest of the circuit, joined onto the start area
    if R < 3 * 100:
        raise Fail("%s is too short for that track's start area." % c["name"])
    B = min(CIRCUIT_JOIN, R / 3)
    BH = min(CIRCUIT_JOIN_H, R / 3)

    def cat(s):
        s = _wrap(s, Lc)
        lo, hi = 0, m
        while hi - lo > 1:
            mid = (lo + hi) // 2
            if cc[mid] <= s:
                lo = mid
            else:
                hi = mid
        f = (s - cc[lo]) / (cc[hi] - cc[lo]) if cc[hi] > cc[lo] else 0.0
        a, b = pts[lo % m], pts[hi % m]
        return [a[k] + f * (b[k] - a[k]) for k in range(4)]

    # the start area, sampled about every 10 m
    ns = max(1, int(round(ZK / 10)))
    ts = [ZK * j / ns for j in range(ns + 1)]
    bs = []
    for t in ts:
        r = _row_at(brows, cb, t)
        bs.append((r[6], -r[8]))
    bmx = sum(p[0] for p in bs) / len(bs)
    bmy = sum(p[1] for p in bs) / len(bs)
    k3 = max(0, K - 3)
    E1, E0 = bpt(K), bpt(0)
    d = (E1[0] - bpt(k3)[0], E1[1] - bpt(k3)[1])
    l = math.hypot(*d)
    D1 = (d[0] / l, d[1] / l)                           # the start area's direction where it ends
    d = (bpt(3)[0] - E0[0], bpt(3)[1] - E0[1])
    l = math.hypot(*d)
    D0 = (d[0] / l, d[1] / l)                           # and where it begins

    def fit(s0):
        """Turn and move the circuit so its stretch from s0 lies best on the start area (least squares);
        also the largest distance left between them."""
        cs = [cat(s0 + t) for t in ts]
        amx = sum(p[0] for p in cs) / len(cs)
        amy = sum(p[1] for p in cs) / len(cs)
        sxx = sxy = 0.0
        for a, b in zip(cs, bs):
            ax, ay, bx, by = a[0] - amx, a[1] - amy, b[0] - bmx, b[1] - bmy
            sxx += ax * bx + ay * by
            sxy += ax * by - ay * bx
        th = math.atan2(sxy, sxx)
        co, si = math.cos(th), math.sin(th)
        T = (co, si, bmx - (co * amx - si * amy), bmy - (si * amx + co * amy))
        res = 0.0
        for a, b in zip(cs, bs):
            x, y = _turn(T, a)
            res = max(res, math.hypot(x - b[0], y - b[1]))
        return res, T

    def tangent(T, u):
        a, b = _turn(T, cat(u - 2)), _turn(T, cat(u + 2))
        x, y = b[0] - a[0], b[1] - a[1]
        l_ = math.hypot(x, y)
        return x / l_, y / l_

    def joins(s0, T):
        """Offsets and direction changes needed where the rest of the circuit meets the start area."""
        u1 = s0 + ZK
        q1, q0 = _turn(T, cat(u1)), _turn(T, cat(u1 + R))
        t1, t0 = tangent(T, u1), tangent(T, u1 + R)
        return ((E1[0] - q1[0], E1[1] - q1[1]), (E0[0] - q0[0], E0[1] - q0[1]),
                (D1[0] - t1[0], D1[1] - t1[1]), (D0[0] - t0[0], D0[1] - t0[1]))

    def moved_by(j):
        e1, e0, a1, a0 = j
        worst = 0.0
        for k in range(31):
            v = B * k / 30
            g = _smooth_off(v / B)
            worst = max(worst, math.hypot((e1[0] + a1[0] * v) * g, (e1[1] + a1[1] * v) * g),
                        math.hypot((e0[0] - a0[0] * v) * g, (e0[1] - a0[1] * v) * g))
        return worst

    mids = []                                            # the middle of each corner, metres round the circuit, and
    for a, n, rad in c["corner_runs"]:                   # whether it is a real corner (not a gentle bend)
        mids.append((_wrap(cc[a] + _wrap(cc[(a + n) % m] - cc[a], Lc) / 2, Lc), abs(rad) < CIRCUIT_KEEP_RADIUS))

    def score(s0):
        """What a start area from s0 costs: its change, plus a little for the distance from the real start line and
        for each gentle bend it straightens; never a real corner, never more than CIRCUIT_MAX_CHANGE."""
        res, T = fit(s0)
        change = max(res, moved_by(joins(s0, T)))
        off = _wrap(s0 + sdb, Lc)                        # the game's start line on the circuit
        off = min(off, Lc - off)
        inside = [tight for q, tight in mids if 0 < _wrap(q - s0, Lc) < ZK]
        ok = change <= CIRCUIT_MAX_CHANGE and not any(inside)
        return (0 if ok else 1, change + CIRCUIT_NEAR_REAL * off + CIRCUIT_CORNER_COST * len(inside)), change, off, len(inside)

    best, s0 = None, 0.0
    s = 0.0
    while s < Lc:
        sc = score(s)
        if best is None or sc[0] < best[0]:
            best, s0 = sc, s
        s += 4.0
    for dd in (-3.0, -2.0, -1.0, 1.0, 2.0, 3.0):         # to the metre
        sc = score(s0 + dd)
        if sc[0] < best[0]:
            best, s0 = sc, s0 + dd
    (bad, _), change, line_off, lost = best
    if bad:
        raise Fail("%s has no straight long enough for that track's start and pit area." % c["name"])
    s0 = _wrap(s0, Lc)
    _, T = fit(s0)
    e1, e0, a1, a0 = joins(s0, T)

    # heights: the rest of the circuit ramped so it meets the start area at both ends, slopes matched near them
    u1 = s0 + ZK
    eta1 = E1[2] - cat(u1)[2]
    eta0 = E0[2] - cat(u1 + R)[2]
    rho = (eta0 - eta1) / R
    sb1 = (E1[2] - bpt(k3)[2]) / (cb[K] - cb[k3])
    sb0 = (bpt(3)[2] - E0[2]) / cb[3]
    sc1 = (cat(u1 + 2)[2] - cat(u1 - 2)[2]) / 4
    sc0 = (cat(u1 + R + 2)[2] - cat(u1 + R - 2)[2]) / 4
    sg1 = sb1 - (sc1 + rho)
    sg0 = sb0 - (sc0 + rho)

    def spread(r):
        c_ = r[6:9]
        return [math.dist(r[0:3], c_), math.dist(r[3:6], c_), math.dist(r[9:12], c_), math.dist(r[12:15], c_)]

    o1, o0 = spread(brows[K]), spread(brows[0])
    vs = []
    for i in range(m):
        v = _wrap(cc[i] - u1, Lc)
        if 0.75 < v < R - 0.75:
            vs.append((v, i))
    vs.sort()
    cen = []
    for v, i in vs:
        p = pts[i]
        q = _turn(T, p)
        g1, g0 = _smooth_off(v / B), _smooth_off((R - v) / B)
        x = q[0] + (e1[0] + a1[0] * v) * g1 + (e0[0] + a0[0] * (v - R)) * g0
        y = q[1] + (e1[1] + a1[1] * v) * g1 + (e0[1] + a0[1] * (v - R)) * g0
        z = p[2] + eta1 + rho * v + sg1 * v * _smooth_off(v / BH) + sg0 * (v - R) * _smooth_off((R - v) / BH)
        w = p[3]
        own = [w / 2 + CIRCUIT_VERGE, w / 2, w / 2, w / 2 + CIRCUIT_VERGE]
        ob, g = (o1, g1) if g1 >= g0 else (o0, g0)        # widths and verges: the start area's near it
        cen.append((x, y, z, [a + g * (b - a) for a, b in zip(own, ob)]))

    rows = [list(r) for r in brows[:K + 1]]
    for j, (x, y, z, sp) in enumerate(cen):
        px, py = (cen[j - 1][0], cen[j - 1][1]) if j > 0 else E1[:2]
        nx_, ny_ = (cen[j + 1][0], cen[j + 1][1]) if j + 1 < len(cen) else E0[:2]
        tx, ty = nx_ - px, ny_ - py
        tl = math.hypot(tx, ty)
        tx, ty = (tx / tl, ty / tl) if tl > 1e-9 else (1.0, 0.0)
        nx, ny = -ty, tx                                 # left of the direction of travel
        row = []
        for o in (sp[0], sp[1], 0.0, -sp[2], -sp[3]):
            row += [f32r(x + nx * o), f32r(z), f32r(-(y + ny * o))]
        rows.append(row)
    rows.append(list(rows[0]))

    runs = c["corner_runs"]
    lab = [-1] * m
    for k, (a, n, _) in enumerate(runs):
        for t in range(n):
            lab[(a + t) % m] = k
    labels = [-1] * (K + 1) + [lab[i] for _, i in vs]

    pw = json.loads(json.dumps(base))                    # a deep copy: everything else as the base has it
    pw["cross_sections"] = rows
    pw["flags"] = base["flags"] | 1
    Ln = _centre_cum(rows)[-1]
    pw["length"] = Ln
    pw["start_distance"] = pw["goal_distance"] = sdb
    segs = []
    for s, l_ in enumerate(labels):
        if not segs or l_ != segs[-1][0]:
            segs.append([l_, s, 1])
        segs[-1][2] += 1
    pw["segments"] = [{"points": n, "start_index": s, "radius": 0.0 if l_ < 0 else float(runs[l_][2])}
                      for l_, s, n in segs]
    pw["zones"], pw["section_boundaries"] = circuit_zones(base, Lb, Z1, Ln)
    pw["title"] = c["name"][:64]
    return pw, {"change": change, "line_off": line_off, "corners_lost": lost, "length": Ln, "turn": T, "from": s0}


def _turn(T, p):
    co, si, tx, ty = T
    return co * p[0] - si * p[1] + tx, si * p[0] + co * p[1] + ty


def circuit_zones(base, Lb, Z1, Ln):
    """The base's zones and section bounds on the new road: the start area's as they are (its rows are the
    base's), the rest stretched from the end of the start area, and each kind-10 zone (a section boundary unit)
    put back to the game's 100 m, centred on its boundary (FORMAT.md, editing rule 8), also when the base was
    edited and its own are not."""
    def stretch(v):
        if v <= Z1:
            return v
        if v <= Lb:
            return Z1 + (v - Z1) * (Ln - Z1) / (Lb - Z1)
        return Ln + (v - Lb)

    zones = [{"kind": z["kind"], "start": stretch(z["start"]), "end": stretch(z["end"])} for z in base["zones"]]
    for z in zones:
        if 2 <= z["kind"] <= 10 and abs(z["end"] - Ln) < 1.0:
            z["end"] = Ln
    bounds = [stretch(v) for v in base["section_boundaries"]]
    if any(b <= a for a, b in zip([Z1] + bounds, bounds)) or any(b >= Ln for b in bounds):
        n = len(bounds)
        bounds = [Z1 + (Ln - Z1) * k / (n + 1) for k in range(1, n + 1)]
    run = sorted((z for z in zones if 2 <= z["kind"] <= 10), key=lambda z: z["start"])
    ln = 100.0
    for z in [z for z in run if z["kind"] == 10]:
        i = run.index(z)
        mid = (z["start"] + z["end"]) / 2
        b = min(bounds, key=lambda q: abs(q - mid)) if bounds else mid
        lo = run[i - 1]["start"] + 1 if i > 0 else 0.0
        hi = run[i + 1]["end"] - 1 if i + 1 < len(run) else Ln
        z["start"], z["end"] = max(lo, b - ln / 2), min(hi, b + ln / 2)
        if i > 0:
            run[i - 1]["end"] = z["start"]
        if i + 1 < len(run):
            run[i + 1]["start"] = z["end"]
    return zones, bounds


def cmd_circuits(args):
    out = [{"id": c["id"], "name": c["name"], "layout": c.get("layout", ""), "country": c.get("country", ""),
            "length": c.get("length"), "corners": c.get("corners"), "in_gt": c.get("in_gt", []),
            "credit": (c.get("source") or {}).get("credit", "")} for c in all_circuits(args.circuits)]
    print(json.dumps(out, indent=1))  # plain ASCII: any console can show it


def cmd_circuit(args):
    save = Save(args.save, args.title_id, args.eboot)
    c = find_circuit(args.circuit, args.circuits)
    slot = parse_slot(args.base)
    fr, base = save.read_track(slot)
    pw, fit = circuit_road(c, base)
    if args.title:
        pw["title"] = args.title.strip()[:64] or pw["title"]
    check_pathway(pw)
    payload = build_pathway(pw)
    parse_pathway(payload)                                   # must read back
    try:
        row = save.row_for(slot)
    except Fail:
        row = None
    v = list_values(pw)
    info = {"format": "gt5-course-track", "version": 1, "pwy": "plain", "title": pw["title"], "author": pw["author"],
            "template_course_code": pw["template_course_code"], "comment": OSM_COMMENT,
            "genre": (row or {}).get("genre") or genre_for(save, pw), "weather": v["weather"]}
    thumbs = track_thumbs(pw)
    fd, tmp = tempfile.mkstemp(suffix=".zip", prefix="circuit-")
    os.close(fd)
    try:
        with zipfile.ZipFile(tmp, "w", zipfile.ZIP_DEFLATED) as z:
            z.writestr("course.json", json.dumps(info, indent=1, ensure_ascii=False))
            z.writestr("course.pwy", frame(payload, fr))
            z.writestr("thumb_M.png", thumbs["M"])
            z.writestr("thumb_L.png", thumbs["L"])
        cmd_import(argparse.Namespace(save=args.save, title_id=args.title_id, eboot=args.eboot, zip=tmp,
                                      no_favorite=args.no_favorite, genre=args.genre, force=args.force))
    finally:
        try:
            os.remove(tmp)
        except OSError:
            pass
    print("%s: %.0f m, built on track %d \"%s\"; its start and pit area is %.0f m from the real start line, "
          "and the shape changed by up to %.0f m to fit it. Map data (c) OpenStreetMap contributors (ODbL)."
          % (c["name"], pw["length"], slot, base["title"], fit["line_off"], fit["change"]))


def main(argv=None):
    ap = argparse.ArgumentParser(prog="course_tracks.py", description="List, share and edit GT5 Course Maker tracks.")
    ap.add_argument("--save", help="save folder (default: this install's hdd0\\game)")
    ap.add_argument("--title-id", help="game folder to use, e.g. BCES00569")
    ap.add_argument("--eboot", help="take the save key from this decrypted EBOOT.elf")
    ap.add_argument("--force", action="store_true", help="change the save even while gt5.exe runs")
    sub = ap.add_subparsers(dest="cmd", required=True)
    p = sub.add_parser("list")
    p.add_argument("dir", nargs="?")
    p.set_defaults(fn=cmd_list)
    p = sub.add_parser("export")
    p.add_argument("slot")
    p.add_argument("zip")
    p.set_defaults(fn=cmd_export)
    p = sub.add_parser("import")
    p.add_argument("zip")
    p.add_argument("--no-favorite", action="store_true")
    p.add_argument("--genre")
    p.set_defaults(fn=cmd_import)
    p = sub.add_parser("set-title")
    p.add_argument("slot")
    p.add_argument("title")
    p.set_defaults(fn=cmd_set_title)
    p = sub.add_parser("read")
    p.add_argument("slot")
    p.add_argument("json")
    p.set_defaults(fn=cmd_read)
    p = sub.add_parser("write")
    p.add_argument("slot")
    p.add_argument("json")
    p.set_defaults(fn=cmd_write)
    p = sub.add_parser("circuits")
    p.add_argument("--circuits")
    p.set_defaults(fn=cmd_circuits)
    p = sub.add_parser("circuit")
    p.add_argument("circuit")
    p.add_argument("base")
    p.add_argument("--title")
    p.add_argument("--circuits")
    p.add_argument("--no-favorite", action="store_true")
    p.add_argument("--genre")
    p.set_defaults(fn=cmd_circuit)
    # options are accepted before or after the command
    pre = argparse.ArgumentParser(add_help=False)
    for a in ("--save", "--title-id", "--eboot"):
        pre.add_argument(a)
    pre.add_argument("--force", action="store_true")
    known, rest = pre.parse_known_args(argv)
    args = ap.parse_args(rest)
    for k in ("save", "title_id", "eboot"):
        if getattr(known, k):
            setattr(args, k, getattr(known, k))
    args.force = args.force or known.force
    if not hasattr(args, "dir"):
        args.dir = None
    try:
        args.fn(args)
    except Fail as e:
        sys.stderr.write("course_tracks: %s\n" % e)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
