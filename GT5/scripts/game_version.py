#!/usr/bin/env python3
"""game_version.py - game updates and the GT5 Master Mod for the Linux build (setup.sh runs it):

    bash setup.sh --game-version 2.11      Sony's official updates up to that one, then the build
    bash setup.sh --master-mod             update 2.11 if needed, the newest Master Mod, then the build
    bash setup.sh --remove-mod             the game's own files back

By itself, without the build after it:

    python game_version.py show
    python game_version.py to <version>
    python game_version.py master-mod [<the mod's .zip>]
    python game_version.py remove-mod
    python game_version.py exe             the installed update's executable into GT5/input, if it's still the disc's

It does what game_version.ps1, install_pkg.ps1, update_exe.ps1, master_mod.ps1 and install_mod.ps1 do on
Windows, with the same files (gt5_updates.txt, USRDIR/mod_installed.txt, PDIPFS_before_mod), except going back
to an older version, the Master Mod's Debug Cam add-on and the Sound mod.

Updates come from Sony's own update server. gt5_updates.txt pins each one (address, size, SHA-1): a download is
used only when it is exactly that file. They are kept in downloads/game-updates. ps3_unlock.py unpacks them and
keeps what they replace until all of them and the update's executable are in place; if anything fails, the game
goes back to how it was. The Master Mod (by Nenkai and ddm) comes from its own site, https://gt5mm.gt-mod.site/,
and is checked against the game's files before anything is changed. Saves are not touched; the save is backed up
before a mod goes on or comes off.

Exit codes: 0 done (or nothing to do), 2 not done.
"""
import argparse
import hashlib
import html
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import time
import urllib.parse
import urllib.request
import zipfile

HERE = os.path.dirname(os.path.abspath(__file__))
PAGE = "https://gt5mm.gt-mod.site/downloads.html"
DISC_SHA = {"1535B865EC7DD58E7704B378B8621532ECF844E1", "40126D2D14B0A95B9601BB11E3A6E778186067AC",
            "49A3662D4B541BB4E0C2E72D2602F89FEB710E71"}
TRIED = {"01.00", "02.01", "02.11", "02.17"}            # versions people have played on this port
SAFE = re.compile(r"^[A-Za-z0-9_.\-]+(/[A-Za-z0-9_.\-]+)*$")


class Stop(Exception):
    """Ends the run with a message; whatever was begun is put back first."""


def say(s=""):
    print(s, flush=True)


def shown(v):
    return v[1:] if v.startswith("0") else v


def norm(v):
    m = re.match(r"^(\d{1,2})\.(\d{2})$", v.strip())
    return "%02d.%s" % (int(m.group(1)), m.group(2)) if m else v.strip()


def read_sfo(path):
    try:
        with open(path, "rb") as f:
            b = f.read()
    except OSError:
        return {}
    if len(b) < 20 or b[:4] != b"\0PSF":
        return {}
    key_t, data_t, n = struct.unpack_from("<III", b, 8)
    r = {}
    for i in range(n):
        e = 20 + i * 16
        if e + 16 > len(b):
            break
        ko, fmt, length, _max, do = struct.unpack_from("<HHIII", b, e)
        end = b.find(b"\0", key_t + ko)
        if end < 0 or data_t + do + length > len(b) or fmt == 0x0404:
            continue
        r[b[key_t + ko:end].decode("ascii", "replace")] = b[data_t + do:data_t + do + length].rstrip(b"\0").decode("utf-8", "replace").strip()
    return r


def sha1(path):
    h = hashlib.sha1()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(4 << 20), b""):
            h.update(chunk)
    return h.hexdigest().upper()


