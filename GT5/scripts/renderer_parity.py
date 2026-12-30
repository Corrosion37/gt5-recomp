#!/usr/bin/env python3
"""renderer_parity.py: every launcher / F1 setting against the three ways the game draws (DirectX 12, Vulkan on
Windows, Vulkan on Linux): has it, shown greyed (or hidden) with a few words, or silently ignored.

Reads only. Standard library only. Built on settings_inventory.py (which finds every switch, where the code reads
it and where a player sees it); this adds, for every place a switch is read:
  - which build compiles that file: the Windows gt5.exe (GT5/CMakeLists.txt, the runtime's own CMake glob) and the
    Linux one (GT5/linux/CMakeLists.txt; no launcher and no F1 menu there);
  - whether the line sits inside #if _WIN32 / !_WIN32 / __linux__ ... (a small preprocessor that knows only the
    platform macros; any other macro counts as "either way");
  - which renderer the file serves (settings_inventory.renderer_of, and the facts below for shared files);
  - for GT5/src files whose effect comes through a build-time wrap of the game's code (gt5_pre_<name>, a
    `wrap:<name>` line in src/native/ppu_natives.txt): Windows applies those wraps when it builds
    (scripts/ppu_native_patch.py); a build that does not (Linux today) compiles the file but never calls it.
and for the Vulkan renderer on Windows, whether the launcher greys the row (VulkanLacks) and the F1 menu hides it
(k_vk_menu_hidden, rows the renderer must enable, the look pass).

  python GT5/scripts/renderer_parity.py [--runtime DIR] [--inventory settings_inventory.json] [--out PARITY.md]
      [--check]

--inventory: reuse settings_inventory.py's JSON instead of scanning again (40 s).
--check: exit 1 when a setting is silently ignored by the Vulkan renderer on Windows (shown and acted on by
  nobody); the Linux column only reports (there is no menu to grey there).
"""
import argparse
import json
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
DEV = os.path.dirname(os.path.dirname(HERE))
sys.path.insert(0, HERE)
import settings_inventory as inv  # noqa: E402

# ---- facts the file names cannot show (each with the line that shows it) ---------------------------------------

# Read in a file both renderers compile, but only one renderer draws the effect (key: (dx12, vulkan)).
SHARED_FACTS = {
    **{k: (True, False) for k, v in inv.RENDERER_FACTS.items() if v == "dx12 only"},
}
# Keys whose F1 row the Vulkan menu enables itself (rsx_vulkan_backend.c vk_menu_start: gt5_setting_enable). Found
# from the inventory's menu calls; nothing to list by hand.

