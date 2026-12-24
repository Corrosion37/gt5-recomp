"""Does every processor of this PC give the same answer?

The port is built on the player's PC: git fetches and unpacks the code, Python tools turn the game's code into
C++, then a compiler turns that into gt5.exe. All of it assumes the processor calculates correctly. Some do not:
a processor core that has become unstable gives a wrong answer now and then, which shows up as git saying a
download is damaged ("inflate: data stream error", "bad object"), a tool stopping with an error that makes no
sense, a compiler crash, or a game that misbehaves. Seen on Intel's 13th and 14th generation desktop processors.

The check gives the same small jobs to every logical processor, each run pinned to one of them, and compares the
answers. The jobs are the kinds of work the install does, because a faulty core can get one kind wrong and
another right, and they run on many processors at once, both halves of a core together, as a build loads the PC:
a faulty core can calculate right while it runs alone. (10 Dec 2026, an i9-14900KF: git's packing on one core gave
a different, damaged result on every run while both of that core's logical processors were busy, and the right
one while only one was; Python work on it was right either way.)
  git      git packs a fixed set of generated files (its compressor, as in a fetch, an update, a repack)
  compile  the compiler that builds the game (clang-cl, when it is on this PC) compiles one fixed source
  lift     one of the lift's own Python jobs, or a stand-in of the same kind of work before the first lift
A run that stops with an error, or gives a different answer from the other processors, is a wrong calculation.
The report says which processors gave them, and which to leave out: the whole core of each (both its logical
processors), since they share the core's circuits.

    python pc_check.py [--rounds 4] [--rounds-other 1] [--together N] [--cpus 0,1,2] [--jobs git,compile,lift]
                       [--git-mb 64] [--json FILE]

Exit code 0: every run agreed. 1: some did not (the table says where). 2: the check could not run.
Standard library only; Windows and Linux. Nothing outside the temporary folder is written.
"""
import argparse
import ctypes
import glob
import hashlib
import json
import os
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent
BASE = HERE.parent.parent          # the install folder (GT5\scripts -> GT5 -> install)

# The child: pin itself to one logical processor, then either run a program (stdin from a file; its output hashed
# as it comes, on this same processor: a wrong hash is a wrong answer too) or a Python job in this same interpreter.
CHILD = r"""
import hashlib, os, sys, runpy, subprocess
cpu = int(sys.argv[1])
if os.name == "nt":
    import ctypes
    k = ctypes.windll.kernel32
    k.GetCurrentProcess.restype = ctypes.c_void_p
    k.SetProcessAffinityMask.argtypes = [ctypes.c_void_p, ctypes.c_size_t]
    if not k.SetProcessAffinityMask(k.GetCurrentProcess(), 1 << cpu):
        sys.exit(97)
else:
    os.sched_setaffinity(0, {cpu})
if sys.argv[2] == "--run":
    inp, out, cmd = sys.argv[3], sys.argv[4], sys.argv[5:]
    err = os.path.join(out, "err.txt")
    h = hashlib.sha256()
    with open(inp if inp != "-" else os.devnull, "rb") as i, open(err, "wb") as e:
        p = subprocess.Popen(cmd, stdin=i, stdout=subprocess.PIPE, stderr=e)
        for chunk in iter(lambda: p.stdout.read(1 << 20), b""):
            h.update(chunk)
        code = p.wait()
    if code:
        sys.stderr.write(open(err, "rb").read()[-4000:].decode("utf-8", "replace"))
        sys.exit(code)
    os.remove(err)
    open(os.path.join(out, "stdout.sha256"), "w").write(h.hexdigest())
    sys.exit(0)
sys.argv = sys.argv[2:]
runpy.run_path(sys.argv[0], run_name="__main__")
"""

