#!/usr/bin/env python3
"""linux_settings_gen.py: the table of the Linux settings program (GT5/linux/settings_menu.py), made from the same
sources as the Windows launcher's pages, so that the two never drift apart.

    python GT5/scripts/linux_settings_gen.py [--runtime DIR]          write GT5/linux/settings_pages.json
    python GT5/scripts/linux_settings_gen.py --check [--runtime DIR]  change nothing; exit 1 when the file is not
                                                                      what today's sources make

Read: the launcher (share_docs/launcher/GT5Launcher.cs: its pages, headings, rows, choices, class T's English and
Chinese texts, the Detail ladder), the game's code through settings_inventory.py and renderer_parity.py (whether
each setting does anything in the Linux build), and GT5/play.sh (the values it starts with, its Steam Deck block).
The other languages are not copied: the program reads GT5/lang/<code>.txt, keyed by the English text, as the
launcher does. Only the program's own few words (UI below) are kept here, in every language.

The table holds no dates, paths or anything from this PC, so the same sources always make the same file
(linux_check.py's "settings" check and ship.ps1 compare it). Standard library only (plus the two scripts above).
"""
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
LAUNCHER = os.path.join(DEV, "share_docs", "launcher", "GT5Launcher.cs")
PLAY_SH = os.path.join(GT5, "play.sh")

# The launcher's pages in its own order (LauncherForm: names[]); Play, Online parties and Help have no settings rows.
PAGES = [("Display", "nav.display"), ("Performance", "nav.performance"), ("Camera", "nav.camera"), ("Controls", "nav.controls"),
         ("Game", "nav.game"), ("Mods", "nav.mods"), ("Lan", "nav.lan"), ("Updates", "nav.updates")]

# Languages: (code, name in itself). en and zh are in the launcher's texts; the rest in GT5/lang/<code>.txt.
LANGS = [("en", "English"), ("zh", "中文（简体）"), ("es", "Español"), ("pt-br", "Português (Brasil)"),
         ("fr", "Français"), ("it", "Italiano"), ("de", "Deutsch")]

# What the Linux build does with a setting, where the code alone can't say it (each checked by hand, 17 Dec 2026):
# (verdict, reason). Verdicts: yes, no, detail (needs GT5_LINUX_DETAIL), native (needs GT5_PPU_NATIVE).
OVERRIDES = {
    # Anti-aliasing: SMAA is DirectX 12's (src/gt5_smaa.cpp is not in GT5/linux/CMakeLists.txt); DLSS and FSR come as
    # Windows plug-ins (rsx_vulkan_win32.c is empty off Windows). rsx_draw_engine.c reads LD_AA, but with no upscaler.
    "LD_AA": ("no", "windows"),
    # The Detail step: this program writes the step's settings itself, as the launcher does (DetailApply).
    "GT5_DETAIL": ("yes", ""),
    # The launcher's own language: on Linux, this program's.
    "GT5_LAUNCHER_LANG": ("yes", ""),
    "GT5_RENDERER": ("no", "vulkan"),
    # [curhide] #185: the pointer is hidden by the Windows window's WM_SETCURSOR (menu/gt5_menu.cpp); the SDL window has none.
    "GT5_CURSOR_HIDE": ("no", "windows"),
    # cellPad.c reads a DualSense itself on Windows only; SDL2's controller has neither its triggers nor its haptics here.
    "PAD_DS_TRIGGERS": ("no", "windows"),
    "PAD_DS_HAPTICS": ("no", "windows"),
    # gt5_telemetry.cpp gathers these, the F1 overlay (menu/gt5_menu.cpp, gt5_hud_edit_ui.h) draws them, and Linux has
    # no overlay yet (as GT5_HUD_RADAR in renderer_parity.LINUX_FACTS)
    **{k: ("no", "overlay") for k in ("GT5_HUD_SECTORS", "GT5_HUD_FUEL", "GT5_HUD_RADAR_STYLE", "GT5_HUD_RADAR_RANGE",
                                      "GT5_HUD_RADAR_POS", "GT5_HUD_RADAR_X", "GT5_HUD_RADAR_Y", "GT5_HUD_RADAR_SIZE",
                                      "GT5_HUD_RADAR", "GT5_HUD_INPUTS", "GT5_HUD_DELTA")},
}

