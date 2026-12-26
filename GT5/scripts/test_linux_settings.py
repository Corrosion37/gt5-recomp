#!/usr/bin/env python3
"""Tests for the Linux settings program (GT5/linux/settings_menu.py) and its table's generator
(linux_settings_gen.py): GT5/settings.sh read and written as bash reads it, the rows and their values, play.sh's and the
Steam Deck block's values, setup.sh's lines, the numbered and the full-screen menus (with a stand-in for curses, so they
run where Python has no curses), controller events. Runs in a scratch folder; reads the real settings_pages.json.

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
WHEEL, PAD = "Logitech G29 Driving Force Racing Wheel", "DualSense Wireless Controller"


def a_pc(**kw):
    return sm.Pc(**dict(dict(screen=(2560, 1440), hz=144, card=("AMD Radeon RX 6800 XT", 16368), addresses=["192.0.2.7"],
                             devices=("", PAD, True), language="en", deck=False), **kw))


class Scratch(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.dir = self.tmp.name
        self.m = self.reload()

    def tearDown(self):
        self.tmp.cleanup()

    def file(self):
        try:
            with open(os.path.join(self.dir, "settings.sh"), encoding="utf-8") as f:
                return f.read()
        except OSError:
            return ""

    def reload(self, build=True, **kw):
        return sm.Model(self.dir, TABLE, options={"detail": build, "native": build}, pc=a_pc(**kw))

    def pick(self, id, name, m=None):
        """The value of that name chosen in a row."""
        m = m or self.m
        m.choose(m.rows[id], next(p for p in m.picks(m.rows[id]) if p.name == name))

    def says(self, id, m=None):
        m = m or self.m
        return m.shown(m.rows[id])

    def names(self, id, m=None):
        m = m or self.m
        return [p.name for p in m.picks(m.rows[id])]

    def ids(self, page, m=None):
        m = m or self.m
        return [r["id"] for r in m.shown_rows(next(p for p in TABLE["pages"] if p["id"] == page))]


class FirstTest(Scratch):
    """What a new install starts with, and the two copies of the launcher's rules."""

    def test_cards_as_the_launcher_sees_them(self):
        for name, mb, tier in (("NVIDIA GeForce GTX 1650", 4096, 1), ("NVIDIA GeForce GTX 1650 SUPER", 4096, 2), ("NVIDIA GeForce GTX 1660", 6144, 2),
                               ("NVIDIA GeForce GTX 1060 3GB", 3072, 1), ("NVIDIA GeForce GTX 1080 Ti", 0, 3), ("NVIDIA GeForce RTX 2070 SUPER", 0, 3),
                               ("NVIDIA GeForce RTX 3060", 0, 3), ("NVIDIA GeForce RTX 4060 Laptop GPU", 8000, 2), ("NVIDIA GeForce RTX 4070", 0, 4),
                               ("NVIDIA GeForce RTX 5070 Ti", 0, 4), ("AMD Radeon RX 6800 XT (RADV NAVI21)", 16384, 4), ("AMD Radeon RX 580 Series (RADV POLARIS10)", 8192, 2),
                               ("Advanced Micro Devices, Inc. [AMD/ATI] Navi 22 [Radeon RX 6700/6700 XT/6750 XT / 6800M/6850M XT] (rev c1)", 12272, 2),
                               ("AMD Custom GPU 0932 (RADV VANGOGH)", 1024, 0), ("AMD Radeon 780M (RADV PHOENIX)", 512, 1), ("Intel(R) UHD Graphics 630 (CFL GT2)", 0, 0),
                               ("Intel(R) Arc(tm) A770 Graphics (DG2)", 16000, 3), ("AMD Radeon Graphics (RADV RENOIR)", 512, 0), ("", 0, -1)):
            self.assertEqual(sm.gpu_tier(name, mb), tier, name)

    def test_weak_cards_as_in_the_launcher(self):
        path = os.path.join(GT5, "..", "share_docs", "launcher", "app", "FirstStart.cs")
        if not os.path.exists(path):
            path = os.path.join(GT5, "..", "launcher", "app", "FirstStart.cs")
        if not os.path.exists(path):
            self.skipTest("no launcher source here")
        with open(path, encoding="utf-8") as f:
            text = f.read()
        at = text.index("string[] WeakCards =")
        cs = re.findall(r'@"([^"]*)=(\d+)"', text[at:text.index("};", at)])
        self.assertGreater(len(cs), 50)
        self.assertEqual([(p, int(n)) for p, n in cs], sm.WEAK_CARDS)

    def test_lines(self):
        a, b, c, d = "NVIDIA GeForce GTX 1650", "NVIDIA GeForce GTX 1660", "NVIDIA GeForce RTX 3060", "NVIDIA GeForce RTX 4070"
        for name, w, h, want in ((a, 1920, 1080, "1080"), (b, 2560, 1440, "1440"), (b, 3440, 1440, "1080"), (c, 3440, 1440, "1440"), (c, 3840, 2160, "1440"),
                                 (d, 3840, 2160, "2160"), (d, 1440, 2560, "1440"), (d, 1280, 720, "1080"), (d, 0, 0, "1080"), ("", 1920, 1080, "1080"),
                                 ("NVIDIA GeForce GTX 1050", 1920, 1080, "1080"), ("NVIDIA GeForce GTX 1050", 2560, 1080, "900"), ("NVIDIA GeForce GTX 750 Ti", 1920, 1080, "900"),
                                 ("Intel(R) Iris(R) Xe Graphics (TGL GT2)", 1920, 1080, "720"), ("Intel(R) UHD Graphics 630 (CFL GT2)", 1920, 1080, "540"),
                                 ("AMD Radeon 780M (RADV PHOENIX)", 1920, 1200, "900"), ("AMD Radeon Graphics (RADV RENOIR)", 1920, 1080, "540")):
            self.assertEqual(sm.first_lines((name, 0), w, h), want, (name, w, h))

    def test_a_new_install(self):
        self.assertEqual(sm.first_start(self.reload(card=("NVIDIA GeForce RTX 3060", 0)), True, False), "NVIDIA GeForce RTX 3060: 1440p")
        self.assertEqual(self.file().splitlines()[1:], ["export LD_RES_FIRST=1440"])      # the rest goes by itself
        before = self.file()
        self.assertEqual(sm.first_start(self.reload(card=("NVIDIA GeForce RTX 4090", 0)), True, False), "", "once only")
        self.assertEqual(before, self.file())

    def test_a_new_install_on_a_weak_pc(self):
        intel = ("Intel(R) UHD Graphics 630 (CFL GT2)", 0)
        self.assertIn("540p", sm.first_start(self.reload(card=intel, screen=(1920, 1080)), True, True))
        for line in ("LD_RES_FIRST=540", "GT5_AUTO_DETAIL=1", "PS3_WORLD_DETAIL=50", "LD_SHADOWS=standard", "LD_AA=off", "LD_ANISO=4"):
            self.assertIn("export %s\n" % line, self.file())
        m = self.reload(card=intel)
        self.assertEqual((self.says("quality", m), self.says("antialiasing", m)), ("Low", "Off"))

    def test_an_install_there_is(self):
        # an update: only where the resolution starts; anti-aliasing is SMAA with nothing written
        sm.first_start(self.reload(card=("Intel(R) UHD Graphics 630 (CFL GT2)", 0), screen=(1920, 1080)), False, True)
        self.assertEqual(self.file().splitlines()[1:], ["export LD_RES_FIRST=540"])
        os.remove(os.path.join(self.dir, "settings.sh"))
        self.m.write([("LD_RES_TARGET", "1080")])
        self.assertEqual(sm.first_start(self.reload(), False, True), "")

    def test_the_processor(self):
        os.makedirs(os.path.join(self.dir, "proc"))
        for cores, threads, slow in ((4, 8, True), (6, 6, True), (6, 12, False), (8, 16, False), (2, 4, True)):
            with open(os.path.join(self.dir, "proc", "cpuinfo"), "w") as f:
                for i in range(threads):
                    f.write("processor\t: %d\nphysical id\t: 0\ncore id\t\t: %d\n\n" % (i, i % cores))
            self.assertEqual(sm.slow_processor(self.dir), slow, (cores, threads))
        self.assertFalse(sm.slow_processor(os.path.join(self.dir, "nowhere")))

    def test_a_deck_is_left_alone(self):
        self.assertEqual(sm.first_start(self.reload(deck=True), True, False), "")
        self.m.write([("GT5_PRESET", "deck")])
        self.assertEqual(sm.first_start(self.reload(), True, False), "")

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

    def test_the_rate(self):
        old = sm.run_text
        try:
            sm.run_text = lambda *c: ("Screen 0: minimum 320 x 200\nHDMI-1 connected 1920x1080+0+0\n   1920x1080     60.00*+  50.00\n"
                                      "DP-1 connected primary 2560x1440+1920+0\n   2560x1440     59.95    143.97*+\n   1920x1080     60.00\n")
            self.assertEqual(sm.this_rate(), 144)
            sm.run_text = lambda *c: ""
            self.assertEqual(sm.this_rate(), 0)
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


