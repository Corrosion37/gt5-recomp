# Requirements and setup by hand

Part of the [GT5 Recomp README](../README.md#contents).

<a id="requirements"></a>

## Requirements

- **Windows:** Windows 10 or 11 (x64), a Direct3D 12 graphics card.
- **Linux:** x86-64 with FFmpeg 6.1 or newer (Ubuntu 24.04 and 26.04, Linux Mint 22 or similar) and a Vulkan driver.
- A 64-bit processor with SSE4.2 (Intel from 2008, AMD from 2011; fastest with AVX2, see
  [older processors](#older-processors)) and 8 GB of RAM at the least. The installer stops below 8 GB; with
  16 GB or more the first build runs more jobs at once and is quicker. What to expect in races:
  [Will it run on my PC?](WILL-IT-RUN.md)
- About 25 GB free (30 GB on Linux), including about 17 GB of game files.
- Your own GT5 disc dump. No PS3 system software file and no RPCS3 are needed.
- Compiler: the installer fetches standalone tools ([no Visual Studio needed](#no-visual-studio)), or use an
  installed Visual Studio 2022 with *Desktop development with C++*, *C++ Clang tools for Windows* and a
  Windows SDK. Git and Python are fetched into the install folder when needed.
- Microsoft's Visual C++ Redistributable: each build puts its runtime files beside `gt5.exe` from the compiler's
  own copy (Visual Studio's, or the standalone tools' when they bring one new enough), so it doesn't have to be
  installed. When none came with the compiler, the build says so in one line and the game uses the one installed
  in Windows.

<a id="older-processors"></a>

### Older processors

The game is built on your PC for its processor; setup and updates pick the level, nothing to choose.

| Processor | Built for |
|---|---|
| Intel Core 4th generation (2013) and newer, AMD Ryzen, other AMD from 2015 | AVX2 (fastest) |
| AMD FX-4300 / 6300 / 8300, A8 / A10 from 2012 to 2014 | AVX and FMA |
| Intel Core 2nd and 3rd generation, AMD FX-4100 / 6100 / 8100 | AVX |
| Intel Core 1st generation; most Pentium, Celeron and Atom without AVX | SSE4.2 |

Below AVX2 the game is the same but runs more slowly. A copy moved to a PC with an older processor says so
when it starts; the launcher's **Build** button (or `Update.bat`) then builds it for that PC. To pick a level by hand,
`set GT5_CPU=avx` (or `avx2`, `avx-fma`, `sse42`) before `GT5\scripts\build.cmd gt5`; on Linux
`GT5_CPU=avx bash setup.sh`.

<a id="pc-check"></a>

### A processor that calculates wrongly

Some PCs have one or two logical processors that give wrong results (seen on a 14th generation Intel
desktop CPU), which breaks the long build with errors that make no sense. Setup tests every processor
first and leaves out any that fail, and tells you which. Run the test by hand with
`powershell -ExecutionPolicy Bypass -File pc-check.ps1`. The PC still has the fault: the newest BIOS (for
Intel 13th and 14th generation it includes Intel's fix), default CPU settings and standard memory speed
usually cure it.

<a id="no-visual-studio"></a>

### No Visual Studio needed

Without Visual Studio, setup runs `get-toolchain.ps1`, which puts the compiler tools in the install folder
(`tools\toolchain`): LLVM 19.1.5 (clang-cl), CMake, Ninja, and Microsoft's C++ libraries and Windows SDK
(via [mmozeiko's portable-msvc.py](https://gist.github.com/mmozeiko)). About 1.5 GB, every download
checked, no administrator rights; delete the folder to remove it. Microsoft's part is under Microsoft's
licence, which the script shows before it continues.

<a id="setup"></a>

## Setup

`setup.ps1` does almost everything and can be run as often as you like: it checks your files, says what's
missing, and builds once everything is there.

1. Get the port (Git needed for updates; the ZIP can't update):

   ```
   git clone https://github.com/MormonFTP-hub/gt5-recomp
   cd gt5-recomp
   powershell -ExecutionPolicy Bypass -File setup.ps1
   ```

   (Or double-click `setup.bat`.) It fetches and patches ps3recomp, Python and FFmpeg, offers the compiler
   tools if there's no Visual Studio, then lists the game files you still need as `[missing]`.
2. Copy your disc dump's `PS3_GAME` folder to `GT5\vfs`, so that `GT5\vfs\PS3_GAME\USRDIR` exists. Setup
   unlocks the executable itself.
3. Run setup again. It generates the game code (about 10 minutes) and builds `gt5.exe` (20 to 50 minutes the
   first time).
4. Play with the launcher or `GT5\play.bat`. Saves are in `GT5\gamedata`, logs in `GT5\logs`.

The installer can be stopped with **Cancel** or its cross; the next start goes on from there.

If setup stops with an error, post its output in the
[discussions](https://github.com/MormonFTP-hub/gt5-recomp/discussions) or the
[problem form](https://github.com/MormonFTP-hub/gt5-recomp/issues/new?template=2-problem.yml).

```
gt5-recomp\
  setup.bat, setup.ps1, update.ps1
  ps3recomp\, ffmpeg\, venv\, tools\   fetched or made by setup
  GT5\
    vfs\PS3_GAME\                      YOU ADD: the PS3_GAME folder from your disc
    input\                             EBOOT.elf, unlocked from your disc by setup
    generated\, src\gen\, analysis\    generated from your EBOOT.elf
    build\                             gt5.exe
    gamedata\, hdd0\, logs\            made when you play
```