# The program's own words, in every language. {0} is filled in by the program.
UI = {
    "title": {"en": "GT5 Recomp settings", "zh": "GT5 Recomp 设置", "es": "Ajustes de GT5 Recomp",
              "pt-br": "Configurações do GT5 Recomp", "fr": "Réglages de GT5 Recomp", "it": "Impostazioni di GT5 Recomp",
              "de": "GT5 Recomp – Einstellungen"},
    "saved_note": {"en": "Changes apply at the next start.", "zh": "更改在下次启动时生效。",
                   "es": "Los cambios valen desde el próximo inicio.", "pt-br": "As mudanças valem no próximo início.",
                   "fr": "Les changements comptent au prochain lancement.", "it": "Le modifiche valgono dal prossimo avvio.",
                   "de": "Änderungen gelten ab dem nächsten Start."},
    "keys": {"en": "Arrows: move   Enter: change   Esc: back   Q: quit",
             "zh": "方向键：移动   Enter：更改   Esc：返回   Q：退出",
             "es": "Flechas: mover   Enter: cambiar   Esc: volver   Q: salir",
             "pt-br": "Setas: mover   Enter: mudar   Esc: voltar   Q: sair",
             "fr": "Flèches : déplacer   Entrée : changer   Échap : retour   Q : quitter",
             "it": "Frecce: muovi   Invio: cambia   Esc: indietro   Q: esci",
             "de": "Pfeile: bewegen   Enter: ändern   Esc: zurück   Q: beenden"},
    "pad_keys": {"en": "D-pad: move   A: change   B: back   Start: quit", "zh": "十字键：移动   A：更改   B：返回   Start：退出",
                 "es": "Cruceta: mover   A: cambiar   B: volver   Start: salir",
                 "pt-br": "Direcional: mover   A: mudar   B: voltar   Start: sair",
                 "fr": "Croix : déplacer   A : changer   B : retour   Start : quitter",
                 "it": "Croce: muovi   A: cambia   B: indietro   Start: esci",
                 "de": "Steuerkreuz: bewegen   A: ändern   B: zurück   Start: beenden"},
    "more": {"en": "More", "zh": "更多", "es": "Más", "pt-br": "Mais", "fr": "Plus", "it": "Altro", "de": "Mehr"},
    "not_linux": {"en": "Not on Linux", "zh": "Linux 上没有", "es": "No en Linux", "pt-br": "Não no Linux",
                  "fr": "Pas sous Linux", "it": "Non su Linux", "de": "Nicht unter Linux"},
    "why_windows": {"en": "Windows only", "zh": "仅限 Windows", "es": "Solo Windows", "pt-br": "Só Windows",
                    "fr": "Windows seulement", "it": "Solo Windows", "de": "Nur Windows"},
    "why_dx12": {"en": "DirectX 12 only", "zh": "仅限 DirectX 12", "es": "Solo DirectX 12", "pt-br": "Só DirectX 12",
                 "fr": "DirectX 12 seulement", "it": "Solo DirectX 12", "de": "Nur DirectX 12"},
    "why_overlay": {"en": "Needs the F1 menu (Windows)", "zh": "需要 F1 菜单（Windows）", "es": "Necesita el menú F1 (Windows)",
                    "pt-br": "Precisa do menu F1 (Windows)", "fr": "Demande le menu F1 (Windows)",
                    "it": "Serve il menu F1 (Windows)", "de": "Braucht das F1-Menü (Windows)"},
    "why_vulkan": {"en": "Linux always uses Vulkan", "zh": "Linux 始终使用 Vulkan", "es": "Linux usa siempre Vulkan",
                   "pt-br": "O Linux sempre usa Vulkan", "fr": "Linux utilise toujours Vulkan",
                   "it": "Linux usa sempre Vulkan", "de": "Linux nutzt immer Vulkan"},
    "needs_full": {"en": "Needs a new build: bash setup.sh",
                   "zh": "需要重新编译：bash setup.sh",
                   "es": "Necesita compilar de nuevo: bash setup.sh",
                   "pt-br": "Precisa compilar de novo: bash setup.sh",
                   "fr": "Demande une nouvelle compilation : bash setup.sh",
                   "it": "Serve una nuova build: bash setup.sh",
                   "de": "Braucht einen neuen Build: bash setup.sh"},
    "build_std": {"en": "* needs a new build: bash setup.sh",
                  "zh": "* 需要重新编译：bash setup.sh",
                  "es": "* necesita compilar de nuevo: bash setup.sh",
                  "pt-br": "* precisa compilar de novo: bash setup.sh",
                  "fr": "* demande une nouvelle compilation : bash setup.sh",
                  "it": "* serve una nuova build: bash setup.sh",
                  "de": "* braucht einen neuen Build: bash setup.sh"},
    "playsh_value": {"en": "Default: {0}", "zh": "默认：{0}", "es": "Predeterminado: {0}", "pt-br": "Padrão: {0}",
                     "fr": "Par défaut : {0}", "it": "Predefinito: {0}", "de": "Standard: {0}"},
    "deck_value": {"en": "Steam Deck settings: {0}", "zh": "Steam Deck 设置：{0}", "es": "Ajustes de Steam Deck: {0}",
                   "pt-br": "Configurações do Steam Deck: {0}", "fr": "Réglages Steam Deck : {0}",
                   "it": "Impostazioni Steam Deck: {0}", "de": "Steam-Deck-Einstellungen: {0}"},
    "not_set": {"en": "Not set", "zh": "未设置", "es": "Sin fijar", "pt-br": "Não definido", "fr": "Non défini",
                "it": "Non impostato", "de": "Nicht gesetzt"},
    "other": {"en": "Other…", "zh": "其他…", "es": "Otro…", "pt-br": "Outro…", "fr": "Autre…", "it": "Altro…", "de": "Anderer…"},
    "type_value": {"en": "Type a value. Empty: not set. Esc: cancel.", "zh": "输入值。留空：不设置。Esc：取消。",
                   "es": "Escribe un valor. Vacío: sin fijar. Esc: cancelar.",
                   "pt-br": "Digite um valor. Vazio: não definido. Esc: cancelar.",
                   "fr": "Tapez une valeur. Vide : non défini. Échap : annuler.",
                   "it": "Scrivi un valore. Vuoto: non impostato. Esc: annulla.",
                   "de": "Wert eingeben. Leer: nicht gesetzt. Esc: abbrechen."},
    "custom": {"en": "Custom", "zh": "自定义", "es": "Personalizado", "pt-br": "Personalizado", "fr": "Personnalisé",
               "it": "Personalizzato", "de": "Eigene"},
    "on": {"en": "On", "zh": "开", "es": "Sí", "pt-br": "Ligado", "fr": "Oui", "it": "Sì", "de": "An"},
    "off": {"en": "Off", "zh": "关", "es": "No", "pt-br": "Desligado", "fr": "Non", "it": "No", "de": "Aus"},
    "linux_page": {"en": "Linux and Steam Deck", "zh": "Linux 与 Steam Deck", "es": "Linux y Steam Deck",
                   "pt-br": "Linux e Steam Deck", "fr": "Linux et Steam Deck", "it": "Linux e Steam Deck",
                   "de": "Linux und Steam Deck"},
    "language": {"en": "Language", "zh": "语言", "es": "Idioma", "pt-br": "Idioma", "fr": "Langue", "it": "Lingua",
                 "de": "Sprache"},
    "lang_system": {"en": "System", "zh": "系统", "es": "Sistema", "pt-br": "Sistema", "fr": "Système", "it": "Sistema",
                    "de": "System"},
    "no_address": {"en": "No network", "zh": "无网络", "es": "Sin red", "pt-br": "Sem rede", "fr": "Aucun réseau",
                   "it": "Nessuna rete", "de": "Kein Netzwerk"},
    "deck_label": {"en": "Steam Deck settings", "zh": "Steam Deck 设置", "es": "Ajustes de Steam Deck",
                   "pt-br": "Configurações do Steam Deck", "fr": "Réglages Steam Deck",
                   "it": "Impostazioni Steam Deck", "de": "Steam-Deck-Einstellungen"},
    "deck_help": {"en": "Settings you change yourself stay.", "zh": "你自己更改的设置保持不变。",
                  "es": "Lo que cambies tú se mantiene.", "pt-br": "O que você mudar continua valendo.",
                  "fr": "Vos propres réglages restent.", "it": "Le tue modifiche restano.",
                  "de": "Eigene Änderungen bleiben."},
    "deck_suggest": {"en": "Steam Deck: turn on the Steam Deck settings.", "zh": "Steam Deck：请打开 Steam Deck 设置。",
                     "es": "Steam Deck: activa los Ajustes de Steam Deck.",
                     "pt-br": "Steam Deck: ligue as Configurações do Steam Deck.",
                     "fr": "Steam Deck : activez les Réglages Steam Deck.",
                     "it": "Steam Deck: attiva le Impostazioni Steam Deck.",
                     "de": "Steam Deck: Steam-Deck-Einstellungen einschalten."},
    "fullscreen": {"en": "Full screen", "zh": "全屏", "es": "Pantalla completa", "pt-br": "Tela cheia",
                   "fr": "Plein écran", "it": "Schermo intero", "de": "Vollbild"},
    "fullscreen_help": {"en": "Leave off in the Deck's Game Mode.", "zh": "在 Deck 的游戏模式下保持关闭。",
                        "es": "En el Modo Juego de la Deck, dejar en No.", "pt-br": "No Modo Jogo do Deck, deixe desligado.",
                        "fr": "En mode Jeu du Deck, laissez sur Non.", "it": "In Modalità Gioco del Deck, lascia No.",
                        "de": "Im Spielmodus des Decks aus lassen."},
    "deck_sets": {"en": "Sets:", "zh": "包含：", "es": "Fija:", "pt-br": "Define:", "fr": "Règle :", "it": "Imposta:",
                  "de": "Setzt:"},
    # [deckarg] the last start was "bash GT5/play.sh deck" (settings_menu.started_with_deck reads play.sh's note)
    "deck_by_arg": {"en": "On (play.sh deck)", "zh": "开（play.sh deck）", "es": "Sí (play.sh deck)",
                    "pt-br": "Ligado (play.sh deck)", "fr": "Oui (play.sh deck)", "it": "Sì (play.sh deck)",
                    "de": "An (play.sh deck)"},
    "deck_arg": {"en": "Last start: “play.sh deck”. It turns the Steam Deck settings on.",
                 "zh": "上次启动：“play.sh deck”，会打开 Steam Deck 设置。",
                 "es": "Último inicio: «play.sh deck». Activa los Ajustes de Steam Deck.",
                 "pt-br": "Último início: “play.sh deck”. Ele liga as Configurações do Steam Deck.",
                 "fr": "Dernier lancement : « play.sh deck ». Il active les Réglages Steam Deck.",
                 "it": "Ultimo avvio: “play.sh deck”. Attiva le Impostazioni Steam Deck.",
                 "de": "Letzter Start: „play.sh deck“. Er schaltet die Steam-Deck-Einstellungen ein."},
    "rb": {"en": "Fast brightness readings", "zh": "快速亮度读取", "es": "Lecturas rápidas de brillo",
           "pt-br": "Leitura rápida de brilho", "fr": "Mesure rapide de la luminosité",
           "it": "Lettura rapida della luminosità", "de": "Schnelle Helligkeitsmessung"},
    "rb_help": {"en": "Higher frame rate. Brightness follows a frame later.", "zh": "帧率更高。亮度晚一帧跟上。",
                "es": "Más fps. El brillo llega un fotograma después.", "pt-br": "Mais fps. O brilho chega um quadro depois.",
                "fr": "Plus d'images/s. La luminosité suit une image après.", "it": "Più fps. La luminosità arriva un fotogramma dopo.",
                "de": "Mehr fps. Die Helligkeit folgt ein Bild später."},
    "pool": {"en": "Reuse graphics memory", "zh": "重复使用显存", "es": "Reutilizar memoria gráfica",
             "pt-br": "Reutilizar memória gráfica", "fr": "Réutiliser la mémoire graphique",
             "it": "Riusa la memoria grafica", "de": "Grafikspeicher wiederverwenden"},
    "pool_help": {"en": "Off if you see flicker.", "zh": "如有闪烁请关闭。", "es": "Desactívalo si parpadea.",
                  "pt-br": "Desligue se piscar.", "fr": "À désactiver en cas de scintillement.",
                  "it": "Disattivala se sfarfalla.", "de": "Bei Flackern ausschalten."},
}


