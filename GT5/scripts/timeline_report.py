#!/usr/bin/env python3
"""timeline_report.py -- draws the [tl] lines of a log (src/gt5_timeline.cpp) again: who held a frame up.

    python scripts/timeline_report.py logs/play.err [--ms 0.25] [--strips]

For each recording: what the drawing, the SPU jobs and the game's own thread did at the same time; for each place where the
drawing stood still, how long, and which job ended just before it went on; the same for the game's thread; and per program,
how long its jobs ran while the drawing or the game's thread waited. --strips adds one line per thread and frame, a
character for every --ms.
"""
import collections
import re
import sys

UNIT = 0.01     # ms, the lines' unit
ENTRY = re.compile(r"^([a-z](?:\d+_)?)([A-Z](?:\d+_)?)(-?\d*)\.(\d+)(?::([0-9a-f]+))?$|^(-?\d*)\.(\d+)(.*)$")


def recordings(path):
    """[(first line, {name: [(start ms, end ms, mark, list, rest)]}, {letter: address})]"""
    out, cur = [], None
    for raw in open(path, encoding="utf-8", errors="replace"):
        at = raw.find("[tl] ")
        if at < 0:
            continue
        line = raw[at + 5:].rstrip()
        if re.match(r"[\d.]+ ms at ", line):
            cur = (line, collections.defaultdict(list), {})
            out.append(cur)
            pos = collections.defaultdict(int)
            continue
        if cur is None:
            continue
        if line.startswith("programs:"):
            cur[2].update((k, v) for k, v in re.findall(r"(\w+)=([0-9A-F]{8})", line))
            continue
        name, _, rest = line.partition(":")
        for e in rest.split():
            m = ENTRY.match(e)
            if not m:
                continue        # a line another thread wrote into
            job = m.group(1) is not None
            gap, dur = (m.group(3), m.group(4)) if job else (m.group(6), m.group(7))
            t0 = pos[name] + (int(gap) if gap not in ("", "-") else 0)
            pos[name] = t0 + int(dur)
            cur[1][name].append((t0 * UNIT, pos[name] * UNIT, m.group(1) or "", m.group(2) or "", m.group(5) if job else m.group(8)))
    return out


def union(spans):
    out = []
    for a, b in sorted(spans):
        if out and a <= out[-1][1]:
            out[-1][1] = max(out[-1][1], b)
        else:
            out.append([a, b])
    return out


def overlap(spans, a, b):
    return sum(max(0.0, min(b, y) - max(a, x)) for x, y in spans if x < b and y > a)