# With no lift job on disk yet (a fresh install), a stand-in of the same kind of work: a pure-Python
# loop over objects with attribute reads, comparisons, list building and hashing.
SYNTHETIC = r"""
import hashlib, sys
class Ins:
    def __init__(self, addr, op, a, b):
        self.addr = addr; self.op = op; self.a = a; self.b = b
x = 0x2545F491
ins = []
for i in range(60000):
    x = (x * 1103515245 + 12345) & 0xFFFFFFFF
    ins.append(Ins(i * 4, x >> 26, (x >> 13) & 127, x & 127))
h = hashlib.sha256()
bounds = [(s, s + 2400) for s in range(0, 240000, 2000)]
for rnd in range(int(sys.argv[sys.argv.index("--loops") + 1])):
    for (s, e) in bounds:
        fn = [i for i in ins if s <= i.addr < e]
        acc = 0
        for idx, i in enumerate(fn):
            if i.op & 1:
                acc = (acc * 31 + i.a * i.b + idx) & 0xFFFFFFFFFFFF
            elif i.a < i.b:
                acc ^= i.addr << (i.op & 7)
        h.update(acc.to_bytes(8, "little"))
open(sys.argv[sys.argv.index("--output") + 1] + "/out.txt", "w").write(h.hexdigest())
"""


def lcg(x):
    return (x * 6364136223846793005 + 1442695040888963407) & 0xFFFFFFFFFFFFFFFF


# ---- the git job: git's packing over generated files ----------------------------------------------------------------
WORDS = ("static int uint32_t void return if else for while const struct ctx r3 r4 r5 r6 r7 r8 r9 r10 lr cr0 gpr fpr "
         "vr mem_read32 mem_write32 ppu_call spu_ls 0x00000000 0xFFFFFFFF 0x80000000 + - * / & | ^ << >> == != <= >= "
         "( ) { } ; , = -> . [ ] goto label_ case default break switch u64 i64 float double def self None True "
         "False import from yield lambda").split()


def git_files(mb):
    """mb megabytes of files like the ones a fetch brings (code and text with repeats, some binary), the same on
    every PC: the blobs' contents in order."""
    # a pool of lines, then files made of pool lines (some with a number changed) and runs of binary
    x = 0x9E3779B97F4A7C15
    pool = []
    for i in range(3000):
        x = lcg(x)
        toks = []
        y = x
        for _ in range(3 + (x >> 59) % 12):
            y = lcg(y)
            w = WORDS[(y >> 33) % len(WORDS)]
            if (y >> 61) == 0:
                w += "%X" % ((y >> 8) & 0xFFFFF)
            toks.append(w)
        pool.append(("    " * ((x >> 40) % 4) + " ".join(toks) + "\n").encode())
    files = []
    total = mb << 20
    n = 0
    f = 0
    while n < total:
        x = lcg(x ^ f)
        size = 6000 + (x >> 40) % 120000
        parts = []
        got = 0
        while got < size:
            x = lcg(x)
            k = x >> 60
            if k == 15:                       # a run of binary (tables, pictures)
                b = bytearray()
                y = x
                for _ in range(48):
                    y = lcg(y)
                    b += (y >> 32).to_bytes(4, "little")
                part = bytes(b)
            elif k < 3:                       # a line with a number changed
                part = pool[(x >> 20) % len(pool)].replace(b"r3", b"r%d" % ((x >> 8) % 32))
            else:
                part = pool[(x >> 20) % len(pool)]
            parts.append(part)
            got += len(part)
        files.append(b"".join(parts))
        n += got
        f += 1
    return files


def find_git():
    for g in (shutil.which("git"), str(BASE / "tools" / "git" / "cmd" / "git.exe")):
        if g and os.path.isfile(g):
            return g
    return None