def T(texts, key):
    """(English, Chinese) of a launcher text key."""
    en, zh = texts.get(key, ("", "", 0))[:2]
    return {"en": en, "zh": zh} if zh else {"en": en}


def read(path):
    with open(path, encoding="utf-8-sig") as f:
        return f.read()


# ---- the launcher's page layout ---------------------------------------------------------------------------------

def page_positions(src, methods):
    """A sort key for any launcher line: the line itself inside a Build<Page>Page method, or (the call site of the
    helper method holding it, the line) when a helper adds rows for a page (WlookShadowRows, AddGripRows ...).
    Returns pos(line) -> (page or None, key tuple)."""
    import settings_inventory as inv
    lines = src.split("\n")
    calls = {}
    for n, line in enumerate(lines, 1):
        for m in re.finditer(r"\b([A-Z]\w+)\s*\(", line):
            calls.setdefault(m.group(1), []).append(n)
    memo = {}

    def pos(line, depth=0):
        meth = inv.method_at(methods, line)
        if meth is None or depth > 8:
            return None, (line,)
        mm = re.match(r"Build(\w+)Page$", meth)
        if mm:
            return mm.group(1), (line,)
        if meth not in memo:
            memo[meth] = (None, (line,))
            for c in calls.get(meth, []):
                cm = inv.method_at(methods, c)
                if cm and cm != meth:
                    memo[meth] = pos(c, depth + 1)
                    break
        page, key = memo[meth]
        return page, key + (line,)
    return pos


