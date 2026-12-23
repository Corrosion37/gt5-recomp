"""update_estimate.py: how long an update (or the build of a first install) takes on this PC, and a record of how
long it did take, so the next estimate is this PC's own.

    python update_estimate.py estimate --relift 0|1 [--from REV] [--to REV] [--full 1] [--cores N] [--threads N] [--jobs N]
        (--full 1: setup.ps1's first build, everything) prints "GT5_ESTIMATE <total> <relift> <build> <finish>" (seconds) and a plain line for the log:
        "This update: about N minutes on this PC (...)". Nothing else; never fails the update (exit 0).
    python update_estimate.py big --from REV --to REV [--tags v0.1.272,v0.1.280] [--always 1]
        prints "GT5_BIG <minutes>" when going from one version to the other converts and builds the whole game
        again: one of the tags (channels.json "big") lies between them, or what the code is translated with
        changed, or the converted code is written anew (ppu_opt.py). Nothing for any other update. --always 1: the minutes without looking at versions
    python update_estimate.py record <stage> <seconds>              relift, finish or shaders: this PC's time
    python update_estimate.py record-build <build dir> <seconds>
        the build's wall time, right after it; the compile time of each step comes from .ninja_log (the steps
        whose output is newer than the build's start)
    python update_estimate.py bench                                  the quick processor figure (seconds)

How: what an update rebuilds follows from the files it changes (git diff --name-only REV..REV): GT5's own sources,
the runtime patch (each runtime file it changes, all of them for a shared header), the natives lists, the lift
tools (a re-lift: every lifted file at worst). Each kind of file has a compile time measured on the development
PC (an i9-14900KF, ninja's own times of a full build at -j6, 10 Dec 2026): the reference. This PC's figure is
those times scaled by a quick single-thread test (a short Python loop against the same loop there) and divided
among its cores. Once this PC has built something (record-build), its own speed replaces the guess: the
reference seconds of what it built against the seconds it took. Re-lift, finishing and shaders likewise take
this PC's own past times once there are some.

Kept in .gt5/build-times.json beside GT5 (the last few of each). Standard library only.
"""
import json
import os
import re
import statistics
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
GT5 = os.path.dirname(HERE)
BASE = os.path.dirname(GT5)
STATE = os.path.join(BASE, ".gt5", "build-times.json")
REPO = BASE              # estimate --repo DIR: the versions of another clone (tests)

# Reference compile seconds per file, per group (ninja's times on the development PC, full build at -j6). The
# native copies were measured only under load (72-127 s): 50 is a guess for an idle PC.
REF = {"ppu": 44.1, "ppu_native": 50.0, "spu_patched": 10.9, "spu_any": 7.8, "spu_program": 5.5,
       "runtime": 1.14, "game": 1.7, "natives": 1.7, "menu": 2.7, "custom": 1.7, "other": 1.5}
# A full build: how many of each.
FULL = {"ppu": 48, "spu_patched": 43, "spu_any": 43, "spu_program": 8,
        "runtime": 162, "game": 35, "natives": 15, "menu": 13, "custom": 92}
REF_LINK = 80.0          # lld-link of gt5.exe, unloaded (s)
REF_CONFIGURE = 20.0     # CMake's check and a configure when it runs (s)
REF_RELIFT = 250.0       # relift.ps1 on the development PC: 192 s and about 5 minutes measured
REF_RELIFT_SERIAL = 80.0 # of which the part one processor does (the rest is ppu_lifter's 16 jobs, spu lifts)
REF_FINISH = 90.0        # the launcher's three programs, FSR (and DLSS) plug-ins, ps3recomp pip check (guess)
REF_SHADERS = 60.0       # gt5.exe --prepare-shaders (guess; depends on the shaders this PC has used)
REF_LOOP = 0.132         # bench() on the development PC (best of several, 10 Dec 2026: 0.132-0.140)
EFFICIENCY = 0.7         # of the parallel jobs, the share kept busy (the tail of the build, steps that wait)


