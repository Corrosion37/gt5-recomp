#!/usr/bin/env python3
"""Backups of the game's save, as zip files in GT5/save_backups.

    python scripts/save_backup.py backup [--name "Before the 24 hours"] [--reason "before the Master Mod"] [--auto]
    python scripts/save_backup.py list
    python scripts/save_backup.py restore <a backup's zip>
    python scripts/save_backup.py delete <a backup's zip>

The save is in two places, and a backup holds both, so they always match:
  GT5/gamedata/dev_hdd0/home/00000001/savedata/<title>-GAME (and -BKUP)   the save file the game shows on its screen
  GT5/hdd0/game/<title>/USRDIR/db, replay, car, pace, course, ...          the garage, replays, ghosts, tracks
The game's own data in USRDIR (PDIPFS..., a mod's lists, the update's EBOOT.BIN, the DLC vouchers in vou) is not part
of the save and is left out and left alone.

"backup" is safe while the game runs (it only reads). install_mod.ps1 makes one with --auto before a mod for the
game's files goes on or comes off, since a save made with a mod may not load without it. Backups made with --auto
are kept to the newest 10; the ones you make yourself stay until you delete them.

"restore" needs the game closed. It first backs up the save as it is now (so a restore can itself be undone), then
puts the backup's folders in the place of the current ones. --json prints one JSON object (the launcher reads it).
"""
import argparse
import datetime
import json
import lzma
import os
import re
import shutil
import struct
import subprocess
import sys
import time
import zipfile
import zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
KEEP_AUTO = 10
KEEP_SYNC = 5                 # what save_sync.py replaced with another PC's save: a number of their own, or they would push out the others
MAX_PART = 512 << 20          # a folder in USRDIR bigger than this isn't a save's (left out, and said so)
NOTE = "backup.json"
STAMP = re.compile(r"save-(\d{8}-\d{6})(-auto|-sync)?(?:-\d+)?\.zip$", re.I)


class Fail(Exception):
    def __init__(self, why, text):
        Exception.__init__(self, text)
        self.why, self.text = why, text


def skip_child(name):
    """In USRDIR: the game's own data and the tools' own files, not the save."""
    low = name.lower()
    return (low.startswith("pdipfs") or low.startswith("mod_") or low in ("save_tools.lock", "log.txt", "gt5room", "gt5own")
            or ".backup-" in low or low.endswith((".restoring", ".old-restore")))


def game_child(name):
    """A child of USRDIR itself that is the game's, shared by every save: the update's executable (EBOOT.BIN, which
    update_exe.ps1 makes the game from), the DLC vouchers (vou) and the add-on list (addon_installed.txt, which
    install_mod.ps1 and the game read). Older versions took them into backups and save profiles with the save, so a
    switch to a new profile took them out of the game. Only at the top of USRDIR: deeper down a name is the save's."""
    low = name.lower()
    return low in ("eboot.bin", "vou") or low.endswith("_installed.txt")


def tree_size(p):
    return sum(f.stat().st_size for f in p.rglob("*") if f.is_file()) if p.is_dir() else p.stat().st_size


def save_parts(gt5):
    """-> ([(name in the zip, path)], [left out]): every part of the save that is there."""
    gt5 = Path(gt5)
    parts, left = [], []
    sd = gt5 / "gamedata" / "dev_hdd0" / "home" / "00000001" / "savedata"
    if sd.is_dir():
        for d in sorted(sd.iterdir()):
            if d.is_dir() and not d.name.lower().endswith((".restoring", ".old-restore")):
                parts.append(("savedata/" + d.name, d))
    games = gt5 / "hdd0" / "game"
    if games.is_dir():
        for g in sorted(games.iterdir()):
            usr = g / "USRDIR"
            if not usr.is_dir():
                continue
            for c in sorted(usr.iterdir()):
                if skip_child(c.name) or game_child(c.name):
                    continue
                if tree_size(c) > MAX_PART:
                    left.append(f"{g.name}/{c.name}")
                    continue
                parts.append((f"usrdir/{g.name}/{c.name}", c))
    return parts, left