def headings(src, texts, pos):
    """[(page, sort key, level, text)] of AddPageHead(p, "k", ...) and AddSubHeading(p, T.Get("k"), ...)."""
    out = []
    for n, line in enumerate(src.split("\n"), 1):
        m = re.search(r'\bAddPageHead\(p, "([^"]+)"', line)
        lvl = 1
        if not m:
            m = re.search(r'\bAddSubHeading\(p, T\.Get\("([^"]+)"\)', line)
            lvl = 2
        if m and m.group(1) in texts:
            page, key = pos(n)
            if page:
                out.append((page, key, lvl, T(texts, m.group(1))))
    return out


def more_ranges(src):
    """[(first line, last line)] of each page's More (BeginMore(p, ...) to EndMore(p, ...))."""
    out, first = [], None
    for n, line in enumerate(src.split("\n"), 1):
        if re.search(r"= BeginMore\(p,", line):
            first = n
        elif re.search(r"= EndMore\(p,", line) and first is not None:
            out.append((first, n))
            first = None
    return out


# ---- choices the launcher computes -------------------------------------------------------------------------------

def method_body(src, sig):
    i = src.find(sig)
    if i < 0:
        return ""
    j = src.find("\n        }\n", i)
    return src[i:j if j > 0 else len(src)]