class Game:
    def __init__(self, gt5):
        self.gt5 = gt5
        self.base = os.path.dirname(gt5)
        self.root = os.path.join(gt5, "hdd0", "game")
        self.elf = os.path.join(gt5, "input", "EBOOT.elf")
        self.disc_elf = os.path.join(gt5, "input", "EBOOT.disc-01.00.elf")
        self.undo_dir = os.path.join(gt5, "hdd0", "version-change")
        self.updates = {}                               # title -> [(version, size, sha1, url)], oldest first
        try:
            with open(os.path.join(HERE, "gt5_updates.txt"), encoding="utf-8") as f:
                for line in f:
                    p = line.strip().split(",")
                    if not line.startswith("#") and len(p) >= 5:
                        self.updates.setdefault(p[0], []).append((p[1], int(p[2]), p[3].lower(), p[4]))
        except OSError:
            pass
        for rows in self.updates.values():
            rows.sort()
        self.title = read_sfo(os.path.join(gt5, "vfs", "PS3_GAME", "PARAM.SFO")).get("TITLE_ID", "")
        if not self.title and os.path.isdir(self.root):
            self.title = next((d for d in sorted(os.listdir(self.root)) if d in self.updates), "")
        self.dir = os.path.join(self.root, self.title)
        self.usr = os.path.join(self.dir, "USRDIR")

    def version(self):
        v = read_sfo(os.path.join(self.dir, "PARAM.SFO")).get("APP_VER", "")
        return norm(v) if v else "01.00"

    def mod(self):
        """The installed mod's name ("" = none)."""
        try:
            with open(os.path.join(self.usr, "mod_installed.txt"), encoding="utf-8-sig") as f:
                for line in f:
                    if line.startswith("mod: "):
                        return line[5:].strip()
            return "(a mod)"
        except OSError:
            return ""

    def mod_cut_short(self):
        """The mod's install or its removal was stopped before its end."""
        try:
            with open(os.path.join(self.usr, "mod_installed.txt"), encoding="utf-8-sig") as f:
                return any(line.startswith("unfinished: ") for line in f)
        except OSError:
            return False

    def is_disc_elf(self):
        return os.path.isfile(self.elf) and sha1(self.elf) in DISC_SHA

    def unlock(self, *args):
        """Runs ps3_unlock.py, shows its progress, returns (exit code, why it failed, skipped)."""
        cmd = [sys.executable, "-I", "-X", "utf8", os.path.join(HERE, "ps3_unlock.py"), *args,
               "--keys-dir", os.path.join(self.base, "tools", "ps3_keys")]
        p = subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, encoding="utf-8", errors="replace")
        why, skipped, last = "", False, 0
        try:
            for line in p.stdout:
                m = re.match(r"PKG_PROGRESS\s+(\d+)\s+(\d+)", line)
                if m:
                    pct = int(m.group(1)) * 100 // max(1, int(m.group(2))) // 10 * 10
                    if last < pct < 100:
                        last = pct
                        say("    %d %%" % pct)
                elif line.startswith("PS3_UNLOCK_FAIL"):
                    why = line.split(":", 1)[-1].strip()
                elif line.startswith("PKG_SKIP"):
                    skipped = True
            return p.wait(), why, skipped
        except BaseException:
            p.kill()
            p.wait()
            raise


# ---- A change that failed or was cut short: back to what there was -----------------------------------------------
def undo(g):
    files = os.path.join(g.undo_dir, "files")
    if not os.path.isdir(g.undo_dir):
        return False
    for d, _dirs, names in os.walk(files):
        for n in names:
            src = os.path.join(d, n)
            dst = os.path.join(g.root, os.path.relpath(src, files))
            os.makedirs(os.path.dirname(dst), exist_ok=True)
            os.replace(src, dst)
    new, dirs = [], []
    try:
        with open(os.path.join(g.undo_dir, "undo.txt"), encoding="utf-8") as f:
            for line in f:
                kind, _, rel = line.rstrip("\n").partition("\t")
                if not rel or ".." in rel.split("/") or os.path.isabs(rel):
                    continue
                path = os.path.join(g.root, *rel.split("/"))
                if kind == "new":
                    new.append(path)
                elif kind == "dir":
                    dirs.append(path)
                if kind in ("new", "old") and os.path.exists(path + ".pkgpart"):
                    os.remove(path + ".pkgpart")
    except OSError:
        pass
    for p in new:
        if os.path.isfile(p):
            os.remove(p)
    for d in reversed(dirs):
        try:
            os.rmdir(d)
        except OSError:
            pass                                        # something else is in it
    elf = os.path.join(g.undo_dir, "EBOOT.elf")
    if os.path.isfile(elf):
        os.replace(elf, g.elf)
    shutil.rmtree(g.undo_dir, ignore_errors=True)
    return True


