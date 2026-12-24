#!/usr/bin/env python3
"""Move the whole install to another folder or drive, in two steps the player decides on one by one.

    python GT5/scripts/move_install.py check <new folder>       may it go there? (nothing is changed)
    python GT5/scripts/move_install.py copy <new folder>        copy it there and check every file; the old folder stays
    python GT5/scripts/move_install.py clean <new folder>       take away what a copy left that was stopped (<new folder>.moving)
    python GT5/scripts/move_install.py old                      run in the new place: is the old folder still there?
    python GT5/scripts/move_install.py delete-old               run in the new place: delete the old folder
    --json: "check" and "old" answer in one line of JSON (the launcher's window reads it).

copy: everything goes to <new folder>.moving first: game, saves, settings, the build, the compiler. Each file is read
once and written, and when all are there each copy is read back from the drive and compared (SHA-256). If one differs, if
something in the old folder changed meanwhile, or if it is stopped, the new folder is not made: the old one is as it was.
Then the few places that name the old folder are set to the new one (venv/pyvenv.cfg, GT5/settings.bat, links inside the
install), and <new folder>.moving gets its name. What the build remembers of its folder is made again by the next update
(scripts/build.cmd). Links to folders outside the install stay links to them; what they lead to isn't copied.

delete-old: only the folder this install came from, only when it says itself that it was moved here (.gt5/moved_to.txt),
and only while nothing in it is new or changed since the move (logs aside): someone who went on playing there would lose
that save. A link in it is removed as a link, never what it leads to.

Output while it works: GT5_ADD <phase> <percent> <words> (addon_common.ps1), the last line says how it ended.
Exit code 0: done. The launcher runs it through move_install.ps1.
"""
import argparse
import hashlib
import json
import os
import re
import shutil
import stat
import sys
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
ROOT = HERE.parent.parent
WIN = os.name == "nt"
CHUNK = 4 << 20
MAX_LEN = 110                                    # GT5-Installer.bat's $MaxBaseLen
SPARE = 1 << 30
FROM, TO, HALF = ".gt5/moved_from.json", ".gt5/moved_to.txt", ".gt5-moving"
# Written while this runs, or by the launcher as it closes: copied as they are, not compared, and no reason to keep the old folder.
LOOSE = re.compile(r"^(GT5/logs/|\.gt5/|(.*/)?__pycache__/)", re.I)


class Stop(Exception):
    def __init__(self, why, text):
        super().__init__(text)
        self.why, self.text = why, text


def say(phase, pct, words=""):
    print("GT5_ADD %s %s %s" % (phase, "-" if pct is None else int(pct), words), flush=True)


# ------------------------------------------------------------------ folders and links
def is_link(st):
    """A junction or a symbolic link (an online-only file of OneDrive is neither: it is a file)."""
    return stat.S_ISLNK(st.st_mode) or (WIN and getattr(st, "st_reparse_tag", 0) == stat.IO_REPARSE_TAG_MOUNT_POINT)


def link_target(p):
    t = os.readlink(p)
    return t[4:] if t.startswith("\\\\?\\") else t


def walk(root, seen=lambda n: None):
    """([folders], {file: (size, time)}, {link: where it leads}) of a folder, all as paths below it with "/". Links aren't followed."""
    root = str(root)
    dirs, files, links = [], {}, {}
    todo = [""]
    while todo:
        rel = todo.pop()
        with os.scandir(os.path.join(root, rel)) as it:
            for e in it:
                name = rel + e.name
                st = os.lstat(e.path)                      # not e.stat: Windows' folder list can lag behind a file's size
                if is_link(st):
                    links[name] = link_target(e.path)
                elif stat.S_ISDIR(st.st_mode):
                    dirs.append(name)
                    todo.append(name + "/")
                else:
                    files[name] = (st.st_size, st.st_mtime_ns)
        seen(len(files))
    return dirs, files, links


def inside(path, root):
    p, r = (os.path.normcase(os.path.abspath(str(x))).rstrip("\\/") for x in (path, root))
    return p == r or p.startswith(r + os.sep)


