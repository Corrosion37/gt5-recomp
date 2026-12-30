#!/usr/bin/env python3
"""Save profiles: several saves side by side ("Main", "Testing", ...), one of them in the game at a time.

    python scripts/save_profiles.py list
    python scripts/save_profiles.py new "Testing"          a profile with no save yet (the game starts a new one in it)
    python scripts/save_profiles.py copy "Testing"         a profile that starts as a copy of the save in the game now
    python scripts/save_profiles.py rename p2 "Cheats"
    python scripts/save_profiles.py delete p2              backed up to GT5/save_backups first
    python scripts/save_profiles.py switch p2              p2's save goes into the game, the current one is put aside
    python scripts/save_profiles.py fresh "New game"       new and switch in one: the game starts over, the save is kept
    python scripts/save_profiles.py repair                 finishes a switch that a crash or a power cut stopped
    --json: one line of JSON instead of sentences (the launcher reads it).

What a profile holds is exactly what a save backup holds (save_backup.py): the save folders in
gamedata/dev_hdd0/home/00000001/savedata and the save's folders in hdd0/game/<title>/USRDIR (garage pictures, replays,
ghosts, tracks, db). The game's own data there (PDIPFS..., a mod's lists, the update's EBOOT.BIN, the DLC vouchers)
stays where it is and is shared; "repair" puts back any of those that an older version put aside with a save.

GT5/save_profiles/
  profiles.json      {"active": "p1", "names": {"p1": "Main", "p2": "Testing"}, "made": {...}}: written whole, by
                     replacing the file, so it is always either the old or the new one
  p2/                a profile that is not in the game: savedata/<folder> and usrdir/<title>/<folder>, the same
                     names a backup zip uses. The profile in the game has an empty folder (or none).
  switch.json        only while a switch runs: the journal (below)

A switch only renames folders, on the same drive, so nothing is copied and nothing can be half written. Before the
first rename the whole list of renames is written to switch.json; after each rename the count of renames done is
written again. A crash or a power cut half-way leaves the journal, and the next run of this script (the launcher runs
"repair" when it starts and before Play) does the rest of the list. A rename that fails (a file in use) turns the
switch back, rename by rename, the same way. Something found in a place a rename needs (a new save the game made
there while the switch was unfinished) is never overwritten: it is moved to save_profiles/kept-<date>-<time>.

Everything that changes the save refuses while gt5.exe runs. "delete" first writes the profile as a normal backup
zip (save-<date>-<time>.zip, never deleted by itself), so the launcher's Restore a backup... can bring it back.
"""
import argparse
import datetime
import json
import os
import re
import shutil
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import save_backup as sb  # noqa: E402  (same folder: what the save is, game_running, the backup zip's layout)

ROOT = HERE.parent
FOLDER = "save_profiles"
STATE = "profiles.json"
JOURNAL = "switch.json"
LOCK = "profiles.lock"
PID = re.compile(r"^p(\d{1,4})$")
NAME_MAX = 32
Fail = sb.Fail


# ------------------------------------------------------------------ small helpers
def pdir(gt5):
    return Path(gt5) / FOLDER


def now_stamp():
    return datetime.datetime.now().strftime("%Y%m%d-%H%M%S")


def write_whole(path, obj):
    """The file is either the old one or the new one, never half written."""
    path = Path(path)
    tmp = path.with_name(path.name + ".tmp")
    with open(tmp, "w", encoding="utf-8", newline="\n") as f:
        f.write(json.dumps(obj, indent=1, ensure_ascii=False))
        f.flush()
        os.fsync(f.fileno())
    os.replace(tmp, path)
    if os.name != "nt":                                     # the rename itself reaches the disk
        try:
            fd = os.open(str(path.parent), os.O_RDONLY)
            try:
                os.fsync(fd)
            finally:
                os.close(fd)
        except OSError:
            pass


def read_json(path):
    try:
        with open(path, encoding="utf-8") as f:
            d = json.load(f)
        return d if isinstance(d, dict) else None
    except (OSError, ValueError):
        return None


def remove(p):
    p = Path(p)
    if p.is_dir() and not p.is_symlink():
        shutil.rmtree(p)
    elif p.exists() or p.is_symlink():
        p.unlink()


def clean_name(name):
    name = " ".join(str(name or "").split())
    return "".join(ch for ch in name if ch.isprintable())[:NAME_MAX].strip()