# Read by a file the Linux build compiles, but what the player sees comes from code it does not have (checked by
# hand, 10 Dec 2026). Value: (the Linux verdict, why).
LINUX_FACTS = {
    # gt5_telemetry.cpp gathers the numbers; the F1 overlay (menu/gt5_menu_ui.cpp) draws them
    "GT5_HUD_DELTA": ("build option GT5_LINUX_DETAIL", "computed in gt5_telemetry.cpp, drawn by the F1 overlay (menu/gt5_menu_ui.cpp)"),
    "GT5_HUD_INPUTS": ("build option GT5_LINUX_DETAIL", "computed in gt5_telemetry.cpp, drawn by the F1 overlay (menu/gt5_menu_ui.cpp)"),
    "GT5_HUD_RADAR": ("build option GT5_LINUX_DETAIL", "computed in gt5_telemetry.cpp, drawn by the F1 overlay (menu/gt5_menu_ui.cpp)"),
    # gt5_telemetry.cpp only reports it; the work is gt5_governor.cpp's
    "GT5_AUTO_DETAIL": ("build option GT5_LINUX_DETAIL", "gt5_governor.cpp acts on it, with gt5_carlod.cpp's caps"),
    # the paths come through hook:modfile_alias (gt5_modfiles.cpp)
    "GT5_HEAVY_TRACKS": ("build option GT5_PPU_NATIVE", "the track is known by hook:modfile_alias (gt5_modfiles.cpp)"),
    "GT5_BSPEC_LIGHT": ("build option GT5_LINUX_DETAIL", "gt5_bspeclight.cpp acts on it"),
    # gt5_governor.cpp reads them too, for its own steps; the pass is held back by gt5_envshadow.cpp's hooks
    "PS3_SHADOW_RATE": ("build option GT5_PPU_NATIVE", "wrap in gt5_envshadow.cpp"),
    "PS3_SHADOW_FAR_RATE": ("build option GT5_PPU_NATIVE", "hook in gt5_envshadow.cpp"),
    # gt5_cockpit.cpp [chasecam]: the scaling runs in gt5_hook_chase_mount, a build-time hook (hook:chase_mount)
    "PS3_CHASE_DIST": ("build option GT5_PPU_NATIVE", "scaled in gt5_hook_chase_mount (hook:chase_mount, gt5_cockpit.cpp)"),
    "GT5_STD_COCKPIT": ("build option GT5_PPU_NATIVE", "gt5_hook_car_info (hook:car_info, gt5_stdcockpit.cpp)"),
    "GT5_CAR_DIRT": ("build option GT5_PPU_NATIVE", "gt5_pre_car_dirt (wrap:car_dirt, gt5_cardirt.cpp)"),
    "GT5_DIRT_LIMIT": ("build option GT5_PPU_NATIVE", "gt5_pre_car_dirt (wrap:car_dirt, gt5_cardirt.cpp)"),
    "GT5_CAR_MARKS": ("build option GT5_PPU_NATIVE", "gt5_pre_car_dirt (wrap:car_dirt, gt5_cardirt.cpp)"),
    "PS3_HEADLIGHT_POWER": ("build option GT5_PPU_NATIVE", "gt5_pre_addlight_gain (wrap:addlight_gain, gt5_headlamps.cpp)"),
    "GT5_PSP_CARS": ("build option GT5_PPU_NATIVE", "gt5_hook_script_read (hook:script_read, gt5_pspcars.cpp)"),
    "PS3_HEADLIGHTS": ("build option GT5_PPU_NATIVE", "gt5_hook_car_light_mode (hook:car_light_mode, gt5_headlamps.cpp)"),
    "PS3_CHASE_MOVE": ("build option GT5_PPU_NATIVE", "the spring changed in gt5_pre_chase_follow (wrap:chase_follow, gt5_chaseswing.cpp)"),
    "GT5_HARD_MODE": ("build option GT5_PPU_NATIVE", "gt5_pre_race_reserve (wrap:race_reserve, gt5_hardmode.cpp)"),
    "GT5_HARDCORE": ("build option GT5_PPU_NATIVE", "gt5_hook_modfile_load (wrap:modfile_load, gt5_modfiles.cpp)"),
    "PS3_CHASE_HEIGHT": ("build option GT5_PPU_NATIVE", "scaled in gt5_hook_chase_mount (hook:chase_mount, gt5_cockpit.cpp)"),
}
# Read in a runtime file every build has, but it acts only through a switch that a GT5/src file hands over: without
# that file in a build's list, no effect there. Value: (the file under src/, why).
NEEDS_SRC = {
    # rsx_frame_rate.c reads GT5_SPEED; the half-rate mod's switch reaches it only through gt5_framerate.cpp
    "GT5_SPEED": ("gt5_framerate.cpp", "the half-rate switch is handed to the runtime by src/gt5_framerate.cpp"),
}

# ---- the preprocessor: which platform a line is compiled for ---------------------------------------------------