def setup_git(tmp, mb):
    """A bare repository in tmp holding the generated files as one pack, stored whole (no compression, no deltas:
    the runs do all the compressing), and the list of their names for pack-objects. None when git isn't here."""
    git = find_git()
    if not git:
        return None
    repo = tmp / "g.git"
    env = dict(os.environ, GIT_TERMINAL_PROMPT="0")
    if subprocess.run([git, "init", "-q", "--bare", str(repo)], env=env, capture_output=True).returncode:
        return None
    stream = []
    names = []
    for i, data in enumerate(git_files(mb)):
        stream.append(b"blob\nmark :%d\ndata %d\n" % (i + 1, len(data)) + data + b"\n")
        names.append(hashlib.sha1(b"blob %d\0" % len(data) + data).hexdigest())
    r = subprocess.run([git, "-C", str(repo), "-c", "core.compression=0", "-c", "pack.compression=0",
                        "fast-import", "--quiet", "--big-file-threshold=1"], input=b"".join(stream), env=env,
                       capture_output=True)
    if r.returncode:
        raise RuntimeError("git fast-import: " + r.stderr.decode("utf-8", "replace").strip()[-200:])
    lst = tmp / "objs.txt"
    lst.write_text("".join(n + "\n" for n in names))
    # One thread and no deltas: the same bytes on every processor; level 6 is git's own.
    cmd = [git, "-C", str(repo), "-c", "pack.threads=1", "-c", "pack.compression=6", "pack-objects", "-q",
           "--window=0", "--no-reuse-object", "--stdout"]
    ver = subprocess.run([git, "--version"], capture_output=True, text=True).stdout.strip().replace("git version ", "")
    return {"name": "git", "mb": 150, "what": "git %s packs %d generated files (%d MB)" % (ver, len(names), mb),
            "argv": lambda out: ["--run", str(lst), str(out), *cmd]}


# ---- the compile job: the game's compiler over one fixed source ---------------------------------------------------
def c_source(nfunc=60):
    """A fixed C source with no headers (the compiler runs here without the Windows SDK's include paths)."""
    out = ["typedef unsigned int u32; typedef unsigned long long u64; typedef unsigned char u8;\n",
           "typedef struct { u32 gpr[32]; double fpr[32]; float v[32][4]; u64 lr, ctr; u8 mem[65536]; } ctx_t;\n"]
    out.extend("u64 fn_%d(ctx_t* c, u32 a, u32 b);\n" % f for f in range(nfunc))
    x = 12345
    for f in range(nfunc):
        x = lcg(x)
        out.append("u64 fn_%d(ctx_t* c, u32 a, u32 b) {\n    u64 acc = 0x%XULL;\n" % (f, x & 0xFFFFFFFFFFFF))
        for _ in range(6 + (x >> 60)):
            x = lcg(x)
            k = (x >> 33) % 6
            r1 = (x >> 10) % 32
            r2 = (x >> 20) % 32
            im = (x >> 40) & 0xFFFF
            if k == 0:
                out.append("    for (int i = 0; i < 64; i++) { c->gpr[(i + %d) & 31] += c->gpr[(i * 3 + %d) & 31] ^ (a + i * %d);"
                           " acc += c->gpr[i & 31]; }\n" % (r1, r2, im | 1))
            elif k == 1:
                out.append("    for (int i = 0; i < 32; i++) for (int j = 0; j < 4; j++) c->v[i][j] = c->v[i][j] * %d.5f"
                           " + c->v[(i + %d) & 31][j];\n" % (im % 7, r1))
            elif k == 2:
                out.append("    switch ((a ^ acc) & 7) { case 0: acc += %d; break; case 1: acc ^= (u64)b << %d; break;"
                           " case 2: acc *= %d; break; case 3: c->lr = acc; break; default: acc -= c->gpr[%d]; }\n"
                           % (im, r1 % 31, im | 1, r2))
            elif k == 3:
                out.append("    for (int i = 0; i < 1024; i++) c->mem[(a + i * %d) & 65535] = (u8)(c->mem[(b + i) & 65535]"
                           " + i + %d);\n" % (r1 | 1, im & 255))
            elif k == 4:
                out.append("    { double t = 0; for (int i = 0; i < 32; i++) t += c->fpr[i] * %d.25 - c->fpr[(i + %d) & 31];"
                           " acc += (u64)(long long)t; }\n" % (im % 13, r2))
            else:
                out.append("    if (a > %du) acc = fn_%d(c, a - %d, b + 1) + acc; else acc ^= %du;\n"
                           % (im, (f + 1) % nfunc, im + 1, im))
        out.append("    return acc;\n}\n")
    out.append("u64 run_all(ctx_t* c) { u64 s = 0;\n")
    out.extend("    s += fn_%d(c, %d, %d);\n" % (f, f * 7, f * 13) for f in range(nfunc))
    out.append("    return s; }\n")
    return "".join(out)


