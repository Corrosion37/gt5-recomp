#!/usr/bin/env python3
r"""Show and change the credits, the A-Spec and B-Spec levels, the licences, the garage, the gifts and the names of the
B-Spec drivers in GT5's save.

Run it with the install's own Python, from the GT5 folder, with the game closed:

    ..\venv\Scripts\python.exe scripts\save_edit.py show
    ..\venv\Scripts\python.exe scripts\save_edit.py set --credits 500000
    ..\venv\Scripts\python.exe scripts\save_edit.py set --aspec-level 20 --bspec-level 20
    ..\venv\Scripts\python.exe scripts\save_edit.py licences
    ..\venv\Scripts\python.exe scripts\save_edit.py set-licences --set B=gold --set A-3=silver
    ..\venv\Scripts\python.exe scripts\save_edit.py drivers
    ..\venv\Scripts\python.exe scripts\save_edit.py name-drivers --name "1=M. Silva"
    ..\venv\Scripts\python.exe scripts\save_edit.py garage
    ..\venv\Scripts\python.exe scripts\save_edit.py add-car --label s14_silvia_qs_aero_96

Commands:
  show        Print the save's credits, A-Spec and B-Spec levels and experience.
  set         Change the ones named. The whole save is backed up first (save_backup.py: GT5\save_backups, the
              launcher's Restore a backup... puts it back), then only those numbers are written.
  licences    List the 60 licence tests (B, A, IC, IB, IA and S, ten each) and the medal you have in each.
  set-licences  --set WHAT=RESULT, as many times as you like, done in order. WHAT is a licence (B), one of its tests
              (B-7) or all; RESULT is gold, silver, bronze or none (not done yet).
  drivers     List the B-Spec drivers in your team: their place in the team and their names.
  name-drivers  --name N=NAME, as many times as you like: give the driver in place N another name. Up to 24 letters.
  garage      List the cars in the garage (number, name, colour, the one you drive) and the gifts waiting in
              GT Mode's Gifts (car coupons and paint items).
  cars        List the cars the game itself can give (the labels add-car takes), read from the save's db\system.db.
  add-car     --label L [--count N]: put a Special Car Coupon for that car into Gifts, as the game does for a
              prize car. Open it in GT Mode (Gifts) and the game makes the car and puts it in the garage itself.
  remove-car  --id N: take car number N out of the garage (not the car you drive, not the last car). --ids 3,7-90 takes
              several out in one change of the save, with one backup: the car you drive, one lent online and the last
              car are left out of it (and named); a number that isn't in the garage stops it, with nothing changed.
  add-paint   --gift N [--count K]: K more copies (default 1) of paint item N that is already in Gifts.
  remove-gift --id N: take a car coupon, a paint item or a horn out of Gifts; --ids 3,7-900 takes several out at once.
  keep-paint  --on: paint items are no longer used up when you paint a car in GT Auto (they stay in Gifts);
              --off: used up again, as the game does. Without either: say which it is. It is a rule kept in the
              save itself (an SQLite trigger), so it works on every release and goes with the save. While it is on,
              throwing a paint item away in the game does nothing either: use remove-gift.
  add-horn    --horn N [--count K]: put horn item No.N (1 to 278, the numbers the game's own horn prizes have) into
              Gifts. In GT Mode, with the car you want it on as your car, pick it in Gifts: the game plays the horn
              and fits it, as with a horn you won (cars that have no horn can't take one).
  colours     --id N: the colours car N can have, as the game lists them (from GT5\mods\car_colours.txt, which the
              game writes with GT5_CAR_LIST=1), and the one it has.
  set-colour  --id N --colour C [--any]: give car N colour C (a number from `colours`), as if it came in that colour.
              Not the car you drive (pick another car in the game first). --any also takes a number the game does
              not list for that car (0 to 30); what the game shows then is not known.
  Every change backs the whole save up first, like set.

Options:
  --credits N      0 to 20,000,000 (the most the game itself lets you hold).
  --aspec-level N  A-Spec level, 0 to 40.
  --bspec-level N  B-Spec level, 0 to 40.
  --aspec-exp N    A-Spec experience points, 0 to 99,999,999 (see below).
  --bspec-exp N    B-Spec experience points, 0 to 99,999,999.
  --gt5 DIR        The GT5 folder (default: the one this script is in).
  --title-id ID    Which save, when there is more than one release's (e.g. BCES00569).
  --set WHAT=RESULT  set-licences: see above.
  --name N=NAME    name-drivers: see above.
  --label L        add-car: the car's label, as `cars` lists it (e.g. beat_f_92).
  --id N           remove-car: the car's number in `garage`; remove-gift: the gift's number.
  --ids LIST       remove-car, remove-gift: several numbers, with commas and ranges (3,7-900).
  --gift N         add-paint: the number of a paint item in Gifts.
  --count N        add-car: 1 to 10 coupons; add-paint, add-horn: 1 to 20 copies.
  --horn N         add-horn: the horn's number, 1 to 278.
  --on, --off      keep-paint: on or off.
  --colour C       set-colour: the colour's number in `colours`.
  --any            set-colour: allow a number the game does not list for that car.
  --force          Change the save even though gt5.exe is running (the game writes its own copy back later).
  --json           One line of JSON instead of sentences (the launcher's window).

With a higher level in the save, the game tells you level by level what it opens the next time you go into
GT Mode, with its own messages. The game works the level out from the experience points again whenever a
race adds some, so a level set here also gets the points it needs (500 for level 1, then 1.28 times the
step before: 34,634,713 for level 40), and points set alone also set the level they give. Saving the same
level again repairs a save whose level was set without its points (before v0.1.251).

How the file works (found in the file itself): savedata\<title>-GAME\GT5.0 is a 32-byte header (two words
that depend on the game's version, then the sizes of two blocks) followed by the two blocks. A block is
0x0E, the offset of its table of names, one value and the table. Values carry a kind byte: 01 02 03 04
signed numbers of 1, 2, 4 and 8 bytes, 05 a float, 06 bytes with a length, 07 a name from the table, 08 a
list, 09 a map, 0A an object, 0C 0D 0E 0F unsigned numbers of 1, 2, 4 and 8 bytes, 00 nothing. The first
block is the game's own tree of settings and progress (user_profile/cash, aspec_point, bspec_point,
aspec_lv, bspec_lv, residence/pool with one block of bytes for each B-Spec driver: its name is the 64 bytes
from byte 10 on); the second holds one SQLite database (the garage and the event results). Numbers are
changed in place, so the file keeps its size and everything else in it its place.

The licence tests are rows of that database (t_license): category 0 to 5 is B, A, IC, IB, IA, S, category_index 0 to 9
the test, result -1 not done, 0 gold, 1 silver, 2 bronze. A licence is complete when none of its ten is -1. When a
licence is complete the game itself does the rest the next time you go into GT Mode (its scripts' EventPresentUtil:
the prize car for all bronze, all silver or better, all gold, each once) and in its licence menu (the message that the
next licence is open; user_profile/game_flags/license_category_clear, a bit per licence, says it was shown). So
set-licences writes the results, and takes a licence's bit away when that licence is no longer complete. A test set to
none also loses its best time and place; otherwise they stay as they are.

The garage and the gifts are rows of that database (t_garage, t_itembox_user). Their numbers are the order in which
they came: the game gives a new car the highest garage_id there is plus one, and a new gift gets the next itembox_id
from SQLite, which is the same. The dates beside them (obtained_date, create_date) say less: they are only as good as
the clock was. For them the database is changed
with SQLite itself and put back as the second block; the header's size of block 2 follows, the header's other
words, block 1 and the second block's name table stay byte for byte. A car the game gives (a level, licence or
event prize) arrives as a Special Car Coupon in t_itembox_user (the gift item presentcar_ticket_00, the car's label
in its code column): add-car writes such a coupon and lets the game make the car, because a car's own data in the
garage (its carparameter, 640 bytes of parts and settings) is not worked out here. Which cars the game gives comes
from its own tables in db\system.db (t_presentcar, t_usedcar), read with course_tracks.py's save key.
"""
import argparse
import json
import os
import re
import shutil
import sqlite3
import struct
import sys
import tempfile
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(Path(__file__).resolve().parent))

CREDITS_MAX = 20000000
EXP_MAX = 99999999
LEVEL_MAX = 40


def level_floor(level):
    """The fewest experience points a level needs. GT5 asks 500 for level 1 and 1.28 times the step before for each
    next one, rounded: 34,634,713 in all for level 40. A save fits it (A-Spec 33,349 points = level 12), and the game
    works the level out from the points again whenever a race adds some, so a level needs its points."""
    total, step = 0, 500
    for _ in range(level):
        total += step
        step = int(step * 1.28 + 0.5)
    return total