PLAT = ("win", "linux")
# Known macros per platform (win = clang-cl x64 with the Vulkan renderer built in; linux = clang x86-64, Vulkan).
KNOWN = {
    "WHEEL_EVDEV": (0, 1), "PAD_DESKTOP": (1, 1),      # dinput_evdev.h; cellPad.c
    "_WIN32": (1, 0), "_WIN64": (1, 0), "_MSC_VER": (1, 0), "WIN32": (1, 0), "_M_X64": (1, 0), "_M_AMD64": (1, 0),
    "__linux__": (0, 1), "__linux": (0, 1), "linux": (0, 1), "__unix__": (0, 1), "__unix": (0, 1), "__gnu_linux__": (0, 1),
    "__APPLE__": (0, 0), "__MACH__": (0, 0), "__ANDROID__": (0, 0), "ANDROID": (0, 0), "__OBJC__": (0, 0),
    "PS3RECOMP_RSX_VULKAN": (1, 1), "__x86_64__": (1, 1), "__clang__": (1, 1), "__cplusplus": (None, None),
}
TOK = re.compile(r"\s*(defined\s*\(\s*\w+\s*\)|defined\s+\w+|\w+|&&|\|\||==|!=|<=|>=|[!()<>+\-*/%])")


def eval_cond(expr, p):
    """1, 0, or None (depends on a macro this script does not know: counted as compiled)."""
    expr = expr.split("//")[0].split("/*")[0].strip()
    out = []
    pos = 0
    while pos < len(expr):
        m = TOK.match(expr, pos)
        if not m:
            return None
        t = m.group(1)
        pos = m.end()
        if t.startswith("defined"):
            name = re.sub(r"defined\s*\(?\s*(\w+)\s*\)?", r"\1", t)
            v = KNOWN.get(name, (None, None))[p]
            if v is None:
                return None
            out.append(str(v))
        elif re.fullmatch(r"\d+[uUlL]*", t):
            out.append(str(int(re.sub(r"[uUlL]", "", t))))
        elif re.fullmatch(r"\w+", t):
            v = KNOWN.get(t, (None, None))[p]
            if v is None:
                return None
            out.append(str(v))
        else:
            out.append({"&&": " and ", "||": " or ", "!": " not "}.get(t, t))
    try:
        return 1 if eval("".join(out), {"__builtins__": {}}) else 0
    except Exception:
        return None


_REGIONS = {}


def regions(path):
    """For each line (1-based list): (compiled on win, compiled on linux), each True / False."""
    if path in _REGIONS:
        return _REGIONS[path]
    try:
        lines = inv.read(path).split("\n")
    except OSError:
        _REGIONS[path] = None
        return None
    res = [(True, True)]
    # stack of frames per platform: [active_now, taken_before, parent_active]
    stack = []
    cont = ""
    for raw in lines:
        line = cont + raw
        if line.rstrip().endswith("\\"):
            cont = line.rstrip()[:-1] + " "
            res.append(res[-1] if stack else (True, True))
            continue
        cont = ""
        m = re.match(r"\s*#\s*(if|ifdef|ifndef|elif|else|endif)\b(.*)", line)
        if m:
            d, arg = m.group(1), m.group(2).strip()
            if d in ("if", "ifdef", "ifndef"):
                frame = []
                for p in range(2):
                    parent = all(f[p][0] for f in stack)
                    if d == "if":
                        v = eval_cond(arg, p)
                    else:
                        name = arg.split()[0] if arg.split() else ""
                        v = KNOWN.get(name, (None, None))[p]
                        if v is not None and d == "ifndef":
                            v = 1 - v
                    act = v is None or v == 1
                    frame.append([act, act and v == 1, v is None])
                stack.append(frame)
            elif d in ("elif", "else") and stack:
                frame = stack[-1]
                for p in range(2):
                    taken, unknown = frame[p][1], frame[p][2]
                    v = 1 if d == "else" else eval_cond(arg, p)
                    if taken:
                        frame[p] = [False, True, unknown]
                    else:
                        act = v is None or v == 1 or unknown
                        frame[p] = [act, v == 1 and not unknown, unknown or v is None]
            elif d == "endif" and stack:
                stack.pop()
            res.append(tuple(all(f[p][0] for f in stack) for p in range(2)))
            continue
        res.append(tuple(all(f[p][0] for f in stack) for p in range(2)))
    _REGIONS[path] = res
    return res


# ---- which build compiles a file ---------------------------------------------------------------------------------

SRC_RE = r"\bsrc/([A-Za-z0-9_/]+\.(?:cpp|cc|c))\b"