def tree_size(p):
    p = Path(p)
    if not p.exists():
        return 0
    return sb.tree_size(p) if p.is_dir() else p.stat().st_size


_lock_fd = None


def lock(gt5):
    """One profile command at a time, and none while a tool (Course Maker, Tracks, Ghosts) changes the save."""
    global _lock_fd
    d = pdir(gt5)
    d.mkdir(parents=True, exist_ok=True)
    fd = os.open(str(d / LOCK), os.O_RDWR | os.O_CREAT, 0o644)
    try:
        if os.name == "nt":
            import msvcrt
            os.lseek(fd, 0, os.SEEK_SET)
            msvcrt.locking(fd, msvcrt.LK_NBLCK, 1)
        else:
            import fcntl
            fcntl.flock(fd, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except OSError:
        os.close(fd)
        raise Fail("busy", "Another save profile change is running right now; try again once it has finished")
    _lock_fd = fd
    try:
        import course_tracks as ct
        games = Path(gt5) / "hdd0" / "game"
        for g in sorted(games.iterdir()) if games.is_dir() else []:
            if (g / "USRDIR").is_dir():
                try:
                    ct.lock_save(str(g / "USRDIR"))
                except ct.Fail as e:
                    raise Fail("busy", str(e))
    except ImportError:
        pass


# ------------------------------------------------------------------ the state
def read_state(gt5):
    """profiles.json, checked: {"active": id, "names": {id: name}, "made": {id: stamp}} or None when there is none."""
    st = read_json(pdir(gt5) / STATE)
    if not st:
        return None
    names = {}
    for k, v in (st.get("names") or {}).items():
        if PID.match(str(k)):
            names[str(k)] = clean_name(v) or ("Profile " + PID.match(str(k)).group(1))
    if not names:
        return None
    made = {k: str(v) for k, v in (st.get("made") or {}).items() if k in names}
    active = str(st.get("active") or "")
    if active not in names:
        active = ""
    return {"active": active, "names": names, "made": made}


def save_state(gt5, st):
    pdir(gt5).mkdir(parents=True, exist_ok=True)
    write_whole(pdir(gt5) / STATE, {"active": st["active"], "names": st["names"], "made": st.get("made", {})})


def next_id(gt5, st):
    used = set(st["names"]) if st else set()
    d = pdir(gt5)
    if d.is_dir():
        for c in d.iterdir():                              # folders too, so a leftover is never reused by mistake
            m = re.match(r"^(p\d{1,4})(?:\..*)?$", c.name)
            if m:
                used.add(m.group(1))
    n = 1
    while "p%d" % n in used:
        n += 1
    return "p%d" % n


def ensure_state(gt5):
    """The state, made with the save in the game as "Main" the first time a profile is made."""
    st = read_state(gt5)
    if st is None:
        pid = next_id(gt5, None)
        st = {"active": pid, "names": {pid: "Main"}, "made": {pid: now_stamp()}}
        save_state(gt5, st)
    elif not st["active"]:
        # Profiles but none marked as the one in the game (the file was edited by hand): the save in the game becomes a
        # profile of its own, so no profile's folder is ever taken for it.
        pid = next_id(gt5, st)
        st["names"][pid] = unique_name(st, "Recovered")
        st["made"][pid] = now_stamp()
        st["active"] = pid
        save_state(gt5, st)
    return st


def unique_name(st, base):
    taken = {n.casefold() for n in st["names"].values()} if st else set()
    if base.casefold() not in taken:
        return base
    n = 2
    while ("%s %d" % (base, n)).casefold() in taken:
        n += 1
    return "%s %d" % (base, n)


def check_name(st, name, but=None):
    name = clean_name(name)
    if not name:
        raise Fail("name", "Give the profile a name")
    for pid, n in (st["names"].items() if st else []):
        if pid != but and n.casefold() == name.casefold():
            raise Fail("taken", "There is already a profile called %s" % n)
    return name


# ------------------------------------------------------------------ where a profile's parts live
def live_parts(gt5):
    """[(name, path)] of the save in the game (save_backup's parts), and the folders left out as too big."""
    return sb.save_parts(gt5)


def stored_parts(gt5, pid):
    """[(name, path)] of a profile kept aside in save_profiles/<pid>: the same names a backup zip uses."""
    base = pdir(gt5) / pid
    out = []
    sd = base / "savedata"
    if sd.is_dir():
        for c in sorted(sd.iterdir()):
            out.append(("savedata/" + c.name, c))
    ud = base / "usrdir"
    if ud.is_dir():
        for t in sorted(ud.iterdir()):
            if t.is_dir():
                for c in sorted(t.iterdir()):
                    out.append(("usrdir/%s/%s" % (t.name, c.name), c))
    return out


def stored_path(gt5, pid, name):
    return pdir(gt5) / pid / Path(*name.split("/"))


def rel(gt5, p):
    # abspath, not resolve: a folder that is a link (hdd0 moved elsewhere) keeps its name under GT5
    return Path(os.path.relpath(os.path.abspath(str(p)), os.path.abspath(str(gt5)))).as_posix()


def ab(gt5, r):
    return Path(gt5) / Path(*r.split("/"))


def same_drive(gt5, paths):
    """A switch is only renames: every place must be on the drive of the GT5 folder."""
    try:
        dev = os.stat(pdir(gt5)).st_dev
    except OSError:
        return
    for p in paths:
        q = Path(p)
        while not q.exists() and q != q.parent:
            q = q.parent
        try:
            if os.stat(q).st_dev != dev:
                raise Fail("drive", "Part of the save is on another drive than the GT5 folder (%s), so profiles can't be "
                                    "switched by renaming; nothing was changed" % q)
        except OSError:
            pass


# ------------------------------------------------------------------ the journal
def journal_path(gt5):
    return pdir(gt5) / JOURNAL


def step(gt5, src, dst, kept):
    """One rename of the list. -> True when it was done now. Something already at dst is moved aside, never lost."""
    s, d = ab(gt5, src), ab(gt5, dst)
    if not s.exists() and not s.is_symlink():
        return False                                       # done before (or nothing there)
    if d.exists() or d.is_symlink():
        if not kept["dir"]:
            kept["dir"] = "kept-" + now_stamp()
        aside = pdir(gt5) / kept["dir"] / Path(*dst.split("/"))
        aside.parent.mkdir(parents=True, exist_ok=True)
        os.rename(d, aside)
        kept["what"].append(dst)
    d.parent.mkdir(parents=True, exist_ok=True)
    os.rename(s, d)
    return True


def run_journal(gt5, j):
    """Do (forward) or undo (back) the journal's renames from where it stopped; writes the count after each one."""
    moves = j["moves"]
    kept = {"dir": j.get("kept") or "", "what": list(j.get("kept_what") or [])}

    def note():
        j["kept"], j["kept_what"] = kept["dir"], kept["what"]
        write_whole(journal_path(gt5), j)

    if j.get("mode") == "back":
        while j["done"] > 0:
            src, dst = moves[j["done"] - 1]
            step(gt5, dst, src, kept)                      # undo: back from dst to src
            j["done"] -= 1
            note()
    else:
        while j["done"] < len(moves):
            src, dst = moves[j["done"]]
            step(gt5, src, dst, kept)
            j["done"] += 1
            note()
    return kept


def finish_journal(gt5, j):
    """The journal's switch done (or undone): the state names the profile in the game, the journal goes. One of
    save_sync.py's ("what": "sync", another PC's save coming in) is the same renames with no profile in them."""
    kept = run_journal(gt5, j)
    if j.get("what") == "sync":
        os.remove(journal_path(gt5))
        return kept
    st = read_state(gt5) or {"active": "", "names": {}, "made": {}}
    want = j["to"] if j.get("mode") != "back" else j["from"]
    for pid in (j["from"], j["to"]):
        if pid not in st["names"]:
            st["names"][pid] = unique_name(st, "Recovered")
    st["active"] = want
    save_state(gt5, st)
    os.remove(journal_path(gt5))
    return kept


def repair(gt5, quiet_if_none=True):
    """A switch a crash stopped: finished. Also tidies what a crash in copy or delete left."""
    out = {"repaired": False, "kept": ""}
    d = pdir(gt5)
    if not d.is_dir():
        return out
    j = read_json(journal_path(gt5))
    if j is None and journal_path(gt5).exists():
        # The journal is written whole and replaced, so an unreadable one is damage from outside: nothing is guessed.
        raise Fail("journal", "The save profile switch's note (%s) can't be read; nothing was changed. "
                              "Ask for help on the Discord before you play" % journal_path(gt5))
    if j is not None:
        if sb.game_running():
            raise Fail("game", "Close the game first")
        kept = finish_journal(gt5, j)
        out.update(repaired=True, kept=kept["dir"], mode=j.get("mode") or "forward",
                   active=j.get("to" if j.get("mode") != "back" else "from", ""))
    st = read_state(gt5)
    for c in list(d.iterdir()):
        try:
            if c.name.endswith(".part") and PID.match(c.name[:-5]):
                remove(c)                                  # a copy that didn't finish: the save it came from is intact
            elif c.name.endswith(".deleting") and PID.match(c.name[:-9]):
                pid = c.name[:-9]
                if st and pid in st["names"] and not (d / pid).exists():
                    os.rename(c, d / pid)                  # stopped before the list lost it: it stays a profile
                else:
                    remove(c)                              # its backup zip was written before this
            elif c.name.endswith(".tmp"):
                remove(c)
        except OSError:
            pass
    # A profile's folder with a save in it that the list doesn't name (a copy that stopped just before it was listed,
    # or profiles.json lost): listed again as "Recovered", so nothing in this folder is ever out of sight.
    orphans = [c.name for c in sorted(d.iterdir()) if PID.match(c.name) and c.is_dir()
               and (st is None or c.name not in st["names"]) and stored_parts(gt5, c.name)]
    if orphans:
        if st is None:
            pid = next_id(gt5, None)                       # the save in the game keeps its own profile
            st = {"active": pid, "names": {pid: "Main"}, "made": {pid: now_stamp()}}
        for o in orphans:
            st["names"][o] = unique_name(st, "Recovered")
            st["made"][o] = now_stamp()
        save_state(gt5, st)
        out["recovered"] = orphans
    back = bring_back(gt5)                                 # the game's own files an older version put aside
    if back:
        out["back"] = back
    return out


def tidy(folder):
    """Empty folders left in a profile's folder once its save went into the game."""
    for root, dirs, files in os.walk(str(folder), topdown=False):
        if root != str(folder):
            try:
                os.rmdir(root)                             # only when empty
            except OSError:
                pass


def newest(p):
    try:
        if p.is_dir():
            return max([f.stat().st_mtime for f in p.rglob("*") if f.is_file()] or [p.stat().st_mtime])
        return p.stat().st_mtime
    except OSError:
        return 0


def game_files_aside(gt5):
    """[(title, path)]: the game's own files (save_backup.game_child) that an older version put aside in a profile."""
    out = []
    d = pdir(gt5)
    for c in sorted(d.iterdir()) if d.is_dir() else []:
        ud = c / "usrdir"
        if not (PID.match(c.name) and ud.is_dir()):
            continue
        for t in sorted(ud.iterdir()):
            if t.is_dir():
                out += [(t.name, x) for x in sorted(t.iterdir()) if sb.game_child(x.name)]
    return out


def bring_back(gt5):
    """Older versions moved the update's EBOOT.BIN, the DLC vouchers and the add-on list with the save, so after a switch
    to a new profile the game had none. Each goes back into the game where it has none (the newest copy first; for the
    vouchers, each one the game hasn't got). -> [what went back]"""
    found = game_files_aside(gt5)
    if not found or sb.game_running():
        return []
    found.sort(key=lambda tx: newest(tx[1]), reverse=True)
    back = []
    for title, x in found:
        game = Path(gt5) / "hdd0" / "game" / title
        usr = game / "USRDIR"
        live = usr / x.name
        low = x.name.lower()
        if not usr.is_dir():
            continue                                       # that release isn't installed here
        try:
            if x.is_dir():
                for f in sorted(x.rglob("*")):
                    dst = live / f.relative_to(x)
                    if f.is_file() and not dst.exists() and not dst.is_symlink():
                        dst.parent.mkdir(parents=True, exist_ok=True)
                        os.rename(f, dst)
                        back.append(rel(gt5, dst))
                tidy(x)
                try:
                    os.rmdir(x)
                except OSError:
                    pass                                   # the game has those too: they stay where they are
                continue
            if live.exists() or live.is_symlink():
                continue
            if low == "eboot.bin" and not (game / "PARAM.SFO").is_file():
                continue                                   # no update is installed now: it isn't the game's any more
            if low.endswith("_installed.txt") and not (usr / ("PDIPFS_before_" + low[:-len("_installed.txt")])).exists():
                continue                                   # that add-on came off since
            os.rename(x, live)
            back.append(rel(gt5, live))
        except OSError:
            pass                                           # tried again next time
    return back


# ------------------------------------------------------------------ the commands
def describe(gt5):
    st = read_state(gt5)
    unfinished = journal_path(gt5).exists()
    live, left = live_parts(gt5)
    out = {"folder": str(pdir(gt5)), "unfinished": unfinished, "shared": left, "profiles": [], "active": ""}
    if st is None:
        out["profiles"].append({"id": "", "name": "Main", "active": True, "size": sum(tree_size(p) for _, p in live),
                                "has_save": bool(live), "made": ""})
        out["active"] = ""
        return out
    out["active"] = st["active"]
    for pid in sorted(st["names"], key=lambda k: int(k[1:])):
        if pid == st["active"]:
            parts = live
        else:                                              # the game's own files an older version put aside aren't a save
            parts = [(n, p) for n, p in stored_parts(gt5, pid) if not sb.game_part(n)]
        out["profiles"].append({"id": pid, "name": st["names"][pid], "active": pid == st["active"],
                                "size": sum(tree_size(p) for _, p in parts), "has_save": bool(parts),
                                "made": st.get("made", {}).get(pid, "")})
    return out


def cmd_new(gt5, name):
    if sb.game_running():
        raise Fail("game", "Close the game first")
    st = ensure_state(gt5)
    name = check_name(st, name)
    pid = next_id(gt5, st)
    st["names"][pid] = name
    st["made"][pid] = now_stamp()
    save_state(gt5, st)
    return {"id": pid, "name": name}


def cmd_copy(gt5, name):
    if sb.game_running():
        raise Fail("game", "Close the game first")
    live, left = live_parts(gt5)
    if not live:
        raise Fail("nosave", "There's no save yet: play the game once first")
    st = ensure_state(gt5)
    name = check_name(st, name)
    need = sum(tree_size(p) for _, p in live)
    try:
        free = shutil.disk_usage(str(Path(gt5))).free
        if free < need + (64 << 20):
            raise Fail("space", "There isn't enough free space on the drive for a copy of the save (%.0f MB)" % (need / 1048576))
    except OSError:
        pass
    pid = next_id(gt5, st)
    part = pdir(gt5) / (pid + ".part")
    if part.exists():
        remove(part)
    try:
        for n, p in live:
            dst = part / Path(*n.split("/"))
            dst.parent.mkdir(parents=True, exist_ok=True)
            if p.is_dir():
                shutil.copytree(p, dst, ignore=lambda d, names: [x for x in names if sb.skip_child(x)])
            else:
                shutil.copy2(p, dst)
        os.rename(part, pdir(gt5) / pid)                   # whole, or not there at all
    except OSError as e:
        try:
            remove(part)
        except OSError:
            pass
        raise Fail("io", "The copy couldn't be made (%s); nothing was changed" % (e.strerror or e))
    st["names"][pid] = name
    st["made"][pid] = now_stamp()
    save_state(gt5, st)
    return {"id": pid, "name": name, "size": need, "shared": left}


def cmd_rename(gt5, pid, name):
    st = read_state(gt5)
    if st is None and pid in ("", "main"):
        st = ensure_state(gt5)                             # renaming the only save: it becomes the first profile
        pid = st["active"]
    if not st or pid not in st["names"]:
        raise Fail("noprofile", "There is no such profile")
    name = check_name(st, name, but=pid)
    st["names"][pid] = name
    save_state(gt5, st)
    return {"id": pid, "name": name}


def zip_profile(gt5, pid, name):
    """A profile kept aside, as a backup zip save_backup.py's restore takes (same names, same note)."""
    parts = stored_parts(gt5, pid)
    if not parts:
        return None
    out_dir = sb.backup_dir(gt5)
    out_dir.mkdir(parents=True, exist_ok=True)
    stamp = now_stamp()
    out, n = out_dir / ("save-%s.zip" % stamp), 1
    while out.exists():
        n += 1
        out = out_dir / ("save-%s-%d.zip" % (stamp, n))
    tmp = out.with_suffix(".part")
    import zipfile
    files = 0
    try:
        with zipfile.ZipFile(tmp, "w", zipfile.ZIP_DEFLATED) as z:
            for nm, p in parts:
                if p.is_file():
                    sb.zip_add(z, p, nm)
                    files += 1
                    continue
                z.writestr(nm + "/", "")
                for f in sorted(p.rglob("*")):
                    r = nm + "/" + f.relative_to(p).as_posix()
                    if f.is_dir():
                        z.writestr(r + "/", "")
                    else:
                        sb.zip_add(z, f, r)
                        files += 1
            z.writestr(sb.NOTE, json.dumps({"made": stamp, "reason": "save profile %s, before it was deleted" % name,
                                            "auto": False, "files": files, "parts": [nm for nm, _ in parts],
                                            "left_out": []}, indent=1))
        tmp.replace(out)
    except OSError as e:
        try:
            tmp.unlink()
        except OSError:
            pass
        raise Fail("io", "The profile couldn't be backed up first (%s), so it wasn't deleted" % (e.strerror or e))
    return out


def cmd_delete(gt5, pid):
    st = read_state(gt5)
    if not st or pid not in st["names"]:
        raise Fail("noprofile", "There is no such profile")
    if pid == st["active"]:
        raise Fail("active", "That profile is the one in the game: switch to another one first")
    if sb.game_running():
        raise Fail("game", "Close the game first")
    name = st["names"][pid]
    z = zip_profile(gt5, pid, name)                        # first the backup, whole
    folder = pdir(gt5) / pid
    gone = pdir(gt5) / (pid + ".deleting")
    if folder.exists():
        if gone.exists():
            remove(gone)
        os.rename(folder, gone)
    del st["names"][pid]
    st.get("made", {}).pop(pid, None)
    save_state(gt5, st)
    try:
        if gone.exists():
            remove(gone)
    except OSError:
        pass                                               # repair takes it away later; its zip is written
    return {"id": pid, "name": name, "backup": z.name if z else ""}


def cmd_switch(gt5, pid):
    if sb.game_running():
        raise Fail("game", "Close the game first")
    st = read_state(gt5)
    if not st or pid not in st["names"]:
        raise Fail("noprofile", "There is no such profile")
    if pid == st["active"]:
        return {"id": pid, "name": st["names"][pid], "same": True}
    if not st["active"]:
        st = ensure_state(gt5)                             # none marked as in the game: the save there gets a profile first
    cur = st["active"]
    live, left = live_parts(gt5)
    want = stored_parts(gt5, pid)
    # A folder too big for a backup (save_backup.MAX_PART) stays in the game, shared by all profiles; but when the other
    # profile has its own copy of it (made while it was smaller), this one is put aside too, or that copy could never
    # come in and the switch would be refused for good.
    wanted = {n for n, _ in want}
    for l in list(left):
        if "usrdir/" + l in wanted:
            g, c = l.split("/", 1)
            live.append(("usrdir/" + l, Path(gt5) / "hdd0" / "game" / g / "USRDIR" / c))
            left.remove(l)
    moves = []
    for n, p in live:                                      # 1: the save in the game, put aside in its profile
        moves.append((rel(gt5, p), rel(gt5, stored_path(gt5, cur, n))))
    for n, p in want:                                      # 2: the other profile's save, put in the game
        t = sb.target_of(gt5, n)
        if t is None:
            continue                                       # not a part of a save (a file put there by hand): it stays
        moves.append((rel(gt5, p), rel(gt5, t)))
    # Nothing may be in a place a rename needs, other than what the first renames take away.
    away = {m[0] for m in moves[:len(live)]}
    for src, dst in moves:
        d = ab(gt5, dst)
        if (d.exists() or d.is_symlink()) and dst not in away:
            raise Fail("inway", "%s is in the way (a folder that is shared by all profiles); nothing was changed" % dst)
    same_drive(gt5, [ab(gt5, m[0]) for m in moves] + [ab(gt5, m[1]) for m in moves])
    j = {"from": cur, "to": pid, "moves": [list(m) for m in moves], "done": 0, "mode": "forward", "made": now_stamp()}
    write_whole(journal_path(gt5), j)
    try:
        kept = run_journal(gt5, j)
    except OSError as e:
        why = e.strerror or str(e)
        j["mode"] = "back"
        try:
            write_whole(journal_path(gt5), j)
            finish_journal(gt5, j)
        except OSError:
            raise Fail("half", "The switch stopped (%s) and couldn't be turned back yet. Nothing is lost: it is finished "
                               "the next time the launcher starts (or run: save_profiles.py repair)" % why)
        raise Fail("io", "The switch couldn't be done (%s; is a file of the save open in another program?). "
                         "Everything is as it was" % why)
    j_done = finish_journal(gt5, j)
    tidy(pdir(gt5) / pid)
    return {"id": pid, "name": st["names"][pid], "from": st["names"].get(cur, ""), "moved": len(moves),
            "kept": j_done["dir"] or kept["dir"], "shared": left}


def cmd_fresh(gt5, name):
    """Start the game over (the launcher's Game page): a new empty profile, switched to at once. The save in the game is
    put aside in its own profile. A switch that can't be done takes the new profile back off the list."""
    if sb.game_running():
        raise Fail("game", "Close the game first")
    if not live_parts(gt5)[0]:
        raise Fail("empty", "There's no save in the game: it starts a new one by itself")
    st = ensure_state(gt5)
    pid = cmd_new(gt5, unique_name(st, clean_name(name) or "New game"))["id"]
    try:
        return cmd_switch(gt5, pid)
    except Fail:
        st = read_state(gt5)
        if st and st["active"] != pid and not journal_path(gt5).exists() and pid in st["names"]:
            del st["names"][pid]
            st["made"].pop(pid, None)
            save_state(gt5, st)
        raise


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("what", choices=["list", "new", "copy", "rename", "delete", "switch", "fresh", "repair"])
    ap.add_argument("args", nargs="*")
    ap.add_argument("--gt5", default=str(ROOT))
    ap.add_argument("--json", action="store_true")
    a = ap.parse_args()
    for s in (sys.stdout, sys.stderr):
        try:
            s.reconfigure(encoding="utf-8")
        except (AttributeError, ValueError):
            pass
    want = {"list": 0, "new": 1, "copy": 1, "rename": 2, "delete": 1, "switch": 1, "fresh": 1, "repair": 0}[a.what]
    if len(a.args) != want:
        ap.error("%s takes %d argument(s)" % (a.what, want))
    gt5 = a.gt5
    try:
        if a.what == "list":
            r = describe(gt5)
            text = "\n".join("%s %-4s %-32s %6.1f MB%s" % ("*" if p["active"] else " ", p["id"], p["name"], p["size"] / 1048576,
                                                          "" if p["has_save"] else "  (no save yet)") for p in r["profiles"])
            if r["unfinished"]:
                text += "\nA switch didn't finish: run  save_profiles.py repair"
        else:
            lock(gt5)
            fixed = repair(gt5)
            if a.what == "repair":
                r = fixed
                text = ("The unfinished switch is done." if fixed["repaired"] else "Nothing to repair." if not fixed.get("back") else "") + \
                       (" Something that was in the way is kept in %s." % (pdir(gt5) / fixed["kept"]) if fixed.get("kept") else "") + \
                       (" The game's own files put back from a profile: %s." % ", ".join(fixed["back"]) if fixed.get("back") else "")
            elif a.what == "new":
                r = cmd_new(gt5, a.args[0])
                text = "Made %s (%s). Switch to it and the game starts a new save." % (r["name"], r["id"])
            elif a.what == "copy":
                r = cmd_copy(gt5, a.args[0])
                text = "Made %s (%s), a copy of the save in the game (%.1f MB)." % (r["name"], r["id"], r["size"] / 1048576)
            elif a.what == "rename":
                r = cmd_rename(gt5, a.args[0], a.args[1])
                text = "%s is now called %s." % (r["id"], r["name"])
            elif a.what == "delete":
                r = cmd_delete(gt5, a.args[0])
                text = "Deleted %s." % r["name"] + (" Its save is kept as %s." % r["backup"] if r["backup"] else "")
            elif a.what == "fresh":
                r = cmd_fresh(gt5, a.args[0])
                text = "The game starts from the beginning in %s; your save is kept in %s." % (r["name"], r["from"])
            else:
                r = cmd_switch(gt5, a.args[0])
                text = "%s is already the one in the game." % r["name"] if r.get("same") else \
                       "%s is now the save in the game; %s is put aside." % (r["name"], r["from"])
            if fixed.get("repaired") and a.what != "repair":
                r["repaired"] = True
    except Fail as e:
        print(json.dumps({"ok": False, "why": e.why, "text": e.text}) if a.json else e.text)
        return 1
    except OSError as e:
        t = "Something went wrong with the save's files (%s)" % (e.strerror or e)
        print(json.dumps({"ok": False, "why": "io", "text": t}) if a.json else t)
        return 1
    r["ok"] = True
    print(json.dumps(r, ensure_ascii=False) if a.json else text)
    return 0


if __name__ == "__main__":
    sys.exit(main())