def zip_info(z, f, name):
    """What the zip z says about the file f as name. A zip only knows the years 1980 to 2107: another date (a save copied from a PS3 or
    RPCS3 can have 1970) goes in as the nearest it has. ZipFile.write stops at such a file, and on Windows at one from
    before 1970 even when it is told not to be strict."""
    st = f.stat()
    try:
        when = time.localtime(st.st_mtime)[:6]
    except (OSError, OverflowError, ValueError):
        when = (1980, 1, 1, 0, 0, 0)
    zi = zipfile.ZipInfo(name, min(max(when, (1980, 1, 1, 0, 0, 0)), (2107, 12, 31, 23, 59, 58)))
    zi.compress_type = z.compression
    zi.external_attr = (st.st_mode & 0xFFFF) << 16
    zi.file_size = st.st_size
    return zi


def zip_add(z, f, name):
    with open(f, "rb") as src, z.open(zip_info(z, f, name), "w") as dst:
        shutil.copyfileobj(src, dst, 1 << 20)


def backup_dir(gt5):
    return Path(gt5) / "save_backups"


def backup(gt5, reason="", auto=False, keep=None, name="", sync=False, whole=True):
    """name: the player's own word for it, in the note only: the file's name stays its date. sync: save_sync.py's.
    whole=False: what there is, also when the game's own save isn't among it."""
    kind = "-sync" if sync else "-auto" if auto else ""
    parts, left = save_parts(gt5)
    if whole and not any(n.startswith("savedata/") for n, _ in parts) and not any("/db" in n for n, _ in parts):
        raise Fail("nosave", "There's no save yet: play the game once first")
    out_dir = backup_dir(gt5)
    out_dir.mkdir(parents=True, exist_ok=True)
    stamp = datetime.datetime.now().strftime("%Y%m%d-%H%M%S")
    base = f"save-{stamp}{kind}"
    out, n = out_dir / (base + ".zip"), 1
    while out.exists():
        n += 1
        out = out_dir / f"{base}-{n}.zip"
    tmp = out.with_suffix(".part")
    files = 0
    try:
        with zipfile.ZipFile(tmp, "w", zipfile.ZIP_DEFLATED) as z:
            for part, p in parts:
                if p.is_file():
                    zip_add(z, p, part)
                    files += 1
                    continue
                z.writestr(part + "/", "")            # an empty folder is still part of the save
                for f in sorted(p.rglob("*")):
                    rel = part + "/" + f.relative_to(p).as_posix()
                    if f.is_dir():
                        z.writestr(rel + "/", "")
                    elif not skip_child(f.name):
                        zip_add(z, f, rel)
                        files += 1
            z.writestr(NOTE, json.dumps({"made": stamp, "name": note_name({"name": name}), "reason": reason, "auto": auto or sync, "files": files,
                                         "parts": [n for n, _ in parts], "left_out": left}, indent=1))
        tmp.replace(out)
    except OSError as e:
        try:
            tmp.unlink()
        except OSError:
            pass
        raise Fail("io", f"The backup couldn't be written ({e.strerror or e})")
    if kind:                                           # the newest automatic ones stay
        autos = sorted((p for p in out_dir.glob(f"save-*{kind}*.zip")
                        if STAMP.match(p.name) and not (keep and p.name == Path(keep).name)), key=lambda p: p.name)
        for old in autos[:-(KEEP_SYNC if sync else KEEP_AUTO)]:
            try:
                old.unlink()
            except OSError:
                pass
    return {"zip": str(out), "name": out.name, "files": files, "size": out.stat().st_size, "left_out": left}


def note_name(note):
    """The name in a backup's note as the lists show it: the zip can be somebody else's, with anything in it."""
    n = note.get("name") if isinstance(note, dict) else ""
    n = " ".join(n[:4000].split()) if isinstance(n, str) else ""
    return "".join(c for c in n if c.isprintable())[:40].strip()


def read_note(path):
    try:
        with zipfile.ZipFile(path) as z:
            if z.getinfo(NOTE).file_size > 1 << 20:                      # not one of ours
                return None
            note = json.loads(z.read(NOTE).decode("utf-8"))
            return note if isinstance(note, dict) else None
    except (OSError, KeyError, ValueError, EOFError, RuntimeError, MemoryError, zlib.error, lzma.LZMAError, struct.error, zipfile.BadZipFile):
        return None