def cmake_src(path):
    """(every src/ file the CMake file names, {file: option} for those named only inside `if(<OPTION>)` of an
    option() that is OFF unless asked, {option: default ON/OFF})."""
    try:
        text = inv.read(path)
    except OSError:
        return set(), {}, {}
    names = set(re.findall(SRC_RE, text))
    opts = {m.group(1): m.group(2).upper() for m in re.finditer(r"^\s*option\(\s*(\w+)\s+\"[^\"]*\"\s+(ON|OFF)\s*\)",
                                                                   text, re.M | re.I)}
    optin, outside, stack = {}, set(), []
    for line in text.splitlines():
        s = line.split("#", 1)[0].strip()
        m = re.match(r"if\s*\(\s*(\w+)", s, re.I)
        if m:
            stack.append(m.group(1) if opts.get(m.group(1)) == "OFF" else None)
        elif re.match(r"endif\s*\(", s, re.I) and stack:
            stack.pop()
        if re.match(r"(option|message)\s*\(", s, re.I):
            continue                          # a description, not a source list
        for f in re.findall(SRC_RE, s):
            gate = next((o for o in reversed(stack) if o), None)
            if gate:
                optin.setdefault(f, gate)
            else:
                outside.add(f)
    return names, {f: o for f, o in optin.items() if f not in outside}, opts


def build_lists(rt):
    win, _, _ = cmake_src(os.path.join(DEV, "GT5", "CMakeLists.txt"))
    lin, lin_optin, lin_opts = cmake_src(os.path.join(DEV, "GT5", "linux", "CMakeLists.txt"))
    # the PPU boot scaffold both take from the runtime's test folders
    scaffold = {"runtime/ppu/tests/boot_main.cpp", "runtime/ppu/ppu_loader.cpp", "runtime/ppu/ppu_hle.cpp",
                "runtime/ppu/ppu_fs.cpp", "runtime/ppu/ppu_sysprx.cpp"}
    lin_text = inv.read(os.path.join(DEV, "GT5", "linux", "CMakeLists.txt"))
    # The PPU native step on Linux: True (always), the name of the OFF-unless-asked option that brings it, or False.
    lin_native = "ppu_native_patch.py" in lin_text and "ppu_natives.txt" in lin_text
    if lin_native and lin_opts.get("GT5_PPU_NATIVE") == "OFF":
        lin_native = "GT5_PPU_NATIVE"
    return {"win": win, "linux": lin, "linux_optin": lin_optin, "scaffold": scaffold,
            "linux_ppu_native": lin_native,
            "win_ppu_native": "ppu_native_patch.py" in inv.read(os.path.join(DEV, "GT5", "CMakeLists.txt"))}


def compiled_in(at, lists, rt):
    """(windows exe, linux exe) for a read's file ('runtime/libs/video/x.c:12' or 'dev/GT5/src/x.cpp:3')."""
    path = at.rsplit(":", 1)[0]
    if path.startswith("runtime/"):
        rel = path[len("runtime/"):]
        name = rel.rsplit("/", 1)[-1]
        if rel.endswith(".m") or "/tests/" in rel and rel not in lists["scaffold"]:
            return (False, False)
        if rel.startswith("runtime/ppu/") or rel.startswith("runtime/host/"):
            ok = rel in lists["scaffold"] or rel.endswith((".h", ".inc"))
            return (ok, ok)
        if name in ("rsx_metal_backend.m",):
            return (False, False)
        return (True, True)
    if path.startswith("dev/GT5/linux/"):
        return (False, True)
    if path.startswith("dev/GT5/src/"):
        rel = path[len("dev/GT5/"):]
        if rel.endswith((".h", ".hpp", ".inc")):
            return (True, True)
        sub = rel[len("src/"):]
        if sub.startswith("upscale/"):
            return (True, False)           # the DLSS / FSR / XeSS plug-ins: DLLs the Windows add-ons build
        # Linux: True, False, or the build option (off unless asked) that brings the file in
        return (sub in lists["win"], lists["linux_optin"].get(sub) or sub in lists["linux"])
    if path.startswith("dev/share_docs/launcher/"):
        return (True, False)
    return (True, True)