def ints_in(text):
    return [int(x.replace(" ", "")) for x in re.findall(r"-\s*\d+|\d+", text)]


def computed_choices(key, row, src, texts):
    """Choices of a list the launcher builds in code, as the launcher builds them (None: use what was parsed; a
    string: the program makes them where it runs, e.g. this PC's network addresses)."""
    cf = row.get("choices_from", "")
    name = cf.split(" ")[0] if cf else ""
    game = {"value": "", "label": T(texts, "cockpit.game")}
    if name == "CockpitChoices":
        inner = re.search(r"\{(.*)\}\s*,\s*(\S+)\s*,\s*(\S+)\s*\)", cf)
        if inner:
            plus, minus = inner.group(2), inner.group(3)
            out = [game]
            for v in ints_in(inner.group(1)):
                out.append({"value": str(v), "label": T(texts, plus if v > 0 else minus), "arg": abs(v)})
            return out
    if name in ("ChasePct", "c.ToArray"):
        body = method_body(src, "Choice[] ChasePct()" if name == "ChasePct" else "int AddGripRows(")
        m = re.search(r"new\[\] \{([^}]*)\}", body)
        if m:
            return [game] + [{"value": str(v), "label": {"en": "%d %%" % v}} for v in ints_in(m.group(1))]
    if name == "WindowSizes":
        body = method_body(src, "static Choice[] WindowSizes()")
        out = [{"value": "", "label": T(texts, "size.default")}]
        sizes = re.findall(r'new\[\] \{ "(\d+)", "(\d+)", "([^"]*)" \}', body)
        # The Steam Deck's screen, which the launcher (Windows) has no reason to list
        sizes.insert(1, ("1280", "800", " (Steam Deck)"))
        for w, h, extra in sizes:
            out.append({"value": "%sx%s" % (w, h), "label": {"en": "%s x %s%s" % (w, h, extra)}})
        return out
    if name == "ffb.ToArray" and key == "PS3_WHEEL_FFB":
        return [{"value": "", "label": T(texts, "size.default")}] + \
               [{"value": str(v), "label": {"en": "%d%%" % v}} for v in range(100, -1, -10)]
    if name == "LanAddressChoices":
        return "lan_addresses"
    if name == "uiLangs.ToArray":
        return "ui_langs"
    return None


