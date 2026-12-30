#!/usr/bin/env python3
"""linux_settings_gen.py: the table of the Linux settings program (GT5/linux/settings_menu.py), made from the one list of
the settings (GT5/config/settings.toml, settings_gen.py) as the launcher's and the F1 menu's rows are.

    python GT5/scripts/linux_settings_gen.py [--runtime DIR]          write GT5/linux/settings_pages.json
    python GT5/scripts/linux_settings_gen.py --check [--runtime DIR]  change nothing; exit 1 when the file is not
                                                                      what today's sources make

A row, or a value of one, that can't do anything in the Linux build is left out: by its `when` (Windows, DirectX 12, HDR,
DLSS and FSR), and by what the game's code does with its key (settings_inventory.py, renderer_parity.py, OVERRIDES).
Also in the table: what GT5/play.sh starts with, and its Steam Deck block. No dates, paths or anything from this PC, so
the same sources always make the same file (linux_check.py's "settings" check, flow.py)."""
import argparse
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
GT5 = os.path.dirname(HERE)
DEV = os.path.dirname(GT5)
sys.path.insert(0, HERE)

OUT = os.path.join(GT5, "linux", "settings_pages.json")
PLAY_SH = os.path.join(GT5, "play.sh")

LANGS = ["en", "zh", "es", "pt-br", "fr", "it", "de", "ru"]

# A word of `when` that is the same on every Linux PC; the others (a wheel, a wide screen, another setting) are looked at there.
WHEN = {"dx12": False, "windows": False, "hdr": False, "monitors2": False, "rtx": False, "fsr": False, "xess": False, "fg3": False, "fg4": False,
        "vulkan": True, "smaa": True}

# What the Linux build does with a setting, where the code alone can't say it (each checked by hand, 17 Dec 2026):
# (verdict, reason). Verdicts: yes, no, detail (needs GT5_LINUX_DETAIL), native (needs GT5_PPU_NATIVE).
OVERRIDES = {
    # Anti-aliasing: SMAA (src/aa/gt5_smaa_vk.cpp); DLSS, FSR and XeSS come as Windows plug-ins (LINUX_CHOICES).
    "LD_AA": ("yes", ""),
    # The Detail step: this program writes the step's settings itself, as the launcher does (DetailApply).
    "GT5_DETAIL": ("yes", ""),
    # The launcher's own language: on Linux, this program's.
    "GT5_LAUNCHER_LANG": ("yes", ""),
    "GT5_RENDERER": ("no", "vulkan"),
    # The in-game menu (menu/gt5_menu_ui.cpp) names these for their rows; what they do is the Windows window's
    # (GT5_LAUNCH_WINDOW; SDL's here), AMD's plug-in's, and the wheel code's (libs/hardware/wheel_host_win.c: DirectInput, evdev here).
    "GT5_LAUNCH_WINDOW": ("yes", ""),
    "GT5_FSR_UP_VERSION": ("no", "windows"),
    **{k: ("yes", "") for k in ("PS3_WHEEL_BUTTONS", "PS3_WHEEL_PEDALS", "PS3_WHEEL_PEDAL_DEVICE", "PS3_WHEEL_BUTTON_DEVICE",
                                "PS3_WHEEL_THROTTLE_DEVICE", "PS3_WHEEL_BRAKE_DEVICE", "PS3_WHEEL_CLUTCH_DEVICE",
                                "PS3_WHEEL_SHIFTER_DEVICE")},
    # Steering with the mouse takes Windows' raw input (wheel_host_win.c, mouse_thread).
    **{k: ("no", "windows") for k in ("PS3_MOUSE_STEER", "PS3_MOUSE_STEER_SENS", "PS3_MOUSE_STEER_CENTER")},
    # The colour looks (gt5_look_vk.cpp) come with the in-game menu, and that with the Detail settings.
    **{k: ("detail", "") for k in ("GT5_LOOK", "GT5_LOOK_COLOUR", "GT5_LOOK_CONTRAST", "GT5_LOOK_BRIGHT", "GT5_LOOK_WARM", "GT5_LOOK_PIXELS",
                                   "GT5_LOOK_GRAIN", "GT5_LOOK_VIGNETTE", "GT5_LOOK_SHARPEN", "GT5_LOOK_LUT", "GT5_LOOK_LUT_MIX", "GT5_LOOK_FILE",
                                   "GT5_MENU_STYLE")},
    # cellPad.c reads a DualSense itself on Windows only; SDL2's controller has neither its triggers nor its haptics here.
    "PAD_DS_TRIGGERS": ("no", "windows"),
    "PAD_DS_HAPTICS": ("no", "windows"),
    "PAD_XB_TRIGGERS": ("no", "windows"),
    # gt5_telemetry.cpp gathers these, the F1 overlay (menu/gt5_menu.cpp, gt5_hud_edit_ui.h) draws them; it comes with the
    # Detail settings (as GT5_HUD_RADAR in renderer_parity.LINUX_FACTS)
    **{k: ("detail", "") for k in ("GT5_HUD_SECTORS", "GT5_HUD_FUEL", "GT5_HUD_RADAR_STYLE", "GT5_HUD_RADAR_RANGE",
                                      "GT5_HUD_RADAR_POS", "GT5_HUD_RADAR_X", "GT5_HUD_RADAR_Y", "GT5_HUD_RADAR_SIZE",
                                      "GT5_HUD_RADAR", "GT5_HUD_INPUTS", "GT5_HUD_DELTA", "GT5_HUD_OVERTAKE", "GT5_GHOST_RACE")},
}