def full_path(at, rt):
    path = at.rsplit(":", 1)[0]
    if path.startswith("runtime/"):
        return os.path.join(rt, path[len("runtime/"):])
    if path.startswith("dev/"):
        return os.path.join(DEV, path[len("dev/"):])
    return None


def line_platforms(at, lists, rt):
    win, lin = compiled_in(at, lists, rt)
    fp = full_path(at, rt)
    try:
        n = int(at.rsplit(":", 1)[1])
    except (IndexError, ValueError):
        n = 0
    if fp and fp.endswith((".c", ".cpp", ".cc", ".h", ".inc", ".hpp")):
        reg = regions(fp)
        if reg and 0 < n < len(reg):
            w, l = reg[n]
            win, lin = win and w, (lin if l else False)   # lin may be an option's name: kept as it is
    return win, lin


# ---- wraps: GT5/src files whose effect comes through a build-time wrap ------------------------------------------

def wrap_files(kind="wrap"):
    """{file: [names]}: GT5/src files defining gt5_pre_<name> for a `wrap:<name>` line (kind "wrap"), or
    gt5_hook_<name> for a `hook:<name>` line (kind "hook": the file's other code works without it, so these only
    get a list, not a verdict)."""
    natives = os.path.join(DEV, "GT5", "src", "native", "ppu_natives.txt")
    try:
        names = set(re.findall(r"\b%s:(\w+)" % kind, inv.read(natives)))
    except OSError:
        names = set()
    fn_re = r"\bgt5_pre_(\w+)\s*\(" if kind == "wrap" else r"\bgt5_hook_(\w+)\s*\("
    out = {}
    srcdir = os.path.join(DEV, "GT5", "src")
    for fn in os.listdir(srcdir):
        if not fn.endswith(".cpp"):
            continue
        text = inv.read(os.path.join(srcdir, fn))
        hooks = sorted(set(re.findall(fn_re, text)) & names)
        if hooks:
            out["dev/GT5/src/" + fn] = hooks
    return out


# ---- the verdicts --------------------------------------------------------------------------------------------------

def consumers(k):
    direct, indirect, script = inv.consumers_of(k)
    return direct + indirect, script


