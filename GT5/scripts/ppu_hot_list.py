#!/usr/bin/env python3
"""Make ppu_hot.txt: which functions of the game a race keeps busy, for ppu_opt.py to place side by side.

    ppu_hot_list.py <profile.json> <generated folder of the same game version> [output] [--also <pairs.json> <folder>]...

The profile is {"leaf": {"func_XXXXXXXX": samples}, "pair": [[callee, caller, thread, samples], ...]}, as the sampling
profiler's script writes it. Functions are told by their machine code (ppu_opt.Busy), so the list holds nothing of the
game and serves its other versions too. Three groups, by time per byte: the first half of all samples, up to four
fifths, the rest.

--also: another version of the game that was compiled anew, so that its machine code differs: {"address here": "address
there"} for the functions that are the same source. They get their own lines, with the same group.
"""
import collections
import json
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ppu_opt  # noqa: E402


def functions(gdir):
    """(the reader of this folder's machine code, {function: where the next one starts})"""
    starts = set()
    for f in os.listdir(gdir):
        if re.fullmatch(r"ppu_recomp_\d+\.cpp", f):
            with open(os.path.join(gdir, f), encoding="latin-1") as h:
                starts |= {int(x, 16) for x in re.findall(r"^void func_([0-9A-F]{8})\(ppu_context\* ctx\) \{", h.read(), re.M)}
    starts = sorted(starts)
    return ppu_opt.Busy(gdir), dict(zip(starts, starts[1:]))


def main():
    args, also = sys.argv[1:], []
    while "--also" in args:
        i = args.index("--also")
        also.append(args[i + 1:i + 3])
        del args[i:i + 3]
    prof, gdir = args[:2]
    out = args[2] if len(args) > 2 else os.path.join(ppu_opt.HERE, "ppu_hot.txt")
    j = json.load(open(prof, encoding="utf-8"))
    w = collections.Counter({int(k[5:], 16): v for k, v in j["leaf"].items() if re.fullmatch(r"func_[0-9A-F]{8}", k)})
    for callee, caller, _, n in j["pair"]:
        if re.fullmatch(r"func_[0-9A-F]{8}", caller):
            w[int(caller[5:], 16)] += n
    know, end = functions(gdir)
    seen, group, of, lost = collections.Counter(), {}, {}, 0
    for a in sorted(w):
        c = know.code(a, end[a]) if a in end else ()
        if len(c) < 4:                      # too short to be told from others
            lost += w[a]
            continue
        k = (len(c), know.key(c))
        seen[k] += w[a]
        of[a] = k
    total, acc = sum(seen.values()), 0
    with open(out, "w", encoding="ascii", newline="\n") as f:
        f.write("# The functions of the game a race keeps busy (scripts/ppu_hot_list.py): length in words, hash of the machine\n"
                "# code, group. ppu_opt.py finds them in any version of the game and places them side by side.\n")
        for k in sorted(seen, key=lambda k: (-seen[k] / min(k[0], 120), k)):
            group[k] = 0 if acc < total * 0.5 else 1 if acc < total * 0.8 else 2
            f.write("%d %s %d\n" % (k + (group[k],)))
            acc += seen[k]
        for pairs, folder in also:
            there, tend = functions(folder)
            more = {}
            for a, b in json.load(open(pairs, encoding="utf-8")).items():
                a, b = int(a, 16), int(b, 16)
                c = there.code(b, tend[b]) if a in of and b in tend else ()
                if len(c) >= 4:
                    k = (len(c), there.key(c))
                    if k not in group:
                        more[k] = min(more.get(k, 2), group[of[a]])
            group.update(more)
            for k in sorted(more, key=lambda k: (more[k], k)):
                f.write("%d %s %d\n" % (k + (more[k],)))
            print("%s: %d more" % (folder, len(more)))
    print("%d functions, %.1f %% of the samples left out as too short" % (len(seen), 100 * lost / max(1, total + lost)))


if __name__ == "__main__":
    main()