# ---- Downloads ---------------------------------------------------------------------------------------------------
def download(url, dst, size=0, done=0, total=0):
    """To dst + ".part", going on where an earlier try stopped. size: what it has to be (0 = what the server says)."""
    part = dst + ".part"
    for attempt in range(1, 5):
        have = os.path.getsize(part) if os.path.isfile(part) else 0
        if size and have == size:
            return part
        if size and have > size:
            os.remove(part)
            have = 0
        try:
            req = urllib.request.Request(url, headers={"User-Agent": "gt5-pc-game-version"})
            if have:
                req.add_header("Range", "bytes=%d-" % have)
            with urllib.request.urlopen(req, timeout=60) as r:
                if have and r.status != 206:            # the server sent it all: start over
                    have = 0
                length = int(r.headers.get("Content-Length") or 0)
                want = size or (have + length if length else 0)
                whole = total or want
                got, tick = have, time.time()
                with open(part, "ab" if have else "wb") as o:
                    while True:
                        chunk = r.read(1 << 20)
                        if not chunk:
                            break
                        o.write(chunk)
                        got += len(chunk)
                        if time.time() - tick >= 5:
                            tick = time.time()
                            say("    %d MB of %d MB" % ((done + got) >> 20, whole >> 20))
            if not want or os.path.getsize(part) == want:
                return part
            say("  the download stopped early; trying again")
        except OSError as e:                            # urllib's errors are OSErrors
            say("  the download stopped (%s); trying again" % e)
        time.sleep(min(30, 5 * attempt))
    raise Stop("The download didn't work. Run it again later: what's downloaded is kept.")


def pkg_is_listed(path, row):
    """The size, the SHA-1 of all but the last 32 bytes, and those 32 bytes (that SHA-1, then zeros)."""
    _v, size, want, _url = row
    if not os.path.isfile(path) or os.path.getsize(path) != size:
        return False
    h, left = hashlib.sha1(), size - 32
    with open(path, "rb") as f:
        while left > 0:
            b = f.read(min(4 << 20, left))
            if not b:
                return False
            h.update(b)
            left -= len(b)
        tail = f.read(32)
    return h.hexdigest() == want and tail == bytes.fromhex(want) + bytes(12)


def room(path, need, what):
    free = shutil.disk_usage(path).free
    if free < need:
        raise Stop("Not enough free space for %s: about %.1f GB is needed, %.1f GB is free." % (what, need / 2**30, free / 2**30))


# ---- Game updates ------------------------------------------------------------------------------------------------
def unlock_exe(g, keep_for_undo=False):
    """The installed update's EBOOT.BIN, unlocked, becomes GT5/input/EBOOT.elf. The disc's is kept beside it."""
    src = os.path.join(g.usr, "EBOOT.BIN")
    if not os.path.isfile(src):
        raise Stop("The update's executable isn't there (GT5/hdd0/game/%s/USRDIR/EBOOT.BIN)." % g.title)
    out = os.path.join(g.gt5, "input", "EBOOT.update.tmp.elf")
    os.makedirs(os.path.dirname(out), exist_ok=True)
    code, why, _ = g.unlock("eboot", src, out)
    if code != 0 or not os.path.isfile(out):
        raise Stop("The update's executable couldn't be unlocked: %s" % (why or "code %d" % code))
    if os.path.isfile(g.elf):
        if g.is_disc_elf() and not os.path.isfile(g.disc_elf):
            shutil.copy2(g.elf, g.disc_elf)
        if keep_for_undo:
            os.makedirs(g.undo_dir, exist_ok=True)
            shutil.copy2(g.elf, os.path.join(g.undo_dir, "EBOOT.elf"))
    os.replace(out, g.elf)
    say("  GT5/input/EBOOT.elf is the executable of version %s now" % shown(g.version()))


def cmd_exe(g):
    """After update data was copied in by hand: the disc's executable with it stops before the main menu."""
    if g.version() != "01.00" and g.is_disc_elf():
        say("  GT5/hdd0 holds update %s, but GT5/input/EBOOT.elf is the disc's" % shown(g.version()))
        unlock_exe(g)