def verdicts(key, k, lists, rt, wraps):
    cons, script = consumers(k)
    rows_l = k["launcher"].get("rows", [])
    rows_m = [r for r in k["menu"].get("rows", []) if r["row"] is True or isinstance(r["row"], str)]
    needs_host = any("GT5_SF_NEEDS_HOST" in r.get("flags", "") for r in k["menu"].get("rows", []))
    vk_enables = any(c["call"] == "gt5_setting_enable" and c["renderer"] == "vulkan" for c in k.get("menu_calls", []))
    dx_enables = any(c["call"] == "gt5_setting_enable" and c["renderer"] == "dx12" for c in k.get("menu_calls", []))
    has = {"dx12": [], "vkwin": [], "vklin": [], "vklin_wrap": [], "vklin_opt": []}
    for r in cons:
        if r.get("renderer") == "launcher":
            continue
        w, l = line_platforms(r["at"], lists, rt)
        rend = r.get("renderer", "common")
        fdx, fvk = SHARED_FACTS.get(key, (True, True))
        dx_ok = rend in ("dx12", "common") and fdx
        vk_ok = rend in ("vulkan", "common") and fvk
        if rend == "dx12" and key in SHARED_FACTS and SHARED_FACTS[key][1]:
            vk_ok = True
        if w and dx_ok:
            has["dx12"].append(r["at"])
        if w and vk_ok:
            has["vkwin"].append(r["at"])
        if l and vk_ok:
            f = r["at"].rsplit(":", 1)[0]
            if f in wraps and lists["linux_ppu_native"] is not True:
                has["vklin_wrap"].append(r["at"])
            elif isinstance(l, str):
                has["vklin_opt"].append(r["at"] + " [" + l + "]")
            else:
                has["vklin"].append(r["at"])
    launcher_only = k.get("read_kind") in ("launcher", "play.bat", "action row")
    # DirectX 12
    if has["dx12"] or launcher_only:
        dx = "has"
    elif needs_host and not dx_enables:
        dx = "hidden"
    else:
        dx = "IGNORED" if (rows_l or rows_m) else "-"
    # Vulkan on Windows: the launcher's VulkanLacks greys the row; the F1 menu hides k_vk_menu_hidden, the look rows,
    # and NEEDS_HOST rows the Vulkan renderer does not enable.
    l_grey = bool(k["launcher"].get("greyed_on_vulkan"))
    m_hide = bool(k["menu"].get("hidden_on_vulkan")) or (needs_host and not vk_enables)
    vk_has = bool(has["vkwin"]) or launcher_only
    if vk_has:
        vk = "has"
        if (rows_l and l_grey) or (rows_m and m_hide and not needs_host):
            vk = "has, but greyed"
    else:
        shown_l = bool(rows_l) and not l_grey
        shown_m = bool(rows_m) and not m_hide
        if shown_l or shown_m:
            vk = "IGNORED"
        else:
            vk = "greyed"
    vk_ui = []
    if rows_l:
        vk_ui.append("launcher grey" if l_grey else "launcher row")
    if rows_m:
        vk_ui.append("F1 hidden" if m_hide else "F1 row")
    # Vulkan on Linux: no launcher, no F1 menu; settings.sh only
    lin_why = ""
    if key in LINUX_FACTS and (has["vklin"] or has["vklin_opt"]):
        lin, lin_why = LINUX_FACTS[key]
        if lin.startswith("build option") and lists["linux_ppu_native"] is True:
            lin = "has"
    elif has["vklin"] or k.get("read_kind") == "play.bat":
        lin = "has"
    elif has["vklin_opt"]:
        lin = "build option " + sorted({a.rsplit("[", 1)[1].rstrip("]") for a in has["vklin_opt"]})[0]
    elif has["vklin_wrap"]:
        lin = "build option " + lists["linux_ppu_native"] if lists["linux_ppu_native"] else "NO EFFECT (wrap)"
    elif k.get("read_kind") in ("launcher", "action row"):
        lin = "launcher only"
    else:
        lin = "NO EFFECT"
    if key in NEEDS_SRC and lin == "has" and NEEDS_SRC[key][0] not in lists["linux"]:
        opt = lists["linux_optin"].get(NEEDS_SRC[key][0])
        lin, lin_why = ("build option " + opt if opt else "NO EFFECT"), NEEDS_SRC[key][1]
    return {"dx12": dx, "vkwin": vk, "vkwin_ui": ", ".join(vk_ui), "linux": lin, "linux_why": lin_why, "has": has}


# ---- the table -----------------------------------------------------------------------------------------------------

def page_of(k):
    pages = [r["page"] for r in k["launcher"].get("rows", [])]
    pages += ["F1 " + r["page"] for r in k["menu"].get("rows", []) if r["row"] is True or isinstance(r["row"], str)]
    return pages[0] if pages else ""


def label_of(k):
    for r in k["launcher"].get("rows", []) + k["menu"].get("rows", []):
        if r.get("label"):
            return r["label"]
    return ""


def first(lst):
    return (lst[0] + (" (+%d)" % (len(lst) - 1) if len(lst) > 1 else "")) if lst else ""