# Rows and words only this program has, in the languages' order.
WORDS = {
    "Settings": ["Settings", "设置", "Ajustes", "Configurações", "Paramètres", "Impostazioni", "Einstellungen"],
    "No network": ["No network", "无网络", "Sin red", "Sem rede", "Pas de réseau", "Nessuna rete", "Kein Netzwerk"],
}
DECK = {"id": "deck", "key": "GT5_PRESET", "kind": "toggle", "name": ["Steam Deck"], "on": "deck", "off": "|off", "when": "deck"}
MUSIC = {"id": "musicfolder", "key": "GT5_MUSIC_DIR", "kind": "text", "max": 240, "shown": "music", "when": "GT5_MUSIC=1",
         "name": ["Music folder", "音乐文件夹", "Carpeta de música", "Pasta de música", "Dossier de musique", "Cartella della musica", "Musikordner"]}
# (the launcher's words: share_docs/launcher/app/Texts.cs, on.*)
LAN = {"id": "lan", "name": ["LAN", "局域网"], "rows": [
    {"id": "lan", "key": "GT5_LAN", "kind": "toggle", "name": ["LAN", "局域网"], "on": "1", "off": "", "when": ""},
    {"id": "lanip", "key": "GT5_LAN_IP", "kind": "choice", "source": "addresses", "when": "GT5_LAN=1",
     "name": ["This PC", "本机", "Este PC", "Este PC", "Ce PC", "Questo PC", "Dieser PC"]},
    {"id": "lanpeers", "key": "GT5_LAN_PEERS", "kind": "text", "max": 240, "when": "GT5_LAN=1",
     "name": ["Other PCs", "其他电脑", "Otros PC", "Outros PCs", "Autres PC", "Altri PC", "Andere PCs"]},
    {"id": "lanpassword", "key": "GT5_LAN_PASSWORD", "kind": "text", "max": 32, "plain": True, "when": "GT5_LAN=1",
     "name": ["Password", "密码", "Contraseña", "Senha", "Mot de passe", "Password", "Passwort"]},
]}


def read(path):
    with open(path, encoding="utf-8-sig") as f:
        return f.read()


# ---- play.sh -----------------------------------------------------------------------------------------------------