def report(rec, step, strips):
    head, rows, names = rec
    total = float(head.split()[0])
    prog = lambda k: "w" + names[k] if k in names else k
    workers = sorted((k for k in rows if re.match(r"job\d+$", k)), key=lambda k: int(k[3:]))
    jobs = [(a, b, prog(k), prog(l)[1:], w) for w in workers for a, b, k, l, _ in rows[w]]
    walk = rows.get("walk", [])
    busy = union([(a, b) for a, b, *_ in walk])
    if walk and "over the edges" not in head:       # before test build 52 a pass that ran at an edge wasn't in the recording
        first, last = busy[0][0], busy[-1][1]
        busy = [[0.0, max(first, busy[0][1])]] + busy[1:] if len(busy) > 1 else [[0.0, total]]
        busy[-1][1] = total
        if first + total - last >= 1.0:
            print(f"\n(an older recording: the first {first:.1f} and the last {total - last:.1f} ms of the drawing are missing, counted as working)")
    waits = [(a, b, r) for a, b, _, _, r in rows.get("ppu", [])]
    asleep = union([(a, b) for a, b, _ in waits])
    print(f"\n{head}")
    if not walk and not jobs:
        print("  nothing in it")
        return
    # at the same time, sampled every 20 us
    seen = collections.Counter()
    n = max(1, int(total / 0.02))
    marks = sorted([(a, 1) for a, b, *_ in jobs] + [(b, -1) for a, b, *_ in jobs])
    i = running = 0
    for s in range(n):
        t = s * 0.02
        while i < len(marks) and marks[i][0] <= t:
            running += marks[i][1]
            i += 1
        seen[(any(a <= t < b for a, b in busy), min(running, 6), any(a <= t < b for a, b in asleep))] += 1
    print("  % of the time       jobs running at once:   0     1     2     3     4     5     6")
    for d in (True, False):
        for z in (False, True):
            r = [100.0 * seen[(d, k, z)] / n for k in range(7)]
            if sum(r) >= 0.5:
                print(f"  drawing {'works' if d else 'waits'}, game {'waits' if z else 'works'} {sum(r):5.1f} %       " + " ".join(f"{x:5.1f}" for x in r))
    flips = [a for a, *_ in rows.get("flip", [])]
    if len(flips) > 1:
        print("  frames (ms):", " ".join(f"{b - a:.1f}" for a, b in zip(flips, flips[1:])))

    def held(title, gaps):
        gaps = [g for g in gaps if g[1] - g[0] >= 0.1]
        if not gaps:
            return
        by, ran = collections.defaultdict(lambda: [0, 0.0]), collections.Counter()
        for a, b, why in gaps:
            ended = [(e, p, l) for s, e, p, l, _ in jobs if a < e <= b + 0.05]
            last = max(ended) if ended else None
            key = (why, f"{last[1]} of list {last[2]}" if last and b - last[0] <= 0.25 else "no job")
            by[key][0] += 1
            by[key][1] += b - a
            for s, e, p, _, _ in jobs:
                o = min(b, e) - max(a, s)
                if o > 0:
                    ran[p] += o
        print(f"  {title}: {sum(b - a for a, b, _ in gaps):.1f} ms in {len(gaps)} waits of 0.1 ms and more; went on after:")
        for (why, who), (c, ms) in sorted(by.items(), key=lambda x: -x[1][1])[:10]:
            print(f"    {ms:6.2f} ms {c:3} x  {why:14} {who}")
        print("    jobs that ran meanwhile (ms):", ", ".join(f"{p} {ms:.1f}" for p, ms in ran.most_common(8)))

    word = {"p": "a jump to itself", "d": "nothing written", "s": "a label"}
    gaps = []
    for (a, b, _, _, r), nxt in zip(walk, walk[1:]):
        if gaps and nxt[0] <= b:
            continue
        gaps.append((b, nxt[0], word.get(r, r)))
    held("the drawing waited", gaps)
    held("the game's thread waited", waits)
    per = collections.defaultdict(lambda: [0, 0.0, 0.0, 0.0])
    for a, b, p, _, _ in jobs:
        x = per[p]
        x[0] += 1
        x[1] += b - a
        x[2] = max(x[2], b - a)
        x[3] += (b - a) - overlap(busy, a, b)
    if per:
        print("  program      jobs  ms in all  longest  while the drawing waited")
        for p, (c, ms, top, alone) in sorted(per.items(), key=lambda x: -x[1][1]):
            print(f"  {p:10} {c:6} {ms:10.2f} {top:8.2f} {alone:10.2f}")
    card = [(a, b, {"g": "the card to finish something", "r": "the thread that makes the driver's calls", "v": "the screen",
                    "q": "the thread that converts the vertices", "p": "its place in time"}.get(r[:1], r) + (f" (line {r[2:]})" if r[1:2] == ":" else ""))
            for a, b, _, _, r in rows.get("card", [])]
    if card:
        by = collections.Counter()
        for a, b, why in card:
            by[why] += b - a
        print("  inside its passes the drawing waited for:", ", ".join(f"{why} {ms:.1f} ms" for why, ms in by.most_common()))
    if strips:
        cuts = [0.0] + [f for f in flips if 0 < f < total] + [total]
        for a, b in zip(cuts, cuts[1:]):
            print(f"  {a:.1f}-{b:.1f} ms, {step} ms a character")
            for name in ["walk", "card"] + workers + ["chain", "ppu"]:
                if not rows.get(name):
                    continue
                s = ""
                t = a
                while t < b:
                    best, who = 0.0, "."
                    for x, y, k, _, r in rows[name]:
                        o = min(t + step, y) - max(t, x)
                        if o > best:
                            best, who = o, k[0] if k else {"walk": "#", "ppu": "-"}.get(name, "#")
                    s += who if best >= step * 0.3 else "."
                    t += step
                print(f"    {name:6} {s}")


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    step = 0.25
    if "--ms" in sys.argv:
        v = sys.argv[sys.argv.index("--ms") + 1]
        step = float(v)
        args.remove(v)
    if len(args) != 1:
        sys.exit(__doc__)
    recs = recordings(args[0])
    print(f"{len(recs)} recording(s) in {args[0]}")
    for r in recs:
        report(r, step, "--strips" in sys.argv)


if __name__ == "__main__":
    main()