def bench():
    """A short single-thread loop: seconds (best of three)."""
    best = 1e9
    for _ in range(3):
        t = time.perf_counter()
        x = 0
        for i in range(1_000_000):
            x = (x * 1103515245 + 12345 + i) & 0xFFFFFFFF
        best = min(best, time.perf_counter() - t)
    return best


def load():
    try:
        with open(STATE, encoding="utf-8") as f:
            d = json.load(f)
            return d if isinstance(d, dict) else {}
    except (OSError, ValueError):
        return {}


def store(d):
    try:
        os.makedirs(os.path.dirname(STATE), exist_ok=True)
        tmp = STATE + ".tmp"
        with open(tmp, "w", encoding="utf-8") as f:
            json.dump(d, f, indent=1)
        os.replace(tmp, STATE)
    except OSError:
        pass


def group(path):
    """The kind of a build step from its output path (ninja_times.py's groups)."""
    p = path.replace("\\", "/")
    if p.endswith(".exe") or p.endswith(".lib") or p.endswith(".dll"):
        return "link"
    if not p.endswith(".obj"):
        return "custom"
    if "ppu_native/" in p:                      # with -DGT5_PPU_FAST=OFF
        return "ppu_native"
    if "ppu_fast/" in p or "/generated/ppu_recomp_" in p:
        return "ppu"
    if "spu_native/" in p or "spu_dbi/" in p:
        return "spu_patched"
    if p.endswith("spu_anyaddr.c.obj"):
        return "spu_any"
    if "/spu/" in p:
        return "spu_program"
    if "ps3recomp_runtime.dir" in p:
        return "runtime"
    if "/src/native/" in p:
        return "natives"
    if "/src/menu/" in p or "/imgui/" in p:
        return "menu"
    if "/src/" in p:
        return "game"
    return "other"


def git_changed(a, b):
    try:
        r = subprocess.run(["git", "-C", REPO, "diff", "--name-only", a, b], capture_output=True, text=True, timeout=60)
        if r.returncode == 0:
            return [l.strip() for l in r.stdout.splitlines() if l.strip()]
    except (OSError, subprocess.SubprocessError):
        pass
    return None


def git_show(rev, path):
    try:
        r = subprocess.run(["git", "-C", REPO, "show", f"{rev}:{path}"], capture_output=True, timeout=60)
        if r.returncode == 0:
            return r.stdout.decode("utf-8", "replace")
    except (OSError, subprocess.SubprocessError):
        pass
    return ""


def changed_lines(a, b, path):
    """Lines (not comments) a list gained or lost between two versions."""
    try:
        r = subprocess.run(["git", "-C", REPO, "diff", "-U0", a, b, "--", path], capture_output=True, timeout=60)
        if r.returncode != 0:
            return 1000
        n = 0
        for l in r.stdout.decode("utf-8", "replace").splitlines():
            if l[:1] in "+-" and not l.startswith(("+++", "---")) and l[1:].strip() and not l[1:].lstrip().startswith("#"):
                n += 1
        return n
    except (OSError, subprocess.SubprocessError):
        return 1000


def patch_files(text):
    """{file: its part of the patch} of a git diff."""
    out, cur, buf = {}, None, []
    for line in text.splitlines():
        m = re.match(r"diff --git a/(\S+) b/", line)
        if m:
            if cur:
                out[cur] = "\n".join(buf)
            cur, buf = m.group(1), []
        elif cur:
            buf.append(line)
    if cur:
        out[cur] = "\n".join(buf)
    return out