class RowsTest(Scratch):
    """The rows: which there are, what they say, what a value writes."""

    def test_pages(self):
        self.assertEqual([p["id"] for p in TABLE["pages"]], ["graphics", "controls", "game", "all", "lan"])
        self.assertEqual(self.ids("graphics"), ["quality", "resolution", "rate", "framegen", "vsync", "window", "fps"])
        self.assertEqual(self.ids("controls"), ["triggers", "symbols", "vibration", "ps3_tilt_steer"])
        for page in ("graphics", "controls", "game"):
            self.assertLessEqual(len(self.ids(page)), 9)
        for gone in ("monitor", "ps3_mouse_steer", "renderer", "ld_hdr", "pad_ds_triggers", "upscaling"):      # not on Linux
            self.assertNotIn(gone, self.m.rows)

    def test_a_build_without_the_detail_settings(self):
        m = self.reload(build=False)
        self.assertNotIn("fps", self.ids("graphics", m))
        self.assertNotIn("ps3_car_detail", self.ids("all", m))
        self.assertIn("quality", self.ids("graphics", m))

    def test_rows_that_come_with_something(self):
        self.assertNotIn("wheelforce", self.ids("controls"))
        m = self.reload(devices=(WHEEL, "", False))
        self.assertEqual(self.names("controller", m), [WHEEL, "Keyboard"])
        self.assertIn("wheelforce", self.ids("controls", m))
        self.pick("controller", "Keyboard", m)
        self.assertIn("export PS3_WHEEL=off\n", self.file())
        self.assertNotIn("wheelforce", self.ids("controls", m))
        self.assertNotIn("musicfolder", self.ids("game"))
        self.m.step(self.m.rows["music"], 1)
        self.assertEqual(self.says("musicfolder"), "music")
        wide = self.reload(screen=(3440, 1440))
        for id in ("gt5_hud_wide", "gt5_menu_fill"):
            self.assertNotIn(id, self.ids("all"))
            self.assertIn(id, self.ids("all", wide))
        self.assertEqual(self.says("gt5_menu_fill", wide), "Screen")
        self.assertEqual(self.ids("lan"), ["lan"])
        self.m.step(self.m.rows["lan"], 1)
        self.assertEqual(self.ids("lan"), ["lan", "lanpeers", "lanpassword"])        # one address: nothing to choose
        self.assertIn("lanip", self.ids("lan", self.reload(addresses=["192.0.2.7", "198.51.100.3"])))

    def test_nothing_set(self):
        for id, want in (("quality", "Ultra"), ("resolution", "2560 x 1440"), ("rate", "144 (screen)"), ("window", "Fullscreen"),
                         ("antialiasing", "SMAA"), ("ld_shadows", "4096"), ("ld_aniso", "16x"), ("movie", "Once")):
            self.assertEqual(self.says(id), want, id)
        self.assertEqual(self.file(), "")
        small = self.reload(card=("NVIDIA GeForce GTX 1650", 4096))
        self.assertEqual((self.says("quality", small), self.says("ld_shadows", small)), ("High", "2048"))
        self.assertEqual(self.says("quality", self.reload(card=("", 0))), "High")               # nothing known of the card

    def test_the_resolution_says_what_is_drawn(self):
        self.m.write([("LD_RES_FIRST", "1080")])
        self.assertEqual(self.says("resolution"), "1920 x 1080")
        os.makedirs(os.path.join(self.dir, "scratch"))
        with open(os.path.join(self.dir, "scratch", "measured_pc.txt"), "w") as f:
            f.write("gt5 measured on this PC, 3\ncard x\nplan 1440 1 2 0 0\nview 1 0\n")
        self.assertEqual((self.says("resolution"), self.says("ld_shadows"), self.says("ld_aniso")), ("2560 x 1440", "2048", "8x"))
        self.pick("resolution", "1920 x 1080")
        self.assertIn("export LD_RES_TARGET=1080\n", self.file())
        self.assertEqual(self.says("resolution"), "1920 x 1080")
        self.pick("resolution", "2560 x 1440")
        self.assertNotIn("LD_RES_TARGET", self.file())
        self.assertIn("3440 x 1440", self.names("resolution", self.reload(screen=(3440, 1440))))
        self.assertIn("1920 x 1080", self.names("resolution", self.reload(screen=(0, 0))))

    def test_quality(self):
        self.pick("quality", "Medium")
        self.assertIn("export LD_SHADOWS=standard\n", self.file())
        self.assertEqual(self.says("quality"), "Medium")
        self.m.write([("LD_SHADOWS", "ultra")])
        self.assertEqual(self.says("quality"), "Custom")
        self.pick("quality", "Ultra")                       # this card's own step: nothing written
        self.assertEqual([l for l in self.file().splitlines() if not l.startswith("#")], [])
        self.pick("quality", "Low")
        self.assertIn("export PS3_NO_CROWD=1\n", self.file())
        self.assertNotIn("GT5_DETAIL", self.file())

    def test_one_part_of_it(self):
        self.pick("ld_shadows", "1024")
        self.assertIn("export LD_SHADOWS=standard\n", self.file())
        self.pick("ld_shadows", "4096")                     # what this card has by itself
        self.assertNotIn("LD_SHADOWS", self.file())

    def test_scenery_shadows(self):
        row = self.m.rows["ps3_track_shadows"]               # with Ultra shadows by themselves
        self.assertEqual((self.says("quality"), self.m.is_on(row)), ("Ultra", True))
        self.m.step(row, 1)
        self.assertIn("export PS3_TRACK_SHADOWS=0\n", self.file())
        self.assertEqual((self.says("quality"), self.m.is_on(row)), ("Custom", False))
        self.m.step(row, 1)
        self.assertNotIn("PS3_TRACK_SHADOWS", self.file())
        self.assertEqual((self.says("quality"), self.m.is_on(row)), ("Ultra", True))
        self.pick("quality", "High")
        self.assertFalse(self.m.is_on(row))

    def test_frame_rate(self):
        self.assertEqual(self.names("rate"), ["30", "60", "90", "120", "144 (screen)", "No limit"])
        self.pick("rate", "60")
        self.assertIn("export GT5_SPEED=60\n", self.file())
        for old in ("auto", "0", "144", "240"):             # what older versions wrote, and more than the screen shows
            self.m.write([("GT5_SPEED", old)])
            self.assertEqual(self.says("rate"), "144 (screen)", old)
        self.assertEqual(self.names("rate", self.reload(hz=0))[-2], "Screen")

    def test_a_value_of_the_players_own(self):
        self.m.write([("GT5_SPEED", "75"), ("LD_ANISO", "3"), ("LD_FRAMEGEN", "1"), ("LD_FRAMEGEN_MULT", "4")])
        self.assertEqual(self.says("rate"), "75")
        self.assertIn("75", self.names("rate"))
        self.assertEqual(self.says("ld_aniso"), "3x")
        self.assertEqual(self.says("framegen"), "2x")
        self.assertEqual(self.names("framegen"), ["Off", "2x"])
        self.m.step(self.m.rows["ld_aniso"], 1)
        self.assertEqual(self.says("ld_aniso"), "Off")

    def test_language(self):
        self.assertEqual(self.names("language")[0], "English (US)")
        self.m.write([("GT5_LAUNCHER_LANG", "fr")])
        self.pick("language", "Deutsch")
        self.assertIn("export PS3_LANG=de\n", self.file())
        self.assertNotIn("GT5_LAUNCHER_LANG", self.file())
        self.assertEqual(self.m.texts.word("Settings"), "Einstellungen")
        self.assertEqual(self.says("window"), "Vollbild")
        self.assertEqual(self.says("units"), "km/h, kW")
        self.m.undo(self.m.rows["language"])
        self.assertEqual((self.says("units"), self.m.texts.word("Settings")), ("mph, hp", "Settings"))

    def test_numbers_and_switches(self):
        row = self.m.rows["vibration"]
        self.assertEqual(self.m.shown(row), "100 %")
        self.m.step(row, -1)
        self.assertEqual((self.m.shown(row), "export PAD_RUMBLE_STRENGTH=90\n" in self.file()), ("90 %", True))
        self.m.step(row, 1)
        self.assertNotIn("PAD_RUMBLE", self.file())
        self.m.write_number(row, 100000)
        self.assertEqual(self.m.shown(row), "200 %")
        self.m.undo(row)
        self.assertEqual(self.m.shown(row), "100 %")
        self.m.step(self.m.rows["vsync"], 1)
        self.assertIn("export LD_PRESENT_SYNC=0\n", self.file())
        self.m.step(self.m.rows["vsync"], 1)
        self.assertNotIn("LD_PRESENT_SYNC", self.file())

    def test_the_players_own_files(self):
        for d, n in (("looks", "Evening.txt"), ("looks", "Film stock.cube"), ("hud", "Mine.txt"), ("hud", "clean.txt")):
            os.makedirs(os.path.join(self.dir, d), exist_ok=True)
            open(os.path.join(self.dir, d, n), "w").close()
        self.assertEqual(self.names("look")[-2:], ["Evening", "Film stock"])
        self.pick("look", "Film stock")
        self.assertIn("export GT5_LOOK_LUT='Film stock.cube'\n", self.file())
        self.assertEqual(self.says("look"), "Film stock")
        self.pick("look", "Original")
        self.assertNotIn("GT5_LOOK", self.file())
        self.assertEqual(self.names("hud").count("Mine"), 1)
        self.assertNotIn("clean", self.names("hud"))

    def test_every_value_can_be_chosen(self):
        for m in (self.reload(devices=(WHEEL, PAD, True), screen=(3440, 1440)), self.reload(deck=True)):
            m.write([("GT5_MUSIC", "1"), ("GT5_HUD_RADAR", "1"), ("PS3_PAD_STEER", "1"), ("PS3_TILT_STEER", "1"), ("GT5_SPOTTER", "1")])
            for r in [r for p in TABLE["pages"] for r in m.shown_rows(p)]:
                for name in [p.name for p in m.picks(r)] if r["kind"] == "choice" else []:
                    self.pick(r["id"], name, m)
                    self.assertEqual(m.shown(r), {"English (UK)": "English (UK)"}.get(name, name), r["id"])
                    self.pick("language", "English (US)", m)
                m.undo(r)

    def test_controllers(self):
        text = ("I: Bus=0003 Vendor=046d Product=c24f Version=0111\nN: Name=\"%s\"\nH: Handlers=event5 js0\nB: FF=300040000 0\n\n"
                "I: Bus=0005 Vendor=054c Product=0ce6 Version=8111\nN: Name=\"%s\"\nH: Handlers=event7 js1\nB: FF=107030000 0\n\n"
                "I: Bus=0011 Vendor=0001 Product=0001\nN: Name=\"AT keyboard\"\nH: Handlers=kbd event3\n" % (WHEEL, PAD))
        self.assertEqual(sm.controllers(text), (WHEEL, PAD, True))
        base = "I: Bus=0003 Vendor=346e Product=0004\nN: Name=\"%s\"\nH: Handlers=event5 js0\nB: FF=%s\n"
        self.assertEqual(sm.controllers(base % ("MOZA R5 Base", "40000 0"))[0], "MOZA R5 Base")        # FF_CONSTANT
        self.assertEqual(sm.controllers(base % ("USB Vibration Gamepad", "40000 0"))[0], "")
        self.assertEqual(sm.controllers(base % ("Microsoft X-Box 360 pad", "107030000 0"))[:2], ("", "Microsoft X-Box 360 pad"))
        self.assertEqual(sm.controllers(""), ("", "", False))