def level_for(points):
    """The level a number of experience points gives, 0 to LEVEL_MAX."""
    level = 0
    while level < LEVEL_MAX and level_floor(level + 1) <= points:
        level += 1
    return level


def fit_levels(want, before):
    """A level set without its points gets the fewest points it needs (when the save's own points don't fit it);
    points set without a level get the level they give. Both set: both kept as asked."""
    for spec in ("aspec", "bspec"):
        lv, pts = want.get(spec + "_level"), want.get(spec + "_exp")
        if lv is not None and pts is None:
            if level_for(before[spec + "_exp"]) != lv:
                want[spec + "_exp"] = level_floor(lv)
        elif pts is not None and lv is None:
            want[spec + "_level"] = level_for(pts)


FIELDS = {"credits": "user_profile/cash", "aspec_exp": "user_profile/aspec_point", "bspec_exp": "user_profile/bspec_point",
          "aspec_level": "user_profile/aspec_lv", "bspec_level": "user_profile/bspec_lv"}
FMT = {1: ">b", 2: ">h", 3: ">i", 4: ">q", 0x0C: ">B", 0x0D: ">H", 0x0E: ">I", 0x0F: ">Q"}


class Fail(Exception):
    def __init__(self, why, text):
        super().__init__(text)
        self.why, self.text = why, text


class Layout(Exception):
    pass


def _index(b, p):
    v = b[p]
    if v < 0x80:
        return v, p + 1
    if v < 0xC0:
        return ((v & 0x3F) << 8) | b[p + 1], p + 2
    raise Layout("an index of more than two bytes")


def _names(b, off):
    n, p = _index(b, off)
    out = []
    for _ in range(n):
        ln, p = _index(b, p)
        out.append(b[p:p + ln].decode("utf-8", "replace"))
        p += ln
    return out, p


def _walk(b, p, tab, spans, path, depth=0):
    """One value at p: returns (a key for it when it can be one, the place after it). Plain numbers are noted
    in spans as path -> (place of the kind byte, kind); so are blocks of bytes (kind 6)."""
    if depth > 64:
        raise Layout("values nested too deep")
    t = b[p]
    at = p
    p += 1
    key = None
    if t in (1, 0x0C):
        key, p = b[p], p + 1
    elif t in (2, 0x0D):
        key, p = struct.unpack_from(">H", b, p)[0], p + 2
    elif t in (3, 0x0E):
        key, p = struct.unpack_from(">I", b, p)[0], p + 4
    elif t in (4, 0x0F):
        key, p = struct.unpack_from(">Q", b, p)[0], p + 8
    elif t == 5:
        p += 4
    elif t == 6:
        p += 4 + struct.unpack_from(">I", b, p)[0]
    elif t == 7:
        i, p = _index(b, p)
        key = tab[i]
    elif t == 8:
        n = struct.unpack_from(">I", b, p)[0]
        p += 4
        for k in range(n):
            _, p = _walk(b, p, tab, spans, path + (str(k),), depth + 1)
    elif t == 9:
        n = struct.unpack_from(">I", b, p)[0]
        p += 4
        for _ in range(n):
            k, p = _walk(b, p, tab, None, path, depth + 1)
            _, p = _walk(b, p, tab, spans, path + (str(k),), depth + 1)
    elif t == 0x0A:
        _, p = _walk(b, p, tab, spans, path, depth + 1)
    elif t != 0:
        raise Layout("a value of a kind not known (%#x)" % t)
    if p > len(b):
        raise Layout("a value runs past the end")
    if spans is not None and (t in FMT or t == 6):
        spans["/".join(path)] = (at, t)
    return key, p


def read_file(path):
    """The file's bytes and, for the first block, where each plain number is: path -> (offset in the file of
    the number itself, kind). A block of bytes (kind 6) has the offset of its length."""
    return parse(Path(path).read_bytes())


def parse(raw):
    """read_file for bytes already read."""
    try:
        if len(raw) < 48:
            raise Layout("too short")
        n1, n2 = struct.unpack_from(">II", raw, 8)
        if 32 + n1 + n2 != len(raw) or n1 < 16 or any(raw[16:32]):
            raise Layout("the header's sizes do not fill the file")
        b = raw[32:32 + n1]
        if b[0] != 0x0E:
            raise Layout("the first block does not start as expected")
        off = struct.unpack_from(">I", b, 1)[0]
        if not 5 < off < len(b):
            raise Layout("no table of names")
        tab, end = _names(b, off)
        spans = {}
        _, p = _walk(b, 5, tab, spans, ())
        if p != off or end != len(b):
            raise Layout("the block's parts do not meet")
    except (Layout, IndexError, struct.error) as e:
        raise Fail("layout", "The save file is laid out in a way this tool does not know (%s); nothing was changed" % e)
    return raw, {k: (32 + at + 1, t) for k, (at, t) in spans.items()}


def values(raw, spans):
    out = {}
    for name, path in FIELDS.items():
        if path not in spans:
            raise Fail("layout", "The save file has no %s; nothing was changed" % path)
        at, t = spans[path]
        out[name] = struct.unpack_from(FMT[t], raw, at)[0]
    return out


def save_folders(gt5, title_id=None):
    sd = Path(gt5) / "gamedata" / "dev_hdd0" / "home" / "00000001" / "savedata"
    found = []
    if sd.is_dir():
        for d in sorted(sd.iterdir()):
            m = re.fullmatch(r"([A-Z]{4}\d{5})-GAME", d.name)
            if m and (d / "GT5.0").is_file() and (not title_id or m.group(1) == title_id):
                found.append((m.group(1), d))
    if not found:
        raise Fail("nosave", "There's no save yet: play the game once first")
    if len(found) > 1:
        raise Fail("many", "This install has saves of more than one release (%s): pick one with --title-id"
                   % ", ".join(t for t, _ in found))
    tid, game = found[0]
    if any(re.fullmatch(r"GT5\.[1-9]\d*", f.name) for f in game.iterdir()):
        raise Fail("layout", "The save is in more than one file, which this tool does not know; nothing was changed")
    # a save the game was stopped in the middle of: it puts these files in their place at its next start, over any change
    if any((sd / (tid + x) / ".new" / "save-is-whole.txt").is_file() for x in ("-GAME", "-BKUP")):
        raise Fail("unfinished", "The game was stopped while it saved. Start it once so it can finish, then try again")
    bkup = sd / (tid + "-BKUP") / "GT5.0"
    return tid, game / "GT5.0", bkup if bkup.is_file() else None


def write_file(path, data):
    tmp = Path(str(path) + ".part")
    try:
        tmp.write_bytes(data)
        for wait in (0.05, 0.1, 0.2, 0.4, 0.8, 0):
            try:
                os.replace(tmp, path)
                break
            except PermissionError:                    # a virus scanner or a cloud sync has it open for a moment
                if not wait:
                    raise
                time.sleep(wait)
    except OSError as e:
        try:
            tmp.unlink()
        except OSError:
            pass
        raise Fail("io", "The save couldn't be written (%s)" % (e.strerror or e))


def cmd_show(a):
    tid, game, _ = save_folders(a.gt5, a.title_id)
    raw, spans = read_file(game)
    r = values(raw, spans)
    r["title_id"] = tid
    return r, ("%s: %s credits; A-Spec level %d (%s experience); B-Spec level %d (%s experience)"
               % (tid, format(r["credits"], ","), r["aspec_level"], format(r["aspec_exp"], ","), r["bspec_level"],
                  format(r["bspec_exp"], ",")))