def play_sh():
    """(the values play.sh exports before it reads settings.sh, its Steam Deck block's values)."""
    text = read(PLAY_SH)
    head = text.split('. "$HERE/settings.sh"')[0]
    starts = {}
    for m in re.finditer(r"^export ([A-Z][A-Z0-9_]*)=(\S*)\s*$", head, re.M):
        v = m.group(2)
        if "$" in v:          # a path in the install (PS3_VFS_ROOT ...): not a setting a player picks
            continue
        starts[m.group(1)] = v.strip('"')
    deck = {}
    block = re.search(r'GT5_PRESET:-\}" = deck \]; then(.*?)\nfi\n', text, re.S)
    if block:
        code = "\n".join(l for l in block.group(1).split("\n") if not l.lstrip().startswith("#"))
        for m in re.finditer(r"\b(?:deck|deck_too) ([A-Z][A-Z0-9_]*) (\S+?)(?:;|\s|$)", code):
            deck[m.group(1)] = m.group(2).strip('"')
    return starts, deck


# ---- the whole table ---------------------------------------------------------------------------------------------

def verdict(key, v):
    """(linux, reason) from renderer_parity's verdict, with OVERRIDES."""
    if key in OVERRIDES:
        return OVERRIDES[key]
    lin = v["linux"]
    if lin == "has":
        return "yes", ""
    if lin.startswith("build option GT5_LINUX_DETAIL"):
        return "detail", ""
    if lin.startswith("build option GT5_PPU_NATIVE"):
        return "native", ""
    if lin == "launcher only":
        return "no", "launcher"
    dx_only = v["dx12"] == "has" and not v["vkwin"].startswith("has")
    return "no", "dx12" if dx_only else "windows"


def here(when):
    """What is left of a `when` on Linux; None: never."""
    left = []
    for w in when.split():
        no, word = w.startswith("!"), w.lstrip("!")
        if word in WHEN:
            if WHEN[word] == no:
                return None
        else:
            left.append(w)
    return " ".join(left)


def pair(s):
    k, v = s.split("=", 1)
    return [k, v]


def values(gen, reg, s, does):
    """A row's values: its name, the switches it writes, and each set of switches that means it."""
    out = []
    for v in s["values"]:
        when = here(v["when"])
        if when is None:
            continue
        sets = [pair(x) for x in v["sets"] if does(x.split("=")[0])]
        means = [[s["key"], v["v"]]] if s["key"] else sets
        writes = [[k, x.split("|")[0]] for k, x in ([[s["key"], v["v"]]] if s["key"] else []) + sets]
        name = names(gen, reg, v["name"])
        same = next((o for o in out if o["name"] == name), None)
        if v["hidden"] and v["when"] and same:         # what another value comes to here
            same["is"].append(means)
            continue
        item = {"name": name, "sets": writes, "is": [means]}
        if when:
            item["when"] = when
        if v["hidden"]:
            item["hidden"] = True
        out.append(item)
    return out


def names(gen, reg, text):
    c = gen.columns(reg, text)
    while len(c) > 1 and not c[-1]:
        c.pop()
    return c