def listing(gt5):
    out = []
    d = backup_dir(gt5)
    for p in sorted(d.glob("save-*.zip"), key=lambda p: p.name, reverse=True) if d.is_dir() else []:
        m = STAMP.match(p.name)
        note = read_note(p) if m else None
        if not note:
            continue
        s = m.group(1)
        out.append({"name": p.name, "zip": str(p), "made": f"{s[0:4]}-{s[4:6]}-{s[6:8]} {s[9:11]}:{s[11:13]}",
                    "called": note_name(note), "reason": str(note.get("reason") or ""), "auto": bool(note.get("auto")), "size": p.stat().st_size})
    return {"folder": str(d), "backups": out}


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


def target_of(gt5, name):
    """A part's name in the zip -> where it lives, or None for a name that isn't a save part."""
    bits = name.split("/")
    if any(b in ("", ".", "..") or ":" in b or "\\" in b for b in bits):
        return None
    gt5 = Path(gt5)
    if len(bits) == 2 and bits[0] == "savedata":
        return gt5 / "gamedata" / "dev_hdd0" / "home" / "00000001" / "savedata" / bits[1]
    if len(bits) == 3 and bits[0] == "usrdir" and not skip_child(bits[2]) and not game_child(bits[2]):
        return gt5 / "hdd0" / "game" / bits[1] / "USRDIR" / bits[2]
    return None


def game_part(name):
    """A part's name in an older backup's note that is one of the game's own files (game_child): left as it is."""
    bits = str(name).split("/")
    return len(bits) == 3 and bits[0] == "usrdir" and game_child(bits[2])


def restore(gt5, src):
    src = Path(src)
    note = read_note(src) if src.is_file() else None
    if not note or not isinstance(note.get("parts"), list):
        raise Fail("notbackup", "That file isn't a save backup made by this port")
    if game_running():
        raise Fail("game", "Close the game first")
    wanted = {}
    for name in note["parts"]:
        if game_part(name):
            continue                                   # a backup made by an older version holds the game's own files
        t = target_of(gt5, str(name))
        if t is None:
            raise Fail("notbackup", "That file isn't a save backup made by this port")
        wanted[str(name)] = t
    # Only for the game that is installed here: a backup of another release would land beside the game, unseen.
    here = {g.name for g in (Path(gt5) / "hdd0" / "game").iterdir()} if (Path(gt5) / "hdd0" / "game").is_dir() else set()
    titles = {n.split("/")[1] for n in wanted if n.startswith("usrdir/")}
    if titles and here and not titles & here:
        raise Fail("othergame", "This backup is from another release of the game (%s); here is %s"
                   % (", ".join(sorted(titles)), ", ".join(sorted(here))))
    try:                                               # the Tracks and Ghosts tools write the same files
        sys.path.insert(0, str(Path(__file__).resolve().parent))
        import course_tracks as ct
        for t in titles & here if here else titles:
            usr = Path(gt5) / "hdd0" / "game" / t / "USRDIR"
            if usr.is_dir():
                try:
                    ct.lock_save(str(usr))
                except ct.Fail as e:
                    raise Fail("busy", str(e))
    except ImportError:
        pass
    try:
        kept = backup(gt5, "before restoring " + src.name, auto=True, keep=src)
    except Fail as e:
        if e.why != "nosave":
            raise
        kept = None
    done, moved = [], []
    try:
        with zipfile.ZipFile(src) as z:
            names = [i for i in z.infolist()]
            for part, target in wanted.items():
                new = target.with_name(target.name + ".restoring")
                if new.exists():
                    shutil.rmtree(new) if new.is_dir() else new.unlink()
                mine = [i for i in names if i.filename == part or i.filename.startswith(part + "/")]
                is_file = len(mine) == 1 and mine[0].filename == part and not mine[0].is_dir()
                if is_file:
                    new.parent.mkdir(parents=True, exist_ok=True)
                    new.write_bytes(z.read(mine[0]))
                else:
                    new.mkdir(parents=True)
                    for i in mine:
                        rel = i.filename[len(part) + 1:]
                        if not rel:
                            continue
                        if any(b in ("..", ".") or ":" in b for b in rel.rstrip("/").split("/")):
                            raise Fail("notbackup", "That file isn't a save backup made by this port")
                        dst = new / rel
                        if i.is_dir():
                            dst.mkdir(parents=True, exist_ok=True)
                        else:
                            dst.parent.mkdir(parents=True, exist_ok=True)
                            dst.write_bytes(z.read(i))
                done.append((target, new))
        # Everything is unpacked: now swap, keeping what was there until all of it is in.
        current, _ = save_parts(gt5)
        gone = [p for n, p in current if n not in wanted]            # parts the backup doesn't have: a faithful restore
        for target, new in done:
            old = target.with_name(target.name + ".old-restore")
            if old.exists():
                shutil.rmtree(old) if old.is_dir() else old.unlink()
            if target.exists():
                target.rename(old)
                moved.append((old, target))
            new.rename(target)
        for p in gone:
            old = p.with_name(p.name + ".old-restore")
            if old.exists():
                shutil.rmtree(old) if old.is_dir() else old.unlink()
            p.rename(old)
            moved.append((old, None))
    except (OSError, zipfile.BadZipFile, Fail) as e:
        for old, target in reversed(moved):                           # put back what was moved away
            back = target if target is not None else old.with_name(old.name[:-len(".old-restore")])
            try:
                if back.exists():
                    shutil.rmtree(back) if back.is_dir() else back.unlink()
                old.rename(back)
            except OSError:
                pass
        for _, new in done:
            try:
                if new.exists():
                    shutil.rmtree(new) if new.is_dir() else new.unlink()
            except OSError:
                pass
        if isinstance(e, Fail):
            raise
        raise Fail("io", "The save couldn't be put back (%s). Nothing was changed%s."
                   % (getattr(e, "strerror", None) or e, "; your save as it was is also in " + kept["name"] if kept else ""))
    for old, _ in moved:
        try:
            shutil.rmtree(old) if old.is_dir() else old.unlink()
        except OSError:
            pass
    return {"restored": src.name, "parts": len(wanted), "kept": kept["name"] if kept else ""}