def cmd_set(a):
    want = {}
    for name, v, top in (("credits", a.credits, CREDITS_MAX), ("aspec_level", a.aspec_level, LEVEL_MAX),
                         ("bspec_level", a.bspec_level, LEVEL_MAX), ("aspec_exp", a.aspec_exp, EXP_MAX),
                         ("bspec_exp", a.bspec_exp, EXP_MAX)):
        if v is None:
            continue
        if not 0 <= v <= top:
            raise Fail("range", "%s has to be between 0 and %s" % (name.replace("_", " "), format(top, ",")))
        want[name] = v
    if not want:
        raise Fail("nothing", "Name at least one of --credits, --aspec-level, --bspec-level, --aspec-exp and --bspec-exp")
    import save_backup
    if save_backup.game_running() and not a.force:
        raise Fail("game", "Close the game first: it keeps the save in memory and writes it back")
    tid, game, bkup = save_folders(a.gt5, a.title_id)
    raw, spans = read_file(game)
    before = values(raw, spans)
    fit_levels(want, before)
    changed = {k: v for k, v in want.items() if before[k] != v}
    r = dict(before)
    r.update({"title_id": tid, "changed": sorted(changed), "backup": ""})
    if not changed:
        return r, "Nothing to change: the save already has those numbers."
    try:
        made = save_backup.backup(a.gt5, "before the save was edited", True)
    except save_backup.Fail as e:
        raise Fail("backup", "The save couldn't be backed up first (%s); nothing was changed" % e.text)
    r["backup"] = made["name"]
    for path, own in ((game, True), (bkup, False)):
        if path is None:
            continue
        try:
            data, sp = (raw, spans) if own else read_file(path)
            values(data, sp)
        except Fail:
            if own:
                raise
            continue                                   # the game's second copy is in a shape not known: left as it is
        out = bytearray(data)
        for k, v in changed.items():
            at, t = sp[FIELDS[k]]
            struct.pack_into(FMT[t], out, at, v)
        try:
            write_file(path, bytes(out))
        except Fail:
            if own:
                raise                                  # (the game's copy has the numbers by now: that is the save)
    r.update(changed)
    return r, ("Saved: %s. The save as it was is in %s (GT5\\save_backups)."
               % (", ".join("%s %s" % (k.replace("_", " "), format(v, ",")) for k, v in sorted(changed.items())), made["name"]))


# ---------------------------------------------------------------- the garage and the gifts (the second block's database)
JD_1970 = 210866760000                 # the database keeps times as seconds since the Julian day epoch
COUPON_ITEM = "presentcar_ticket_00"   # the game's Special Car Coupon: the car is the label in the gift's code column
CAR_GIFT = (9, 901)                    # (type, category): SPECIAL ITEM / Free Car Gift Card
PAINT_GIFT = (6, 601)                  # GT AUTO / Color Paint
MAX_ADD_CARS, MAX_ADD_PAINT = 10, 20
GIFTS_MAX = 7000                       # user_profile/itembox/max_itembox, when the save does not say
RIDING, FRIEND = "user_profile/garage/riding_id", "user_profile/garage/friend_car_id"
GAMEDAY, GIFTS_ROOM = "user_profile/gameday", "user_profile/itembox/max_itembox"
# [keep-paint] A trigger in the save's own database: the game's SQLite (3.6.6.2 in 1.00, triggers built in, 2.11 the
# same) then skips the DELETE with which GT Auto uses up a paint item (GameItemUtil::ItemBox::delete2, by itembox_id
# or by gameitem_id and colour); status 1 is a gift of your own (5 = an online gift waiting, which is left to the game).
KEEP_PAINT = "gt5recomp_keep_paint"
KEEP_PAINT_SQL = ("CREATE TRIGGER %s BEFORE DELETE ON t_itembox_user WHEN OLD.type_id = %d AND OLD.category_id = %d "
                  "AND OLD.status = 1 BEGIN SELECT RAISE(IGNORE); END" % (KEEP_PAINT, PAINT_GIFT[0], PAINT_GIFT[1]))
# [horn] A horn item: TUNEPARTS / Horns, the game's item horn_01, argument1 the horn's number. The game's own horn prizes
# take a number from 1 to 278 (pdistd::MRandom::GetValue(1, 279)); in Gifts, the game plays a horn before it is fitted.
HORN_GIFT = (5, 596)
HORN_ITEM = "horn_01"
HORN_MAX, MAX_ADD_HORNS = 278, 20


def db_block(raw):
    """The second block as (where its SQLite bytes start in the file, how many there are, its table of names)."""
    try:
        n1, n2 = struct.unpack_from(">II", raw, 8)
        b = raw[32 + n1:]
        if len(b) != n2 or len(b) < 27 or b[0] != 0x0E or b[5] != 6:
            raise Layout("the second block is not one database")
        off = struct.unpack_from(">I", b, 1)[0]
        n = struct.unpack_from(">I", b, 6)[0]
        if 10 + n != off or off >= len(b):
            raise Layout("the second block's parts do not meet")
        _, end = _names(b, off)
        if end != len(b):
            raise Layout("the second block's names do not end it")
        if b[10:26] != b"SQLite format 3\0":
            raise Layout("the second block is not a SQLite database")
    except (Layout, IndexError, struct.error) as e:
        raise Fail("layout", "The save file is laid out in a way this tool does not know (%s); nothing was changed" % e)
    return 32 + n1 + 10, n, b[off:]


def with_db(raw, db):
    """The file with another database in its second block: the header's size of block 2 and the block's own offset
    and length follow it; the header's other words, block 1 and the block's table of names stay as they are."""
    n1 = struct.unpack_from(">I", raw, 8)[0]
    _, _, names = db_block(raw)
    b2 = b"\x0e" + struct.pack(">I", 10 + len(db)) + b"\x06" + struct.pack(">I", len(db)) + db + names
    head = bytearray(raw[:32])
    struct.pack_into(">I", head, 12, len(b2))
    return bytes(head) + raw[32:32 + n1] + b2


class Db:
    """A database (the save's, or system.db's) in a file of its own for SQLite, in a temporary folder."""

    # Header fields a SQLite of today fills in that the game's (older) SQLite leaves 0: the size in pages (+28),
    # version-valid-for (+92) and the SQLite version (+96). Put back to 0 when they were 0, so the file looks as the
    # game's own writes do (a SQLite of today then takes the size from the file, as the game's does).
    LATER_FIELDS = ((28, 4), (92, 8))

    def __init__(self, data):
        self.dir = tempfile.mkdtemp(prefix="gt5_save_")
        self.path = os.path.join(self.dir, "save.sqlite")
        with open(self.path, "wb") as f:
            f.write(data)
        self.zero = [(o, n) for o, n in self.LATER_FIELDS if not any(data[o:o + n])]
        self.con = sqlite3.connect(self.path)

    def cols(self, table):
        return [r[1] for r in self.con.execute("PRAGMA table_info(%s)" % table)]

    def rows(self, sql, args=()):
        cur = self.con.execute(sql, args)
        names = [c[0] for c in cur.description]
        return [dict(zip(names, r)) for r in cur.fetchall()]

    def done(self):
        """Commit, let SQLite check the whole file, and hand back its bytes."""
        self.con.commit()
        self.con.close()
        self.con = None
        data = bytearray(Path(self.path).read_bytes())
        for o, n in self.zero:
            data[o:o + n] = bytes(n)
        Path(self.path).write_bytes(bytes(data))
        self.con = sqlite3.connect(self.path)
        ok = self.con.execute("PRAGMA integrity_check").fetchone()[0]
        self.con.close()
        self.con = None
        if ok != "ok":
            raise Fail("check", "The changed save failed SQLite's own check (%s); nothing was changed" % ok)
        if Path(self.path).read_bytes() != bytes(data):
            raise Fail("check", "SQLite changed the save again while checking it; nothing was changed")
        return bytes(data)

    def close(self):
        if self.con is not None:
            self.con.close()
            self.con = None
        shutil.rmtree(self.dir, ignore_errors=True)


def _decode(b, p, tab, depth=0):
    """One value of the block format as Python (maps as dicts, lists, blobs as bytes): (value, place after it)."""
    if depth > 32:
        raise Layout("values nested too deep")
    t = b[p]
    p += 1
    if t in FMT:
        w = struct.calcsize(FMT[t])
        return struct.unpack_from(FMT[t], b, p)[0], p + w
    if t == 5:
        return struct.unpack_from(">f", b, p)[0], p + 4
    if t == 6:
        n = struct.unpack_from(">I", b, p)[0]
        return bytes(b[p + 4:p + 4 + n]), p + 4 + n
    if t == 7:
        i, p = _index(b, p)
        return tab[i], p
    if t == 8:
        n = struct.unpack_from(">I", b, p)[0]
        p += 4
        out = []
        for _ in range(n):
            v, p = _decode(b, p, tab, depth + 1)
            out.append(v)
        return out, p
    if t == 9:
        n = struct.unpack_from(">I", b, p)[0]
        p += 4
        out = {}
        for _ in range(n):
            k, p = _decode(b, p, tab, depth + 1)
            v, p = _decode(b, p, tab, depth + 1)
            out[k] = v
        return out, p
    if t == 0x0A:
        return _decode(b, p, tab, depth + 1)
    if t == 0:
        return None, p
    raise Layout("a value of a kind not known (%#x)" % t)


