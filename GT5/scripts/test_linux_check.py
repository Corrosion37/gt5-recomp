#!/usr/bin/env python3
"""Tests for linux_check.py: small made-up dev and runtime trees, each with one kind of Linux build break seen before
(the generated name table asking for a Windows-only cell* helper, as #112 and v0.1.248; a new src file in neither the
Linux list nor $notOnLinux, as #97; a Windows header where Linux compiles it), and the same tree mended.

    python GT5/scripts/test_linux_check.py
"""
import os
import sys
import tempfile
import textwrap
import unittest

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import linux_check as lc  # noqa: E402

GEN_HLE = textwrap.dedent('''\
    import re
    DEF_RE = re.compile(r"^(?!static)[A-Za-z_][\\w \\t\\*]*?\\b(_?(?:cell|sys|sce|_sys)\\w+)\\s*\\([^;]*?\\)\\s*\\{", re.M)
    ''')

PAD_GOOD = textwrap.dedent('''\
    #include "wheel.h"
    int cellPadInit(unsigned max) { return 0; }
    #ifdef _WIN32
    int pad_kb_wheel_buttons(void) { return 1; }
    #endif
    ''')

# v0.1.248: a Windows-only helper with the cellPad prefix; gen_hle_nids.py --all lists it, Linux has no definition
PAD_248 = textwrap.dedent('''\
    #include "wheel.h"
    int cellPadInit(unsigned max) { return 0; }
    #ifdef _WIN32
    int cellPad_kb_wheel_buttons(void) { return 1; }
    #endif
    ''')

PAD_248_MENDED = PAD_248.replace("#endif", "#else\nint cellPad_kb_wheel_buttons(void) { return 0; }\n#endif")

WHEEL_H = textwrap.dedent('''\
    #pragma once
    #ifdef __cplusplus
    extern "C" {
    #endif
    int wheel_host_read(int* out);
    #ifdef __cplusplus
    }
    #endif
    ''')

WHEEL_WIN_ONLY = textwrap.dedent('''\
    #include "wheel.h"
    #ifdef _WIN32
    #include <windows.h>
    int wheel_host_read(int* out) { *out = 1; return 1; }
    #endif
    ''')

WHEEL_BOTH = WHEEL_WIN_ONLY.replace("#endif", "#else\nint wheel_host_read(int* out) { *out = 0; return 0; }\n#endif")

CALLER = textwrap.dedent('''\
    #include "wheel.h"
    int pad_poll_wheel(void)
    {
        int v = 0;
        wheel_host_read(&v);
        return v;
    }
    ''')

# cellPad.c's own pattern: the back end chosen per platform by a macro the file #defines; the Windows header only
# where that macro says XInput
AUDIO_PATTERN = textwrap.dedent('''\
    #if defined(PS3RECOMP_PAD_USE_SDL2)
      #define PAD_BACKEND_XINPUT 0
    #elif defined(_WIN32)
      #define PAD_BACKEND_XINPUT 1
    #else
      #define PAD_BACKEND_XINPUT 0
    #endif
    #if PAD_BACKEND_XINPUT
      #include <windows.h>
      #include <xinput.h>
    #endif
    int audio_open(void) { return 0; }
    ''')

MENU_H = textwrap.dedent('''\
    #pragma once
    #if defined(_WIN32) && !defined(GT5_MENU_NO_D3D12)
    #include <windows.h>
    #include <d3d12.h>
    #endif
    void menu_draw(void);
    ''')