def cmd_to(g, to):
    rows = g.updates.get(g.title)
    if not rows:
        raise Stop("There are no official updates listed for %s." % (g.title or "this game (no GT5/vfs/PS3_GAME/PARAM.SFO)"))
    listed = "1.00, " + ", ".join(shown(r[0]) for r in rows)
    want = rows[-1][0] if to.lower() in ("newest", "latest") else norm(to)
    if want != "01.00" and want not in [r[0] for r in rows]:
        raise Stop("%s has no update %s. Versions: %s." % (g.title, to, listed))
    cur = g.version()
    say("GT5 %s is at version %s; going to %s." % (g.title, shown(cur), shown(want)))
    if want == cur:
        say("It's already at %s: nothing to do." % shown(want))
        return cmd_exe(g)
    if want < cur:
        raise Stop("Going back to an older version isn't in the Linux setup yet. Nothing was changed.")
    if g.mod():
        raise Stop("A game mod is installed: a different version would overwrite part of it. First: bash setup.sh --remove-mod")
    if want not in TRIED:
        say("Version %s hasn't been tried with this port yet: 1.00, 2.01, 2.11 and 2.17 are known to work." % shown(want))
    need = [r for r in rows if cur < r[0] <= want]
    cache = os.path.join(g.base, "downloads", "game-updates")
    os.makedirs(cache, exist_ok=True)
    os.makedirs(g.root, exist_ok=True)
    path = {r[0]: os.path.join(cache, os.path.basename(urllib.parse.urlparse(r[3]).path)) for r in need}
    todo = [r for r in need if not pkg_is_listed(path[r[0]], r)]
    total = sum(r[1] for r in todo)
    room(cache, total + sum(r[1] for r in need) * 1.2, "the updates")
    if todo:
        say("== Downloading the game updates from Sony (%d MB)" % (total >> 20))
    done = 0
    for r in todo:
        say("  update %s (%d MB)" % (shown(r[0]), r[1] >> 20))
        part = download(r[3], path[r[0]], r[1], done, total)
        if not pkg_is_listed(part, r):
            os.remove(part)
            raise Stop("Update %s didn't come down as Sony lists it (checksum): nothing was changed. Run it again." % shown(r[0]))
        os.replace(part, path[r[0]])
        done += r[1]
    say("== Installing %d update package(s)" % len(need))
    try:
        for r in need:
            say("  update %s" % shown(r[0]))
            code, why, _ = g.unlock("pkg", path[r[0]], g.root, "--undo", g.undo_dir)
            if code != 0:
                raise Stop("Update %s wasn't installed: %s" % (shown(r[0]), why or "the unpacker stopped (code %d)" % code))
        if g.version() != want:
            raise Stop("The game isn't at %s after the install (it reads %s)." % (shown(want), shown(g.version())))
        unlock_exe(g, keep_for_undo=True)
    except BaseException:
        if undo(g):
            say("The game is back at version %s." % shown(g.version()))
        raise
    shutil.rmtree(g.undo_dir, ignore_errors=True)
    say("GT5 %s is now at version %s." % (g.title, shown(want)))


# ---- The Master Mod (or another mod that is a zip of PDIPFS files) -----------------------------------------------
def keep_save(g, why, anyway=False):
    """The save as it is now, as a zip in GT5/save_backups. When it can't be made, nothing is changed either (install_mod.ps1 too)."""
    said = {}
    try:
        r = subprocess.run([sys.executable, "-X", "utf8", os.path.join(HERE, "save_backup.py"), "backup", "--auto", "--json", "--reason", why, "--gt5", g.gt5],
                           capture_output=True, text=True, encoding="utf-8", errors="replace", timeout=600)
        said = json.loads(r.stdout.strip().splitlines()[-1])
    except (OSError, subprocess.SubprocessError, ValueError, IndexError):
        pass
    if said.get("ok"):
        say("  Saved: %s (%s files) in GT5/save_backups" % (said.get("name"), said.get("files")))
    elif said.get("why") != "nosave" and anyway:           # half a mod comes out all the same: the game doesn't start with it
        say("  The save couldn't be backed up first (%s)." % (said.get("text") or "the backup tool stopped"))
    elif said.get("why") != "nosave":
        raise Stop("The save couldn't be backed up first (%s). Nothing was changed." % (said.get("text") or "the backup tool stopped"))


# Stopped at any moment, the game still starts: PDIPFS/K/4D is the game's list of its files, so it goes in last, once
# every file it names is there, and comes out first. An "unfinished:" line in the mod's list says a change is going on: the
# first thing written and the last to go (install_mod.ps1 does the same on Windows).
TOC = "K/4D"