def car_data(blob):
    """What is known of a car's carparameter column: the block format again, {version, data}, data 640 bytes with the
    car's code (its row in the car database) at +0x84 and its colour number at +0x90. None in another shape."""
    try:
        if not blob or blob[0] != 0x0E:
            return None
        off = struct.unpack_from(">I", blob, 1)[0]
        tab, end = _names(blob, off)
        v, p = _decode(blob, 5, tab)
        if p != off or end != len(blob) or not isinstance(v, dict):
            return None
        d = v.get("data")
        if not isinstance(d, bytes) or len(d) < 0x94:
            return None
        return {"version": v.get("version"), "size": len(d), "code": struct.unpack_from(">I", d, 0x84)[0], "colour": d[0x90]}
    except (Layout, IndexError, struct.error, TypeError):
        return None


def _day(v):
    """A database time as yyyy-mm-dd; '' when it is not a date after 1971 (early saves of the port have 1970)."""
    try:
        t = int(v) - JD_1970
        return time.strftime("%Y-%m-%d", time.gmtime(t)) if t >= 366 * 86400 else ""
    except (TypeError, ValueError, OverflowError, OSError):
        return ""


def _num(raw, spans, path, default=None):
    if path not in spans:
        return default
    at, t = spans[path]
    return struct.unpack_from(FMT[t], raw, at)[0]


def view(raw, spans, d):
    """The garage and the gifts of one copy of the save, as the launcher's window shows them."""
    riding, friend = _num(raw, spans, RIDING, -1), _num(raw, spans, FRIEND, -1)
    cars = []
    for r in d.rows("SELECT * FROM t_garage ORDER BY garage_id"):
        cp = car_data(r.get("carparameter"))
        cars.append({"id": r["garage_id"], "code": r.get("car_code"), "name": r.get("name_EN") or "",
                     "name_jp": r.get("name_JP") or "", "maker": r.get("tuner_label") or "", "year": r.get("year"),
                     "colour": r.get("color"), "paint": r.get("paint_color"), "pp": r.get("pp"), "power": r.get("power"),
                     "mass": r.get("mass"), "drive": r.get("drive_train") or "", "country": r.get("country") or "",
                     "favourite": bool(r.get("favorite")), "odometer": r.get("odometer"), "got": _day(r.get("obtained_date")),
                     "in_use": r["garage_id"] == riding, "friend": r["garage_id"] == friend,
                     "data_ok": bool(cp and cp["code"] == r.get("car_code") and cp["colour"] == r.get("color"))})
    gifts = []
    for r in d.rows("SELECT * FROM t_itembox_user ORDER BY itembox_id"):
        kind = ("car" if (r.get("type_id"), r.get("category_id")) == CAR_GIFT else
                "paint" if (r.get("type_id"), r.get("category_id")) == PAINT_GIFT else
                "horn" if (r.get("type_id"), r.get("category_id")) == HORN_GIFT else "other")
        gifts.append({"id": r["itembox_id"], "kind": kind, "type": r.get("type_id"), "category": r.get("category_id"),
                      "item": r.get("gameitem_id"), "name": r.get("item_name") or "", "code": r.get("code") or "",
                      "paint": r.get("argument1") if kind == "paint" else None,
                      "horn": r.get("argument1") if kind == "horn" else None, "got": _day(r.get("create_date"))})
    return {"release": {0xF9: "1.00", 0xFA: "2.xx"}.get(struct.unpack_from(">I", raw, 0)[0], "other"),
            "in_use": riding, "cars": cars, "gifts": gifts, "keep_paint": keeps_paint(d),
            "max_gifts": _num(raw, spans, GIFTS_ROOM, GIFTS_MAX) or GIFTS_MAX}


def keeps_paint(d):
    return bool(d.con.execute("SELECT COUNT(*) FROM sqlite_master WHERE type = 'trigger' AND name = ?",
                              (KEEP_PAINT,)).fetchone()[0])


def _keep_paint_off(d):
    """Take the keep-paint trigger out for a change of this tool's own; True when it was there (put it back after)."""
    had = keeps_paint(d)
    if had:
        d.con.execute("DROP TRIGGER %s" % KEEP_PAINT)
    return had


def open_copy(path):
    """(bytes, number places of block 1, its database open in SQLite) of one copy of the save."""
    raw, spans = read_file(path)
    start, n, _ = db_block(raw)
    d = Db(raw[start:start + n])
    try:
        need = {"t_garage": {"garage_id", "car_code", "color", "name_EN", "carparameter"},
                "t_itembox_user": {"itembox_id", "create_date", "gameday", "status", "type_id", "category_id",
                                   "gameitem_id", "item_name", "argument1", "code"}}
        for table, cols in need.items():
            if not cols <= set(d.cols(table)):
                raise Fail("layout", "The save's %s is laid out in a way this tool does not know; nothing was changed"
                           % table)
    except sqlite3.Error as e:
        d.close()
        raise Fail("layout", "The save's database couldn't be read (%s); nothing was changed" % e)
    except Fail:
        d.close()
        raise
    return raw, spans, d


def game_cars(gt5, tid):
    """The cars the game gives, {label: "gift" | "used"}, and its coupon item (id, type, category), read from the
    save's db\\system.db with course_tracks.py's key (t_presentcar: every prize and coupon car; t_usedcar: the used car
    lots). Fail when that file can't be read."""
    try:
        import course_tracks as ct
    except ImportError:
        raise Fail("cars", "The list of the game's cars couldn't be read (course_tracks.py is missing)")
    try:
        sdb = ct.Save(os.path.join(str(gt5), "hdd0", "game"), title_id=tid).db()
    except ct.Fail as e:
        raise Fail("cars", "The list of the game's cars couldn't be read: %s" % e)
    except (OSError, ValueError, struct.error) as e:
        raise Fail("cars", "The list of the game's cars couldn't be read (%s)" % e)
    d = Db(sdb.sqlite)
    try:
        labels = {}
        for (lab,) in d.con.execute("SELECT DISTINCT carcode FROM t_presentcar"):
            if lab:
                labels[lab] = "gift"
        for (lab,) in d.con.execute("SELECT DISTINCT car_code FROM t_usedcar"):
            if lab:
                labels.setdefault(lab, "used")
        coupon = d.con.execute("SELECT gameitem_id, type_id, category_id FROM t_gameitem WHERE item_code = ?",
                               (COUPON_ITEM,)).fetchone()
    except sqlite3.Error as e:
        raise Fail("cars", "The list of the game's cars couldn't be read (%s)" % e)
    finally:
        d.close()
    if not labels:
        raise Fail("cars", "The game's list of cars in db\\system.db is empty: start GT Mode once, then try again")
    return labels, coupon


def cmd_garage(a):
    tid, game, _ = save_folders(a.gt5, a.title_id)
    raw, spans, d = open_copy(game)
    try:
        r = view(raw, spans, d)
    finally:
        d.close()
    r["title_id"] = tid
    lines = ["%s: %d car(s) in the garage, %d gift(s) waiting" % (tid, len(r["cars"]), len(r["gifts"]))]
    for c in r["cars"]:
        lines.append("  car %-5s %-44s colour %-3s%s%s" % (c["id"], c["name"], c["colour"],
                     "  (the car you drive)" if c["in_use"] else "", "" if c["data_ok"] else "  (its data is not as expected)"))
    for g in r["gifts"]:
        what = {"car": "car coupon: %s" % g["code"], "paint": "paint item: %s" % g["name"]}.get(
            g["kind"], "gift %s/%s %s" % (g["type"], g["category"], g["name"]))
        lines.append("  gift %-4s %s" % (g["id"], what))
    return r, "\n".join(lines)


def cmd_cars(a):
    tid, _, _ = save_folders(a.gt5, a.title_id)
    labels, coupon = game_cars(a.gt5, tid)
    cars = [{"label": k, "from": v} for k, v in sorted(labels.items())]
    r = {"title_id": tid, "cars": cars, "coupon": bool(coupon)}
    return r, "%d cars the game gives:\n%s" % (len(cars), "\n".join("  " + c["label"] for c in cars))


def with_numbers(raw, spans, numbers):
    """The file with these plain numbers of block 1 changed in place (path -> value)."""
    out = bytearray(raw)
    for path, v in numbers.items():
        at, t = spans[path]
        struct.pack_into(FMT[t], out, at, v)
    return bytes(out)


# [paint] A car's colour: t_garage.color and the byte at +0x90 of its carparameter data (seen equal on 3 of 3 cars).
# The number is the car's VARIATION row number less one (seen on 1.00 for 2 of 2 cars: the paint item the game gave
# with the car names the same colour); the game lists each car's colours in mods\car_colours.txt (gt5_carstats.cpp,
# GT5_CAR_LIST=1). With --any a number up to ANY_COLOURS - 1 (the most colours a car of 1.00 has) is taken too.
ANY_COLOURS = 31