def file_system(folder):
    """"NTFS", "FAT32" ... and whether it is a network drive (Windows; else "", False)."""
    if not WIN:
        return "", False
    import ctypes
    top = os.path.splitdrive(os.path.abspath(str(folder)))[0] + "\\"
    name = ctypes.create_unicode_buffer(64)
    k = ctypes.windll.kernel32
    ok = k.GetVolumeInformationW(top, None, 0, None, None, None, name, 64)
    return (name.value if ok else ""), k.GetDriveTypeW(top) == 4


def exists_above(p):
    p = Path(os.path.abspath(str(p)))
    while not p.exists() and p != p.parent:
        p = p.parent
    return p


def check(new, root, files=None):
    """Everything that can be known before a byte is copied. -> {to, need, free, files}; Stop says what is wrong."""
    root = Path(root)
    text = str(new).strip().strip('"')
    if WIN and re.match(r"^[\\/]{2}", text):
        raise Stop("network", "That's a network folder: the game can't run there")
    new = Path(os.path.abspath(text))
    if WIN:
        rest = os.path.splitdrive(str(new))[1]
        if not re.match(r"^[A-Za-z]:\\", str(new)) or re.search(r"[^A-Za-z0-9 _.\-\\+@~]", rest):   # GT5-Installer.bat Get-PathTrouble
            raise Stop("letters", "Choose a path with only English letters and numbers")
        if any(re.match(r"^(CON|PRN|AUX|NUL|COM\d|LPT\d)(\..*)?$", x, re.I) for x in rest.split("\\")):
            raise Stop("letters", "Windows keeps one of these names for a device")
        if len(str(new)) > MAX_LEN:
            raise Stop("long", "That folder's path is too long (%d letters, at most %d)" % (len(str(new)), MAX_LEN))
    if inside(new, root) or inside(root, new):
        raise Stop("inside", "The new folder can't be inside the old one, nor the old one in it")
    if new.exists() and (not new.is_dir() or any(new.iterdir())):
        raise Stop("notempty", "That folder isn't empty")
    near = exists_above(new)
    if near == near.parent and not near.exists():
        raise Stop("nodrive", "That drive isn't there")
    fs, net = file_system(near)
    if net:
        raise Stop("network", "Network drives don't work")
    if fs.upper().startswith("FAT"):
        raise Stop("fat", "This drive can't hold files over 4 GB, and the game has one")
    if (root / ".gt5" / "version-change.txt").exists() or (root / "GT5" / "save_profiles" / "switch.json").exists():
        raise Stop("unfinished", "A change of the game or of the save isn't finished: start the launcher first")
    if files is None:
        files = walk(root)[1]
    longest = max([len(x) for x in files] or [0])
    if WIN and len(str(new)) + len(".moving") + 1 + longest > 259:
        raise Stop("long", "That folder's path is too long for the files of the install (%d letters, at most %d)" % (len(str(new)), 251 - longest))
    need = sum(s for s, _ in files.values())
    free = shutil.disk_usage(str(near)).free
    half = Path(str(new) + ".moving")
    if (half / HALF).is_file():                            # a copy that was stopped: it goes first, its room counts
        free += sum(s for s, _ in walk(half)[1].values())
    if free < need + SPARE:
        raise Stop("space", "%.0f GB needed, %.0f GB free" % ((need + SPARE) / 1e9, free / 1e9))
    return {"to": str(new), "need": need, "free": free, "files": len(files)}