class FileTest(Scratch):
    def test_values_bash_reads_back(self):
        vals = {"PS3_USER_NAME": "Jo's car", "GT5_MUSIC_DIR": "/home/deck/My Music/$HOME `x`", "PS3_KEYS": "cross:W,square:Space",
                "GT5_TELEMETRY_ADDR": "127.0.0.1:20777", "GT5_PHOTO_DIR": "C:\\photos\\\"new\"", "PS3_LANG": "pt-br",
                "GT5_LAN_PEERS": "192.168.1.2,192.168.1.3", "GT5_MUSIC_RACE_DIR": "música/赛车"}
        for k, v in vals.items():
            self.m.write([(k, v)])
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
        m.write([("GT5_SPEED", "")])
        m.write([("PS3_VIDEO_MODE", "720")])
        self.assertEqual(self.file(), "# mine\nexport PS3_WHEEL_PEDALS=inverted\nalias x=y\nexport A=1 B=2\n"
                                      "export PS3_VIDEO_MODE=720\n")

    def test_a_players_own_if(self):
        # both halves keep a line: an empty one is a syntax error at which the shell stops reading the file
        text = "if [ -e /dev/dri/card1 ]; then\n    export LD_ANISO=16\nelse\n    export LD_ANISO=4\nfi\nexport GT5_SPEED=30\n"
        for value, line in (("8", "export LD_ANISO=8"), ("", ":")):
            with open(os.path.join(self.dir, "settings.sh"), "w", encoding="utf-8", newline="\n") as f:
                f.write(text)
            self.reload().write([("LD_ANISO", value)])
            self.assertEqual(self.file(), "if [ -e /dev/dri/card1 ]; then\n    %s\nelse\n    %s\nfi\nexport GT5_SPEED=30\n" % (line, line))
            if BASH:
                r = subprocess.run([BASH, "-c", '. ./settings.sh; printf "%s %s" "$LD_ANISO" "$GT5_SPEED"'], cwd=self.dir, capture_output=True)
                self.assertEqual((r.stdout.decode(), r.stderr.decode()), (value + " 30", ""))
        for line, d in (("if a; then b; fi", 0), ("if a; then", 1), ("  fi", -1), ("for x in 1 2; do", 1), ("done # if", -1), ("f() {", 1), ("}", -1),
                        ("echo if fi", 0), ("case $x in", 1), ("a && { b; }", 0), ("else", 0), ("while :; do echo 'done'; done", 0)):
            self.assertEqual(sm.shell_depth(line), d, line)

    def test_last_line_wins_and_every_line_is_changed(self):
        with open(os.path.join(self.dir, "settings.sh"), "w", encoding="utf-8") as f:
            f.write("export LD_ANISO=8\nexport LD_ANISO=4\n")
        m = self.reload()
        self.assertEqual(m.value("LD_ANISO")[0], "4")
        m.write([("LD_ANISO", "2")])
        self.assertEqual(self.file(), "export LD_ANISO=2\nexport LD_ANISO=2\n")

    def test_play_sh_values(self):
        # play.sh exports PS3_SKIP_INTRO=once before it reads settings.sh
        self.assertEqual(self.m.value("PS3_VIDEO_MODE"), ("1080", "play.sh"))
        self.assertEqual(self.m.value("LD_AA"), ("", "game"))
        self.m.write([("PS3_VIDEO_MODE", "1080")])
        self.assertNotIn("PS3_VIDEO_MODE", self.file())
        self.pick("movie", "Always")
        self.assertIn("unset PS3_SKIP_INTRO\n", self.file())
        self.assertEqual(self.reload().value("PS3_SKIP_INTRO"), ("", "file"))
        self.assertEqual(self.says("movie"), "Always")
        self.pick("movie", "Once")
        self.assertNotIn("PS3_SKIP_INTRO", self.file())

    def test_what_play_sh_starts_with_is_the_lists(self):
        import settings_gen
        starts, _ = gen.play_sh()
        for r in settings_gen.load()["setting"]:
            if r["default"] and r["key"] in starts:
                self.assertEqual(starts[r["key"]], r["default"], r["key"])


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
        m.write([("PS3_VIDEO_MODE", "720")])
        self.assertEqual(self.read_bytes(), b"# mine\nexport PS3_USER_NAME=Jos\xe9\nexport GT5_SPEED=30\n"
                                            b"export PS3_VIDEO_MODE=720\n")

    def test_bom_and_crlf(self):
        self.write_bytes(b"\xef\xbb\xbfexport GT5_SPEED=30\r\nexport LD_ANISO=4\r\n")
        m = self.reload()
        self.assertEqual(m.value("GT5_SPEED"), ("30", "file"))
        m.write([("LD_ANISO", "8")])
        self.assertEqual(self.read_bytes(), b"export GT5_SPEED=30\nexport LD_ANISO=8\n")

    def test_tilde_path_reaches_the_home_folder(self):
        for typed, line in (("~/My Music", "export GT5_MUSIC_DIR=~/'My Music'"), ("~/Music", "export GT5_MUSIC_DIR=~/Music"),
                            ("~", "export GT5_MUSIC_DIR=~")):
            self.m.write([("GT5_MUSIC_DIR", typed)])
            self.assertIn(line + "\n", self.file())
            self.assertEqual(self.reload().value("GT5_MUSIC_DIR"), (typed, "file"))
            if BASH:
                out = subprocess.run([BASH, "-c", '. ./settings.sh; printf "%s" "$GT5_MUSIC_DIR"'], cwd=self.dir,
                                     capture_output=True, env=dict(os.environ, HOME="/home/deck")).stdout.decode("utf-8")
                self.assertEqual(out, "/home/deck" + typed[1:])
        self.m.write([("GT5_MUSIC_DIR", "/a/~b")])                # a ~ further on is the folder's own name
        self.assertIn("export GT5_MUSIC_DIR='/a/~b'\n", self.file())

    def test_change_made_elsewhere_is_kept(self):
        m = self.reload()
        m.write([("LD_ANISO", "4")])
        with open(os.path.join(self.dir, "settings.sh"), "a", encoding="utf-8") as f:
            f.write("export GT5_PRESET=deck\n")                # setup.sh --deck while the menu is open
        m.write([("LD_ANISO", "8")])
        self.assertIn("export GT5_PRESET=deck\n", self.file())

    def test_typed(self):
        for typed, want in ((" 42 ", 42), ("2,5", 2.5), ("80 %", 80), ("", None), ("abc", None), ("inf", None), ("nan", None)):
            self.assertEqual(sm.typed_number({}, typed), want, typed)
        self.assertEqual(sm.typed_text({"max": 5}, ' a"b\tcdefg '), "abcde")
        self.assertEqual(sm.typed_text({"plain": True}, "pä$s w-1_"), "ps w-1_")