def car_colours(gt5):
    """{car_code: [(colour, name), ...]} from GT5\mods\car_colours.txt, or None when the game hasn't written it."""
    path = os.path.join(gt5, "mods", "car_colours.txt")
    if not os.path.isfile(path):
        return None
    out = {}
    with open(path, encoding="utf-8", errors="replace") as f:
        for line in f:
            if line.startswith("#"):
                continue
            p = line.rstrip("\r\n").split("\t")
            if len(p) < 3 or not p[1].isdigit() or not p[2].isdigit():
                continue
            out.setdefault(int(p[1]), []).append((int(p[2]), p[3] if len(p) > 3 else ""))
    return out


def _car_data_at(blob):
    """Where the 640-byte data of a carparameter blob starts in the blob (its colour is +0x90 from there), or -1."""
    try:
        off = struct.unpack_from(">I", blob, 1)[0]
        tab, _ = _names(blob, off)
        v, _ = _decode(blob, 5, tab)
        d = v.get("data") if isinstance(v, dict) else None
        if not isinstance(d, bytes) or len(d) < 0x94:
            return -1
        at = blob.find(d)
        return at if at >= 0 and blob.find(d, at + 1) < 0 else -1
    except (Layout, IndexError, struct.error, TypeError, AttributeError):
        return -1


def _garage_car(d, cid):
    rows = d.rows("SELECT garage_id, car_code, color, name_EN, carparameter FROM t_garage WHERE garage_id = ?", (cid,))
    if not rows:
        raise Fail("id", "There's no car %d in the garage; nothing was changed" % cid)
    return rows[0]


def cmd_colours(a):
    if a.id is None:
        raise Fail("nothing", "Name the car with --id (its number in save_edit.py garage)")
    tid, game, _ = save_folders(a.gt5, a.title_id)
    raw, spans, d = open_copy(game)
    try:
        row = _garage_car(d, a.id)
    finally:
        d.close()
    known = car_colours(a.gt5)
    cols = (known or {}).get(row["car_code"], [])
    r = {"title_id": tid, "id": a.id, "name": row.get("name_EN") or "", "code": row["car_code"], "colour": row["color"],
         "list": known is not None, "listed": bool(cols), "in_use": a.id == _num(raw, spans, RIDING, -1),
         "colours": [{"n": n, "name": nm} for n, nm in sorted(cols)], "any_max": ANY_COLOURS - 1}
    lines = ["Car %d %s: colour %s" % (a.id, r["name"], row["color"])]
    if known is None:
        lines.append("The game's list of colours isn't there yet: start the game once with GT5_CAR_LIST=1.")
    elif not cols:
        lines.append("The game's list of colours has none for this car.")
    for c in r["colours"]:
        lines.append("  %2d %s%s" % (c["n"], c["name"], "  (now)" if c["n"] == row["color"] else ""))
    return r, "\n".join(lines)


def cmd_set_colour(a):
    if a.id is None or a.colour is None:
        raise Fail("nothing", "Name the car with --id and the colour with --colour (save_edit.py colours --id N)")
    known = car_colours(a.gt5)
    if not a.any and known is None:
        raise Fail("nolist", "The game's list of colours isn't there yet: start the game once with GT5_CAR_LIST=1 "
                             "(or use --any); nothing was changed")
    if not 0 <= a.colour < ANY_COLOURS:
        raise Fail("range", "colour has to be between 0 and %d; nothing was changed" % (ANY_COLOURS - 1))
    first = {}

    def change(d, raw, spans, own):
        row = _garage_car(d, a.id)
        if own:
            first.update({k: row[k] for k in ("garage_id", "car_code", "color")})
        elif {k: row[k] for k in ("garage_id", "car_code", "color")} != first:
            raise Fail("id", "the second copy has another car there")
        if a.id == _num(raw, spans, RIDING, -1):
            raise Fail("in_use", "Car %d is the car you drive: pick another car in the game first; nothing was changed"
                       % a.id)
        names = dict((known or {}).get(row["car_code"], []))
        if not a.any and a.colour not in names:
            raise Fail("colour", "The game doesn't list colour %d for this car (save_edit.py colours --id %d); nothing "
                                 "was changed" % (a.colour, a.id))
        blob = row.get("carparameter")
        cp = car_data(blob) if isinstance(blob, bytes) else None
        at = _car_data_at(blob) if cp else -1
        if not cp or at < 0 or cp["code"] != row["car_code"] or cp["colour"] != row["color"]:
            raise Fail("layout", "This car's data is not laid out as this tool knows; nothing was changed")
        new = bytearray(blob)
        new[at + 0x90] = a.colour
        new = bytes(new)
        cq = car_data(new)
        if not cq or cq["code"] != cp["code"] or cq["colour"] != a.colour or len(new) != len(blob):
            raise Fail("layout", "This car's data couldn't be changed safely; nothing was changed")
        d.con.execute("UPDATE t_garage SET color = ?, carparameter = ? WHERE garage_id = ?", (a.colour, new, a.id))
        return {"id": a.id, "name": row.get("name_EN") or "", "colour": a.colour, "was": row["color"],
                "colour_name": names.get(a.colour, ""), "listed": a.colour in names}

    return edit(a, change, lambda i: "Saved: car %d (%s) is now colour %d%s (it was %d)." % (
        i["id"], i["name"], i["colour"], " " + i["colour_name"] if i["colour_name"] else "", i["was"]))


def edit(a, change, said, keep=""):
    """Back the whole save up, then change the game's copy and the -BKUP copy (2.xx) of the save with
    change(d, raw, spans, own): it changes the open database d, or raises Fail when it can't be done on that copy.
    Numbers of block 1 to change with it are left in the "numbers" it returns (path -> value), taken out again here.
    The game's copy must take the change; a -BKUP copy that can't is left as it is (and said so).
    keep: the reason for a backup that stays until the player deletes it (a change that can't be undone by hand, as
    New Game+); without it the backup is an automatic one, and only the newest ten of those are kept."""
    import save_backup
    if save_backup.game_running() and not a.force:
        raise Fail("game", "Close the game first: it keeps the save in memory and writes it back")
    tid, game, bkup = save_folders(a.gt5, a.title_id)
    out = {}
    for path, own in ((game, True), (bkup, False)):
        if path is None:
            continue
        try:
            raw, spans, d = open_copy(path)
        except Fail:
            if own:
                raise
            out[path] = None
            continue
        try:
            info = change(d, raw, spans, own)
            data = with_db(with_numbers(raw, spans, info.pop("numbers", {})), d.done())
        except sqlite3.Error as e:
            if own:
                raise Fail("layout", "The save's database couldn't be changed (%s); nothing was changed" % e)
            out[path] = None
            continue
        except Fail:
            if own:
                raise
            out[path] = None
            continue
        finally:
            d.close()
        parse(data)       # the new bytes read back as a save: block 1 as it was, the sizes agree
        db_block(data)
        out[path] = (data, info)
    r = {"title_id": tid, "backup": "", "second_copy": "none" if bkup is None else "changed"}
    try:
        made = save_backup.backup(a.gt5, keep or "before the save was edited", not keep)
    except save_backup.Fail as e:
        raise Fail("backup", "The save couldn't be backed up first (%s); nothing was changed" % e.text)
    r["backup"] = made["name"]
    write_file(game, out[game][0])
    if bkup is not None:
        if out.get(bkup) is None:
            r["second_copy"] = "left"
        else:
            try:
                write_file(bkup, out[bkup][0])
            except Fail:                               # the game's copy is written: that is the save, and saying no now would be wrong
                r["second_copy"] = "left"
    r.update(out[game][1])
    text = said(out[game][1]) + " The save as it was is in %s (GT5\\save_backups)." % made["name"]
    if r["second_copy"] == "left":
        text += " The game's second copy of the save (-BKUP) was left as it was."
    return r, text


def _gifts_room(d, raw, spans, n):
    have = d.con.execute("SELECT COUNT(*) FROM t_itembox_user").fetchone()[0]
    room = _num(raw, spans, GIFTS_ROOM, GIFTS_MAX) or GIFTS_MAX
    if have + n > room:
        raise Fail("full", "Gifts has room for %d and holds %d already" % (room, have))


