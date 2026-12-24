#!/usr/bin/env python3
"""Tests for the Linux settings program (GT5/linux/settings_menu.py) and its table's generator
(linux_settings_gen.py): GT5/settings.sh read and written as bash reads it, play.sh's and the Steam Deck block's
values, the Detail ladder, setup.sh --deck's line, the numbered and the full-screen menus (with a stand-in for
curses, so they run where Python has no curses), controller events. Runs in a scratch folder; reads the real
settings_pages.json and GT5/lang.

    python GT5/scripts/test_linux_settings.py
"""
import json
import os
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
GT5 = os.path.dirname(HERE)
sys.path.insert(0, os.path.join(GT5, "linux"))
sys.path.insert(0, HERE)
import settings_menu as sm  # noqa: E402
import linux_settings_gen as gen  # noqa: E402

with open(os.path.join(GT5, "linux", "settings_pages.json"), encoding="utf-8") as _f:
    TABLE = json.load(_f)
BASH = shutil.which("bash")


class Scratch(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.dir = self.tmp.name
        self.m = sm.Model(self.dir, TABLE, deck=False, options={"detail": False, "native": False}, addresses=["192.0.2.7"])
        self.t = sm.Texts(TABLE, "en", os.path.join(GT5, "lang"))

    def tearDown(self):
        self.tmp.cleanup()

    def file(self):
        with open(os.path.join(self.dir, "settings.sh"), encoding="utf-8") as f:
            return f.read()

    def reload(self, **kw):
        return sm.Model(self.dir, TABLE, deck=kw.get("deck", False), options={"detail": False, "native": False},
                        addresses=["192.0.2.7"])


class FirstTest(Scratch):
    """A new install's resolution, and the two copies of the launcher's rules."""

    def test_cards_as_the_launcher_sees_them(self):
        for name, mb, tier in (("NVIDIA GeForce GTX 1650", 4096, 1), ("NVIDIA GeForce GTX 1650 SUPER", 4096, 2), ("NVIDIA GeForce GTX 1660", 6144, 2),
                               ("NVIDIA GeForce GTX 1060 3GB", 3072, 1), ("NVIDIA GeForce GTX 1080 Ti", 0, 3), ("NVIDIA GeForce RTX 2070 SUPER", 0, 3),
                               ("NVIDIA GeForce RTX 3060", 0, 3), ("NVIDIA GeForce RTX 4060 Laptop GPU", 8000, 2), ("NVIDIA GeForce RTX 4070", 0, 4),
                               ("NVIDIA GeForce RTX 5070 Ti", 0, 4), ("AMD Radeon RX 6800 XT (RADV NAVI21)", 16384, 4), ("AMD Radeon RX 580 Series (RADV POLARIS10)", 8192, 2),
                               ("Advanced Micro Devices, Inc. [AMD/ATI] Navi 22 [Radeon RX 6700/6700 XT/6750 XT / 6800M/6850M XT] (rev c1)", 12272, 2),
                               ("AMD Custom GPU 0932 (RADV VANGOGH)", 1024, 0), ("AMD Radeon 780M (RADV PHOENIX)", 512, 1), ("Intel(R) UHD Graphics 630 (CFL GT2)", 0, 0),
                               ("Intel(R) Arc(tm) A770 Graphics (DG2)", 16000, 3), ("AMD Radeon Graphics (RADV RENOIR)", 512, 0), ("", 0, -1)):
            self.assertEqual(sm.gpu_tier(name, mb), tier, name)

    def test_lines(self):
        for tier, w, h, want in ((1, 1920, 1080, "1080"), (0, 1920, 1080, ""), (-1, 3840, 2160, ""), (2, 2560, 1440, "1440"), (2, 3440, 1440, "1080"), (3, 3440, 1440, "1440"),
                                 (3, 3840, 2160, "1440"), (4, 3840, 2160, "2160"), (4, 1440, 2560, "1440"), (4, 1280, 720, ""), (4, 0, 0, "")):
            self.assertEqual(sm.first_lines(tier, w, h), want, (tier, w, h))

    def test_first_start(self):
        self.assertIn("1440p", sm.first_start(self.m, ("NVIDIA GeForce RTX 3060", 0), (2560, 1440)))
        self.assertIn("export LD_RES_TARGET=1440\n", self.file())
        self.assertEqual(sm.first_start(self.reload(), ("NVIDIA GeForce RTX 4090", 0), (3840, 2160)), "", "chosen already: kept")
        self.assertIn("export LD_RES_TARGET=1440\n", self.file())

    def test_first_start_leaves_a_deck_alone(self):
        self.assertEqual(sm.first_start(self.reload(deck=True), ("NVIDIA GeForce RTX 4090", 0), (3840, 2160)), "")
        self.m.set("GT5_PRESET", "deck")
        self.assertEqual(sm.first_start(self.reload(), ("NVIDIA GeForce RTX 4090", 0), (3840, 2160)), "")

    def test_the_screen(self):
        d = os.path.join(self.dir, "sys/class/drm")
        for n, st, modes in (("card1-DP-1", "connected", "2560x1440\n1920x1080\n"), ("card1-HDMI-A-1", "disconnected", ""), ("card1-eDP-1", "connected", "1920x1200\n")):
            os.makedirs(os.path.join(d, n))
            for f, t in (("status", st + "\n"), ("modes", modes)):
                with open(os.path.join(d, n, f), "w") as o:
                    o.write(t)
        old, sm.run_text = sm.run_text, lambda *c: "DP-1 connected primary 2560x1440+0+0\n" if c[0] == "xrandr" else ""
        try:
            self.assertEqual(sm.this_screen(self.dir), (2560, 1440))
            sm.run_text = lambda *c: ""
            self.assertEqual(sm.this_screen(self.dir), (1920, 1200))
        finally:
            sm.run_text = old

    def test_the_card(self):
        old, sm.run_text = sm.run_text, lambda *c: ("GPU0:\n\tdeviceType = PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU\n\tdeviceName = AMD Radeon Graphics (RADV RENOIR)\n"
                                                    "GPU1:\n\tdeviceType = PHYSICAL_DEVICE_TYPE_DISCRETE_GPU\n\tdeviceName = AMD Radeon RX 6600 (RADV NAVI23)\n") if c[0] == "vulkaninfo" else ""
        try:
            self.assertEqual(sm.this_card(self.dir)[0], "AMD Radeon RX 6600 (RADV NAVI23)")
            sm.run_text = lambda *c: "03:00.0 VGA compatible controller: Advanced Micro Devices, Inc. [AMD/ATI] Navi 23 [Radeon RX 6600]\n" if c[0] == "lspci" else ""
            self.assertEqual(sm.gpu_tier(sm.this_card(self.dir)[0]), 3)
        finally:
            sm.run_text = old

    def test_the_row_says_what_is_drawn(self):
        row = self.m.rows["LD_RES_TARGET"]
        self.assertEqual(self.m.shown(row, self.t), "720p")          # play.sh's 720 mode
        self.m.choose("LD_RES_TARGET", "1080")
        self.assertIn("export LD_RES_TARGET=1080\n", self.file())
        self.assertEqual(self.reload().shown(row, self.t), "1080p")
        self.m.choose("LD_RES_TARGET", "720")
        self.assertNotIn("LD_RES_TARGET", self.file())
        self.m.choose("PS3_VIDEO_MODE", "1080")
        self.assertEqual(self.m.shown(row, self.t), "1080p")


class FileTest(Scratch):
    def test_values_bash_reads_back(self):
        vals = {"PS3_USER_NAME": "Jo's car", "GT5_MUSIC_DIR": "/home/deck/My Music/$HOME `x`", "PS3_KEYS": "cross:W,square:Space",
                "GT5_TELEMETRY_ADDR": "127.0.0.1:20777", "GT5_PHOTO_DIR": "C:\\photos\\\"new\"", "PS3_LANG": "pt-br",
                "GT5_LAN_PEERS": "192.168.1.2,192.168.1.3", "GT5_MUSIC_RACE_DIR": "música/赛车"}
        for k, v in vals.items():
            self.m.set(k, v)
        m2 = self.reload()
        for k, v in vals.items():
            self.assertEqual(m2.value(k), (v, "file"), k)
        if BASH:
            names = sorted(vals)
            script = ". ./settings.sh; " + "; ".join('printf "%%s\\0" "$%s"' % n for n in names)
            out = subprocess.run([BASH, "-c", script], cwd=self.dir, capture_output=True).stdout.decode("utf-8")
            self.assertEqual(out.split("\0")[:-1], [vals[n] for n in names])

    def test_own_lines_stay(self):
        with open(os.path.join(self.dir, "settings.sh"), "w", encoding="utf-8", newline="\n") as f:
            f.write("# mine\nexport PS3_WHEEL_PEDALS=inverted\nexport GT5_SPEED=30\nalias x=y\nexport A=1 B=2\n")
        m = self.reload()
        self.assertEqual(m.value("GT5_SPEED"), ("30", "file"))
        m.set("GT5_SPEED", "")
        m.set("PS3_VIDEO_MODE", "1080")
        self.assertEqual(self.file(), "# mine\nexport PS3_WHEEL_PEDALS=inverted\nalias x=y\nexport A=1 B=2\n"
                                      "export PS3_VIDEO_MODE=1080\n")

    def test_last_line_wins_and_one_line_left(self):
        with open(os.path.join(self.dir, "settings.sh"), "w", encoding="utf-8") as f:
            f.write("export LD_ANISO=8\nexport LD_ANISO=4\n")
        m = self.reload()
        self.assertEqual(m.value("LD_ANISO")[0], "4")
        m.set("LD_ANISO", "2")
        self.assertEqual(self.file(), "export LD_ANISO=2\n")

    def test_play_sh_values(self):
        # play.sh exports PS3_VIDEO_MODE=720 and PS3_SKIP_INTRO=once before it reads settings.sh
        self.assertEqual(self.m.value("PS3_VIDEO_MODE"), ("720", "play.sh"))
        self.m.set("PS3_VIDEO_MODE", "720")
        self.assertFalse(os.path.exists(os.path.join(self.dir, "settings.sh")) and "PS3_VIDEO_MODE" in self.file())
        self.m.set("PS3_SKIP_INTRO", "")
        self.assertIn("unset PS3_SKIP_INTRO\n", self.file())
        self.assertEqual(self.reload().value("PS3_SKIP_INTRO"), ("", "file"))
        self.m.set("PS3_SKIP_INTRO", "once")
        self.assertNotIn("PS3_SKIP_INTRO", self.file())

    def test_number_default_is_no_line(self):
        self.m.set("PAD_RUMBLE_STRENGTH", "100")
        self.assertFalse(os.path.exists(os.path.join(self.dir, "settings.sh")) and "PAD_RUMBLE" in self.file())
        self.m.set("PAD_RUMBLE_STRENGTH", "60")
        self.assertIn("export PAD_RUMBLE_STRENGTH=60", self.file())


class FileSafetyTest(Scratch):
    """rev1 (18 Dec): what a player's own file may hold, and paths typed with ~."""

    def write_bytes(self, data):
        with open(os.path.join(self.dir, "settings.sh"), "wb") as f:
            f.write(data)

    def read_bytes(self):
        with open(os.path.join(self.dir, "settings.sh"), "rb") as f:
            return f.read()

    def test_not_utf8_bytes_kept(self):
        # a Latin-1 name (a line copied from a Windows settings.bat): no crash at start, the bytes come back unchanged
        self.write_bytes(b"# mine\nexport PS3_USER_NAME=Jos\xe9\nexport GT5_SPEED=30\n")
        m = self.reload()
        self.assertEqual(m.value("GT5_SPEED"), ("30", "file"))
        m.choose("PS3_VIDEO_MODE", "1080")
        self.assertEqual(self.read_bytes(), b"# mine\nexport PS3_USER_NAME=Jos\xe9\nexport GT5_SPEED=30\n"
                                            b"export PS3_VIDEO_MODE=1080\n")

    def test_bom_and_crlf(self):
        self.write_bytes(b"\xef\xbb\xbfexport GT5_SPEED=30\r\nexport LD_ANISO=4\r\n")
        m = self.reload()
        self.assertEqual(m.value("GT5_SPEED"), ("30", "file"))
        m.choose("LD_ANISO", "8")
        self.assertEqual(self.read_bytes(), b"export GT5_SPEED=30\nexport LD_ANISO=8\n")

    def test_tilde_path_reaches_the_home_folder(self):
        for typed, line in (("~/My Music", "export GT5_MUSIC_DIR=~/'My Music'"), ("~/Music", "export GT5_MUSIC_DIR=~/Music"),
                            ("~", "export GT5_MUSIC_DIR=~")):
            self.m.choose("GT5_MUSIC_DIR", typed)
            self.assertIn(line + "\n", self.file())
            self.assertEqual(self.reload().value("GT5_MUSIC_DIR"), (typed, "file"))
            if BASH:
                out = subprocess.run([BASH, "-c", '. ./settings.sh; printf "%s" "$GT5_MUSIC_DIR"'], cwd=self.dir,
                                     capture_output=True, env=dict(os.environ, HOME="/home/deck")).stdout.decode("utf-8")
                self.assertEqual(out, "/home/deck" + typed[1:])
        self.m.choose("GT5_MUSIC_DIR", "/a/~b")                # a ~ further on is the folder's own name
        self.assertIn("export GT5_MUSIC_DIR='/a/~b'\n", self.file())

    def test_change_made_elsewhere_is_kept(self):
        m = self.reload()
        m.choose("LD_ANISO", "4")
        with open(os.path.join(self.dir, "settings.sh"), "a", encoding="utf-8") as f:
            f.write("export GT5_PRESET=deck\n")                # setup.sh --deck while the menu is open
        m.choose("LD_ANISO", "8")
        self.assertIn("export GT5_PRESET=deck\n", self.file())

    def test_number_text(self):
        row = {"min": 0, "max": 100, "decimals": 0}
        self.assertEqual(sm.number_text(row, "150"), "100")
        self.assertEqual(sm.number_text(row, " 42 "), "42")
        self.assertEqual(sm.number_text(row, ""), "")
        for bad in ("abc", "inf", "nan", "-inf"):
            self.assertIsNone(sm.number_text(row, bad), bad)
        self.assertEqual(sm.number_text({"min": 0, "max": 5, "decimals": 1}, "2,5"), "2.5")


class DeckTest(Scratch):
    def test_deck_block_values_and_own_wins(self):
        self.m.choose("GT5_PRESET", "deck")
        self.assertEqual(self.file().splitlines()[-1], "export GT5_PRESET=deck")
        self.assertEqual(self.m.value("PS3_WINDOW_SIZE"), ("1280x800", "deck"))
        self.assertEqual(self.m.value("GT5_SPEED"), ("", "game"))      # 60, the game's own (30 until 22 Dec 2026)
        self.m.choose("PS3_WINDOW_SIZE", "1920x1080")
        self.assertEqual(self.m.value("PS3_WINDOW_SIZE"), ("1920x1080", "file"))
        # "Default" over the Deck block: an empty value (the block fills only names not set at all)
        self.m.choose("PS3_WINDOW_SIZE", "")
        self.assertIn("export PS3_WINDOW_SIZE=\n", self.file())
        self.assertEqual(self.m.value("PS3_WINDOW_SIZE"), ("", "file"))
        self.m.choose("PS3_WINDOW_SIZE", "1280x800")
        self.assertNotIn("PS3_WINDOW_SIZE", self.file())

    def test_play_sh_deck_block_matches_table(self):
        starts, deck = gen.play_sh()
        self.assertEqual(deck, TABLE["deck"])
        self.assertNotIn("GT5_SPEED", deck)                  # 60: AlexWooz's Deck, 51 to 57 in races (#44)
        self.assertEqual(deck.get("PS3_WINDOW_SIZE"), "1280x800")
        self.assertEqual(starts.get("PS3_VIDEO_MODE"), "720")
        self.assertEqual(starts.get("VK_RB_ASYNC"), "1")    # AlexWooz's +14 % on a Deck (#44), on for every Linux PC
        self.assertNotIn("VK_RB_ASYNC", deck)
        self.assertNotIn("VK_IMAGE_POOL", deck)              # on for every Linux player by default

    def test_deck_row_says_what_it_sets(self):
        t = self.t
        row = TABLE_ROWS["GT5_PRESET"]
        notes = self.m.deck_note(row, t)
        self.assertEqual(len(notes), 1)
        self.assertIn("1280", notes[0])
        self.assertEqual(self.m.deck_note(TABLE_ROWS["GT5_SPEED"], t), [])
        self.m.choose("GT5_PRESET", "deck")
        self.assertEqual(self.m.value("VK_RB_ASYNC")[0], "1")
        self.m.choose("VK_RB_ASYNC", "0")
        self.assertIn("export VK_RB_ASYNC=0\n", self.file())

    def test_setup_sh_deck_line(self):
        # setup.sh --deck writes "export GT5_PRESET=deck" and --deck off drops every line matching this pattern
        with open(os.path.join(GT5, os.pardir, "share_docs", "setup.sh"), encoding="utf-8") as f:
            setup = f.read()
        self.assertIn("export GT5_PRESET=deck", setup)
        pat = re.compile(r"^[ \t]*export[ \t][ \t]*GT5_PRESET=")
        self.assertIn("^[[:space:]]*export[[:space:]][[:space:]]*GT5_PRESET=", setup)
        self.m.choose("GT5_PRESET", "deck")
        lines = self.file().splitlines()
        self.assertTrue(any(pat.match(l) for l in lines))
        with open(os.path.join(self.dir, "settings.sh"), "w", encoding="utf-8") as f:
            f.write("\n".join(l for l in lines if not pat.match(l)) + "\n")
        self.assertEqual(self.reload().value("GT5_PRESET"), ("", "game"))

    def test_play_sh_deck_shown(self):
        # rev1: "bash GT5/play.sh deck" turned the Deck settings on and the program showed the rows without them
        with open(os.path.join(GT5, "play.sh"), encoding="utf-8") as f:
            play = f.read()
        self.assertIn('how="play.sh deck"', play)
        self.assertIn('notes="Steam Deck settings: on ($how)."', play)
        self.assertIn("sed 's/^/[play.sh] /'", play)
        self.assertEqual(sm.PLAY_DECK_NOTE, "[play.sh] " + "Steam Deck settings: on (%s)." % "play.sh deck")
        logs = os.path.join(self.dir, "logs")
        os.makedirs(logs)
        err = os.path.join(logs, "play.err")
        self.assertFalse(self.reload().deck_arg)                    # no log yet
        with open(err, "w", encoding="utf-8") as f:
            f.write(sm.PLAY_DECK_NOTE + "\n[play.sh] Not used on Linux (Windows only): PS3_WHEEL\n[RSX vulkan] ...\n")
        m = self.reload()
        t = self.t
        row = TABLE_ROWS["GT5_PRESET"]
        self.assertTrue(m.deck_arg and m.deck_on() and m.deck_by_arg_only())
        self.assertEqual(m.value("PS3_WINDOW_SIZE"), ("1280x800", "deck"))
        self.assertEqual(m.shown(row, t), t.u("deck_by_arg"))
        self.assertIn(t.u("deck_arg"), m.note(row, t))
        ws = TABLE_ROWS["PS3_WINDOW_SIZE"]
        self.assertIn(t.u("deck_value", m.shown(ws, t, "1280x800")), m.note(ws, t))
        # the Deck's own value picked: written, so a start without "deck" has it too; "" over it: an empty value
        m.choose("GT5_SPEED", "30")
        self.assertIn("export GT5_SPEED=30\n", self.file())
        m.choose("PS3_WINDOW_SIZE", "")
        self.assertIn("export PS3_WINDOW_SIZE=\n", self.file())
        # the row turned on as well: said by the row itself, no note about the start
        m.choose("GT5_PRESET", "deck")
        self.assertFalse(m.deck_by_arg_only())
        self.assertEqual(m.shown(row, t), t.u("on"))
        self.assertNotIn(t.u("deck_arg"), m.note(row, t))
        # a start through GT5_PRESET=deck or without deck: nothing of play.sh deck
        for first in ("[play.sh] Steam Deck settings: on (GT5_PRESET=deck).\n", "[play.sh] Not used on Linux: X\n", ""):
            with open(err, "w", encoding="utf-8") as f:
                f.write(first + "Gran Turismo 5\n")
            self.assertFalse(self.reload().deck_arg, first)

    def test_deck_detected(self):
        d = os.path.join(self.dir, "dmi")
        os.makedirs(d)
        for name, want in (("Jupiter\n", True), ("Galileo\n", True), ("Z790 AORUS\n", False)):
            with open(os.path.join(d, "product_name"), "w") as f:
                f.write(name)
            self.assertEqual(sm.is_steam_deck(d), want)


class LadderTest(Scratch):
    def test_step_writes_its_column_and_custom(self):
        lad = TABLE["detail_ladder"]
        self.assertEqual(lad["steps"][3], "vlight")
        self.m.choose("GT5_DETAIL", "vlight")
        col = {r[0]: r[4] for r in lad["table"]}
        for k, want in col.items():
            if want != "^" and TABLE_ROWS.get(k, {}).get("linux") != "no":
                self.assertEqual(self.m.value(k)[0], want, k)
        self.assertTrue(self.m.detail_holds(3))
        self.m.choose("PS3_CAR_DETAIL", "70")
        self.assertEqual(self.m.value("GT5_DETAIL")[0], "custom")
        self.m.choose("GT5_DETAIL", "")
        self.assertEqual(self.m.value("PS3_CAR_DETAIL"), ("", "game"))
        self.assertEqual(self.m.value("GT5_SPEED"), ("", "game"))

    def test_windows_only_keys_left_alone(self):
        self.m.choose("GT5_DETAIL", "1999")
        self.assertNotIn("GT5_LOOK_PIXELS", self.file())      # DirectX 12's look pass: nothing on Linux


TABLE_ROWS = {it["key"]: it for p in TABLE["pages"] for it in p["items"] if "key" in it}


class TableTest(unittest.TestCase):
    def test_every_launcher_page_and_rows(self):
        ids = [p["id"] for p in TABLE["pages"]]
        self.assertEqual(ids[:6], ["linux", "display", "performance", "camera", "controls", "game"])
        self.assertGreater(len(TABLE_ROWS), 140)
        for k in ("LD_RES_TARGET", "GT5_SPEED", "PS3_VIDEO_MODE", "GT5_DETAIL", "PAD_TRIGGERS", "GT5_LAN"):
            self.assertEqual(TABLE_ROWS[k]["linux"], "yes", k)
        for k in ("LD_AA", "GT5_LOOK", "PS3_MONITOR", "GT5_RENDERER", "GT5_HUD_RADAR_POS"):
            self.assertEqual(TABLE_ROWS[k]["linux"], "no", k)
            self.assertIn("why", TABLE_ROWS[k])
        self.assertEqual(TABLE_ROWS["PS3_CAR_DETAIL"]["linux"], "detail")
        # automatic detail and 30 fps in B-Spec come with the Detail settings, city tracks and the shadow rates with the
        # hooks (GT5_PPU_NATIVE), the menus' rate and the lighter background are in every build
        for k in ("GT5_AUTO_DETAIL", "GT5_BSPEC_LIGHT"):
            self.assertEqual(TABLE_ROWS[k]["linux"], "detail", k)
        for k in ("GT5_HEAVY_TRACKS", "PS3_SHADOW_RATE", "PS3_SHADOW_FAR_RATE"):
            self.assertEqual(TABLE_ROWS[k]["linux"], "native", k)
        for k in ("GT5_MENU_FPS", "GT5_BACKGROUND"):
            self.assertEqual(TABLE_ROWS[k]["linux"], "yes", k)

    def test_no_computed_junk_in_choices(self):
        for k, it in TABLE_ROWS.items():
            for c in it.get("choices", []):
                self.assertNotRegex(c["value"], r"[\s\[\]()+]", k)
                self.assertNotIn("ToString", json.dumps(c["label"]), k)

    def test_cockpit_choices_formatted(self):
        it = TABLE_ROWS["PS3_COCKPIT_FOV"]
        self.assertEqual([c["value"] for c in it["choices"]][:3], ["", "-10", "-5"])
        t = sm.Texts(TABLE, "en", os.path.join(GT5, "lang"))
        m = sm.Model(tempfile.gettempdir(), TABLE, deck=False, options={})
        labels = dict(m.choices(it, t))
        self.assertNotIn("{0}", labels["10"])
        self.assertIn("10", labels["10"])

    def test_texts_in_every_language(self):
        for code, _ in TABLE["langs"]:
            t = sm.Texts(TABLE, code, os.path.join(GT5, "lang"))
            for key in TABLE["ui"]:
                self.assertTrue(t.u(key), (code, key))
        es = sm.Texts(TABLE, "es", os.path.join(GT5, "lang"))
        self.assertNotEqual(es.t(TABLE_ROWS["GT5_SPEED"]["label"]), "Frame rate")
        zh = sm.Texts(TABLE, "zh", os.path.join(GT5, "lang"))
        self.assertEqual(zh.t(TABLE_ROWS["GT5_SPEED"]["label"]), TABLE_ROWS["GT5_SPEED"]["label"]["zh"])

    def test_system_lang(self):
        self.assertEqual(sm.system_lang({"LANG": "pt_BR.UTF-8"}), "pt-br")
        self.assertEqual(sm.system_lang({"LANG": "de_DE.UTF-8"}), "de")
        self.assertEqual(sm.system_lang({"LC_ALL": "C", "LANG": "zh_CN.UTF-8"}), "zh")
        self.assertEqual(sm.system_lang({}), "en")


class PadTest(unittest.TestCase):
    def ev(self, value, typ, num):
        return struct.pack("IhBB", 0, value, typ, num)

    def test_events(self):
        p = sm.Pad(paths=[])
        self.assertEqual(p.event(self.ev(1, 1, 0)), "enter")
        self.assertEqual(p.event(self.ev(1, 1, 1)), "back")
        self.assertEqual(p.event(self.ev(0, 1, 0)), None)
        self.assertEqual(p.event(self.ev(1, 0x81, 0)), None)          # the starting state
        self.assertEqual(p.event(self.ev(-32767, 2, 7)), "up")       # D-pad as a hat
        self.assertEqual(p.event(self.ev(-32767, 2, 7)), None)       # held: once
        self.assertEqual(p.event(self.ev(0, 2, 7)), None)
        self.assertEqual(p.event(self.ev(32767, 2, 1)), "down")      # left stick
        self.assertEqual(p.event(self.ev(1, 1, 14)), "down")         # D-pad as buttons

    def test_buttons_by_what_the_driver_says(self):
        # joydev numbers buttons in key-code order; JSIOCGBTNMAP gives the codes (linux/input-event-codes.h)
        xpad = [0x130, 0x131, 0x133, 0x134, 0x136, 0x137, 0x13a, 0x13b, 0x13c, 0x13d, 0x13e,
                0x2c0, 0x2c1, 0x2c2, 0x2c3]                           # Steam Input / xpad, D-pad as buttons
        dualsense = [0x130, 0x131, 0x133, 0x134, 0x136, 0x137, 0x138, 0x139, 0x13a, 0x13b, 0x13c, 0x13d, 0x13e]
        deck = [0x130, 0x131, 0x133, 0x134, 0x136, 0x137, 0x138, 0x139, 0x13a, 0x13b, 0x13c, 0x13d, 0x13e,
                0x220, 0x221, 0x222, 0x223]                           # hid-steam: the D-pad as BTN_DPAD_*
        self.assertEqual(sm.Pad.buttons(xpad), sm.Pad.FIXED)
        ds = sm.Pad.buttons(dualsense)
        self.assertEqual((ds.get(0), ds.get(1), ds.get(9)), ("enter", "back", "quit"))   # cross, circle, options
        self.assertNotIn(7, ds)                                       # R2 doesn't quit
        self.assertNotIn(11, ds)                                      # L3 doesn't move
        dk = sm.Pad.buttons(deck)
        self.assertEqual([dk.get(i) for i in (9, 13, 14, 15, 16)], ["quit", "up", "down", "left", "right"])
        self.assertNotIn(7, dk)
        generic = [0x120, 0x121, 0x122, 0x123, 0x124, 0x125, 0x126, 0x127, 0x128, 0x129]   # BTN_TRIGGER ...
        self.assertEqual(sm.Pad.buttons(generic), sm.Pad.FIXED)
        self.assertEqual(sm.Pad.buttons(None), sm.Pad.FIXED)
        p = sm.Pad(paths=[])
        self.assertEqual(p.event(self.ev(1, 1, 7), ds), None)
        self.assertEqual(p.event(self.ev(1, 1, 9), ds), "quit")


class PlainMenuTest(Scratch):
    def test_pick_frame_rate(self):
        pages = [p["id"] for p in TABLE["pages"]]
        rows = [it["key"] for it in TABLE["pages"][pages.index("display")]["items"] if "key" in it]
        speed = TABLE_ROWS["GT5_SPEED"]
        n30 = [c["value"] for c in speed["choices"]].index("30") + 1
        answers = iter([str(pages.index("display") + 1), str(rows.index("GT5_SPEED") + 1), str(n30), "", "q"])
        out = []
        sm.PlainMenu(self.m, self.t, inp=lambda p: next(answers), out=out.append).run()
        self.assertIn("export GT5_SPEED=30", self.file())
        self.assertFalse(any("Not on Linux" in line for line in out))      # only under More

    def test_more_opens_and_is_remembered(self):
        pages = [p["id"] for p in TABLE["pages"]]
        page = TABLE["pages"][pages.index("display")]
        main = [it for it in page["items"] if not it.get("more")]
        answers = iter([str(pages.index("display") + 1), str(len(main) + 1), "", "q"])
        out = []
        sm.PlainMenu(self.m, self.t, inp=lambda p: next(answers), out=out.append).run()
        self.assertIn("export GT5_LAUNCHER_MORE=display", self.file())
        self.assertTrue(any("Not on Linux" in line for line in out))
        self.assertEqual(len(self.m.page_items(page)), len(page["items"]) + 1)
        self.m.more_turn(page)
        self.assertEqual(len(self.m.page_items(page)), len(main) + 1)
        self.assertNotIn("GT5_LAUNCHER_MORE", self.file())

    def test_greyed_row_is_not_changed(self):
        pages = [p["id"] for p in TABLE["pages"]]
        page = TABLE["pages"][pages.index("display")]
        self.m.more_turn(page)
        rows = [it.get("key") for it in self.m.page_items(page) if "heading" not in it]
        answers = iter([str(pages.index("display") + 1), str(rows.index("LD_AA") + 1), "2", "", "q"])
        sm.PlainMenu(self.m, self.t, inp=lambda p: next(answers), out=lambda s: None).run()
        self.assertNotIn("LD_AA", self.file())

    def name_prompt(self, last):
        """The Game page's Player name row, then `last` at its value prompt (a text, or an exception to raise)."""
        self.m.choose("PS3_USER_NAME", "Kaz")
        pages = [p["id"] for p in TABLE["pages"]]
        rows = [it["key"] for it in TABLE["pages"][pages.index("game")]["items"] if "key" in it]
        answers = [str(pages.index("game") + 1), str(rows.index("PS3_USER_NAME") + 1), last]

        def inp(prompt):
            a = answers.pop(0) if answers else "q"
            if isinstance(a, type) and issubclass(a, BaseException):
                raise a()
            return a
        sm.PlainMenu(self.m, self.t, inp=inp, out=lambda s: None).run()
        return self.reload().value("PS3_USER_NAME")[0]

    def test_value_prompt_end_of_input_keeps(self):
        self.assertEqual(self.name_prompt(EOFError), "Kaz")      # Ctrl-D: was written as the name "q"

    def test_value_prompt_esc_keeps(self):
        self.assertEqual(self.name_prompt("\x1b"), "Kaz")        # "Esc: keep it as it is": was an empty name

    def test_value_prompt_number_clamped(self):
        pages = [p["id"] for p in TABLE["pages"]]
        ctl = [it for it in TABLE["pages"][pages.index("controls")]["items"] if "key" in it]
        n = [it["key"] for it in ctl].index("PAD_RUMBLE_STRENGTH")
        answers = iter([str(pages.index("controls") + 1), str(n + 1), "100000", "", "q"])
        sm.PlainMenu(self.m, self.t, inp=lambda p: next(answers), out=lambda s: None).run()
        self.assertEqual(self.m.value("PAD_RUMBLE_STRENGTH")[0], sm.number_text(ctl[n], "100000"))
        self.assertNotIn("100000", self.file())


class FakeCurses:
    KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_ENTER, KEY_BACKSPACE, KEY_PPAGE, KEY_NPAGE = range(259, 267)
    A_BOLD, A_DIM, A_REVERSE, A_UNDERLINE = 1, 2, 4, 8
    error = Exception

    def curs_set(self, n):
        pass

    def beep(self):
        pass


class FakeScreen:
    def __init__(self, keys, h=30, w=100):
        self.keys, self.h, self.w = list(keys), h, w
        self.rows, self.frames = {}, []

    def getmaxyx(self):
        return self.h, self.w

    def erase(self):
        self.rows = {}

    def addstr(self, y, x, s, attr=0):
        assert sm.width(s) <= self.w - x, (y, x, s)
        line = self.rows.get(y, "")
        self.rows[y] = line[:x].ljust(x) + s

    def refresh(self):
        self.frames.append([self.rows.get(i, "") for i in range(self.h)])

    def getch(self):
        return self.keys.pop(0) if self.keys else ord("q")

    def get_wch(self):
        k = self.getch()
        return k

    def keypad(self, on):
        pass

    def timeout(self, ms):
        pass

    def move(self, y, x):
        pass


class CursesMenuTest(Scratch):
    def run_keys(self, keys, lang="en", h=30, w=100):
        c = FakeCurses()
        scr = FakeScreen(keys, h, w)
        menu = sm.CursesMenu(self.m, sm.Texts(TABLE, lang, os.path.join(GT5, "lang")), c)
        menu.t_dir = lambda: os.path.join(GT5, "lang")
        menu.run(scr)
        return scr

    def test_deck_on_from_the_linux_page(self):
        c = FakeCurses()
        scr = self.run_keys([10, c.KEY_DOWN, c.KEY_RIGHT, 27, ord("q")])
        self.assertIn("export GT5_PRESET=deck", self.file())
        self.assertTrue(any("Steam Deck" in line for f in scr.frames for line in f))

    def test_list_picker_and_typed_text(self):
        c = FakeCurses()
        pages = [p["id"] for p in TABLE["pages"]]
        game = TABLE["pages"][pages.index("game")]["items"]
        keyed = [i for i, it in enumerate(game) if "key" in it]
        down_to_name = keyed.index(next(i for i in keyed if game[i]["key"] == "PS3_USER_NAME"))
        keys = [c.KEY_DOWN] * pages.index("game") + [10] + [c.KEY_DOWN] * down_to_name + [10] + list("Kaz") + [10, 27, ord("q")]
        self.run_keys(keys)
        self.assertIn("export PS3_USER_NAME=Kaz", self.file())

    def test_greyed_row_beeps_and_stays(self):
        c = FakeCurses()
        pages = [p["id"] for p in TABLE["pages"]]
        page = TABLE["pages"][pages.index("display")]
        main = len([it for it in page["items"] if not it.get("more")])
        self.m.more_turn(page)
        n = [it.get("key") for it in self.m.page_items(page) if "heading" not in it].index("LD_AA")
        self.m.more_turn(page)
        # down to More, right opens it, on to the row
        scr = self.run_keys([c.KEY_DOWN, 10] + [c.KEY_DOWN] * main + [c.KEY_RIGHT] + [c.KEY_DOWN] * (n - main) + [c.KEY_RIGHT, 10, 27, ord("q")])
        self.assertNotIn("LD_AA", self.file())
        self.assertIn("export GT5_LAUNCHER_MORE=display", self.file())
        self.assertTrue(any("Not on Linux" in line for f in scr.frames for line in f))

    def test_every_page_draws_in_every_language_small_screen(self):
        c = FakeCurses()
        for code, _ in TABLE["langs"]:
            keys = []
            for i in range(len(TABLE["pages"])):
                keys += [10] + ([c.KEY_DOWN] * 80 + [c.KEY_RIGHT]) * 2 + [27, c.KEY_DOWN]
            self.run_keys(keys + [ord("q")], lang=code, h=14, w=50)

    def test_typing_with_a_controller_connected(self):
        # With a controller the menus wait 100 ms for a key; curses' get_wch raises "no input" when that time runs out
        # (getch returns -1). Typing a value must not end the program.
        class TimedScreen(FakeScreen):
            ms = -1

            def timeout(self, ms):
                self.ms = ms

            def get_wch(self):
                if self.ms >= 0:
                    raise FakeCurses.error("no input")
                return FakeScreen.get_wch(self)

        class OnePad:
            fds = [99]

            def poll(self):
                return []
        c = FakeCurses()
        pages = [p["id"] for p in TABLE["pages"]]
        game = TABLE["pages"][pages.index("game")]["items"]
        keyed = [i for i, it in enumerate(game) if "key" in it]
        down = keyed.index(next(i for i in keyed if game[i]["key"] == "PS3_USER_NAME"))
        scr = TimedScreen([c.KEY_DOWN] * pages.index("game") + [10] + [c.KEY_DOWN] * down + [10] + list("Kaz") +
                          [10, 27, ord("q")])
        menu = sm.CursesMenu(self.m, self.t, c, OnePad())
        menu.run(scr)
        self.assertIn("export PS3_USER_NAME=Kaz", self.file())
        self.assertEqual(scr.ms, 100)                             # the menus' own wait is back afterwards

    def test_terminal_that_cannot_show_the_letters(self):
        # LC_ALL=C: curses encodes as ASCII, and addstr raises UnicodeEncodeError on "…", "°", Chinese ...
        class AsciiScreen(FakeScreen):
            def addstr(self, y, x, s, attr=0):
                s.encode("ascii")
                FakeScreen.addstr(self, y, x, s, attr)
        c = FakeCurses()
        for code in ("zh", "fr"):
            keys = []
            for i in range(len(TABLE["pages"])):
                keys += [10] + ([c.KEY_DOWN] * 80 + [c.KEY_RIGHT]) * 2 + [27, c.KEY_DOWN]
            scr = AsciiScreen(keys + [ord("q")])
            sm.CursesMenu(self.m, sm.Texts(TABLE, code, os.path.join(GT5, "lang")), c).run(scr)
            self.assertTrue(any("?" in line for f in scr.frames for line in f))

    def test_language_row_redraws(self):
        c = FakeCurses()
        langs = [x for x, _ in TABLE["langs"]]
        scr = self.run_keys([10] + [c.KEY_RIGHT] * (1 + langs.index("de")) + [27, ord("q")])
        self.assertIn("export GT5_LAUNCHER_LANG=de", self.file())
        self.assertTrue(any("Linux und Steam Deck" in line for f in scr.frames for line in f))


class CommandLineTest(Scratch):
    def run_cli(self, *args):
        return subprocess.run([sys.executable, os.path.join(GT5, "linux", "settings_menu.py"), "--gt5", self.dir] +
                              list(args), capture_output=True, text=True, encoding="utf-8",
                              env=dict(os.environ, PYTHONIOENCODING="utf-8"))

    def test_set_get_list_deck(self):
        os.makedirs(os.path.join(self.dir, "lang"))
        r = self.run_cli("--set", "GT5_SPEED=30", "--deck", "on")
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertIn("export GT5_PRESET=deck", self.file())
        r = self.run_cli("--get", "PS3_WINDOW_SIZE")
        self.assertEqual(r.stdout.strip(), "PS3_WINDOW_SIZE=1280x800 (deck)")
        r = self.run_cli("--list")
        self.assertIn("GT5_SPEED", r.stdout)
        r = self.run_cli("--deck", "off")
        self.assertNotIn("GT5_PRESET", self.file())
        before = self.file()
        for bad in ("BAD-NAME=1", "GT5 SPEED=1", "PS3_USER_NAME=a\nb"):
            r = self.run_cli("--set", bad)
            self.assertEqual(r.returncode, 2, bad)
        self.assertEqual(self.file(), before)

    def test_terminal_curses_cannot_drive(self):
        # TERM=xterm-kitty over ssh, no terminfo for it: curses' setupterm fails before anything is drawn
        from unittest import mock

        class FakeMod:
            class error(Exception):
                pass

            @staticmethod
            def wrapper(fn):
                raise FakeMod.error("setupterm: could not find terminal")
        import io

        class Tty(io.StringIO):
            def isatty(self):
                return True
        real_pad, out = sm.Pad, Tty()
        with mock.patch.dict(sys.modules, {"curses": FakeMod}), mock.patch.object(sys, "stdin", Tty("")), \
                mock.patch.object(sys, "stdout", out), mock.patch.object(sm, "Pad", lambda: real_pad(paths=[])):
            self.assertEqual(sm.main(["--gt5", self.dir]), 0)
        self.assertIn("could not find terminal", out.getvalue())
        self.assertIn("GT5 Recomp", out.getvalue())                    # the numbered menus came up

    def test_plain_menu_without_a_terminal(self):
        r = subprocess.run([sys.executable, os.path.join(GT5, "linux", "settings_menu.py"), "--gt5", self.dir],
                           input="q\n", capture_output=True, text=True, encoding="utf-8",
                           env=dict(os.environ, PYTHONIOENCODING="utf-8"))
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertIn("GT5 Recomp", r.stdout)


class GeneratorTest(unittest.TestCase):
    def test_cockpit_parse(self):
        texts = {"cockpit.game": ("As in the game", "", 0), "cfov.wider": ("{0}° wider", "", 0),
                 "cfov.narrower": ("{0}° narrower", "", 0)}
        row = {"choices_from": "CockpitChoices ( new [ ] { - 10 , - 5 , 5 } , cfov.wider , cfov.narrower )"}
        ch = gen.computed_choices("PS3_COCKPIT_FOV", row, "", texts)
        self.assertEqual([(c["value"], c.get("arg")) for c in ch], [("", None), ("-10", 10), ("-5", 5), ("5", 5)])
        self.assertEqual(ch[1]["label"]["en"], "{0}° narrower")

    def test_literal_filter(self):
        row = {"choices": [{"value": "", "label": "Default"}, {"value": "z [ 0 ] + x", "label": "z"},
                           {"value": "720", "label": "720p"}, {"value": "720", "label": "again"}]}
        self.assertEqual([c["value"] for c in gen.literal_choices(row)], ["", "720"])


if __name__ == "__main__":
    unittest.main()