def write(keys, lists, rt, wraps, out, meta):
    player = sorted(k for k, v in keys.items() if v["visibility"] == "player")
    docd = sorted(k for k, v in keys.items() if v["visibility"] == "documented")
    res = {k: verdicts(k, keys[k], lists, rt, wraps) for k in player + docd}
    L = []
    w = L.append
    w("# Renderer parity: every launcher / F1 setting x DirectX 12, Vulkan on Windows, Vulkan on Linux")
    w("")
    w("Made by `GT5/scripts/renderer_parity.py` %s from settings_inventory.py's scan of:" % meta["when"])
    for s, p in meta["sources"].items():
        w("- %s: `%s`" % (s, p))
    w("")
    w("**How to read it.** A setting *has it* when code that renderer's build compiles reads it (the file is in that")
    w("build's source list and the line is not inside `#if _WIN32` / `#if !_WIN32` for the other platform). Vulkan on")
    w("Windows: *greyed* when the launcher greys the row (`VulkanLacks`) and the F1 menu hides it (`k_vk_menu_hidden`, the")
    w("look rows, rows the renderer must enable). **IGNORED** = shown as usable while that renderer does nothing with it.")
    w("Linux has no launcher and no F1 menu (settings are `export` lines in `GT5/settings.sh`): **NO EFFECT** = nothing")
    w("the Linux build compiles reads it; **NO EFFECT (wrap)** = read in a file the Linux build compiles, but its effect")
    w("comes through a build-time wrap of the game's code (`wrap:` in `src/native/ppu_natives.txt`) that only the")
    w("Windows build applies; **build option X** = the Linux build has it only when configured with `-DX=ON`")
    w("(`GT5_LINUX_FULL=1 bash setup.sh` turns on both options), off by default.")
    nat = lists["linux_ppu_native"]
    w("Linux PPU native step (wraps and hooks): %s." % ("always built" if nat is True else
                                                     ("only with -D%s=ON" % nat) if nat else "none"))
    w("")
    w("Limits: a read in shared code is counted for both renderers unless a fact in the script says otherwise; macros")
    w("other than the platform ones count as compiled; names built at run time are not seen (see settings_inventory.py).")
    w("")
    cnt = {}
    for k in player:
        for col in ("dx12", "vkwin", "linux"):
            cnt[(col, res[k][col])] = cnt.get((col, res[k][col]), 0) + 1
    w("## Summary (%d player-facing settings)" % len(player))
    w("")
    for col, name in (("dx12", "DirectX 12"), ("vkwin", "Vulkan on Windows"), ("linux", "Vulkan on Linux")):
        w("- %s: %s" % (name, ", ".join("%d %s" % (v, s) for (c, s), v in sorted(cnt.items()) if c == col)))
    w("")
    ign = [k for k in player if res[k]["vkwin"] == "IGNORED"]
    w("### Silently ignored by Vulkan on Windows (%d)" % len(ign))
    w("")
    for k in ign:
        r = res[k]
        w("- `%s` (%s, %s): read only at %s" % (k, page_of(keys[k]), r["vkwin_ui"], first(r["has"]["dx12"]) or "nowhere"))
    if not ign:
        w("- none")
    w("")
    hg = [k for k in player if res[k]["vkwin"] == "has, but greyed"]
    w("### Greyed or hidden on Vulkan although Vulkan reads it (%d)" % len(hg))
    w("")
    for k in hg:
        w("- `%s` (%s): read by Vulkan at %s" % (k, res[k]["vkwin_ui"], first(res[k]["has"]["vkwin"])))
    if not hg:
        w("- none")
    w("")
    nl = [k for k in player if res[k]["linux"].startswith("NO EFFECT")]
    w("### No effect on Linux (%d)" % len(nl))
    w("")
    for k in nl:
        r = res[k]
        why = ("read only through a wrap the Linux build does not apply: " + first(r["has"]["vklin_wrap"])) \
            if r["linux"] == "NO EFFECT (wrap)" else ("read only at " + (first(r["has"]["dx12"] or r["has"]["vkwin"]) or "nowhere"))
        w("- `%s` (%s): %s" % (k, page_of(keys[k]), r["linux_why"] or why))
    if not nl:
        w("- none")
    w("")
    bo = [k for k in player if res[k]["linux"].startswith("build option")]
    w("### On Linux only with a build option (%d)" % len(bo))
    w("")
    for k in bo:
        r = res[k]
        w("- `%s` (%s): %s; %s" % (k, page_of(keys[k]), r["linux"], r["linux_why"] or
                                  "read at " + first(r["has"]["vklin_opt"] or r["has"]["vklin_wrap"])))
    if not bo:
        w("- none")
    w("")
    w("## Player-facing settings")
    w("")
    w("| Setting | Row | Label | DirectX 12 | Vulkan, Windows | (rows on Vulkan) | Vulkan, Linux | Read at |")
    w("|---|---|---|---|---|---|---|---|")
    for k in player:
        r = res[k]
        at = first(r["has"]["vkwin"] or r["has"]["dx12"] or r["has"]["vklin_wrap"] or r["has"]["vklin_opt"])
        w("| `%s` | %s | %s | %s | %s | %s | %s | %s |" % (k, inv.md_escape(page_of(keys[k])), inv.md_escape(label_of(keys[k])),
                                                          r["dx12"], r["vkwin"], r["vkwin_ui"], r["linux"], at))
    w("")
    w("## Documented only (README / play.bat, no row): Linux players set these in settings.sh")
    w("")
    w("| Setting | DirectX 12 | Vulkan, Windows | Vulkan, Linux | Read at |")
    w("|---|---|---|---|---|")
    for k in docd:
        r = res[k]
        at = first(r["has"]["vkwin"] or r["has"]["dx12"] or r["has"]["vklin_wrap"] or r["has"]["vklin_opt"])
        w("| `%s` | %s | %s | %s | %s |" % (k, r["dx12"], r["vkwin"], r["linux"], at))
    w("")

    def built(rel, where):
        if where == "win":
            return "yes" if rel in lists["win"] else "no"
        o = lists["linux_optin"].get(rel)
        return ("with -D%s=ON" % o) if o else ("yes" if rel in lists["linux"] else "no")
    nat = lists["linux_ppu_native"]
    nat_txt = "yes" if nat is True else ("with -D%s=ON" % nat) if nat else "no"
    w("## Files whose effect needs a build-time wrap (`gt5_pre_<name>` + `wrap:<name>` in ppu_natives.txt)")
    w("")
    w("The wraps themselves are applied on Windows: %s; on Linux: %s." % ("yes" if lists["win_ppu_native"] else "no", nat_txt))
    w("")
    for f, hooks in sorted(wraps.items()):
        rel = f[len("dev/GT5/src/"):]
        w("- `src/%s`: %s (file in the Windows build: %s, Linux build: %s)" % (rel, ", ".join(hooks), built(rel, "win"),
                                                                             built(rel, "linux")))
    w("")
    w("## Build-time hooks (`gt5_hook_<name>` + `hook:<name>`): the file's other code works without them")
    w("")
    w("Applied by the same step as the wraps (Linux: %s). Settings these files read are not marked above; what the hook" % nat_txt)
    w("adds is missing without the step.")
    w("")
    for f, hooks in sorted(wrap_files("hook").items()):
        rel = f[len("dev/GT5/src/"):]
        w("- `src/%s`: %s (Linux build: %s)" % (rel, ", ".join(hooks), built(rel, "linux")))
    w("")
    with open(out, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(L) + "\n")
    return res, player


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--runtime")
    ap.add_argument("--inventory", help="settings_inventory.json made before (else the code is scanned now)")
    ap.add_argument("--out", default="PARITY.md")
    ap.add_argument("--json", help="also write the verdicts as JSON here")
    ap.add_argument("--check", action="store_true")
    a = ap.parse_args()
    rt = inv.find_runtime(a.runtime)
    if a.inventory:
        d = json.load(open(a.inventory, encoding="utf-8"))
        keys, meta = d["settings"], d["meta"]
    else:
        keys, _, meta = inv.collect(rt)
    lists = build_lists(rt)
    wraps = wrap_files()
    res, player = write(keys, lists, rt, wraps, a.out, meta)
    if a.json:
        with open(a.json, "w", encoding="utf-8", newline="\n") as f:
            json.dump(res, f, indent=1, sort_keys=True)
    ign = [k for k in player if res[k]["vkwin"] == "IGNORED"]
    nl = [k for k in player if res[k]["linux"].startswith("NO EFFECT")]
    print("%d player-facing settings: %d silently ignored by Vulkan on Windows, %d with no effect on Linux -> %s"
          % (len(player), len(ign), len(nl), os.path.abspath(a.out)))
    if a.check and ign:
        print("FAIL: ignored by Vulkan on Windows while shown: " + ", ".join(ign))
        sys.exit(1)


if __name__ == "__main__":
    main()