def literal_choices(row):
    out, seen = [], set()
    for c in row.get("choices", []):
        v = c.get("value") or ""
        if v in seen:          # a list made one of two ways (LD_SHADERS: ShadersBgDefault): the first one
            continue
        seen.add(v)
        lab = c.get("label") or ""
        if re.search(r"[\s\[\]()+]", v) or re.search(r"\b(ToString|T\.Get)\b|\[ \d \]", lab):
            continue
        label = {"en": lab}
        if c.get("label_zh"):
            label["zh"] = c["label_zh"]
        out.append({"value": v, "label": label})
    return out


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
        for m in re.finditer(r"\bdeck ([A-Z][A-Z0-9_]*) (\S+?)(?:;|\s|$)", code):
            deck[m.group(1)] = m.group(2)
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


def lone_headings_out(items):
    """A small heading that has one row left here (the others do nothing on Linux) goes. Under More its row then comes
    before the first heading there; above it, the row stays where it is."""
    out, first = [], None                       # first: where More's first small heading is in `out`
    i = 0
    while i < len(items):
        it = items[i]
        if "heading" in it and it.get("level") == 2:
            j = i + 1
            while j < len(items) and "key" in items[j] and items[j].get("more") == it.get("more"):
                j += 1
            if j - i == 2:
                if it.get("more") and first is not None:
                    out.insert(first, items[i + 1])
                    first += 1
                else:
                    out.append(items[i + 1])
                i = j
                continue
            if it.get("more") and first is None:
                first = len(out)
        out.append(it)
        i += 1
    if [i for i, it in enumerate(out) if "heading" in it and not it.get("more")] == [0]:
        out.pop(0)                              # the only heading above More, over all of its rows: the page's name says it
    return out