def _insert(d, row):
    cols = [c for c in d.cols("t_itembox_user") if c in row]
    d.con.execute("INSERT INTO t_itembox_user (%s) VALUES (%s)" % (", ".join(cols), ", ".join("?" * len(cols))),
                  [row[c] for c in cols])
    return d.con.execute("SELECT last_insert_rowid()").fetchone()[0]


# [prize] What the career's windows gave (rivals, collections) stands in the save itself, written together with the prize: never twice in
# one save, and a backup put back, another profile or a new game has neither the prize nor the note.
PRIZES = "gt5recomp_prizes"


def prizes(d):
    """{id: {"label", "credits"}} of an open save."""
    return {r["id"]: r for r in d.rows("SELECT id, label, credits FROM %s" % PRIZES)} if d.cols(PRIZES) else {}


def prizes_in(gt5, title):
    """The same of the save in the game; a save that can't be read has none (claiming one looks again)."""
    try:
        _, _, d = open_copy(save_folders(str(gt5), title or None)[1])
    except Fail:
        return {}
    try:
        return prizes(d)
    finally:
        d.close()


def _note_prize(d, own, prize, label, credits):
    if own and prize in prizes(d):
        raise Fail("again", "This prize has been given already")
    d.con.execute("CREATE TABLE IF NOT EXISTS %s (id TEXT PRIMARY KEY, label TEXT, credits INTEGER)" % PRIZES)
    d.con.execute("INSERT OR REPLACE INTO %s VALUES (?, ?, ?)" % PRIZES, (prize, label, credits))


def give_credits(a, n, prize):
    """n credits as a prize: all of them or none."""
    def change(d, raw, spans, own):
        now = _num(raw, spans, FIELDS["credits"], None)
        if now is None:
            raise Fail("layout", "The save's credits were not found; nothing was changed")
        if now + n > CREDITS_MAX:
            raise Fail("full", "The save holds %s credits at most" % format(CREDITS_MAX, ","))
        _note_prize(d, own, prize, "", n)
        return {"credits": n, "numbers": {FIELDS["credits"]: now + n}}

    return edit(a, change, lambda i: "Saved: %s credits more." % format(i["credits"], ","))


def cmd_add_car(a, prize=""):
    label = (a.label or "").strip()
    n = 1 if a.count is None else a.count
    if not label:
        raise Fail("nothing", "Name the car with --label (the list: save_edit.py cars)")
    if not 1 <= n <= MAX_ADD_CARS:
        raise Fail("range", "count has to be between 1 and %d" % MAX_ADD_CARS)
    tid, _, _ = save_folders(a.gt5, a.title_id)
    labels, coupon = game_cars(a.gt5, tid)
    if label not in labels:
        raise Fail("label", "%s is not a car this game gives (the list: save_edit.py cars); nothing was changed" % label)
    if not coupon or tuple(coupon[1:]) != CAR_GIFT:
        raise Fail("layout", "The game's Special Car Coupon is not where it was expected; nothing was changed")

    def change(d, raw, spans, own):
        _gifts_room(d, raw, spans, n)
        if prize:
            _note_prize(d, own, prize, label, 0)
        now = int(time.time()) + JD_1970
        day = _num(raw, spans, GAMEDAY, 0) or 0
        ids = []
        for _ in range(n):
            ids.append(_insert(d, {"create_date": now, "gameday": day, "status": 1, "type_id": CAR_GIFT[0],
                                   "category_id": CAR_GIFT[1], "gameitem_id": coupon[0], "exp_threshold": 0,
                                   "item_name": "", "argument1": 0, "argument2": 0, "argument3": 0, "argument4": 0,
                                   "code": label, "blob": ""}))
        return {"label": label, "count": n, "gifts": ids}

    return edit(a, change, lambda i: "Saved: %d Special Car Coupon(s) for %s in Gifts. Open them in GT Mode (Gifts) "
                                     "and the game puts the car in your garage." % (i["count"], i["label"]))


def cmd_remove_car(a):
    ids = sorted(set(([a.id] if a.id is not None else []) + (id_list(a.ids) if a.ids else [])))
    if not ids:
        raise Fail("nothing", "Name the car with --id (its number in save_edit.py garage), or several with --ids 3,7-90")
    first, go, left = {}, [], []

    def change(d, raw, spans, own):
        have = {r["garage_id"]: r for r in d.rows("SELECT garage_id, car_code, obtained_date, name_EN FROM t_garage")}
        for cid in ids if own else go:
            if cid not in have:
                raise Fail("id", "There's no car %d in the garage; nothing was changed" % cid)
            if own:
                first[cid] = have[cid]
            elif have[cid] != first[cid]:
                raise Fail("id", "the second copy has another car there")
        stay = {_num(raw, spans, FRIEND, -1): "the car you lend to your friends online",
                _num(raw, spans, RIDING, -1): "the car you drive"}
        if own:
            for cid in ids:
                if cid in stay:
                    left.append({"id": cid, "name": have[cid].get("name_EN") or "", "why": "in_use", "text": stay[cid]})
                else:
                    go.append(cid)
            if go and len(go) == len(have):              # one car always stays: the one that came first
                cid = go.pop(0)
                left.append({"id": cid, "name": have[cid].get("name_EN") or "", "why": "last",
                             "text": "the last car in the garage"})
            if not go:
                x = left[0]
                raise Fail(x["why"], "That is the last car in the garage; nothing was changed" if x["why"] == "last" else
                           "Car %d is %s: pick another %s in the game first; nothing was changed"
                           % (x["id"], x["text"], "car" if x["id"] == _num(raw, spans, RIDING, -1) else "one"))
        elif any(cid in stay for cid in go) or len(go) >= len(have):
            raise Fail("in_use", "the second copy needs one of these cars")
        d.con.executemany("DELETE FROM t_garage WHERE garage_id = ?", [(cid,) for cid in go])
        return {"removed": go[0] if len(ids) == 1 else go, "count": len(go), "left": left,
                "name": (first[go[0]].get("name_EN") or "") if len(go) == 1 else ""}

    def said(i):
        text = ("Saved: car %d (%s) is no longer in the garage." % (go[0], i["name"]) if i["count"] == 1 else
                "Saved: %d cars are no longer in the garage." % i["count"])
        return text + "".join(" Car %d (%s) was left there: it is %s." % (x["id"], x["name"], x["text"]) for x in i["left"])

    return edit(a, change, said)


def _gift(d, gid):
    rows = d.rows("SELECT * FROM t_itembox_user WHERE itembox_id = ?", (gid,))
    return rows[0] if rows else None


def cmd_add_paint(a):
    if a.gift is None:
        raise Fail("nothing", "Name the paint item with --gift (its number in save_edit.py garage)")
    n = 1 if a.count is None else a.count
    if not 1 <= n <= MAX_ADD_PAINT:
        raise Fail("range", "count has to be between 1 and %d" % MAX_ADD_PAINT)
    first = {}

    def change(d, raw, spans, own):
        g = _gift(d, a.gift)
        if g is None or (g.get("type_id"), g.get("category_id")) != PAINT_GIFT:
            raise Fail("id", "Gift %d is not a paint item; nothing was changed" % a.gift)
        same = {k: v for k, v in g.items() if k not in ("itembox_id", "create_date")}
        if own:
            first.update(same)
        elif same != first:
            raise Fail("id", "the second copy has another gift there")
        if g.get("presentbox_itembox_id") is not None:
            raise Fail("id", "Gift %d came from the game's online gifts; only copies of paint items of your own can be "
                       "made; nothing was changed" % a.gift)
        _gifts_room(d, raw, spans, n)
        now = int(time.time()) + JD_1970
        ids = []
        for _ in range(n):
            row = dict(same)
            row["create_date"] = now
            ids.append(_insert(d, row))
        return {"paint": g.get("item_name") or "", "count": n, "gifts": ids}

    return edit(a, change, lambda i: "Saved: %d more paint item(s) %s in Gifts." % (i["count"], i["paint"]))


def id_list(text):
    """"3", "3,7" or "3,7-900" as a sorted list of numbers."""
    out = set()
    for part in text.split(","):
        m = re.fullmatch(r"\s*(\d+)(?:\s*-\s*(\d+))?\s*", part)
        lo, hi = (int(m.group(1)), int(m.group(2) or m.group(1))) if m else (1, 0)
        if hi < lo or hi - lo > 100000:
            raise Fail("range", "--ids %s: use numbers and ranges, such as 3,7-900" % text)
        out.update(range(lo, hi + 1))
    return sorted(out)