def work(changed, a, b, relift):
    """Reference compile seconds this update rebuilds, and the words for what it is."""
    n = {}

    def add(k, count):
        n[k] = n.get(k, 0) + count

    what = []
    if relift:
        # Every lifted file at worst (a change to the lifter changes them all); keep_times.py keeps the rest.
        for k in ("ppu", "spu_patched", "spu_any", "spu_program"):
            add(k, FULL[k])
        add("custom", FULL["custom"])
        what.append("the game's code translated again")
    if changed is None:
        if not relift:
            add("runtime", 20)
            add("game", 5)
        what.append("changes not known")
        return n, what
    gt5 = [c for c in changed if c.startswith("GT5/")]
    if any(c == "GT5/patches/ps3recomp.patch" for c in gt5):
        old = patch_files(git_show(a, "GT5/patches/ps3recomp.patch"))
        new = patch_files(git_show(b, "GT5/patches/ps3recomp.patch"))
        diff = [f for f in set(old) | set(new) if old.get(f) != new.get(f)]
        heads = [f for f in diff if f.endswith(".h") or f.endswith(".inc")]
        srcs = [f for f in diff if f.endswith((".c", ".cpp"))]
        if any(f.startswith("runtime/spu/") for f in heads):
            for k in ("spu_patched", "spu_any", "spu_program"):
                add(k, FULL[k])
        if heads:
            add("runtime", FULL["runtime"])
            add("game", FULL["game"])
        else:
            add("runtime", len(srcs))
        if any(f.startswith("runtime/ppu/ppu_fast") for f in heads) and not relift:
            add("ppu", FULL["ppu"])
        if any(f.startswith("tools/") for f in diff) and not relift:
            what.append("lift tools changed")
        if diff:
            what.append(f"{len(diff)} runtime file(s)")
    # Native copies: only those whose text changes are compiled (ppu_native_patch.py, spu_native_patch.py write
    # an unchanged copy not at all), so a change to a list rebuilds at most one copy per changed line; a change
    # to the script, the generator or a header the copies include rebuilds them all.
    for lst, gen, k in (("GT5/src/native/ppu_natives.txt", ("GT5/scripts/ppu_opt.py", "GT5/cmake/ppu_fast.cmake"), "ppu"),
                        ("GT5/src/native/natives.txt", ("GT5/scripts/spu_native_patch.py",), "spu_patched")):
        if relift or n.get(k, 0) >= FULL[k]:
            continue
        m = FULL[k] if any(c in gen for c in gt5) else min(FULL[k], changed_lines(a, b, lst)) if lst in gt5 else 0
        if m:
            add(k, m)
            add("custom", FULL[k])                  # every copy's step runs; most write nothing
            what.append("native code")
    src = [c for c in gt5 if c.startswith("GT5/src/") and c.endswith((".c", ".cpp"))]
    for c in src:
        add(group("/" + c + ".obj"), 1)
    if [c for c in gt5 if c.startswith("GT5/src/") and c.endswith(".h")]:
        add("game", FULL["game"])
    if src:
        what.append(f"{len(src)} game file(s)")
    if not n:
        what.append("no game code changed")
    return n, list(dict.fromkeys(what))


def own_speed(st):
    """(reference seconds per second of this PC's build, link seconds) from the builds recorded here, or None."""
    rows = [r for r in st.get("builds", []) if r.get("ref", 0) >= 300 and r.get("wall", 0) > 30]
    if not rows:
        return None
    r = rows[-1]
    rate = r["ref"] / max(1.0, r["wall"] - r.get("link", 0))
    return rate, r.get("link") or None


def median(st, stage):
    v = st.get("stages", {}).get(stage, [])
    return statistics.median(v) if v else None