def write(root, rel, text):
    p = os.path.join(root, *rel.split("/"))
    os.makedirs(os.path.dirname(p), exist_ok=True)
    with open(p, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
    return p


class Tree:
    """A made-up dev tree and runtime: just what linux_check reads."""

    def __init__(self, base):
        self.dev = os.path.join(base, "dev")
        self.rt = os.path.join(base, "runtime")
        write(self.rt, "tools/gen_hle_nids.py", GEN_HLE)
        write(self.rt, "libs/input/cellPad.c", PAD_GOOD)
        write(self.rt, "libs/hardware/wheel.h", WHEEL_H)
        write(self.rt, "libs/hardware/wheel_host_win.c", WHEEL_BOTH)
        write(self.rt, "libs/input/pad_wheel.c", CALLER)
        write(self.rt, "libs/audio/cellAudio.c", AUDIO_PATTERN.replace("audio_open", "cellAudioInit"))
        write(self.rt, "include/ps3emu/ps3types.h", "#pragma once\n#include <stdint.h>\n")
        write(self.dev, "ship.ps1", "$notOnLinux = @('gt5_win.cpp')\n")
        write(self.dev, "export_share.py",
              'FILES = [\n    "src/gt5_a.cpp",\n    "src/gt5_menu.h",\n    "linux/CMakeLists.txt",\n]\nPY_HEADER = ""\n')
        write(self.dev, "GT5/CMakeLists.txt", "add_executable(gt5\n  src/gt5_a.cpp\n  src/gt5_win.cpp\n)\n")
        write(self.dev, "GT5/linux/CMakeLists.txt",
              "set(GT5_WINDOWS_ONLY gt5_win.cpp)\nadd_executable(gt5\n  src/gt5_a.cpp\n)\n")
        write(self.dev, "GT5/src/gt5_a.cpp", '#include "gt5_menu.h"\nint gt5_a(void) { return 0; }\n')
        write(self.dev, "GT5/src/gt5_win.cpp", "#include <windows.h>\nint gt5_win(void) { return 0; }\n")
        write(self.dev, "GT5/src/gt5_menu.h", MENU_H)

    def run(self, *only):
        return lc.run(self.rt, only or ("table", "winonly", "lists", "headers"), dev=self.dev)


class LinuxCheckTest(unittest.TestCase):
    def setUp(self):
        self._saved = (lc.DEV, lc.GT5)
        self._tmp = tempfile.TemporaryDirectory()
        self.t = Tree(self._tmp.name)

    def tearDown(self):
        lc.DEV, lc.GT5 = self._saved
        self._tmp.cleanup()

    def test_clean_tree_passes(self):
        self.assertEqual(self.t.run(), [])

    # ---- 1. the name table (#112, v0.1.248) ----
    def test_v0248_cellpad_helper_is_caught(self):
        write(self.t.rt, "libs/input/cellPad.c", PAD_248)
        found = self.t.run("table")
        self.assertEqual(len(found), 1, found)
        self.assertIn("cellPad_kb_wheel_buttons", found[0])
        self.assertIn("libs/input/cellPad.c:4", found[0])

    def test_linux_stand_in_mends_it(self):
        write(self.t.rt, "libs/input/cellPad.c", PAD_248_MENDED)
        self.assertEqual(self.t.run("table"), [])

    def test_static_helper_is_not_registered(self):
        write(self.t.rt, "libs/input/cellPad.c", PAD_248.replace("int cellPad_kb", "static int cellPad_kb"))
        self.assertEqual(self.t.run("table"), [])

    def test_definition_elsewhere_in_linux_build_counts(self):
        write(self.t.rt, "libs/input/cellPad.c", PAD_248)
        write(self.t.rt, "libs/input/pad_linux.c", "#ifdef __linux__\nint cellPad_kb_wheel_buttons(void) { return 0; }\n#endif\n")
        self.assertEqual(self.t.run("table"), [])

    def test_name_only_in_a_comment_is_still_registered(self):
        # gen_hle_nids.py reads the raw text: a definition-looking line in a /* */ comment is listed too
        write(self.t.rt, "libs/input/cellPad.c", PAD_GOOD + "/*\nint cellPadOld(void) {\n*/\n")
        found = self.t.run("table")
        self.assertEqual(len(found), 1, found)
        self.assertIn("cellPadOld", found[0])

    # ---- 2. Windows-only definitions called from Linux code ----
    def test_windows_only_function_called_on_linux(self):
        write(self.t.rt, "libs/hardware/wheel_host_win.c", WHEEL_WIN_ONLY)
        found = self.t.run("winonly")
        self.assertEqual(len(found), 1, found)
        self.assertIn("wheel_host_read", found[0])
        self.assertIn("pad_wheel.c:5", found[0])

    def test_call_inside_ifdef_win32_is_fine(self):
        write(self.t.rt, "libs/hardware/wheel_host_win.c", WHEEL_WIN_ONLY)
        write(self.t.rt, "libs/input/pad_wheel.c", CALLER.replace("    wheel_host_read(&v);\n",
                                                                   "#ifdef _WIN32\n    wheel_host_read(&v);\n#endif\n"))
        self.assertEqual(self.t.run("winonly"), [])

    def test_same_named_static_helper_is_not_a_call(self):
        write(self.t.rt, "libs/hardware/wheel_host_win.c", WHEEL_WIN_ONLY)
        write(self.t.rt, "libs/input/pad_wheel.c",
              CALLER.replace('#include "wheel.h"\n', '#include "wheel.h"\nstatic int wheel_host_read(int* o) { return 0; }\n'))
        self.assertEqual(self.t.run("winonly"), [])

    def test_namespaced_cpp_function_is_not_the_c_one(self):
        # a C++ file's ns::start() (gt5_rec_dx12.cpp) is not what C code calling its own start() means
        write(self.t.dev, "GT5/src/gt5_win.cpp", "namespace rec {\nbool start_rec(int fps) { return fps > 0; }\n}\n")
        write(self.t.dev, "GT5/src/gt5_rec.h", "#pragma once\nnamespace rec {\nbool start_rec(int fps);\n}\n")
        write(self.t.dev, "GT5/src/gt5_a.cpp", '#include "gt5_rec.h"\nstatic int start_rec(int x) { return x; }\n'
                                               'int gt5_a(void) { return start_rec(1); }\n')
        self.assertEqual(self.t.run("winonly"), [])
        write(self.t.dev, "GT5/src/gt5_a.cpp", '#include "gt5_rec.h"\nint gt5_a(void) { return rec::start_rec(1); }\n')
        found = self.t.run("winonly")
        self.assertEqual(len(found), 1, found)
        self.assertIn("rec::start_rec", found[0])

    # ---- 3. the source lists (#97) ----
    def test_new_src_file_in_neither_list(self):
        write(self.t.dev, "GT5/src/gt5_new.cpp", "int gt5_new(void) { return 0; }\n")
        write(self.t.dev, "GT5/CMakeLists.txt", "add_executable(gt5\n  src/gt5_a.cpp\n  src/gt5_win.cpp\n  src/gt5_new.cpp\n)\n")
        found = self.t.run("lists")
        self.assertEqual(len(found), 1, found)
        self.assertIn("gt5_new.cpp", found[0])

    def test_lists_disagree(self):
        write(self.t.dev, "ship.ps1", "$notOnLinux = @('gt5_win.cpp', 'gt5_other.cpp')\n")
        found = self.t.run("lists")
        self.assertTrue(any("differ" in f and "gt5_other.cpp" in f for f in found), found)

    def test_linux_file_missing_from_export(self):
        write(self.t.dev, "GT5/linux/CMakeLists.txt",
              "set(GT5_WINDOWS_ONLY gt5_win.cpp)\nadd_executable(gt5\n  src/gt5_a.cpp\n  src/gt5_b.cpp\n)\n")
        write(self.t.dev, "GT5/src/gt5_b.cpp", "int gt5_b(void) { return 0; }\n")
        write(self.t.dev, "GT5/CMakeLists.txt", "add_executable(gt5\n  src/gt5_a.cpp\n  src/gt5_b.cpp\n  src/gt5_win.cpp\n)\n")
        found = self.t.run("lists")
        self.assertEqual(len(found), 1, found)
        self.assertIn("src/gt5_b.cpp", found[0])
        self.assertIn("export_share.py", found[0])

    def test_named_source_that_does_not_exist(self):
        write(self.t.dev, "GT5/linux/CMakeLists.txt",
              "set(GT5_WINDOWS_ONLY gt5_win.cpp)\nadd_executable(gt5\n  src/gt5_a.cpp\n  src/gt5_gone.cpp\n)\n")
        found = self.t.run("lists")
        self.assertTrue(any("gt5_gone.cpp, which doesn't exist" in f for f in found), found)

    # ---- 4. Windows headers ----
    def test_unguarded_windows_header(self):
        write(self.t.rt, "libs/misc/net_helpers.c", "#include <winsock2.h>\nint net_helper(void) { return 0; }\n")
        found = self.t.run("headers")
        self.assertEqual(len(found), 1, found)
        self.assertIn("winsock2.h", found[0])

    def test_windows_header_reached_through_a_header(self):
        write(self.t.dev, "GT5/src/gt5_menu.h", "#pragma once\n#include <d3d12.h>\nvoid menu_draw(void);\n")
        found = self.t.run("headers")
        self.assertEqual(len(found), 1, found)
        self.assertIn("d3d12.h", found[0])
        self.assertIn("included from GT5/src/gt5_a.cpp", found[0])

    def test_backend_macro_pattern_is_fine(self):
        # the clean tree already holds both (cellAudio.c's macro pattern, gt5_menu.h's && !defined); spelled out here
        self.assertEqual(self.t.run("headers"), [])


class PreprocessorTest(unittest.TestCase):
    def regions(self, text):
        with tempfile.TemporaryDirectory() as d:
            return lc.regions(write(d, "f.c", text))

    def test_platform_branches(self):
        r = self.regions("#ifdef _WIN32\nwin\n#elif defined(__linux__)\nlin\n#else\nother\n#endif\n")
        self.assertEqual(r[2], (True, False))
        self.assertEqual(r[4], (False, True))
        self.assertEqual(r[6], (False, False))

    def test_unknown_switch_is_either_way(self):
        r = self.regions("#if GT5_SOMETHING\na\n#else\nb\n#endif\n")
        self.assertEqual(r[2], (True, True))
        self.assertEqual(r[4], (True, True))

    def test_three_valued_and_or(self):
        r = self.regions("#if defined(_WIN32) && !defined(X)\na\n#endif\n#if defined(__linux__) || FOO\nb\n#endif\n")
        self.assertEqual(r[2], (True, False))     # Linux: 0 && ? = 0
        self.assertEqual(r[5], (True, True))      # Windows: 0 || ? = ?, compiled; Linux: 1

    def test_macro_defined_per_platform(self):
        r = self.regions(AUDIO_PATTERN)
        line = AUDIO_PATTERN.split("\n").index("  #include <windows.h>") + 1
        self.assertEqual(r[line], (True, False))

    def test_ifndef_and_undef(self):
        r = self.regions("#define A 1\n#undef A\n#ifndef A\nx\n#endif\n#if A\ny\n#endif\n")
        self.assertEqual(r[4], (True, True))
        self.assertEqual(r[7], (False, False))

    def test_nested_and_continuation(self):
        r = self.regions("#if defined(_WIN32) || \\\n    defined(_WIN64)\n#if 0\nz\n#endif\nw\n#endif\n")
        self.assertEqual(r[4], (False, False))
        self.assertEqual(r[6], (True, False))

    def test_values_compared(self):
        r = self.regions("#define LEVEL 2\n#if LEVEL >= 2 && LEVEL < 0x10\na\n#endif\n#if LEVEL == 3\nb\n#endif\n")
        self.assertEqual(r[3], (True, True))
        self.assertEqual(r[6], (False, False))


if __name__ == "__main__":
    unittest.main()