def cmd_remove_gift(a):
    ids = ([a.id] if a.id is not None else []) + (id_list(a.ids) if a.ids else [])
    if not ids:
        raise Fail("nothing", "Name the gift with --id (its number in save_edit.py garage), or several with --ids 3,7-900")
    first = {}

    def change(d, raw, spans, own):
        have = {g["itembox_id"]: g for g in d.rows("SELECT * FROM t_itembox_user")}
        names = []
        for gid in ids:
            g = have.get(gid)
            if g is None:
                raise Fail("id", "There's no gift %d; nothing was changed" % gid)
            kind = (g.get("type_id"), g.get("category_id"))
            if kind not in (CAR_GIFT, PAINT_GIFT, HORN_GIFT):
                raise Fail("kind", "Gift %d is not a car coupon, a paint item or a horn; it is left to the game" % gid)
            if own:
                first[gid] = g
            elif g != first[gid]:
                raise Fail("id", "the second copy has another gift there")
            names.append(g.get("code") if kind == CAR_GIFT else g.get("item_name") or "")
        had = _keep_paint_off(d)
        d.con.executemany("DELETE FROM t_itembox_user WHERE itembox_id = ?", [(gid,) for gid in ids])
        if had:
            d.con.execute(KEEP_PAINT_SQL)
        return {"removed": ids[0] if len(ids) == 1 else ids, "count": len(ids), "name": names[0] if len(ids) == 1 else ""}

    return edit(a, change, lambda i: "Saved: gift %d (%s) is no longer in Gifts." % (i["removed"], i["name"])
                if i["count"] == 1 else "Saved: %d gifts are no longer in Gifts." % i["count"])


def cmd_keep_paint(a):
    """[keep-paint] --on / --off; neither: say whether it is on."""
    if a.on and a.off:
        raise Fail("nothing", "Pick one: --on or --off")
    if not a.on and not a.off:
        tid, game, _ = save_folders(a.gt5, a.title_id)
        raw, spans, d = open_copy(game)
        try:
            on = keeps_paint(d)
        finally:
            d.close()
        return ({"title_id": tid, "keep_paint": on},
                "Paint items are %s." % ("kept when used" if on else "used up, as the game does"))
    want = bool(a.on)

    def change(d, raw, spans, own):
        if keeps_paint(d) != want:
            d.con.execute(KEEP_PAINT_SQL if want else "DROP TRIGGER %s" % KEEP_PAINT)
        return {"keep_paint": want}

    return edit(a, change, lambda i: "Saved: paint items are kept when used (they stay in Gifts)." if want else
                "Saved: paint items are used up again, as the game does.")


def game_horn(gt5, tid):
    """The game's horn item (gameitem_id, type, category) from the save's db\\system.db (as game_cars reads it)."""
    import course_tracks as ct
    try:
        sdb = ct.Save(os.path.join(str(gt5), "hdd0", "game"), title_id=tid).db()
    except ct.Fail as e:
        raise Fail("horn", "The game's list of items couldn't be read: %s" % e)
    except (OSError, ValueError, struct.error) as e:
        raise Fail("horn", "The game's list of items couldn't be read (%s)" % e)
    d = Db(sdb.sqlite)
    try:
        return d.con.execute("SELECT gameitem_id, type_id, category_id FROM t_gameitem WHERE item_code = ?",
                             (HORN_ITEM,)).fetchone()
    except sqlite3.Error as e:
        raise Fail("horn", "The game's list of items couldn't be read (%s)" % e)
    finally:
        d.close()


def cmd_add_horn(a):
    """[horn] --horn N [--count K]: horn item No.N in Gifts; the game fits it on the car you drive (Gifts > the item)."""
    n = 1 if a.count is None else a.count
    if a.horn is None or not 1 <= a.horn <= HORN_MAX:
        raise Fail("range", "Name the horn with --horn, a number from 1 to %d" % HORN_MAX)
    if not 1 <= n <= MAX_ADD_HORNS:
        raise Fail("range", "count has to be between 1 and %d" % MAX_ADD_HORNS)
    tid, _, _ = save_folders(a.gt5, a.title_id)
    item = game_horn(a.gt5, tid)
    if not item or tuple(item[1:]) != HORN_GIFT:
        raise Fail("layout", "The game's horn item is not where it was expected; nothing was changed")

    def change(d, raw, spans, own):
        _gifts_room(d, raw, spans, n)
        now = int(time.time()) + JD_1970
        day = _num(raw, spans, GAMEDAY, 0) or 0
        ids = []
        for _ in range(n):
            ids.append(_insert(d, {"create_date": now, "gameday": day, "status": 1, "type_id": HORN_GIFT[0],
                                   "category_id": HORN_GIFT[1], "gameitem_id": item[0], "exp_threshold": 0,
                                   "item_name": "Horn No.%03d" % a.horn, "argument1": a.horn, "argument2": 0,
                                   "argument3": 0, "argument4": 0, "code": "", "blob": ""}))
        return {"horn": a.horn, "count": n, "gifts": ids}

    return edit(a, change, lambda i: "Saved: horn No.%03d in Gifts (%d). In GT Mode, open Gifts with the car you want it "
                                     "on as your car, pick the horn (the game plays it) and fit it." % (i["horn"], i["count"]))


# ---------------------------------------------------------------- the licences (the same database, t_license)
LICENCES = ("B", "A", "IC", "IB", "IA", "S")          # the game's LicenseUtil CATEGORY, 0 to 5
TESTS = 10                                             # tests in each
RESULTS = {"none": -1, "gold": 0, "silver": 1, "bronze": 2}
RESULT_NAMES = {v: k for k, v in RESULTS.items()}
NO_TIME = 1209599999                                   # the game's MAX_LAPTIME1000: no best time yet
CLEAR_FLAGS = "user_profile/game_flags/license_category_clear"
LICENCE_COLS = {"license_id", "category", "category_index", "result", "best_time", "best_score", "best_order"}


def licence_rows(d):
    """{(licence 0-5, test 0-9): its row}, every one of the 60; Fail when the save does not have them as expected."""
    if not LICENCE_COLS <= set(d.cols("t_license")):
        raise Fail("layout", "The save's t_license is laid out in a way this tool does not know; nothing was changed")
    rows = d.rows("SELECT * FROM t_license")
    if not rows:
        raise Fail("nolicences", "This save has no licence tests yet: open the licences in GT Mode once, then try again")
    out = {(r["category"], r["category_index"]): r for r in rows}
    if len(rows) != len(out) or set(out) != {(c, t) for c in range(len(LICENCES)) for t in range(TESTS)} \
            or any(r["result"] not in RESULT_NAMES for r in rows):
        raise Fail("layout", "The save's licence tests are not as this tool knows them; nothing was changed")
    return out


def licence_view(rows):
    out = []
    for c, name in enumerate(LICENCES):
        tests = []
        for t in range(TESTS):
            r = rows[(c, t)]
            tests.append({"n": t + 1, "result": RESULT_NAMES[r["result"]],
                          "time": None if r["best_time"] in (None, NO_TIME) else r["best_time"],
                          "place": r["best_order"] if (r["best_order"] or 0) > 0 else None})
        out.append({"name": name, "tests": tests, "complete": all(t["result"] != "none" for t in tests)})
    return out


def cmd_licences(a):
    tid, game, _ = save_folders(a.gt5, a.title_id)
    raw, spans, d = open_copy(game)
    try:
        lic = licence_view(licence_rows(d))
    except sqlite3.Error as e:
        raise Fail("layout", "The save's licence tests couldn't be read (%s)" % e)
    finally:
        d.close()
    lines = ["%s: %d of %d licence tests done" % (tid, sum(t["result"] != "none" for l in lic for t in l["tests"]),
                                                  len(LICENCES) * TESTS)]
    for l in lic:
        lines.append("  %-2s %s" % (l["name"], "  ".join("%d %s" % (t["n"], "-" if t["result"] == "none" else t["result"])
                                                         for t in l["tests"])))
    return {"title_id": tid, "licences": lic}, "\n".join(lines)


def licence_wants(sets):
    """The --set options as {(licence, test): result}; a later one wins."""
    want = {}
    for s in sets or []:
        m = re.fullmatch(r"\s*([A-Za-z]+)(?:-(\d+))?\s*=\s*([A-Za-z]+)\s*", s)
        name, test, res = (m.group(1).upper(), m.group(2), m.group(3).lower()) if m else ("", None, "")
        if res not in RESULTS or (name != "ALL" and name not in LICENCES) or (name == "ALL" and test) \
                or (test and not 1 <= int(test) <= TESTS):
            raise Fail("range", "--set %s: use a licence (%s), one of its tests (B-1 to B-%d) or all, then = and gold, "
                                "silver, bronze or none" % (s, ", ".join(LICENCES), TESTS))
        for c in range(len(LICENCES)) if name == "ALL" else (LICENCES.index(name),):
            for t in range(TESTS) if not test else (int(test) - 1,):
                want[(c, t)] = RESULTS[res]
    if not want:
        raise Fail("nothing", "Name at least one licence or test with --set (e.g. --set B=gold --set A-3=silver)")
    return want