class DeckTest(Scratch):
    def turn(self, on, m=None):
        (m or self.m).turn(self.m.rows["deck"], on)

    def test_the_row(self):
        self.assertNotIn("deck", self.ids("graphics"))
        m = self.reload(deck=True)
        self.assertEqual(self.ids("graphics", m)[0], "deck")
        self.assertEqual(self.says("deck", m), "Off")
        self.turn(True, m)
        self.assertEqual(self.file().splitlines()[-1], "export GT5_PRESET=deck")
        self.assertIn("deck", self.ids("graphics", self.reload()))          # on elsewhere: there to be turned off

    def test_block_values_and_own_wins(self):
        self.turn(True)
        self.assertEqual(self.m.value("PS3_WINDOW_SIZE"), ("1280x800", "deck"))
        self.assertEqual(self.m.value("GT5_LAUNCH_WINDOW"), ("windowed", "deck"))
        self.assertEqual((self.says("window"), self.says("antialiasing"), self.says("ld_shadows")), ("Window", "Off", "1024"))
        self.pick("antialiasing", "SMAA")
        self.assertIn("export LD_AA=\n", self.file())               # set to nothing: the block fills only names not set at all
        self.assertEqual(self.says("antialiasing"), "SMAA")
        self.pick("antialiasing", "Off")
        self.assertNotIn("LD_AA", self.file())
        self.pick("window", "Fullscreen")
        self.assertIn("export GT5_LAUNCH_WINDOW=borderless\n", self.file())
        self.assertEqual(self.says("window"), "Fullscreen")

    def test_the_block_in_bash(self):
        """play.sh's own lines with a settings.sh: what the program shows is what the game gets."""
        if not BASH:
            self.skipTest("no bash here")
        with open(os.path.join(GT5, "play.sh"), encoding="utf-8") as f:
            play = f.read()
        part = play[play.index("export PS3_VERBOSE=0"):play.index("# Settings that are set but that this Linux build")]
        part = part.replace('HERE="$(cd', "#")
        keys = ["GT5_LAUNCH_WINDOW", "PS3_VIDEO_MODE", "PS3_ASPECT", "LD_AA", "PS3_WINDOW_SIZE", "PS3_CAR_DETAIL", "LD_SHADOWS", "GT5_PRESET"]
        for lines, arg in (("", ""), ("", "deck"), ("export GT5_PRESET=deck\n", ""), ("export GT5_PRESET=off\n", "deck"),
                           ("export GT5_PRESET=deck\nexport LD_AA=\nexport GT5_LAUNCH_WINDOW=max\n", ""),
                           ("export GT5_PRESET=deck\nunset PS3_VIDEO_MODE\nexport PS3_CAR_DETAIL=70\n", ""),
                           ("unset PS3_ASPECT\nexport LD_SHADOWS=ultra\n", "")):
            with open(os.path.join(self.dir, "settings.sh"), "w", newline="\n") as f:
                f.write(lines)
            script = 'HERE="$PWD"; PS3_HDD0_ROOT="$PWD/none"\n' + part + "\nprintf '%s\\n' " + " ".join('"${%s:-}"' % k for k in keys)
            r = subprocess.run([BASH, "-c", script, "play.sh"] + ([arg] if arg else []), cwd=self.dir, capture_output=True, text=True,
                               env={k: v for k, v in os.environ.items() if k not in keys})
            m = self.reload()
            m.deck_arg = arg == "deck"
            want = [m.value(k)[0] for k in keys[:-1]]
            self.assertEqual(r.stdout.split("\n")[:len(want)], want, (lines, arg, r.stderr))
            self.assertEqual(r.stdout.split("\n")[len(want)] == "deck", m.deck_on(), (lines, arg))

    def test_block_matches_the_table(self):
        starts, deck = gen.play_sh()
        self.assertEqual((starts, deck), (TABLE["play_sh"], TABLE["deck"]))
        self.assertNotIn("GT5_SPEED", deck)                  # 60: AlexWooz's Deck, 51 to 57 in races (#44)
        self.assertEqual(deck.get("PS3_VIDEO_MODE"), "720")
        self.assertEqual(starts.get("VK_RB_ASYNC"), "1")    # AlexWooz's +14 % on a Deck (#44), on for every Linux PC

    def test_setup_sh_deck_line(self):
        # setup.sh --deck writes "export GT5_PRESET=deck" and --deck off drops every line matching this pattern
        with open(os.path.join(GT5, os.pardir, "share_docs", "setup.sh"), encoding="utf-8") as f:
            setup = f.read()
        self.assertIn("export GT5_PRESET=deck", setup)
        pat = re.compile(r"^[ \t]*export[ \t][ \t]*GT5_PRESET=")
        self.assertIn("^[[:space:]]*export[[:space:]][[:space:]]*GT5_PRESET=", setup)
        self.turn(True)
        lines = self.file().splitlines()
        self.assertTrue(any(pat.match(l) for l in lines))
        with open(os.path.join(self.dir, "settings.sh"), "w", encoding="utf-8") as f:
            f.write("\n".join(l for l in lines if not pat.match(l)) + "\n")
        self.assertEqual(self.reload().value("GT5_PRESET"), ("", "game"))

    def test_play_sh_deck(self):
        # "play.sh deck" in Steam's launch options: the rows show what such a start has, and Off wins over it
        with open(os.path.join(GT5, "play.sh"), encoding="utf-8") as f:
            play = f.read()
        self.assertIn('how="play.sh deck"', play)
        self.assertIn('notes="Steam Deck settings: on ($how)."', play)
        self.assertIn("sed 's/^/[play.sh] /'", play)
        self.assertEqual(sm.PLAY_DECK_NOTE, "[play.sh] " + "Steam Deck settings: on (%s)." % "play.sh deck")
        os.makedirs(os.path.join(self.dir, "logs"))
        err = os.path.join(self.dir, "logs", "play.err")
        self.assertFalse(self.reload().deck_arg)                    # no log yet
        with open(err, "w", encoding="utf-8") as f:
            f.write(sm.PLAY_DECK_NOTE + "\n[play.sh] Not used on Linux (Windows only): PS3_MONITOR\n[RSX vulkan] ...\n")
        m = self.reload()
        self.assertEqual((self.says("deck", m), m.value("PS3_WINDOW_SIZE")), ("On", ("1280x800", "deck")))
        self.pick("window", "Window", m)                    # the block's own value, chosen: a start without it has it too
        self.assertIn("export GT5_LAUNCH_WINDOW=windowed\n", self.file())
        self.turn(False, m)
        self.assertIn("export GT5_PRESET=off\n", self.file())
        self.assertEqual((self.says("deck", m), m.value("PS3_WINDOW_SIZE")), ("Off", ("", "game")))
        self.turn(True, m)
        self.assertIn("export GT5_PRESET=deck\n", self.file())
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