def put_in(g, src, dst):
    """One file put in place (src: an open file, or bytes): written beside PDIPFS, on the disk, then swapped in, so the
    file there is the old one or the new one and never a part of it."""
    tmp = os.path.join(g.usr, "mod_switch.tmp")
    with open(tmp, "wb") as o:
        if isinstance(src, bytes):
            o.write(src)
        else:
            shutil.copyfileobj(src, o, 1 << 20)
        o.flush()
        os.fsync(o.fileno())
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    os.replace(tmp, dst)


def mark_list(g, path, what):
    """The list's "unfinished:" line: "on", "off", or "" when the change is done."""
    with open(path, encoding="utf-8-sig") as f:
        lines = [x.rstrip("\r\n") for x in f if not x.startswith("unfinished: ")]
    if what:
        i = next((i for i, x in enumerate(lines) if x[:2] in ("+ ", "* ")), len(lines))
        lines.insert(i, "unfinished: " + what)
    put_in(g, ("\n".join(lines) + "\n").encode("utf-8"), path)


def take_out(g, listname, keepname):
    """Puts back what a mod (or its add-on) replaced and deletes what it added, from its list."""
    path = os.path.join(g.usr, listname)
    if not os.path.isfile(path):
        return 0
    with open(path, encoding="utf-8-sig") as f:
        rows = [(x[0], x[2:].strip()) for x in f if x[:2] in ("+ ", "* ")]
    rows = [(k, r) for k, r in rows if SAFE.match(r) and ".." not in r]
    lost = [r for k, r in rows if k == "*" and not os.path.isfile(os.path.join(g.usr, keepname, *r.split("/")))]
    if lost:
        raise Stop("The game's own copy of PDIPFS/%s is missing from %s: nothing was changed. Install the game update again to put the game back." % (lost[0], keepname))
    try:
        mark_list(g, path, "off")
    except OSError:
        pass                                                        # a full disk: the rest frees space
    # What was replaced first, the list of files before the others: from there on nothing asks for what was added.
    for r in sorted((r for k, r in rows if k == "*"), key=lambda r: r != TOC):
        with open(os.path.join(g.usr, keepname, *r.split("/")), "rb") as f:
            put_in(g, f, os.path.join(g.usr, "PDIPFS", *r.split("/")))
    for k, r in rows:
        dst = os.path.join(g.usr, "PDIPFS", *r.split("/"))
        if k == "+" and os.path.isfile(dst):
            os.remove(dst)
    os.remove(path)
    shutil.rmtree(os.path.join(g.usr, keepname), ignore_errors=True)
    return len(rows)


def remove_mod(g):
    take_out(g, "addon_installed.txt", "PDIPFS_before_addon")       # (one put on under Windows)
    n = take_out(g, "mod_installed.txt", "PDIPFS_before_mod")
    shutil.rmtree(os.path.join(g.usr, "mod_addons"), ignore_errors=True)
    return n


def cmd_remove_mod(g):
    name = g.mod()
    if not name:
        return say("No mod is installed here.")
    keep_save(g, "before removing " + name, g.mod_cut_short())
    n = remove_mod(g)
    say("Removed the mod %s (%d files; the game's own files are back)." % (name, n))


def newest_master_mod(g):
    """(file name, address) of the zip for this game's ID on the mod's own download page, or None."""
    try:
        req = urllib.request.Request(PAGE, headers={"User-Agent": "gt5-pc-master-mod"})
        with urllib.request.urlopen(req, timeout=20) as r:
            text = r.read(4 << 20).decode("utf-8", "replace")
    except OSError:
        return None
    m = re.search(r"""href\s*=\s*["']([^"']*?Master_Mod_[0-9][0-9A-Za-z.]*_(?:\(|%28)[A-Za-z]+-""" + g.title + r"""(?:\)|%29)\.zip)["']""", text)
    if not m:
        return None
    url = urllib.parse.urljoin(PAGE, html.unescape(m.group(1)))
    name = urllib.parse.unquote(os.path.basename(urllib.parse.urlparse(url).path))
    return (name, url) if re.match(r"^[A-Za-z0-9_.()\-]+\.zip$", name) else None


def zip_ok(path):
    try:
        with zipfile.ZipFile(path) as z:
            return any(re.search(r"(^|/)PDIPFS/.+", n) for n in z.namelist())
    except (OSError, zipfile.BadZipFile):
        return False