def cmd_set_licences(a):
    want = licence_wants(a.set)
    tid, game, _ = save_folders(a.gt5, a.title_id)
    _, _, d = open_copy(game)
    try:
        rows = licence_rows(d)
    finally:
        d.close()
    if all(rows[k]["result"] == v for k, v in want.items()):
        return ({"title_id": tid, "changed": 0, "backup": "", "licences": licence_view(rows)},
                "Nothing to change: the save already has those results.")

    def change(d, raw, spans, own):
        rows = licence_rows(d)
        n = 0
        for k, v in want.items():
            r = rows[k]
            if r["result"] == v:
                continue
            n += 1
            if v == RESULTS["none"]:
                d.con.execute("UPDATE t_license SET result = ?, best_time = ?, best_score = 0, best_order = -1 "
                              "WHERE license_id = ?", (v, NO_TIME, r["license_id"]))
            else:
                d.con.execute("UPDATE t_license SET result = ? WHERE license_id = ?", (v, r["license_id"]))
        lic = licence_view(licence_rows(d))
        info = {"changed": n, "licences": lic}
        flags = _num(raw, spans, CLEAR_FLAGS)
        if flags is not None:
            keep = flags & ~sum(1 << c for c, l in enumerate(lic) if not l["complete"])
            if keep != flags:
                info["numbers"] = {CLEAR_FLAGS: keep}
        return info

    def said(i):
        text = "Saved: %d licence test(s) changed." % i["changed"]
        if any(l["complete"] for l in i["licences"]):
            text += " The next time you go into GT Mode the game gives the prize cars you have not had yet."
        return text

    return edit(a, change, said)


# ---------------------------------------------------------------- the B-Spec drivers' names (block 1)
# user_profile/residence/pool/<0-5>/data, one block of bytes a driver (144 bytes on 1.00, 160 on 2.11): its version, its
# own length, a byte whose upper half is 1 for a B-Spec driver and 15 for an empty place, a byte not known, then the
# name: 64 bytes, UTF-8, ended by a zero; the driver's country ("RU") comes right after it.
POOL = "user_profile/residence/pool/%d/data"
POOL_MAX = 16
NAME_AT, NAME_ROOM = 10, 64
NAME_LETTERS = 24


def driver_rows(raw, spans):
    """[(place 1.., name, offset in the file of the name)] of the drivers in the team."""
    if POOL % 0 not in spans:
        raise Fail("layout", "The save has no list of B-Spec drivers; nothing was changed")
    out = []
    for i in range(POOL_MAX):
        if POOL % i not in spans:
            break
        at, t = spans[POOL % i]
        n = struct.unpack_from(">I", raw, at)[0] if t == 6 else 0
        d = raw[at + 4:at + 4 + n]
        if n < NAME_AT + NAME_ROOM + 2 or struct.unpack_from(">I", d, 4)[0] != n or d[8] >> 4 not in (1, 15):
            raise Fail("layout", "The save's B-Spec drivers are laid out in a way this tool does not know; nothing was "
                                 "changed")
        name, end, rest = d[NAME_AT:NAME_AT + NAME_ROOM].partition(b"\0")
        try:
            name = name.decode("utf-8")
        except UnicodeDecodeError:
            end = b""
        if not end or any(rest):
            raise Fail("layout", "A B-Spec driver's name is not as this tool knows it; nothing was changed")
        if d[8] >> 4 == 1 and name:
            out.append((i + 1, name, at + 4 + NAME_AT))
    return out


def driver_view(rows):
    return [{"n": n, "name": name} for n, name, _ in rows]


def cmd_drivers(a):
    tid, game, _ = save_folders(a.gt5, a.title_id)
    rows = driver_rows(*read_file(game))
    text = "\n".join(["%s: %d B-Spec driver(s)" % (tid, len(rows))] + ["  %d  %s" % (n, name) for n, name, _ in rows])
    return {"title_id": tid, "letters": NAME_LETTERS, "drivers": driver_view(rows)}, text


def cmd_name_drivers(a):
    want = {}
    for s in a.name or []:
        m = re.fullmatch(r"\s*(\d+)\s*=(.*)", s, re.S)
        name = " ".join(m.group(2).split()) if m else ""
        if not name or len(name) > NAME_LETTERS or not name.isprintable() or len(name.encode("utf-8", "replace")) >= NAME_ROOM:
            raise Fail("range", "--name %s: use the driver's place, = and a name of 1 to %d letters" % (s, NAME_LETTERS))
        want[int(m.group(1))] = name
    if not want:
        raise Fail("nothing", 'Name at least one driver with --name (e.g. --name "1=M. Silva")')
    import save_backup
    if save_backup.game_running() and not a.force:
        raise Fail("game", "Close the game first: it keeps the save in memory and writes it back")
    tid, game, bkup = save_folders(a.gt5, a.title_id)

    def change(path):
        """The file with the new names, and how many were new."""
        raw, spans = read_file(path)
        rows = {n: (name, at) for n, name, at in driver_rows(raw, spans)}
        missing = sorted(set(want) - set(rows))
        if missing:
            raise Fail("nodriver", "There is no B-Spec driver in place %s" % ", ".join(map(str, missing)))
        out, new = bytearray(raw), 0
        for n, name in want.items():
            old, at = rows[n]
            if old != name:
                out[at:at + NAME_ROOM] = name.encode("utf-8").ljust(NAME_ROOM, b"\0")
                new += 1
        out = bytes(out)
        return out, new, driver_rows(*parse(out))

    data, new, rows = change(game)
    r = {"title_id": tid, "letters": NAME_LETTERS, "changed": new, "backup": "", "drivers": driver_view(rows),
         "second_copy": "none" if bkup is None else "changed"}
    if not new:
        return r, "Nothing to change: the drivers already have those names."
    second = None
    if bkup is not None:
        try:
            second = change(bkup)[0]
        except Fail:
            r["second_copy"] = "left"
    try:
        made = save_backup.backup(a.gt5, "before the save was edited", True)
    except save_backup.Fail as e:
        raise Fail("backup", "The save couldn't be backed up first (%s); nothing was changed" % e.text)
    r["backup"] = made["name"]
    write_file(game, data)
    if second is not None:
        write_file(bkup, second)
    text = "Saved: %d name(s) changed. The save as it was is in %s (GT5\\save_backups)." % (new, made["name"])
    if r["second_copy"] == "left":
        text += " The game's second copy of the save (-BKUP) was left as it was."
    return r, text


COMMANDS = {"show": cmd_show, "set": cmd_set, "drivers": cmd_drivers, "name-drivers": cmd_name_drivers, "licences": cmd_licences, "set-licences": cmd_set_licences, "garage": cmd_garage, "cars": cmd_cars, "add-car": cmd_add_car,
            "remove-car": cmd_remove_car, "colours": cmd_colours, "set-colour": cmd_set_colour, "add-paint": cmd_add_paint, "remove-gift": cmd_remove_gift,
            "keep-paint": cmd_keep_paint, "add-horn": cmd_add_horn}


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("what", choices=sorted(COMMANDS))
    ap.add_argument("--credits", type=int)
    ap.add_argument("--aspec-level", type=int)
    ap.add_argument("--bspec-level", type=int)
    ap.add_argument("--aspec-exp", type=int)
    ap.add_argument("--bspec-exp", type=int)
    ap.add_argument("--set", action="append", metavar="WHAT=RESULT")
    ap.add_argument("--name", action="append", metavar="N=NAME")
    ap.add_argument("--label")
    ap.add_argument("--id", type=int)
    ap.add_argument("--ids", metavar="LIST")
    ap.add_argument("--gift", type=int)
    ap.add_argument("--count", type=int)
    ap.add_argument("--horn", type=int)
    ap.add_argument("--on", action="store_true")
    ap.add_argument("--colour", type=int)
    ap.add_argument("--any", action="store_true")
    ap.add_argument("--off", action="store_true")
    ap.add_argument("--gt5", default=str(ROOT))
    ap.add_argument("--title-id")
    ap.add_argument("--force", action="store_true")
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
    r["ok"] = True
    print(json.dumps(r) if a.json else text)
    return 0


if __name__ == "__main__":
    sys.exit(main())