def build(rt=None):
    import settings_inventory as inv
    import renderer_parity as rp
    rt = inv.find_runtime(rt)
    keys, _, _ = inv.collect(rt, os.path.join(GT5, "play.bat"))
    lists, wraps = rp.build_lists(rt), rp.wrap_files()
    src = read(LAUNCHER)
    toks = inv.tokens(src, False)
    texts = inv.launcher_texts(toks)
    methods = inv.launcher_methods(src)
    pos = page_positions(src, methods)
    starts, deck = play_sh()
    mores = more_ranges(src)

    def under_more(key_t):
        return any(a < key_t[0] < b for a, b in mores)

    entries = {}      # page -> [(sort key, item)]
    for page, key_t, lvl, text in headings(src, texts, pos):
        it = {"heading": text, "level": lvl}
        if under_more(key_t):
            it["more"] = True
        entries.setdefault(page, []).append((key_t, it))
    for key, row in inv.launcher_rows(src, toks, texts):
        page, key_t = pos(row["line"])
        if page is None:
            continue
        k = keys.get(key)
        if k is None:
            continue
        lin, why = verdict(key, rp.verdicts(key, k, lists, rt, wraps))
        if why == "launcher":          # about the launcher's own window or updates: nothing here to change
            continue
        item = {"key": key, "kind": {"list": "list", "tick box": "tick", "number": "number", "text": "text"}[row["kind"]],
                "label": {"en": row.get("label") or key}, "linux": lin}
        if row.get("label_zh"):
            item["label"]["zh"] = row["label_zh"]
        if row.get("help"):
            item["help"] = {"en": row["help"]}
            if row.get("help_zh"):
                item["help"]["zh"] = row["help_zh"]
        if why:
            item["why"] = why
        if under_more(key_t):
            item["more"] = True
        if key in starts:
            item["start"] = starts[key]
        if item["kind"] == "list":
            ch = computed_choices(key, row, src, texts) if row.get("computed") else None
            if isinstance(ch, str):
                item["choices_from"] = ch
                ch = []
            item["choices"] = ch if ch is not None else literal_choices(row)
            if key == "LD_RES_TARGET":      # not set is the video mode's own: 1080 on Windows, 720 here (play.sh)
                for c in item["choices"]:
                    c["value"] = c["value"] or "1080"
        elif item["kind"] == "tick":
            item["on"] = row.get("on_value") or "1"
        elif item["kind"] == "number":
            for f in ("min", "max", "step", "default", "decimals", "unit"):
                if row.get(f) is not None:
                    item[f] = row[f]
        elif item["kind"] == "text":
            item["max"] = row.get("max_chars") or 240
            if key in ("GT5_LAN_PASSWORD", "GT5_DISCORD_APP"):     # AddText(..., plain: true)
                item["plain"] = True
        entries.setdefault(page, []).append((key_t, item))

    pages, lang_row = [], []
    for page, nav in PAGES:
        items = [it for _, it in sorted(entries.get(page, []), key=lambda e: e[0])]
        # the page's own first heading is its title
        if items and "heading" in items[0] and items[0]["level"] == 1:
            items = items[1:]
        # this program's language goes on the Linux page
        for it in items:
            if it.get("key") == "GT5_LAUNCHER_LANG":
                it["label"] = {"ui": "language"}
                lang_row.append(it)
        items = [it for it in items if it.get("key") != "GT5_LAUNCHER_LANG"]
        # a heading of the launcher's windows and buttons (no setting rows under it) has nothing to head here
        kept = []
        for i, it in enumerate(items):
            if "heading" in it and page == "Mods":     # its headings are the mod and save windows', none a row's
                continue
            if "heading" in it:
                nxt = next((x for x in items[i + 1:] if "key" in x or ("heading" in x and x["level"] <= it["level"])),
                           None)
                if nxt is None or "key" not in nxt:
                    continue
            kept.append(it)
        # what does nothing on Linux: greyed, with the reason, last under the page's More
        off = [dict(it, more=True) for it in kept if it.get("linux") == "no"]
        if off and any("key" in it and it["linux"] != "no" for it in kept):
            kept = [it for it in kept if it.get("linux") != "no"]
            kept = [it for i, it in enumerate(kept) if "key" in it or (i + 1 < len(kept) and "key" in kept[i + 1])]
            kept = lone_headings_out(kept)
            kept += [{"heading": {"ui": "not_linux"}, "level": 2, "more": True}] + off
        elif off:                      # nothing on that page does anything here
            kept = []
        if any("key" in it for it in kept):
            pages.append({"id": page.lower(), "title": T(texts, nav), "items": kept})

    # The Linux page: this program's language, what only the Linux build has, and the Steam Deck settings.
    shaders_choices = [{"value": "1", "label": T(texts, "on")}, {"value": "0", "label": T(texts, "off")}]
    linux_items = lang_row + [
        {"key": "GT5_PRESET", "kind": "list", "label": {"ui": "deck_label"}, "help": {"ui": "deck_help"}, "linux": "yes",
         "choices": [{"value": "", "label": {"ui": "off"}}, {"value": "deck", "label": {"ui": "on"}}], "deck": True},
        {"key": "PS3RECOMP_VK_FULLSCREEN", "kind": "tick", "on": "1", "label": {"ui": "fullscreen"},
         "help": {"ui": "fullscreen_help"}, "linux": "yes"},
        {"key": "PS3RECOMP_VK_ASYNC_SHADERS", "kind": "list", "label": T(texts, "shaders"),
         "linux": "yes", "choices": shaders_choices, "start": starts.get("PS3RECOMP_VK_ASYNC_SHADERS", "1")},
        {"key": "VK_RB_ASYNC", "kind": "list", "label": {"ui": "rb"}, "help": {"ui": "rb_help"},
         "linux": "yes", "choices": shaders_choices, "start": starts.get("VK_RB_ASYNC", "1")},
        {"key": "VK_IMAGE_POOL", "kind": "list", "label": {"ui": "pool"}, "help": {"ui": "pool_help"}, "linux": "yes",
         "choices": [{"value": "", "label": {"ui": "on"}}, {"value": "0", "label": {"ui": "off"}}]},
    ]
    pages.insert(0, {"id": "linux", "title": {"ui": "linux_page"}, "items": linux_items})

    ladder = None
    m = re.search(r'static readonly string\[\] DetailSteps = \{([^}]*)\};', src)
    t = re.search(r"static readonly string\[\]\[\] DetailTable =\s*\{(.*?)\n        \};", src, re.S)
    if m and t:
        steps = re.findall(r'"([^"]*)"', m.group(1))
        rows = [re.findall(r'"([^"]*)"', r) for r in re.findall(r"new\[\] \{([^}]*)\}", t.group(1))]
        ladder = {"key": "GT5_DETAIL", "steps": steps, "table": rows}

    return {
        "format": 1,
        "made_by": "GT5/scripts/linux_settings_gen.py from share_docs/launcher/GT5Launcher.cs, the game's code and "
                   "GT5/play.sh. Don't edit: run it again.",
        "langs": [list(x) for x in LANGS],
        "ui": UI,
        "pages": pages,
        "detail_ladder": ladder,
        "play_sh": starts,
        "deck": deck,
    }


def dumps(table):
    return json.dumps(table, ensure_ascii=False, indent=1, sort_keys=True) + "\n"


def check(rt=None):
    """"" when GT5/linux/settings_pages.json is what the sources make now, else a few words on what differs."""
    want = dumps(build(rt))
    try:
        have = read(OUT)
    except OSError:
        return "the file is missing"
    if have.replace("\r\n", "\n") == want:
        return ""
    try:
        a, b = json.loads(have), json.loads(want)
        ka = {it["key"] for p in a["pages"] for it in p["items"] if "key" in it}
        kb = {it["key"] for p in b["pages"] for it in p["items"] if "key" in it}
        if ka != kb:
            return "rows added: %s; gone: %s" % (", ".join(sorted(kb - ka)) or "none", ", ".join(sorted(ka - kb)) or "none")
    except (ValueError, KeyError):
        pass
    return "texts, choices or verdicts changed"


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
    n = sum(1 for p in table["pages"] for it in p["items"] if "key" in it)
    print("%d pages, %d rows -> %s" % (len(table["pages"]), n, os.path.relpath(OUT, DEV)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