# ------------------------------------------------------------------ copying and reading back
class Reader:
    """Reads files from the drive itself, past Windows' memory of what was just written; where that can't be had (another
    system, a drive that refuses), the usual way."""

    def __init__(self):
        self.k = self.buf = None
        if WIN:
            import ctypes
            from ctypes import wintypes as w
            k = ctypes.WinDLL("kernel32", use_last_error=True)
            k.CreateFileW.restype, k.CreateFileW.argtypes = w.HANDLE, [w.LPCWSTR, w.DWORD, w.DWORD, w.LPVOID, w.DWORD, w.DWORD, w.HANDLE]
            k.ReadFile.argtypes = [w.HANDLE, w.LPVOID, w.DWORD, ctypes.POINTER(w.DWORD), w.LPVOID]
            k.CloseHandle.argtypes = [w.HANDLE]
            k.VirtualAlloc.restype, k.VirtualAlloc.argtypes = w.LPVOID, [w.LPVOID, ctypes.c_size_t, w.DWORD, w.DWORD]
            at = k.VirtualAlloc(None, CHUNK, 0x3000, 4)
            if at:
                self.k, self.at, self.ct, self.dw = k, at, ctypes, w.DWORD
                self.buf = memoryview((ctypes.c_ubyte * CHUNK).from_address(at)).cast("B")

    def digest(self, path, done):
        h = hashlib.sha256()
        if self.buf is not None:
            f = self.k.CreateFileW("\\\\?\\" + os.path.abspath(path), 0x80000000, 1, None, 3, 0x28000000, None)   # unbuffered, in order
            if f not in (None, self.ct.c_void_p(-1).value):
                try:
                    n = self.dw()
                    while self.k.ReadFile(f, self.at, CHUNK, self.ct.byref(n), None):
                        if not n.value:
                            return h.digest()
                        h.update(self.buf[:n.value])
                        done(n.value)
                    if self.ct.get_last_error() == 38:     # the end of the file
                        return h.digest()
                finally:
                    self.k.CloseHandle(f)
                h = hashlib.sha256()
        with open(path, "rb") as f:
            if hasattr(os, "posix_fadvise"):
                os.fsync(f.fileno())
                os.posix_fadvise(f.fileno(), 0, 0, os.POSIX_FADV_DONTNEED)
            for b in iter(lambda: f.read(CHUNK), b""):
                h.update(b)
                done(len(b))
        return h.digest()


def copy_file(src, dst, done):
    h = hashlib.sha256()
    with open(src, "rb") as f, open(dst, "wb") as g:
        for b in iter(lambda: f.read(CHUNK), b""):
            h.update(b)
            g.write(b)
            done(len(b))
    shutil.copystat(src, dst)                              # times too: the build goes by them; and "read only"
    return h.digest()


def make_link(target, at, was_dir=True):
    if WIN and was_dir:
        import _winapi
        _winapi.CreateJunction(target, at)
    else:
        os.symlink(target, at)