class TableTest(unittest.TestCase):
    def test_words_in_every_language(self):
        """Every name has as many words as languages at most, and no row or page is the English one where the list has another."""
        names = [p["name"] for p in TABLE["pages"]] + list(TABLE["words"].values())
        for p in TABLE["pages"]:
            for r in p["rows"]:
                names += [r["name"]] + [v["name"] for v in r.get("values", [])] + ([r["group"]] if "group" in r else [])
        for n in names:
            self.assertTrue(n[0] and len(n) <= len(TABLE["langs"]), n)
        self.assertEqual(sm.Texts(TABLE, "pt").of(["a", "b", "c", "d"]), "d")
        self.assertEqual(sm.Texts(TABLE, "ja").of(["a", "b"]), "a")
        self.assertEqual(sm.Texts(TABLE, "zh-t").of(["a", "b"]), "b")
        self.assertEqual(sm.Texts(TABLE, "es").of(["a", "b", ""]), "a")

    def test_rows_are_the_lists(self):
        import settings_gen
        reg = settings_gen.load()
        for p in TABLE["pages"][:4]:
            order = [s["id"] for s in settings_gen.rows(reg, False)]
            ids = [r["id"] for r in p["rows"] if r["id"] not in ("deck", "musicfolder")]
            self.assertEqual(ids, sorted(ids, key=order.index))
        self.assertGreater(len(TABLE["pages"][3]["rows"]), 50)

    def test_system_language(self):
        for env, want in (({"LANG": "pt_BR.UTF-8"}, "pt-br"), ({"LANG": "de_DE.UTF-8"}, "de"), ({"LC_ALL": "C", "LANG": "zh_CN.UTF-8"}, "zh-s"),
                          ({"LANG": "zh_TW.UTF-8"}, "zh-t"), ({"LANG": "nb_NO"}, "no"), ({"LANG": "en_AU.UTF-8"}, "en-gb"), ({"LANG": "C.UTF-8"}, "en"),
                          ({"LANG": "cs_CZ.UTF-8"}, "en"), ({}, "en")):
            self.assertEqual(sm.system_language(env), want, env)

    def test_what_is_left_out(self):
        self.assertIsNone(gen.here("windows"))
        self.assertIsNone(gen.here("!vulkan"))
        self.assertEqual(gen.here("vulkan !dx12 wheel !PS3_WHEEL=off|0"), "wheel !PS3_WHEEL=off|0")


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
    def run_with(self, *answers):
        """The numbered menus with these lines typed (an exception is raised); what they showed."""
        left, out = list(answers), []

        def inp(prompt):
            a = left.pop(0) if left else ""
            if isinstance(a, type) and issubclass(a, BaseException):
                raise a()
            return a
        sm.PlainMenu(self.m, inp=inp, out=out.append).run()
        self.assertEqual(left, [])
        return out

    def number(self, page, id):
        return [str([p["id"] for p in TABLE["pages"]].index(page) + 1), str(self.ids(page).index(id) + 1)]

    def test_pick(self):
        out = self.run_with(*self.number("graphics", "rate"), str(self.names("rate").index("60") + 1), "", "")
        self.assertIn("export GT5_SPEED=60", self.file())
        self.assertTrue(any("Frame rate: 144 (screen)" in l for l in out) and any("Frame rate: 60" in l for l in out))

    def test_turn_and_number(self):
        self.run_with(*self.number("graphics", "vsync"), "", "")
        self.assertIn("export LD_PRESENT_SYNC=0", self.file())
        self.run_with(*self.number("controls", "vibration"), "100000", "", "")
        self.assertIn("export PAD_RUMBLE_STRENGTH=200\n", self.file())

    def test_end_of_input_and_esc_keep(self):
        self.m.write([("GT5_LAN", "1"), ("PS3_USER_NAME", "Kaz")])
        for last in (EOFError, "\x1b"):
            self.run_with(*self.number("game", "name"), last)
            self.assertEqual(self.reload().value("PS3_USER_NAME")[0], "Kaz")