def find_clang():
    """The clang-cl the build uses: get-toolchain.ps1's (GT5_TOOLCHAIN, .gt5\\toolchain-path.txt, toolchain next to the
    install), else a Visual Studio's. None when there is none yet."""
    if os.name != "nt":
        return shutil.which("clang")
    cands = []
    if os.environ.get("GT5_TOOLCHAIN"):
        cands.append(Path(os.environ["GT5_TOOLCHAIN"]))
    rec = BASE / ".gt5" / "toolchain-path.txt"
    if rec.is_file():
        try:
            cands.append(Path(rec.read_bytes().decode("utf-8", "replace").strip().strip("\ufeff")))
        except Exception:
            pass
    cands.append(BASE / "tools" / "toolchain")
    cands.append(BASE.parent / "toolchain")
    for c in cands:
        exe = c / "llvm" / "bin" / "clang-cl.exe"
        if (c / "gt5-toolchain.txt").is_file() and exe.is_file():
            return str(exe)
    for pf in (os.environ.get("ProgramFiles", r"C:\Program Files"), os.environ.get("ProgramFiles(x86)", "")):
        if pf:
            for exe in sorted(glob.glob(os.path.join(pf, "Microsoft Visual Studio", "*", "*", "VC", "Tools", "Llvm",
                                                     "x64", "bin", "clang-cl.exe")), reverse=True):
                return exe
    return None


def setup_compile(tmp):
    cc = find_clang()
    if not cc:
        return None
    src = tmp / "t.c"
    src.write_text(c_source(), newline="\n")
    if os.name == "nt":
        flags = ["/nologo", "/c", "/O2", "/Brepro", "/Zl", "/GS-", "/arch:AVX2", "/w"]
        out_flag = lambda out: "/Fo" + str(out / "t.obj")
    else:
        flags = ["-c", "-O2", "-mavx2", "-w", "-ffreestanding"]
        out_flag = lambda out: "-o" + str(out / "t.obj")
    ver = subprocess.run([cc, "--version"], capture_output=True, text=True).stdout.split("\n")[0].strip()
    return {"name": "compile", "mb": 300, "what": "%s compiles one fixed source" % (ver or "the compiler"),
            "argv": lambda out: ["--run", "-", str(out), cc, *flags, out_flag(out), str(src)]}


# ---- the lift job: one of the lift's own Python jobs ------------------------------------------------------------------
def find_lift_job():
    """One of the lift's SPU jobs with the function list the lift made for it, or None."""
    # next to this script (GT5\scripts), or, for a copy of the script run from elsewhere, the GT5 folder
    # it was started in
    gt5 = next((g for g in (HERE.parent, Path.cwd())
                if (g.parent / "ps3recomp" / "tools" / "spu_lifter.py").is_file()), None)
    if gt5 is None:
        return None
    lifter = gt5.parent / "ps3recomp" / "tools" / "spu_lifter.py"
    best = None
    for dump in sorted((gt5 / "analysis" / "spu_miss").glob("spujob_*.bin")):
        fp = dump.name.split("_")[1][:8].upper()
        funcs = gt5 / "spu" / "jobs" / f"j{fp}_funcs.json"
        if funcs.is_file() and (best is None or dump.stat().st_size > best[0].stat().st_size):
            best = (dump, funcs, fp)
    if not best:
        return None
    dump, funcs, fp = best
    return [str(lifter), str(dump), "--base", "0x0", "--functions", str(funcs),
            "--symbol-prefix", f"gt5_j{fp}", "--source-name", "spu_recomp.c"], dump.name


def setup_lift(tmp, synthetic, loops):
    job = None if synthetic else find_lift_job()
    if job:
        argv, what = job
        return {"name": "lift", "mb": 400, "what": "the lift's job " + what,
                "argv": lambda out: [*argv, "--output", str(out)]}
    syn = tmp / "job.py"
    syn.write_text(SYNTHETIC)
    return {"name": "lift", "mb": 80, "what": "a stand-in of the lift's Python work (no lift job on disk yet)",
            "argv": lambda out: [str(syn), "--loops", str(loops), "--output", str(out)]}