def install_mod(g, path):
    if not os.path.isdir(os.path.join(g.usr, "PDIPFS")):
        raise Stop("This install has no game update data yet. First: bash setup.sh --game-version 2.11")
    try:
        z = zipfile.ZipFile(path)
    except (OSError, zipfile.BadZipFile):
        raise Stop("%s isn't a zip that can be read." % path)
    with z:
        # The mod's files: every entry under the PDIPFS folder nearest the top of the zip.
        names = {i.filename.replace("\\", "/"): i for i in z.infolist() if not i.is_dir()}
        tops = [n.split("/")[:n.split("/").index("PDIPFS")] for n in names if "PDIPFS" in n.split("/")[:-1]]
        if not tops:
            raise Stop("That zip has no PDIPFS folder in it, so it isn't a mod this can install.")
        top = "".join(p + "/" for p in min(tops, key=len))
        mod, orig = {}, {}
        for n, i in names.items():
            for prefix, into in ((top + "PDIPFS/", mod), (top + "PDIPFS_ORIGINAL/", orig)):
                if n.startswith(prefix):
                    rel = n[len(prefix):]
                    if not SAFE.match(rel) or ".." in rel:
                        raise Stop("That zip has a file name this won't write (%s): nothing was changed." % n)
                    into[rel] = i
        name = os.path.splitext(os.path.basename(path))[0]
        say("Mod: %s (%d files)" % (name, len(mod)))
        room(g.usr, sum(i.file_size for i in list(mod.values()) + list(orig.values())) + (200 << 20), "the mod")

        def at(folder, rel):
            return os.path.join(g.usr, folder, *rel.split("/"))

        def same(p, info):
            if not os.path.isfile(p) or os.path.getsize(p) != info.file_size:
                return False
            with open(p, "rb") as f:
                return f.read() == z.read(info)
        # The zip's originals are the game files it was made from: the game here must have exactly those. Where a mod is
        # installed already, the game's own copy is in PDIPFS_before_mod. A Master Mod copied in by hand changed them in
        # place: this version's copy still shows the game is the right one, an older version's only with the zip's name.
        changed, other = [], False
        for rel, info in orig.items():
            have = at("PDIPFS_before_mod", rel)
            if not os.path.isfile(have):
                have = at("PDIPFS", rel)
            if same(have, info):
                continue
            changed.append(rel)
            if not (rel in mod and same(have, mod[rel])):
                other = True
        ident = re.search(r"([A-Z]{4}\d{5})", name)
        made_for = re.match(r"GT5_(\d\.\d\d)_", name)
        fits = not other or (ident and ident.group(1) == g.title and made_for and made_for.group(1) == shown(g.version())
                             and all(os.path.isfile(at("PDIPFS", r)) for r in orig))
        if not fits or (ident and ident.group(1) != g.title):
            raise Stop("This mod doesn't fit the game that is installed here (%s %s). The Master Mod needs update 2.11 exactly, and the zip "
                       "made for your game's ID. Nothing was changed." % (g.title, shown(g.version())))
        if not orig:
            say("  note: this zip doesn't bring the game's original files, so it couldn't be checked that it fits this game version")
        if changed:
            say("  a mod copied in by hand is there already: replaced now, and the zip's originals kept for --remove-mod")
        keep_save(g, "before installing " + name)
        if g.mod():
            say("  took out the mod that was installed first (%d files)" % remove_mod(g))

        def put(info, dst):
            os.makedirs(os.path.dirname(dst), exist_ok=True)
            with z.open(info) as s, open(dst, "wb") as o:
                shutil.copyfileobj(s, o, 1 << 20)

        def swap(info, dst):
            with z.open(info) as s:
                put_in(g, s, dst)
        lines = ["# Written by game_version.py: what the mod added (+) and replaced (*) in PDIPFS. --remove-mod reads this.",
                 "mod: " + name, "installed: " + time.strftime("%Y-%m-%d %H:%M"), "unfinished: on"]
        new, over = [], []
        for rel in sorted(mod):
            if rel in orig:
                swap(orig[rel], at("PDIPFS_before_mod", rel))
            elif os.path.isfile(at("PDIPFS", rel)) and not changed:
                with open(at("PDIPFS", rel), "rb") as f:
                    put_in(g, f, at("PDIPFS_before_mod", rel))
            else:
                lines.append("+ " + rel)
                new.append(rel)
                continue
            lines.append("* " + rel)
            over.append(rel)
        added, replaced = len(new), len(over)
        for rel in changed:
            if rel not in mod:                          # changed by the mod that was copied in, left alone by this one
                swap(orig[rel], at("PDIPFS_before_mod", rel))
                lines.append("* " + rel)
                replaced += 1
        # The list before the first file: a copy that is cut short can still be taken out.
        listed = os.path.join(g.usr, "mod_installed.txt")
        put_in(g, ("\n".join(lines) + "\n").encode("utf-8"), listed)
        for rel in new:
            put(mod[rel], at("PDIPFS", rel))
        if hasattr(os, "sync"):
            os.sync()                                   # all of them on the disk before the list of files names them
        for rel in sorted(over, key=lambda r: r == TOC):
            swap(mod[rel], at("PDIPFS", rel))
        mark_list(g, listed, "")
    say("Installed the mod: %d files added, %d replaced (kept in PDIPFS_before_mod)." % (added, replaced))
    say("The first start after this can take a while: the game rebuilds its lists.")