def remove_tree(root, tick=lambda n: None, last=""):
    """A folder with everything in it. A link goes as a link. last: a file of it that goes after all others. -> [what
    couldn't be removed]"""
    left, n = [], 0

    def off(path, f):
        try:
            f(path)
        except PermissionError:
            try:
                os.chmod(path, stat.S_IWRITE)
                f(path)
            except OSError:
                left.append(path)
        except OSError:
            left.append(path)

    dirs, files, links = walk(root)
    for rel in links:
        p = os.path.join(str(root), rel)
        off(p, os.rmdir if WIN and os.lstat(p).st_file_attributes & stat.FILE_ATTRIBUTE_DIRECTORY else os.unlink)
    for rel in sorted(files, key=lambda x: x == last):
        off(os.path.join(str(root), rel), os.unlink)
        n += 1
        tick(n * 100 // max(1, len(files)))
    for rel in sorted(dirs, key=lambda d: d.count("/"), reverse=True):
        off(os.path.join(str(root), rel), os.rmdir)
    off(str(root), os.rmdir)
    return left


def renamed(data, old, new):
    """A text file's bytes with the old folder's name replaced by the new one's: with \\ and with /, whatever the case, and
    only as a whole folder name (...\\GT5 isn't in ...\\GT5-old)."""
    for a, b in ((old, new), (old.replace("\\", "/"), new.replace("\\", "/"))):
        data = re.sub(re.escape(a.encode("utf-8")) + rb'(?=[\\/"\r\n]|$)', lambda m, b=b: b.encode("utf-8"), data, flags=re.I)
    return data


def rename(a, b):
    for k in range(20):
        try:
            return os.rename(a, b)
        except PermissionError:                            # a virus scanner looking at the new files
            if k == 19:
                raise
            time.sleep(0.5)


def clean(new):
    """What a stopped copy left: only a folder that says it is one."""
    half = Path(str(new) + ".moving")
    if not half.exists():
        return {"removed": False}
    if not (half / HALF).is_file():
        raise Stop("notempty", "%s is in the way" % half)
    left = remove_tree(half, last=HALF)
    if left:
        raise Stop("notempty", "%s is in the way and couldn't be removed" % left[0])
    return {"removed": True}


def copy(new, root):
    root = Path(os.path.abspath(str(root)))
    say("check", 0, "Looking at the files")
    dirs, files, links = walk(root)
    c = check(new, root, files)
    new = Path(c["to"])
    half = Path(str(new) + ".moving")
    clean(new)
    total = max(1, c["need"])
    state = {"at": 0, "t": 0.0, "phase": "copy", "base": 0}

    def done(n):
        state["at"] += n
        if time.monotonic() - state["t"] > 0.5:
            state["t"] = time.monotonic()
            # copying is the first half of the bar, comparing the second
            say(state["phase"], min(99, state["base"] + state["at"] * 50 / total), "%.1f / %.1f GB" % (state["at"] / 1e9, total / 1e9))

    made = False
    try:
        half.mkdir(parents=True)
        made = True
        (half / HALF).write_text(str(root), encoding="utf-8")
        for d in dirs:
            (half / d).mkdir(parents=True, exist_ok=True)
        want = {}
        for rel in files:
            src, dst = root / rel, half / rel
            try:
                want[rel] = copy_file(src, dst, done)
            except FileNotFoundError:
                if not LOOSE.match(rel):
                    raise
        state.update(at=0, phase="verify", base=50, t=0.0)
        r = Reader()
        for rel, h in want.items():
            if r.digest(str(half / rel), done) != h:
                raise Stop("differs", "The copy of %s isn't the same as the original" % rel)
        # The whole of one moment: nothing new, nothing changed, nothing gone while it was copied.
        d2, f2, l2 = walk(root)
        odd = [x for x in set(files) ^ set(f2) | {x for x in files if x in f2 and files[x] != f2[x]} if not LOOSE.match(x)]
        if odd or l2 != links:
            raise Stop("changed", "%s changed while it was copied" % (sorted(odd) or ["A link"])[0])
        # Links to the outside now; those inside the install once their goal has its name. One that leads nowhere is left out.
        within = {r: str(new / os.path.relpath(t, root)) for r, t in links.items() if inside(t, root)}
        for rel, t in links.items():
            if rel not in within and os.path.exists(root / rel):
                make_link(t, str(half / rel), os.path.isdir(root / rel))
        for rel in ("venv/pyvenv.cfg", "GT5/settings.bat", ".gt5/toolchain-path.txt"):
            p = half / rel
            if rel in files:                               # (not one behind a link: that is outside, and stays as it is)
                a = p.read_bytes()
                b = renamed(a, str(root), str(new))
                if a != b:
                    p.write_bytes(b)
        (half / ".gt5").mkdir(exist_ok=True)
        (half / FROM).write_text(json.dumps({"old": str(root), "when": time.strftime("%Y-%m-%d %H:%M"), "size": c["need"],
                                             "files": {k: list(v) for k, v in files.items()}}), encoding="utf-8")
        (half / HALF).unlink()
        if new.exists():
            new.rmdir()                                    # the empty one that was chosen
        rename(half, new)
        try:
            for rel, t in within.items():
                if os.path.exists(root / rel):
                    make_link(t, str(new / rel), os.path.isdir(root / rel))
        except OSError:
            rename(new, half)
            raise
        made = False
        try:
            (root / ".gt5").mkdir(exist_ok=True)
            (root / TO).write_text(str(new), encoding="utf-8")
        except OSError:
            pass                                           # the old folder can't be written: it only can't be deleted from here
    except (OSError, Stop, KeyboardInterrupt) as e:
        if made:
            say("remove", None, "Taking the unfinished copy away")
            (half / HALF).write_text(str(root), encoding="utf-8") if half.is_dir() else None
            remove_tree(half, last=HALF)
        if isinstance(e, Stop):
            raise
        if isinstance(e, KeyboardInterrupt):
            raise Stop("stopped", "Stopped")
        if getattr(e, "winerror", 0) in (112, 39) or e.errno == 28:
            raise Stop("space", "The drive is full")
        raise Stop("io", "%s: %s" % (e.strerror or e, e.filename or ""))
    return {"to": str(new), "files": len(files), "size": c["need"], "links": len(links)}


# ------------------------------------------------------------------ the old folder
def old_of(root):
    """What the new place knows of the old one: {old, there, size, when}; {} when this install wasn't moved."""
    root = Path(os.path.abspath(str(root)))
    try:
        n = json.loads((root / FROM).read_text(encoding="utf-8"))
        old = Path(n["old"])
        files = n["files"]
    except (OSError, ValueError, KeyError, TypeError):
        return {}
    there = False
    try:
        there = (old / "GT5").is_dir() and not inside(old, root) and not inside(root, old) and \
            os.path.normcase((old / TO).read_text(encoding="utf-8").strip()) == os.path.normcase(str(root))
    except OSError:
        pass
    return {"old": str(old), "there": there, "size": n.get("size", 0), "when": n.get("when", ""), "files": files}


def delete_old(root):
    o = old_of(root)
    if not o:
        raise Stop("notmoved", "This install wasn't moved by the launcher")
    if not o["there"]:
        raise Stop("gone", "The old folder isn't there any more, or it isn't the one this install came from")
    old = Path(o["old"])
    say("check", 0, "Looking at the old folder")
    _, files, _ = walk(old)
    new = sorted(x for x, v in files.items() if not LOOSE.match(x) and list(v) != o["files"].get(x))
    if new:
        raise Stop("newer", "%d file(s) in the old folder are new or changed since the move, such as %s. It stays" % (len(new), new[0]))
    if WIN:                                                # a program of it that still runs can't be opened for writing
        for exe in [old / "GT5Launcher.exe", old / "GT5" / "build" / "gt5.exe"]:
            if exe.is_file():
                try:
                    os.chmod(exe, stat.S_IWRITE)
                    open(exe, "r+b").close()
                except OSError:
                    raise Stop("open", "The launcher or the game still runs from the old folder: close it first")
    last = [-1]

    def tick(p):
        if p != last[0]:
            last[0] = p
            say("remove", p, "")
    left = remove_tree(old, tick)
    if not left:
        try:
            (Path(root) / FROM).unlink()
        except OSError:
            pass
    return {"old": o["old"], "left": left}


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("what", choices=["check", "copy", "clean", "old", "delete-old"])
    ap.add_argument("folder", nargs="?")
    ap.add_argument("--root", default=str(ROOT))
    ap.add_argument("--json", action="store_true")
    a = ap.parse_args()
    for s in (sys.stdout, sys.stderr):
        try:
            s.reconfigure(encoding="utf-8")
        except (AttributeError, ValueError):
            pass
    if (a.what in ("check", "copy", "clean")) != bool(a.folder):
        ap.error("check, copy and clean take the new folder; old and delete-old take none")
    try:
        if a.what == "check":
            r = check(a.folder, a.root)
            text = "It can go to %s: %.0f GB in %d files, %.0f GB free there." % (r["to"], r["need"] / 1e9, r["files"], r["free"] / 1e9)
        elif a.what == "copy":
            r = copy(a.folder, a.root)
            say("done", 100, "Copied and checked")
            text = "Moved to %s: %d files, %.1f GB, each compared with the original. The old folder is still there." % (r["to"], r["files"], r["size"] / 1e9)
        elif a.what == "clean":
            r = clean(os.path.abspath(a.folder))
            text = "Removed." if r["removed"] else "Nothing was left there."
        elif a.what == "old":
            r = old_of(a.root)
            r.pop("files", None)
            text = "This install wasn't moved." if not r else "It came from %s, which is %s." % (r["old"], "still there" if r["there"] else "gone")
        else:
            r = delete_old(a.root)
            say("done", 100, "The old folder is gone" if not r["left"] else "Some files couldn't be deleted")
            if r["left"]:
                print("move: left")
            text = "%s is deleted." % r["old"] if not r["left"] else "%d file(s) couldn't be deleted, such as %s" % (len(r["left"]), r["left"][0])
    except Stop as e:
        if a.what in ("copy", "delete-old"):
            say("fail", None, e.text)
            print("move: %s" % e.why)
        print(json.dumps({"ok": False, "why": e.why, "text": e.text}) if a.json else e.text)
        return 1
    except OSError as e:
        t = "%s: %s" % (e.strerror or e, e.filename or "")
        if a.what in ("copy", "delete-old"):
            say("fail", None, t)
            print("move: io")
        print(json.dumps({"ok": False, "why": "io", "text": t}) if a.json else t)
        return 1
    r["ok"] = True
    print(json.dumps(r, ensure_ascii=False) if a.json else text)
    return 0


if __name__ == "__main__":
    sys.exit(main())
