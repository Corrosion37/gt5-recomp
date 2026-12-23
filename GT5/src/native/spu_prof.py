#!/usr/bin/env python3
"""spu_prof.py -- how often each branch of the busiest SPU jobs' code runs, for the compiler.

  spu_prof.py <spu_prof.txt> <folder> <image>...     writes <folder>/<image>.<contents>.profdata for the images the
                                                     table has and prints the names (cmake/spu_prof.cmake)
  spu_prof.py --pack <spu_prof.txt> <file>...        makes the table from `llvm-profdata merge -text` files, one an
                                                     image, named <image>.txt

A compiler that knows which way a branch nearly always goes keeps that way short, puts the rest aside and copies small
functions into the places that call them most: up to 12 % less time a job on the recorded jobs, with the same
results. clang reads such counts from a profile (-fprofile-instr-use=<file>). spu_prof.txt holds them, counted in
recorded jobs; there is no code in it, only names (a function's address), clang's hash of the function's shape and the
numbers. clang leaves a record alone whose hash is not its function's, so a lifted file that came out differently
compiles as without a profile, function by function.

The profile is written here and not with llvm-profdata, which many Linux systems do not install with clang: format
version 7, which clang reads since version 12. Whether this compiler takes it is tried when the build is configured.

The table: `image <name>`, then a line a function: name (`@`: gt5_<image>_, `%`: spu_recomp.c:), hash, counters
(`n*k`: k times n). A job's image in another game version has its own part, with the counts of the 1.00 functions that
are the same there.
"""
import hashlib
import re
import struct
import sys
from pathlib import Path

CUTOFFS = (10000, 100000, 200000, 300000, 400000, 500000, 600000, 700000, 800000, 900000, 950000, 990000, 999000,
           999900, 999990, 999999)


def profdata(recs):
    """[(name, hash, counters)] as an indexed profile (llvm/ProfileData/InstrProf*.h: magic, version, hash type,
    where the hash table is; a summary; the table: buckets of records, then where each bucket is)"""
    every = sorted((c for _, _, v in recs for c in v), reverse=True)
    total, rows, seen, at = sum(every), [], 0, 0
    for cut in CUTOFFS:
        want = total * cut // 1000000
        while at < len(every) and seen < want:
            seen += every[at]
            at += 1
        rows.append((cut, every[at - 1] if at else 0, at))
    summary = struct.pack("<8Q", 6, len(rows), len(recs), len(every), max(v[0] for _, _, v in recs), max(every),
                          max([0] + [c for _, _, v in recs for c in v[1:]]), total)
    summary += b"".join(struct.pack("<3Q", *r) for r in rows)
    size = 1
    while len(recs) > 2 and size < len(recs) * 4 // 3 + 1:
        size *= 2
    buckets = [[] for _ in range(size)]
    for name, h, v in recs:
        key = name.encode("latin-1")
        k = struct.unpack("<Q", hashlib.md5(key).digest()[:8])[0]
        data = struct.pack("<2Q%dQ2I" % len(v), h, len(v), *v, 8, 0)
        buckets[k & (size - 1)].append(struct.pack("<3Q", k, len(key), len(data)) + key + data)
    body, where, pos = [], [], 40 + len(summary)
    for b in buckets:
        where.append(pos if b else 0)
        if b:
            s = struct.pack("<H", len(b)) + b"".join(b)
            body.append(s)
            pos += len(s)
    pad = -pos % 8
    head = struct.pack("<5Q", 0x8169666F72706CFF, 7, 0, 0, pos + pad)
    return head + summary + b"".join(body) + bytes(pad) + struct.pack("<2Q%dQ" % size, size, len(recs), *where)


def table(path):
    """{image: [(name, hash, counters)]}"""
    images, cur, img = {}, None, ""
    for line in open(path, encoding="latin-1"):
        f = line.split()
        if not f or line[0] == "#":
            continue
        if f[0] == "image":
            img = f[1]
            cur = images.setdefault(img, [])
            continue
        v = []
        for t in f[2:]:
            n, _, k = t.partition("*")
            v += [int(n)] * int(k or 1)
        n = f[0]
        n = {"@": "gt5_%s_" % img, "%": "spu_recomp.c:"}[n[0]] + n[1:] if n[0] in "@%" else n
        cur.append((n, int(f[1], 16), v))
    return images


def pack(out, files):
    lines = ["# spu_prof.txt -- how often each branch of the busiest SPU jobs' code ran in recorded jobs, for the compiler",
             "# (spu_prof.py says what it is, how it is used and how it is written)."]
    for p in map(Path, files):
        recs = []
        for part in re.split(r"\n\s*\n", "\n".join(s for s in p.read_text(encoding="latin-1").splitlines()
                                                    if s[:1] not in ("#", ":"))):
            f = part.split()
            if len(f) > 3:
                recs.append((f[0], int(f[1]), [int(x) for x in f[3:3 + int(f[2])]]))
        lines.append("image " + p.stem)               # (never round the counts: clang takes a branch's other side
        #                                               as the difference of two of them)
        for n, h, v in sorted(recs):
            t, i = [], 0
            while i < len(v):
                k = 1
                while i + k < len(v) and v[i + k] == v[i]:
                    k += 1
                t.append("%d*%d" % (v[i], k) if k > 2 else " ".join(["%d" % v[i]] * k))
                i += k
            for short, long in (("@", "gt5_%s_" % p.stem), ("%", "spu_recomp.c:")):
                if n.startswith(long):
                    n = short + n[len(long):]
            lines.append("%s %x %s" % (n, h, " ".join(t)))
    Path(out).write_bytes(("\n".join(lines) + "\n").encode("latin-1"))


def main(a):
    if a[:1] == ["--pack"] and len(a) > 2:
        pack(a[1], a[2:])
        return 0
    if len(a) < 3:
        print(__doc__)
        return 2
    images, out, done = table(a[0]), Path(a[1]), []
    out.mkdir(parents=True, exist_ok=True)
    for img in a[2:]:
        if not images.get(img):
            continue
        b = profdata(images[img])
        p = out / ("%s.%s.profdata" % (img, hashlib.sha1(b).hexdigest()[:10]))
        for old in out.glob(img + ".*.profdata"):
            if old != p:
                old.unlink()
        if not p.exists() or p.read_bytes() != b:
            p.write_bytes(b)
        done.append(p.name)
    print(";".join(done))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