def cmd_master_mod(g, path=""):
    if path and not os.path.isfile(path):
        raise Stop("Not found: " + path)
    if not g.updates.get(g.title):
        raise Stop("The game wasn't found in this install (GT5/vfs/PS3_GAME/PARAM.SFO).")
    if g.version() > "02.11":
        raise Stop("The Master Mod needs update 2.11 exactly and this game is at %s. Going back isn't in the Linux setup yet." % shown(g.version()))
    if not path:
        say("== Finding the newest Master Mod for " + g.title)
        cache = os.path.join(g.base, "downloads", "mods")
        os.makedirs(cache, exist_ok=True)
        n = newest_master_mod(g)
        if n:
            path = os.path.join(cache, n[0])
            say("  " + n[0])
            if g.mod() == os.path.splitext(n[0])[0] and g.version() == "02.11" and not g.mod_cut_short():
                return say("It's installed already: nothing to do.")
            if not zip_ok(path):
                room(cache, 3 << 29, "the Master Mod")
                say("== Downloading it from the mod's site")
                part = download(n[1], path)
                if not zip_ok(part):
                    os.remove(part)
                    raise Stop("The download isn't a zip with the mod's files in it: nothing was changed. Try again later.")
                os.replace(part, path)
        else:
            old = [os.path.join(cache, f) for f in os.listdir(cache) if "Master_Mod_" in f and g.title in f and f.endswith(".zip")]
            if not old:
                raise Stop("The Master Mod's site couldn't be read (gt5mm.gt-mod.site). Try again later.")
            path = max(old, key=os.path.getmtime)
            say("  the mod's site couldn't be read: using the copy downloaded before, " + os.path.basename(path))
    if g.version() != "02.11":
        cmd_to(g, "2.11")
    else:
        cmd_exe(g)
    say("== Installing it")
    install_mod(g, path)


def cmd_show(g):
    say("game:    %s" % (g.title or "not found"))
    say("version: %s" % shown(g.version()))
    say("mod:     %s" % (g.mod() or "none"))
    say("updates: %s" % (", ".join(shown(r[0]) for r in g.updates.get(g.title, [])) or "none listed"))


def main():
    ap = argparse.ArgumentParser(description="Game updates and the GT5 Master Mod for the Linux build.")
    ap.add_argument("what", choices=["show", "to", "master-mod", "remove-mod", "exe"])
    ap.add_argument("arg", nargs="?", default="")
    ap.add_argument("--gt5", default=os.path.dirname(HERE), help="the GT5 folder (default: this install's)")
    a = ap.parse_args()
    g = Game(os.path.abspath(a.gt5))
    try:
        if a.what != "show" and undo(g):
            say("The last version change was cut short: the game is back at version %s first." % shown(g.version()))
        if a.what == "show":
            cmd_show(g)
        elif a.what == "exe":
            cmd_exe(g)
        elif a.what == "to":
            if not a.arg:
                raise Stop("Which version? e.g. 2.11")
            cmd_to(g, a.arg)
        elif a.what == "master-mod":
            cmd_master_mod(g, a.arg)
        else:
            cmd_remove_mod(g)
    except Stop as e:
        say(str(e))
        return 2
    except KeyboardInterrupt:
        say("Stopped.")
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main())
