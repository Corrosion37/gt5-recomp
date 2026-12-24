"""settings_check.py: fails (exit 1) when the settings and the code have drifted apart.

  1. A switch is in the code (read by the game or the runtime, the launcher, play.bat, the build scripts) but in
     neither GT5/config/settings.toml nor GT5/config/settings_known.txt.
     Fix: put it in settings.toml (place = "none" when no player needs it) or, for a tester's switch, in settings_known.txt.
  2. A key in settings_known.txt or settings.toml is no longer found anywhere: take it out.
  3. A key is in both files: settings.toml wins, take it out of settings_known.txt.
  4. A file made from settings.toml is out of step with it (settings_gen.py --check).

settings_known.txt is the list of the testers' switches: read by the code, in no menu, not in docs/SETTINGS.md's tables.
  settings_check.py                 the check (run before shipping; takes a few seconds)
  settings_check.py --write-known   rewrite settings_known.txt from what the code has now (only when every new
                                    switch it would add is meant to be there: read the diff)
Needs the runtime checkout next to the dev tree (see settings_inventory.py --runtime) and Python 3.11 or newer."""
import argparse, os, re, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import settings_inventory as inv   # noqa: E402
import settings_gen as gen         # noqa: E402

KNOWN = os.path.join(inv.DEV, "GT5", "config", "settings_known.txt")
SECTIONS = [("player", "player: a launcher or F1 row, not yet in settings.toml"),
            ("documented", "documented in share_docs/README.md, no row"),
            ("code only", "code only: read by the game, the runtime or a script; nowhere a player sees it")]


def read_known(path=KNOWN):
    keys = {}
    if not os.path.exists(path):
        return keys
    for n, line in enumerate(open(path, encoding="utf-8"), 1):
        k = line.split("#", 1)[0].strip()
        if k:
            if k in keys:
                print("settings_known.txt:%d: %s is listed twice" % (n, k))
            keys[k] = n
    return keys


def write_known(found, reg_keys, path=KNOWN):
    L = ["# settings_known.txt: the testers' switches of GT5 Recomp, those that are not in settings.toml. One key per line.",
         "# GT5/scripts/settings_check.py fails when the code has a switch that is in neither file, and when a key",
         "# here is no longer found anywhere. settings_check.py --write-known rewrites it from the code (read the diff",
         "# before committing).",
         "# The sections follow settings_inventory.py's visibility; a key's facts are in its INVENTORY.md / json."]
    for vis, title in SECTIONS:
        ks = sorted(k for k, v in found.items() if v["visibility"] == vis and k not in reg_keys)
        L += ["", "# ---- %s (%d) ----" % (title, len(ks))] + ks
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(L) + "\n")
    return path


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--runtime")
    ap.add_argument("--playbat")
    ap.add_argument("--write-known", action="store_true")
    a = ap.parse_args()
    try:
        reg = gen.load()
        differ = gen.run(reg, write=False, runtime=a.runtime)
    except gen.RegistryError as e:
        print("settings_check: settings.toml: " + str(e))
        return 1
    reg_keys = set(reg["key"])
    found, _, meta = inv.collect(a.runtime, a.playbat)
    if a.write_known:
        print("wrote " + write_known(found, reg_keys))
    known = read_known()
    shipped_bat = os.path.abspath(meta["sources"]["play.bat"]).lower() == os.path.abspath(os.path.join(inv.DEV, "share_docs", "GT5", "play.bat")).lower()
    errors, notes = [], []
    for d in differ:
        errors.append("out of step with settings.toml: %s (run GT5/scripts/settings_gen.py)" % d)
    for k in sorted(found):
        if k not in reg_keys and k not in known:
            v = found[k]
            where = next((r["at"] for r in v.get("reads", [])), None) or v["visibility"]
            errors.append("%s: in the code (%s) but in neither settings.toml nor settings_known.txt" % (k, where))
    for k in sorted(known):
        if k in reg_keys:
            errors.append("%s: in settings.toml and settings_known.txt (line %d): take it out of settings_known.txt" % (k, known[k]))
        elif k not in found:
            msg = "%s: settings_known.txt line %d, but no longer found anywhere: take it out" % (k, known[k])
            # without the shipped play.bat (share_docs/GT5/play.bat) its keys can't be seen: say so, don't fail
            (errors if shipped_bat else notes).append(msg)
    for k in sorted(reg_keys - set(found)):
        errors.append("%s: in settings.toml but not found anywhere in the code" % k)
    for n in notes:
        print("note: " + n)
    for e in errors:
        print("FAIL: " + e)
    print("settings_check: %d switches, %d in settings.toml, %d in settings_known.txt: %s"
          % (len(found), len(reg_keys), len(known), "%d problem(s)" % len(errors) if errors else "all accounted for"))
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