class FakeCurses:
    KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_ENTER, KEY_BACKSPACE, KEY_PPAGE, KEY_NPAGE, KEY_DC = range(259, 268)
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
    def run_keys(self, keys, h=30, w=100, scr=None, pad=None):
        scr = scr or FakeScreen(keys, h, w)
        sm.CursesMenu(self.m, FakeCurses(), pad).run(scr)
        return scr

    def to(self, page, id):
        c = FakeCurses
        return [c.KEY_DOWN] * [p["id"] for p in TABLE["pages"]].index(page) + [10] + [c.KEY_DOWN] * self.ids(page).index(id)

    def test_change_and_undo(self):
        c = FakeCurses
        scr = self.run_keys(self.to("graphics", "rate") + [c.KEY_LEFT, 27, ord("q")])
        self.assertIn("export GT5_SPEED=120\n", self.file())
        self.assertTrue(any(re.search(r"Frame rate +120", l) for l in scr.frames[-2] + scr.frames[-3]))
        self.run_keys(self.to("graphics", "rate") + [c.KEY_DC, 27, ord("q")])
        self.assertNotIn("GT5_SPEED", self.file())

    def test_list_and_typed(self):
        c = FakeCurses
        self.run_keys(self.to("graphics", "rate") + [10, c.KEY_UP, c.KEY_UP, c.KEY_UP, 10, 27, ord("q")])
        self.assertIn("export GT5_SPEED=60\n", self.file())
        self.m.write([("GT5_LAN", "1")])
        self.run_keys(self.to("game", "name") + [10] + list("Kaz") + [10, 27, ord("q")])
        self.assertIn("export PS3_USER_NAME=Kaz", self.file())
        self.run_keys(self.to("controls", "vibration") + [10, 127, 127, 127] + list("80") + [10, 27, ord("q")])
        self.assertIn("export PAD_RUMBLE_STRENGTH=80", self.file())

    def test_the_row_stays_chosen_when_others_come(self):
        self.run_keys(self.to("lan", "lan") + [10, 27, ord("q")])
        self.assertIn("export GT5_LAN=1", self.file())
        p = sm.Page(self.m, TABLE["pages"][2])
        p.sel = [r["id"] for r in p.rows].index("fov")
        self.m.step(self.m.rows["music"], 1)
        p.again()
        self.assertEqual(p.row()["id"], "fov")

    def test_every_page_in_every_language(self):
        """Nothing is cut off at 80 columns; a small terminal draws without a crash."""
        c = FakeCurses
        self.m = self.reload(deck=True, devices=(WHEEL, PAD, True), screen=(3440, 1440))
        self.m.write([("GT5_MUSIC", "1"), ("GT5_LAN", "1"), ("GT5_HUD_RADAR", "1"), ("GT5_SPOTTER", "1"), ("PS3_PAD_STEER", "1")])
        for lang in ("en", "zh-s", "es", "pt-br", "fr", "it", "de", "ru"):
            self.m.write([("PS3_LANG", lang)])
            self.m.texts = sm.Texts(TABLE, lang)
            for p in TABLE["pages"]:
                for r in self.m.shown_rows(p):
                    self.assertLessEqual(sm.width(self.m.texts.of(r["name"])), 40 - 3, (lang, r["id"]))
                    if r["id"] == "controller":              # a wheel's own name may be longer
                        continue
                    for v in [self.m.shown(r)] + [x.name for x in self.m.picks(r)] if r["kind"] == "choice" else [self.m.shown(r)]:
                        self.assertLessEqual(sm.width(v), 80 - 40 - 5, (lang, r["id"], v))
            keys = []
            for i in range(len(TABLE["pages"])):
                keys += [10] + [c.KEY_DOWN] * 80 + [27, c.KEY_DOWN]
            for h, w in ((24, 80), (14, 50), (5, 20)):
                scr = self.run_keys(keys + [ord("q")], h, w)
                self.assertTrue(any(self.m.texts.word("Settings")[:10] in f[0] for f in scr.frames))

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
        self.m.write([("GT5_LAN", "1")])
        scr = TimedScreen(self.to("game", "name") + [10] + list("Kaz") + [10, 27, ord("q")])
        self.run_keys(None, scr=scr, pad=OnePad())
        self.assertIn("export PS3_USER_NAME=Kaz", self.file())
        self.assertEqual(scr.ms, 100)                             # the menus' own wait is back afterwards

    def test_terminal_that_cannot_show_the_letters(self):
        # LC_ALL=C: curses encodes as ASCII, and addstr raises UnicodeEncodeError on arrows, "°", Chinese ...
        class AsciiScreen(FakeScreen):
            def addstr(self, y, x, s, attr=0):
                s.encode("ascii")
                FakeScreen.addstr(self, y, x, s, attr)
        for lang in ("zh-s", "de"):
            self.m.write([("PS3_LANG", lang)])
            self.m.texts = sm.Texts(TABLE, lang)
            scr = self.run_keys(None, scr=AsciiScreen([10, 27, ord("q")]))
            self.assertTrue(any("^v" in line for f in scr.frames for line in f))