def build(rt=None):
    import settings_gen as gen
    import settings_inventory as inv
    import renderer_parity as rp
    reg = gen.load()
    rt = inv.find_runtime(rt)
    keys, _, _ = inv.collect(rt, os.path.join(GT5, "play.bat"))
    lists, wraps = rp.build_lists(rt), rp.wrap_files()
    starts, deck = play_sh()

    def says(key):
        return verdict(key, rp.verdicts(key, keys[key], lists, rt, wraps))[0] if key in keys else "no"

    def row(s):
        when = here(s["when"])
        used = [s["key"]] if s["key"] else [x.split("=")[0] for v in s["values"] for x in v["sets"]]
        said = {says(k) for k in used}
        if when is None or not said - {"no"}:
            return None
        r = {"id": s["id"], "kind": s["kind"], "name": names(gen, reg, s["name"]), "when": when}
        if s["key"]:
            r["key"] = s["key"]
        if "yes" not in said:
            r["needs"] = "detail" if "detail" in said else "native"
        for f in ("source", "unit"):
            if s[f]:
                r[f] = s[f]
        if s["group"]:
            r["group"] = names(gen, reg, s["group"])
        if s["kind"] == "toggle":
            r["on"], r["off"] = s["on"], s["off"]
        elif s["kind"] == "number":
            for f in ("min", "max", "step", "shown"):
                r[f] = s[f]
        elif s["kind"] == "text":
            r["max"], r["shown"] = s.get("max", 240), s.get("hint", "")
        elif s["kind"] == "choice":
            r["values"] = values(gen, reg, s, lambda k: says(k) != "no")
            if sum(1 for v in r["values"] if "hidden" not in v) < 2 and not s["source"]:
                return None
        return r

    pages = []
    for id, name in (("graphics", "Graphics"), ("controls", "Controls"), ("game", "Game"), ("all", "All")):
        rows = [row(s) for s in gen.rows(reg, False) if s["place"] == id and s["kind"] != "action"]
        pages.append({"id": id, "name": names(gen, reg, name), "rows": [r for r in rows if r]})
    pages[0]["rows"].insert(0, DECK)
    game = pages[2]["rows"]
    game.insert(next(i for i, r in enumerate(game) if r["id"] == "music") + 1, MUSIC)
    pages.append(LAN)
    words = {w: names(gen, reg, w) for w in reg["words"]}
    words.update(WORDS)
    return {
        "format": 2,
        "made_by": "GT5/scripts/linux_settings_gen.py from GT5/config/settings.toml, the game's code and GT5/play.sh. Don't edit: run it again.",
        "langs": LANGS,
        "words": words,
        "pages": pages,
        "old": [[s["key"], a, b] for s in reg["setting"] for a, b in s["old"].items()],
        "play_sh": starts,
        "deck": deck,
    }


def dumps(table):
    """One row a line: a change shows as the rows it changes."""
    j = lambda x: json.dumps(x, ensure_ascii=False, sort_keys=True)
    out = ["{"]
    for k in ("format", "made_by", "langs", "old", "play_sh", "deck"):
        out.append(" %s: %s," % (j(k), j(table[k])))
    out.append(' "words": {\n%s\n },' % ",\n".join("  %s: %s" % (j(k), j(v)) for k, v in table["words"].items()))
    out.append(' "pages": [')
    for i, p in enumerate(table["pages"]):
        out.append('  {"id": %s, "name": %s, "rows": [' % (j(p["id"]), j(p["name"])))
        out.append(",\n".join("   " + j(r) for r in p["rows"]))
        out.append("  ]}" + ("," if i + 1 < len(table["pages"]) else ""))
    out += [" ]", "}"]
    return "\n".join(out) + "\n"


def check(rt=None):
    """"" when GT5/linux/settings_pages.json is what the sources make now, else a few words on what differs."""
    want = dumps(build(rt))
    try:
        have = read(OUT).replace("\r\n", "\n")
    except OSError:
        return "the file is missing"
    if have == want:
        return ""
    a, b = set(have.split("\n")), set(want.split("\n"))
    ids = sorted({m.group(1) for l in a ^ b for m in [re.search(r'^   \{.*?"id": "(\w+)"', l)] if m})
    return "rows: " + ", ".join(ids) if ids else "words or play.sh's values"


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--runtime")
    ap.add_argument("--check", action="store_true")
    a = ap.parse_args(argv)
    if a.check:
        why = check(a.runtime)
        print("settings_pages.json: " + ("current" if not why else "OUT OF DATE (%s): run linux_settings_gen.py" % why))
        return 1 if why else 0
    table = build(a.runtime)
    with open(OUT, "w", encoding="utf-8", newline="\n") as f:
        f.write(dumps(table))
    print("%d pages, %d rows -> %s" % (len(table["pages"]), sum(len(p["rows"]) for p in table["pages"]), os.path.relpath(OUT, DEV)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