# ---- this PC ----------------------------------------------------------------------------------------------------------
def cores(n):
    """The logical processors 0..n-1 by physical core: [[0, 1], [2, 3], ..., [16], [17], ...]. One processor a core
    when the layout can't be read."""
    got = []
    try:
        if os.name == "nt":
            k = ctypes.windll.kernel32
            size = ctypes.c_ulong(0)
            k.GetLogicalProcessorInformationEx(0, None, ctypes.byref(size))   # RelationProcessorCore
            buf = ctypes.create_string_buffer(size.value)
            if k.GetLogicalProcessorInformationEx(0, buf, ctypes.byref(size)):
                raw = buf.raw[:size.value]
                o = 0
                while o + 8 <= len(raw):
                    rel = int.from_bytes(raw[o:o + 4], "little")
                    rec = int.from_bytes(raw[o + 4:o + 8], "little")
                    if rec <= 0:
                        break
                    if rel == 0 and int.from_bytes(raw[o + 30:o + 32], "little") >= 1:
                        mask = int.from_bytes(raw[o + 32:o + 40], "little")
                        group = int.from_bytes(raw[o + 40:o + 42], "little")
                        if group == 0:
                            got.append([i for i in range(64) if mask >> i & 1 and i < n])
                    o += rec
        else:
            seen = set()
            for c in range(n):
                p = "/sys/devices/system/cpu/cpu%d/topology/thread_siblings_list" % c
                if c in seen or not os.path.isfile(p):
                    continue
                sib = []
                for part in open(p).read().strip().split(","):
                    a, _, b = part.partition("-")
                    sib.extend(range(int(a), int(b or a) + 1))
                sib = sorted(s for s in sib if s < n)
                seen.update(sib)
                got.append(sib)
    except Exception:
        got = []
    got = [g for g in got if g]
    covered = {c for g in got for c in g}
    if covered != set(range(n)):
        return [[c] for c in range(n)]
    return sorted(got)


def free_memory_mb():
    try:
        if os.name == "nt":
            class MS(ctypes.Structure):
                _fields_ = [("len", ctypes.c_ulong), ("load", ctypes.c_ulong), ("total", ctypes.c_ulonglong),
                            ("avail", ctypes.c_ulonglong), ("tp", ctypes.c_ulonglong), ("ap", ctypes.c_ulonglong),
                            ("tv", ctypes.c_ulonglong), ("av", ctypes.c_ulonglong), ("ae", ctypes.c_ulonglong)]
            m = MS()
            m.len = ctypes.sizeof(m)
            if ctypes.windll.kernel32.GlobalMemoryStatusEx(ctypes.byref(m)):
                return m.avail >> 20
        else:
            return (os.sysconf("SC_AVPHYS_PAGES") * os.sysconf("SC_PAGE_SIZE")) >> 20
    except Exception:
        pass
    return 4096


def processor_name():
    try:
        if os.name == "nt":
            return subprocess.run(["powershell", "-NoProfile", "-Command", "(Get-CimInstance Win32_Processor).Name"],
                                  capture_output=True, text=True, timeout=30).stdout.strip()
        return next((l.split(":", 1)[1].strip() for l in open("/proc/cpuinfo") if l.startswith("model name")), "")
    except Exception:
        return ""


def digest(folder):
    h = hashlib.sha256()
    for p in sorted(Path(folder).rglob("*")):
        if p.is_file():
            h.update(p.name.encode())
            h.update(p.read_bytes())
    return h.hexdigest()