class CommandLineTest(Scratch):
    def run_cli(self, *args, **kw):
        return subprocess.run([sys.executable, os.path.join(GT5, "linux", "settings_menu.py"), "--gt5", self.dir] +
                              list(args), capture_output=True, text=True, encoding="utf-8",
                              env=dict({k: v for k, v in os.environ.items() if k not in ("LANG", "LC_ALL", "LC_MESSAGES")}, PYTHONIOENCODING="utf-8"), **kw)

    def test_set_get_list_deck(self):
        r = self.run_cli("--set", "GT5_SPEED=30", "--deck", "on")
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertIn("export GT5_PRESET=deck", self.file())
        self.assertEqual(self.run_cli("--get", "PS3_WINDOW_SIZE").stdout.strip(), "PS3_WINDOW_SIZE=1280x800 (deck)")
        r = self.run_cli("--list")
        self.assertRegex(r.stdout, r"Frame rate +30 +GT5_SPEED")
        self.assertRegex(self.run_cli("--list", "--lang", "de").stdout, r"Bildrate +30 +GT5_SPEED")
        self.run_cli("--deck", "off")
        self.assertNotIn("GT5_PRESET", self.file())
        before = self.file()
        for bad in ("BAD-NAME=1", "GT5 SPEED=1", "PS3_USER_NAME=a\nb"):
            self.assertEqual(self.run_cli("--set", bad).returncode, 2, bad)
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
        self.assertRegex(out.getvalue(), r"  1  \w+")                    # the numbered menus came up

    def test_plain_menu_without_a_terminal(self):
        r = self.run_cli(input="1\n\n\n")
        self.assertEqual(r.returncode, 0, r.stderr)
        self.assertIn("Frame rate", r.stdout)


if __name__ == "__main__":
    unittest.main()
