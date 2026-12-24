# Linux and the Steam Deck

Part of the [GT5 Recomp README](../README.md#contents).

<a id="linux"></a>

A native x86-64 build with Vulkan and SDL2. Players have raced on it (for example on a Radeon RX 7900
XTX, [#20](https://github.com/MormonFTP-hub/gt5-recomp/issues/20)), but it gets less testing than Windows.

**1. Build dependencies**

```bash
git clone https://github.com/MormonFTP-hub/gt5-recomp
cd gt5-recomp
bash setup.sh --install-deps
```

`--install-deps` uses apt, dnf, pacman or zypper and may ask for your password. Two `[missing]` game files
on the first run are expected.

**2. Game data**

```bash
mkdir -p GT5/vfs/PS3_GAME
cp -a "/path/to/your/disc/PS3_GAME/." GT5/vfs/PS3_GAME/
```

Check that `GT5/vfs/PS3_GAME/USRDIR/EBOOT.BIN`, `GT5/vfs/PS3_GAME/PARAM.SFO` and
`GT5/vfs/PS3_GAME/USRDIR/GT.VOL` exist (no nested `PS3_GAME`). Setup unlocks the executable itself. For a
game update, see [Game updates](GAME-VERSIONS.md#game-updates).

**3. Build**

```bash
bash setup.sh --no-build && bash setup.sh
```

The first build takes 20 to 60 minutes and makes `GT5/build-linux/gt5`. With Clang 20 or newer, one very
large generated file (`wgen_w018CAD00.c`) is built at `-O1`, since Clang 23 stalled on it at `-O2`. If it
still takes too long, `cmake -B GT5/build-linux -DGT5_WGEN_CAD00_OPT=-O0` and then `bash setup.sh` again.

**Play:** `bash GT5/play.sh`. Logs are in `GT5/logs`. Any controller SDL2 knows works, and the keyboard as on
Windows.

<a id="linux-settings"></a>

**Settings:** `bash GT5/play.sh settings` shows the Windows launcher's setting pages in the terminal (Display,
Performance, Camera, Controls, Game, LAN play, and a Linux and Steam Deck page with full screen and the Steam Deck settings).
Move with the arrow keys, change with Enter or left/right, go back with Esc; a controller works too where Linux lets
the program read it. Each change is saved at once in `GT5/settings.sh` and counts from the next start. A page shows
the main settings; the rest is under its More. Settings the Linux build doesn't use are last there, greyed with the
reason, and those a build with `GT5_LINUX_FULL=0` leaves out are marked `*`. It needs only Python 3; `--plain` gives numbered menus, and `--set NAME=value`, `--get NAME`, `--list` and
`--deck on`/`off` work without a menu. You can still edit `GT5/settings.sh` by hand (`export NAME=value` lines, they
survive updates): the program keeps your own lines. New on 17 Dec and not yet tried on a Linux PC or a Deck.

On its Linux and Steam Deck page:

- **Asynchronous shader loading** (`PS3RECOMP_VK_ASYNC_SHADERS`, on): a new car or track doesn't stop the game while
  its shaders are made, but an object can be missing for its first few frames.
- **Fast brightness readings** (`VK_RB_ASYNC`, on): the game sets its brightness from a small sample of the picture. It
  doesn't wait for the graphics card each time; the sample arrives a frame or two later. AlexWooz measured about 14 %
  more frames a second on a Steam Deck (GitHub #44).
- **Reuse graphics memory** (`VK_IMAGE_POOL`, on): one player measured about a quarter more frames a second (AMD card,
  RADV driver).

**Update:** `git pull`, then `bash setup.sh`.

<a id="linux-game-version"></a>

**Game updates and the GT5 Master Mod:** once the game is set up, one command each. Both download what they need,
check it, install it and build the game again for that version:

```bash
bash setup.sh --game-version 2.11   # Sony's official updates up to that one (2.11: 4.4 GB to download, about 10 GB on the drive)
bash setup.sh --master-mod          # the newest Master Mod, with update 2.11 first if it isn't there yet
bash setup.sh --remove-mod          # takes the mod out again
```

If an update doesn't install, the game goes back to the version it was at. Your save is backed up before a mod goes on
or comes off. Going back to an older version, the Debug Cam add-on and the Sound mod are only in the Windows launcher
so far. New on 16 Dec and not yet tried on a Linux PC: please report how it goes.

**Not on Linux yet:** the launcher window (its settings are in the settings program above) and installer, the F1 menu and what it draws over the game (radar, inputs,
lap delta), screenshots and recording, steering wheels, monitor choice. Movies and the on-screen
keyboard are untried. Please report picture bugs with a screenshot. `play.sh` names any setting in
`settings.sh` that the Linux build doesn't use, at the start and at the top of `GT5/logs/play.err`.

**A screen wider than 16:9:** Display > Aspect ratio > Auto (`export PS3_ASPECT=auto` in `GT5/settings.sh`) draws the
race for your screen's shape, with the menus in the middle. Not yet tried on Linux, so it is off until you turn it on.

**Automatic detail:** Performance > Automatic detail (`GT5_AUTO_DETAIL=1`) lowers the detail one step at a time while
the game can't keep up in a race and brings it back when it can. Not yet tried in a race on Linux.

**Detail settings and mods:** every build has the Detail settings (`PS3_CAR_DETAIL`, `PS3_WORLD_DETAIL`,
shadows, crowd) and the parts that hook into the game code (mirrors, reflections, chase camera, mods that
replace game files), as on Windows. Car-stats mods stay Windows-only. Not yet tried in a race on Linux:
`GT5_LINUX_FULL=0 bash setup.sh` builds without them, and `GT5_LINUX_FULL=1` puts them back.

<a id="steam-deck"></a>

## Steam Deck

The Linux build runs on a Steam Deck in a distrobox (builds, boots, races, sound in time). SteamOS's
system files are read-only, so build inside an Ubuntu box. In desktop mode, in Konsole:

```
distrobox create --name gt5 --image ubuntu:24.04
distrobox enter gt5
git clone https://github.com/MormonFTP-hub/gt5-recomp
cd gt5-recomp
bash setup.sh --install-deps
```

Then copy your game files in as above and run `bash setup.sh` inside the box. It needs about 30 GB on the
internal drive; the first build takes one to two hours.

To play from Game Mode: Steam > *Add a Non-Steam Game* > `/usr/bin/distrobox-enter`, with launch options
`-n gt5 -- bash /home/deck/gt5-recomp/GT5/play.sh` (setup prints the exact line). Leave full screen off.
With the Steam Deck settings below AlexWooz measured 59.5 frames a second on the starting grid with test build 53, which
is the limit of 60; without them 33.5 (GitHub #44). Watch mode (`export LD_WATCH=1`) suits B-Spec races and replays.

**Steam Deck settings:** on a Deck `bash setup.sh` turns them on after its first build (it puts
`export GT5_PRESET=deck` in `GT5/settings.sh`), once: if you turn them off, they stay off. Off and on: the settings
program (`bash GT5/play.sh settings`, Linux and Steam Deck page), or `bash setup.sh --deck off` and `--deck` inside
the box. The word `deck` at the end of the launch options (`... GT5/play.sh deck`) turns them on for one start. The
window opens at the Deck's 1280x800, and the Detail settings are those of the Windows launcher's "Very light" step. Anything else in `GT5/settings.sh` still wins.

- **30 instead of 60:** Performance > Frame rate > 30 (`export GT5_SPEED=30`): normal speed, about a third less work, so
  the battery lasts longer. The Steam Deck settings did this until 22 Dec 2026.
- **60 pictures from 30:** with it, Display > Frame generation > On puts a made picture between two drawn ones, so the
  screen shows 60 while the game runs at 30. It costs graphics time, not much processor time. Not tried on a Deck yet.

- **The Deck's graphics clock:** on Auto it can stay at 200 MHz during a race: AlexWooz read 14.0 frames a second that
  way and 17.6 at 1100 MHz (GitHub #44). The Steam Deck settings set it to 1100 MHz while the game runs and put it
  back on Auto afterwards. They leave it alone while a clock of your own is set, and set it again when Steam puts it
  back on Auto during the game. `[deck-gpu]` in `logs/play.err` says what happened. `export GT5_DECK_GPU_CLOCK=0` in `GT5/settings.sh` turns this off, another number
  is another clock. Without the Steam Deck settings, set it yourself: Quick Access > Performance > Manual GPU Clock at
  1100 MHz (with "Use per-game profile"). 1600 MHz was no faster.

- **A faster build of your own (optional, long):** `bash GT5/scripts/pgo_linux.sh gen`, then `record`, play menus
  and a race and quit with Esc, then `use` and `install`. The game is built a second time from what your play used
  most: AlexWooz measured 107 against 92 ms a frame on a Deck's starting grid (GitHub #44), and zarif98's Deck ran it
  end to end. Each build takes an hour or more on a Deck, and it needs LLVM's `llvm-profdata` (Ubuntu: `sudo apt
  install llvm`). `bash GT5/scripts/pgo_linux.sh normal` puts the normal build back. Not tried on this side.

- **The settings program on the Deck:** in desktop mode, in Konsole: `distrobox enter gt5`, then
  `bash GT5/play.sh settings` in the `gt5-recomp` folder. From Game Mode it needs a terminal around it: add Konsole as
  a non-Steam game with the launch options
  `-e distrobox-enter -n gt5 -- bash /home/deck/gt5-recomp/GT5/play.sh settings`. It reads the Deck's controls as a
  controller (D-pad, A, B, Start) where Linux lets it open `/dev/input/js*`; if they do nothing, pick a Steam Input
  layout that puts the D-pad on the arrow keys and A on Enter. Untried on a Deck so far.

- **Refresh rate:** in the Deck's Performance menu, leave the refresh rate at 60 Hz (on the OLED model 60 or
  90 Hz) and the frame limit off. The game shows 30 or 60 pictures a second and nothing in between, so at
  40 Hz some pictures would stay up longer than others.
- **Controls:** Steam Input's gamepad layout hands the Deck's sticks, buttons and triggers to the game as a
  controller, with the game's own buttons (CONTROLS.md). In the layout (Steam button > Controller settings)
  you can also set:
  - steering by tilting the Deck: the gyro "As Joystick", to the left joystick, on while you touch the right
    trackpad or always (the game doesn't read the Deck's gyro itself; the DualSense tilt steering is
    Windows only);
  - the right trackpad as the right joystick, to look around in the cockpit;
  - the back buttons (L4, R4, L5, R5) as R2 and L2, to shift with the game's own layout.
  Throttle and brake on the triggers: `export PAD_TRIGGERS=drive` in `GT5/settings.sh` (the shoulder buttons
  then shift), as **Triggers: Throttle and brake** does on Windows.

**Thread priority:** the game asks for a higher priority for its busiest threads (sound, PPU, RSX) and a lower one for
housekeeping threads, as it does on Windows. SteamOS allows that up to nice -8, in the box too, and `play.sh` asks for it by
itself. The log's `[prio]` line says whether it took. Many other systems don't allow it to a normal user; a line
`<your user name> - nice -8` in `/etc/security/limits.conf` does, from the next login on.