def batches(core_list, together, shift):
    """Groups of whole cores, up to `together` logical processors each (a core alone when it has more), starting
    `shift` cores along, so each round has different neighbours when not all run at once."""
    if core_list:
        shift %= len(core_list)
        core_list = core_list[shift:] + core_list[:shift]
    out, cur = [], []
    for c in core_list:
        if cur and len(cur) + len(c) > together:
            out.append(cur)
            cur = []
        cur = cur + c
    if cur:
        out.append(cur)
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--rounds", type=int, default=4, help="runs of the git job on each processor (default 4)")
    ap.add_argument("--rounds-other", type=int, default=1, help="runs of the other jobs on each processor (default 1)")
    ap.add_argument("--together", type=int, default=0, help="processors busy at the same time (default: all, as far"
                                                            " as free memory allows)")
    ap.add_argument("--cpus", default="", help="only these logical processors, e.g. 0,1,2")
    ap.add_argument("--jobs", default="git,compile,lift", help="which jobs (default git,compile,lift)")
    ap.add_argument("--git-mb", type=int, default=64, help="size of the git job's files in MB (default 64)")
    ap.add_argument("--lift-loops", type=int, default=4, help="length of the lift stand-in (default 4)")
    ap.add_argument("--json", default="", help="also write the result here")
    ap.add_argument("--synthetic", action="store_true", help="use the stand-in job even when a lift job is there")
    ap.add_argument("--list-jobs", action="store_true", help="only say which jobs can run here now")
    a = ap.parse_args()
    if a.list_jobs:
        print(" ".join(j for j, ok in (("git", find_git()), ("compile", find_clang()), ("lift", True)) if ok))
        return 0

    n = os.cpu_count() or 1
    if n > 64 and os.name == "nt":
        n = 64          # one processor group; enough to say whether this PC calculates correctly
    want_cpus = [int(c) for c in a.cpus.split(",") if c.strip()] if a.cpus else list(range(n))
    layout = cores(n)
    core_list = [[c for c in g if c in want_cpus] for g in layout]
    core_list = [g for g in core_list if g]
    cpus = [c for g in core_list for c in g]
    want = [j.strip() for j in a.jobs.split(",") if j.strip()]
    tmp = Path(tempfile.mkdtemp(prefix="gt5_pc_check_"))
    child = tmp / "child.py"
    child.write_text(CHILD)
    jobs = []
    skipped = []
    errored = []
    for name in want:
        try:
            j = (setup_git(tmp, a.git_mb) if name == "git" else setup_compile(tmp) if name == "compile"
                 else setup_lift(tmp, a.synthetic, a.lift_loops) if name == "lift" else None)
        except Exception as e:      # a job that can't be set up here is left out, never the whole check
            skipped.append("%s (%s)" % (name, str(e)[:200]))
            errored.append(name)
            continue
        if j:
            j["rounds"] = a.rounds if name == "git" else a.rounds_other
            jobs.append(j)
        else:
            skipped.append(name + (" (no git here)" if name == "git" else " (no compiler here yet)" if name == "compile" else ""))
    jobs = [j for j in jobs if j["rounds"] > 0]
    if not jobs:
        print("The check could not run: none of its jobs can run here (%s)." % ", ".join(skipped))
        shutil.rmtree(tmp, ignore_errors=True)
        return 2

    name = processor_name()
    free = free_memory_mb()
    print(f"Processor: {name or 'unknown'}, {n} logical processors in {len(layout)} cores; Python {sys.version.split()[0]}")
    for j in jobs:
        # all processors at once unless free memory says fewer (half of what is free, for this job's runs)
        j["together"] = max(2, min(a.together or len(cpus), (free // 2) // j["mb"]))
        print(f"Job {j['name']}: {j['what']}; {j['rounds']} run(s) on each processor, {j['together']} at a time")
    if skipped:
        print("Left out: " + ", ".join(skipped))

    runs = {(j["name"], c): [] for j in jobs for c in cpus}   # -> list of (exit code, digest or "", last error line)
    t0 = time.time()
    seq = 0
    for j in jobs:
        for rnd in range(j["rounds"]):
            for group in batches(core_list, j["together"], rnd * max(1, len(core_list) // max(1, j["rounds"]))):
                procs = []
                for c in group:
                    seq += 1
                    out = tmp / f"o{seq}"
                    out.mkdir()
                    p = subprocess.Popen([sys.executable, "-I", str(child), str(c), *j["argv"](out)],
                                         stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True,
                                         encoding="utf-8", errors="replace")
                    procs.append((c, p, out))
                for c, p, out in procs:
                    try:
                        _, err = p.communicate(timeout=600)
                    except subprocess.TimeoutExpired:
                        p.kill()
                        _, err = p.communicate()
                    last = next((l for l in reversed((err or "").splitlines()) if l.strip()), "")
                    runs[(j["name"], c)].append((p.returncode, digest(out) if p.returncode == 0 else "", last.strip()[:160]))
                    shutil.rmtree(out, ignore_errors=True)
            print(f"  {j['name']}: round {rnd + 1} of {j['rounds']} done ({time.time() - t0:.0f} s)", flush=True)
    shutil.rmtree(tmp, ignore_errors=True)

    if all(code == 97 for r in runs.values() for code, _, _ in r):
        print("The check could not pin its runs to processors on this system.")
        return 2
    # Per job, the answer most runs gave is the right one; a job without such an answer says nothing.
    bad = {}            # cpu -> [errors, different results, first error, {job: "wrong of runs"}]
    total = 0
    unsure = []
    for j in jobs:
        counts = {}
        for c in cpus:
            for code, d, _ in runs[(j["name"], c)]:
                total += 1
                if code == 0:
                    counts[d] = counts.get(d, 0) + 1
        if not counts:
            first = next((e for c in cpus for _, _, e in runs[(j["name"], c)] if e), "(none)")
            unsure.append("%s: no run finished (%s)" % (j["name"], first))
            continue
        good = max(counts, key=counts.get)
        if counts[good] * 2 <= sum(counts.values()):
            unsure.append("%s: no answer most runs agree on" % j["name"])
            continue
        for c in cpus:
            r = runs[(j["name"], c)]
            errs = [e or f"exit code {code}" for code, d, e in r if code != 0]
            diff = sum(1 for code, d, _ in r if code == 0 and d != good)
            if errs or diff:
                b = bad.setdefault(c, [0, 0, "", {}])
                b[0] += len(errs)
                b[1] += diff
                if not b[2]:
                    b[2] = "%s: %s" % (j["name"], errs[0] if errs else "a different result, with no error")
                b[3][j["name"]] = "%d of %d" % (len(errs) + diff, len(r))
    # Left out: the whole core of each processor that went wrong.
    leave = sorted({s for c in bad for g in layout if c in g for s in g})
    print()
    for u in unsure:
        print("Could not judge " + u)
    if not bad:
        print(f"RESULT: all {total} runs gave the same answer. No wrong calculation was seen.")
    else:
        wrong = sum(b[0] + b[1] for b in bad.values())
        print(f"RESULT: {wrong} of {total} runs went wrong, on {len(bad)} of {len(cpus)} logical processors:")
        for c in sorted(bad):
            e, d, first, per = bad[c]
            print(f"  processor {c:2d}: {e} stopped with an error, {d} gave a different result"
                  f" ({', '.join(f'{k} {v}' for k, v in per.items())})   e.g. {first}")
        print("The same program with the same input must always give the same answer, so this is the")
        print("processor (or memory) calculating wrongly, not the game's tools.")
        print("To leave out (each one's whole core): " + ", ".join(str(c) for c in leave))
    print(f"({time.time() - t0:.0f} s)")
    if a.json:
        # "jobs": the ones run, and the ones that were there but could not be set up (so a kept result isn't
        # taken as missing them: pc-check.ps1 checks again when a job missing from it can run)
        json.dump({"processor": name, "logical": n, "jobs": [j["name"] for j in jobs] + errored,
                   "job_text": [j["what"] for j in jobs], "rounds": {j["name"]: j["rounds"] for j in jobs},
                   "together": {j["name"]: j["together"] for j in jobs}, "total": total,
                   "seconds": round(time.time() - t0), "unsure": unsure, "cores": layout,
                   "bad": {str(c): [b[0], b[1], b[2], b[3]] for c, b in bad.items()}, "leave_out": leave},
                  open(a.json, "w"), indent=1)
    if not bad and len(unsure) == len(jobs):
        return 2
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
