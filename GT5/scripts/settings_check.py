"""settings_check.py: fails (exit 1) when the settings and the code have drifted apart.

  1. A switch is in the code (read by the game or the runtime, a launcher or F1 row, the launcher's key list,
     play.bat, the build scripts) but in neither GT5/config/settings.toml nor GT5/config/settings_known.txt.
     Fix: put it in settings.toml (a row a player sees) or, for now, in settings_known.txt.
  2. A key in settings_known.txt or settings.toml is no longer found anywhere: take it out.
  3. A key is in both files: settings.toml wins, take it out of settings_known.txt.
  4. A launcher page made from the registry has a hand-written row (outside the generated block), or an F1 row of
     a registry switch is not the generated one, or a row's menu.shown_when is not on the settings_page() line
     that draws it.
  5. The generated launcher and F1 blocks are out of step with settings.toml (settings_gen.py --check).

settings_known.txt is the list of switches not yet moved into the registry; it should only get shorter.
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
    L = ["# settings_known.txt: every switch of GT5 Recomp that is not (yet) in settings.toml. One key per line.",
         "# GT5/scripts/settings_check.py fails when the code has a switch that is in neither file, and when a key",
         "# here is no longer found anywhere. Moving a switch into settings.toml: take it out of here. This list should",
         "# only get shorter; settings_check.py --write-known rewrites it from the code (read the diff before committing).",
         "# The sections follow settings_inventory.py's visibility; a key's facts are in its INVENTORY.md / json."]
    for vis, title in SECTIONS:
        ks = sorted(k for k, v in found.items() if v["visibility"] == vis and k not in reg_keys)
        L += ["", "# ---- %s (%d) ----" % (title, len(ks))] + ks
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(L) + "\n")
    return path


def page_rows_outside_blocks(reg, found):
    """Launcher rows on a generated page that are not inside its generated block. A `mixed` page has rows written by
    hand too: there only the registry's own rows have to be inside."""
    bad = []
    src = open(gen.LAUNCHER, encoding="utf-8-sig").read().split("\n")
    pages = reg.get("page", {})
    own = {s["key"]: s["launcher"]["page"] for s in reg.get("setting", []) if "launcher" in s}
    for key, v in found.items():
        for r in (v.get("launcher") or {}).get("rows", []):
            page = (r.get("page") or "").lower()
            if page not in pages or (pages[page].get("mixed") and own.get(key) != page):
                continue
            line = r["line"]
            name = "launcher-rows " + page
            a = next((i for i, l in enumerate(src, 1) if "<settings-gen %s>" % name in l), None)
            b = next((i for i, l in enumerate(src, 1) if "</settings-gen %s>" % name in l), None)
            if a is None or b is None or not a < line < b:
                bad.append("%s: a hand-written row on the %s page (GT5Launcher.cs:%d): add it to settings.toml"
                           % (key, page.capitalize(), line))
    return bad


def menu_rows_outside_block(reg):
    """F1 rows of registry switches defined outside the generated block (a second, hand-written row)."""
    bad = []
    lines = open(gen.MENU_UI, encoding="utf-8-sig").read().split("\n")
    a = next((i for i, l in enumerate(lines) if "<settings-gen menu-rows>" in l), None)
    b = next((i for i, l in enumerate(lines) if "</settings-gen menu-rows>" in l), None)
    for s in reg.get("setting", []):
        if not s.get("menu"):
            continue
        pat = re.compile(r'^\s*"%s", GT5_SET_' % re.escape(s["key"]))
        for i, l in enumerate(lines):
            if pat.match(l) and (a is None or not a < i < b):
                bad.append("%s: an F1 row outside the generated block (gt5_menu_ui.cpp:%d)" % (s["key"], i + 1))
    return bad


def menu_show_conditions(reg):
    """A registry row's menu.shown_when must be on the settings_page() line that draws its array."""
    bad = []
    lines = open(gen.MENU_UI, encoding="utf-8-sig").read().split("\n")
    for s in reg.get("setting", []):
        cond = (s.get("menu") or {}).get("shown_when")
        if not cond:
            continue
        arr = next((a["name"] for a in reg.get("menu_array", []) if s["key"] in a.get("keys", [])), None)
        draws = [(i + 1, l) for i, l in enumerate(lines) if arr and re.search(r"setting_row\(&%s\b" % re.escape(arr), l)]
        if not draws:
            bad.append("%s: settings_page() never draws %s" % (s["key"], arr))
        elif not any(cond in l for _, l in draws):
            bad.append("%s: shown_when \"%s\" is not on the line that draws it (gt5_menu_ui.cpp:%d)" % (s["key"], cond, draws[0][0]))
    return bad


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--runtime")
    ap.add_argument("--playbat")
    ap.add_argument("--write-known", action="store_true")
    a = ap.parse_args()
    try:
        reg = gen.load()
        differ = gen.run(reg, write=False)
    except gen.RegistryError as e:
        print("settings_check: settings.toml: " + str(e))
        return 1
    reg_keys = {s["key"] for s in reg.get("setting", [])}
    found, _, meta = inv.collect(a.runtime, a.playbat)
    if a.write_known:
        print("wrote " + write_known(found, reg_keys))
    known = read_known()
    shipped_bat = os.path.abspath(meta["sources"]["play.bat"]).lower() == os.path.abspath(r"C:\Games\GT5\play.bat").lower()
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
            # without the shipped play.bat (C:\Games\GT5\play.bat) its keys can't be seen: say so, don't fail
            (errors if shipped_bat else notes).append(msg)
    for k in sorted(reg_keys - set(found)):
        errors.append("%s: in settings.toml but not found anywhere in the code" % k)
    errors += page_rows_outside_blocks(reg, found)
    errors += menu_rows_outside_block(reg)
    errors += menu_show_conditions(reg)
    for n in notes:
        print("note: " + n)
    for e in errors:
        print("FAIL: " + e)
    print("settings_check: %d switches, %d in settings.toml, %d in settings_known.txt: %s"
          % (len(found), len(reg_keys), len(known), "%d problem(s)" % len(errors) if errors else "all accounted for"))
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