def delete(gt5, name):
    """One of the backups in save_backups, by its zip; anything else stays where it is."""
    f = backup_dir(gt5) / Path(name).name
    if not STAMP.match(f.name) or not f.is_file() or (Path(name).is_absolute() and Path(name).resolve() != f.resolve()):
        raise Fail("nothere", "There's no such backup in save_backups")
    try:
        f.unlink()
    except OSError as e:
        raise Fail("io", "The backup couldn't be deleted (%s)" % (e.strerror or e))
    return {"deleted": f.name}


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("what", choices=["backup", "list", "restore", "delete"])
    ap.add_argument("zip", nargs="?")
    ap.add_argument("--gt5", default=str(ROOT))
    ap.add_argument("--reason", default="")
    ap.add_argument("--name", default="")
    ap.add_argument("--auto", action="store_true")
    ap.add_argument("--json", action="store_true")
    a = ap.parse_args()
    for s in (sys.stdout, sys.stderr):
        try:
            s.reconfigure(encoding="utf-8")
        except (AttributeError, ValueError):
            pass
    if (a.what in ("restore", "delete")) != bool(a.zip):
        ap.error("restore and delete take a backup's zip; backup and list take none")
    try:
        if a.what == "backup":
            r = backup(a.gt5, a.reason[:120], a.auto, name=a.name)
            text = f"Saved: {r['name']} ({r['files']} files, {r['size'] / 1048576:.1f} MB) in {backup_dir(a.gt5)}"
        elif a.what == "list":
            r = listing(a.gt5)
            text = "\n".join(f"{b['made']}  {b['name']}  {b['size'] / 1048576:.1f} MB  {b['called'] or b['reason']}" for b in r["backups"]) \
                   or "No backups yet."
        elif a.what == "delete":
            r = delete(a.gt5, a.zip)
            text = "Deleted: " + r["deleted"]
        else:
            r = restore(a.gt5, a.zip)
            text = f"The save from {r['restored']} is back." + (f" The save as it was is kept in {r['kept']}." if r["kept"] else "")
    except Fail as e:
        print(json.dumps({"ok": False, "why": e.why, "text": e.text}) if a.json else e.text)
        return 1
    r["ok"] = True
    print(json.dumps(r) if a.json else text)
    return 0


if __name__ == "__main__":
    sys.exit(main())