def pc_facts():
    """(cores, threads, jobs): jobs as scripts/build.cmd sets them (GT5_JOBS, else one per thread and at most one
    per 2 GB of memory)."""
    threads = os.cpu_count() or 4
    cores = 0
    ram = 0
    if os.name == "nt":
        try:
            r = subprocess.run(["powershell", "-NoProfile", "-Command",
                                "(Get-CimInstance Win32_Processor | Measure-Object NumberOfCores -Sum).Sum;"
                                "(Get-CimInstance Win32_ComputerSystem).TotalPhysicalMemory"],
                               capture_output=True, text=True, timeout=60)
            v = [int(x) for x in r.stdout.split()]
            cores, ram = v[0], v[1]
        except (OSError, subprocess.SubprocessError, ValueError, IndexError):
            pass
    else:
        try:
            ram = os.sysconf("SC_PAGE_SIZE") * os.sysconf("SC_PHYS_PAGES")
        except (ValueError, OSError, AttributeError):
            pass
    cores = cores or max(1, threads // 2)
    env = os.environ.get("GT5_JOBS", "").strip()
    if env.isdigit() and int(env) > 0:
        jobs = int(env)
    else:
        jobs = min(threads, max(1, ram // (2 << 30))) if ram else threads
    return cores, threads, jobs


def figure(args):
    """(seconds in all, translating, building, finishing and shaders, the words for how, for what)."""
    global REPO
    REPO = args.get("repo") or REPO
    st = load()
    relift = args.get("relift") == "1"
    if args.get("cores") and args.get("threads") and args.get("jobs"):
        cores, threads, jobs = int(args["cores"]), int(args["threads"]), int(args["jobs"])
    else:
        cores, threads, jobs = pc_facts()
    full = args.get("full") == "1"            # setup.ps1: the first build (or a build folder made again)
    if full:
        n, what = dict(FULL), ["the whole game"] + (["its code translated first"] if relift else [])
    else:
        changed = git_changed(args["from"], args["to"]) if args.get("from") and args.get("to") else None
        n, what = work(changed, args.get("from"), args.get("to"), relift)
    ref = sum(REF[k] * c for k, c in n.items())
    speed = None
    own = own_speed(st)
    par = min(jobs, cores + 0.3 * max(0, threads - cores))
    if own:
        rate, link = own
        build = ref / rate if ref else 0
        link = link or REF_LINK
    else:
        speed = REF_LOOP / max(1e-3, bench())
        build = ref / speed / max(1.0, par * EFFICIENCY) if ref else 0
        link = REF_LINK / speed
    build += (link if ref else 0) + REF_CONFIGURE
    rl = 0.0
    if relift:
        rl = median(st, "relift")
        if rl is None:
            speed = speed or REF_LOOP / max(1e-3, bench())
            lpar = min(16.0, cores + 0.3 * max(0, threads - cores))
            rl = (REF_RELIFT_SERIAL + (REF_RELIFT - REF_RELIFT_SERIAL) * 16.0 / max(1.0, lpar)) / speed
    fin = median(st, "finish")
    if fin is None:
        speed = speed or REF_LOOP / max(1e-3, bench())
        fin = REF_FINISH / speed
    sh = median(st, "shaders")
    if sh is None or full:
        sh = 0.0 if full else REF_SHADERS     # a first install has no shaders to prepare yet
    return rl + build + fin + sh, rl, build, fin + sh, own, what


def estimate(args):
    total, rl, build, rest, own, what = figure(args)
    full = args.get("full") == "1"
    print(f"GT5_ESTIMATE {int(total)} {int(rl)} {int(build)} {int(rest)}")
    mins = max(1, int(round(total / 60.0)))
    how = "from this PC's earlier builds" if own else "a first guess from this PC's processor"
    print(f"This {'install' if full else 'update'}: about {mins} minute{'s' if mins != 1 else ''} on this PC "
          f"({', '.join(what)}; {how})")
    return 0


def has(rev, tag):
    """True when the version `tag` is in `rev`'s history (None: no such tag here)."""
    try:
        r = subprocess.run(["git", "-C", REPO, "merge-base", "--is-ancestor", tag + "^{commit}", rev],
                           capture_output=True, timeout=60)
        return True if r.returncode == 0 else False if r.returncode == 1 else None
    except (OSError, subprocess.SubprocessError):
        return None


def translates(a, b):
    """True when what the game's code is translated with differs between two versions (lift_stamp.py's list: the
    lift scripts, and ps3recomp's tools as the patch and its base commit make them)."""
    try:
        sys.path.insert(0, HERE)
        import lift_stamp
        scripts = lift_stamp.SCRIPTS
    except ImportError:
        scripts = ["relift.ps1"]
    changed = git_changed(a, b)
    if changed is None:
        return False
    if any(c == "GT5/scripts/" + s for c in changed for s in scripts) or "GT5/patches/ps3recomp-base.txt" in changed:
        return True
    if "GT5/patches/ps3recomp.patch" not in changed:
        return False
    old = patch_files(git_show(a, "GT5/patches/ps3recomp.patch"))
    new = patch_files(git_show(b, "GT5/patches/ps3recomp.patch"))
    return any(re.fullmatch(r"tools/[^/]+\.py", f) and old.get(f) != new.get(f) for f in set(old) | set(new))


def rewrites(a, b):
    """Is the converted code written anew (scripts/ppu_opt.py) or built against another ppu_fast.h? All of it is
    compiled again then, without converting the game again."""
    changed = git_changed(a, b) or []
    if any(c in ("GT5/scripts/ppu_opt.py", "GT5/cmake/ppu_fast.cmake") for c in changed):
        return True
    if "GT5/patches/ps3recomp.patch" not in changed:
        return False
    old = patch_files(git_show(a, "GT5/patches/ps3recomp.patch"))
    new = patch_files(git_show(b, "GT5/patches/ps3recomp.patch"))
    return any(f.startswith("runtime/ppu/ppu_fast") and old.get(f) != new.get(f) for f in set(old) | set(new))


def big(args):
    global REPO
    REPO = args.get("repo") or REPO
    a, b = args.get("from", ""), args.get("to", "")
    relift = "1"
    if args.get("always") != "1":
        tags = [t for t in args.get("tags", "").split(",") if t.strip()]
        if not (a and b) or not (any(None not in (has(a, t), has(b, t)) and has(a, t) != has(b, t) for t in tags)
                                 or translates(a, b) or rewrites(a, b)):
            return 0
        relift = "1" if translates(a, b) else "0"
    args.update(relift=relift, full="1")
    print(f"GT5_BIG {max(1, int(round(figure(args)[0] / 60.0)))}")
    return 0


def record(stage, secs):
    st = load()
    v = st.setdefault("stages", {}).setdefault(stage, [])
    v.append(round(float(secs), 1))
    del v[:-5]
    store(st)
    return 0


def ninja_time(mt):
    """A .ninja_log mtime as Unix seconds (Windows: ninja keeps 100 ns units from 2001)."""
    if os.name == "nt":
        return (mt + 12622770400 * 10 ** 7) / 1e7 - 11644473600
    return mt / 1e9


def record_build(bdir, secs):
    """The steps the build just ran (.ninja_log entries whose output is newer than the build's start), their
    reference seconds and the time they took. By the outputs' times, so a log ninja compacted still reads right."""
    path = os.path.join(bdir, ".ninja_log")
    since = time.time() - float(secs) - 60
    try:
        with open(path, "rb") as f:
            lines = f.read().decode("utf-8", "replace").splitlines()
    except OSError:
        return 0
    last = {}
    for l in lines:
        p = l.split("\t")
        if len(p) < 5 or l.startswith("#"):
            continue
        try:
            if ninja_time(int(p[2])) < since:
                continue
            last[p[3]] = (int(p[1]) - int(p[0])) / 1000.0
        except ValueError:
            continue
    ref = own = link = 0.0
    steps = 0
    for out, dt in last.items():
        p = [None, None, None, out]
        g = group(p[3])
        steps += 1
        if g == "link":
            if p[3].endswith("gt5.exe"):
                link = dt
            continue
        ref += REF.get(g, 1.5)
        own += dt
    if steps == 0:
        return 0
    st = load()
    b = st.setdefault("builds", [])
    b.append({"when": time.strftime("%Y-%m-%d %H:%M"), "wall": round(float(secs), 1), "steps": steps,
              "ref": round(ref, 1), "own": round(own, 1), "link": round(link, 1)})
    del b[:-5]
    store(st)
    return 0


def main():
    a = sys.argv[1:]
    try:
        if a and a[0] == "bench":
            print(f"{bench():.3f}")
            return 0
        if a and a[0] == "record" and len(a) >= 3:
            return record(a[1], a[2])
        if a and a[0] == "record-build" and len(a) >= 3:
            return record_build(a[1], a[2])
        if a and a[0] in ("estimate", "big"):
            args, i = {}, 1
            while i < len(a):
                if a[i].startswith("--") and i + 1 < len(a):
                    args[a[i][2:]] = a[i + 1]
                    i += 2
                else:
                    i += 1
            return estimate(args) if a[0] == "estimate" else big(args)
    except Exception as e:                    # an estimate never stops an update
        print(f"update_estimate: {e}")
        return 0
    print(__doc__)
    return 0


if __name__ == "__main__":
    sys.exit(main())
