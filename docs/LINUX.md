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

**Settings:** `bash GT5/play.sh settings` shows the launcher's setting pages in the terminal: Graphics, Controls, Game, All
settings, and LAN. Arrow keys move and change, Enter opens a list, Del puts a row back, Esc goes back; a controller works
too where Linux lets the program read it. Each change is saved at once in `GT5/settings.sh` and counts from the next start.
Rows that don't work on Linux or in your build aren't there. It needs only Python 3; `--plain` gives numbered menus, and
`--set NAME=value`, `--get NAME`, `--list` and `--deck on`/`off` work without a menu. You can still edit `GT5/settings.sh` by
hand (`export NAME=value` lines, they survive updates): the program keeps your own lines. Not yet tried on a Linux PC or a
Deck.

**Save on several PCs:** `bash GT5/play.sh sync` chooses a folder your PCs share; the save then goes there after each game and
comes from there before the next ([Save sync](MODS-AND-SAVES.md#save-sync)). Not yet tried on Linux or a Deck.

Three switches are only in `GT5/settings.sh`:

- `export PS3RECOMP_VK_ASYNC_SHADERS=0`: a new car or track waits for its shaders. As it comes, an object can be missing for
  its first few frames instead.
- `export VK_RB_ASYNC=0`: the game waits for the graphics card each time it reads the picture's brightness. Without the wait
  a Steam Deck drew about 14 % more frames a second (GitHub #44).
- `export VK_IMAGE_POOL=0`: graphics memory isn't used again. Using it again gave one player about a quarter more frames a
  second (AMD card, RADV driver).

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

<a id="linux-menu"></a>

**In the game:** F1 opens the settings menu over the picture, as on Windows. With a controller, hold Select and Start
together for half a second (View and Menu on a Steam Deck). It has the same pages; what you change is saved in
`GT5/settings.sh`. The race waits while the menu is open. The radar, pedals, lap time
difference and frame rate it can draw over the picture work too, and so do F6 (free camera), F7 (race display off
and on) and F8 (a [screenshot](FAQ.md#screenshots), into `GT5/screenshots`). Esc asks before it ends the game. Not yet tried on a Linux PC or a Deck. Another key: Controls >
Keyboard keys; other buttons: All settings > Controller > Menu buttons.

<a id="linux-wheels"></a>

**Steering wheels:** a wheel is found when it is plugged in, before or during the game, with its pedals, shifter and force
feedback, and the game sees a Logitech G27, as on Windows. Everything on the [wheels page](CONTROLS.md#wheels) counts here:
F1 > Controls has the wheel's rows and **Wheel** for its buttons and pedals, and a
`set "PS3_WHEEL...=..."` line becomes `export PS3_WHEEL...=...` in `GT5/settings.sh`. The numbers and axis names are the same
as on Windows.

- The kernel's own driver for the Logitech G25, G27, G29 and Driving Force wheels makes one kind of force, the steering force
  GT5 uses in races. The springs and dampers of the menus are worked out by the port and added to it. Drivers that make
  more (Thrustmaster, Fanatec, MOZA, the G920, `new-lg4ff`) are given each force as the game asked for it. The log's
  `[wheel] forces:` line says which.
- The first time a wheel is used it gives a few small twitches to both sides when the game starts, for one to four seconds,
  the last ones stronger if the rim doesn't move: best leave it alone then. Some Linux drivers may have their forces the wrong
  way round, and this shows it before the first real force. The port turns them round if it has to, or switches them off when
  neither way is right, and keeps what it found in `GT5/scratch/wheel_signs.txt`: from the next start on there are no
  twitches, until your system or the wheel's driver gets an update. Logitech's Driving Force wheels, G25, G27 and G29 never
  twitch: their drivers are known.
- Until it knows, no force is stronger than 30 % of what the wheel can do, in a race too, and it tries again while your car
  stands on the grid. If it stays like that, the log's `[wheel]` lines and a notice in the game say so.
  `export PS3_WHEEL_GUARD=0` leaves out the twitches and the limit, `export PS3_WHEEL_FFB_INVERT=1` turns the forces round by
  hand.
- Some wheels need a driver of their own on Linux before any game sees their force feedback. A wheel that has one shows up in
  the log as `[wheel] found ... (force feedback)`.
- `[wheel] ... this user may not read it` in the log: your system keeps the wheel from your user. Put this line into
  `/etc/udev/rules.d/70-wheel.rules` (as root), then plug the wheel in again:
  `KERNEL=="event*", SUBSYSTEM=="input", ENV{ID_INPUT_JOYSTICK}=="1", TAG+="uaccess"`
- `export PS3_WHEEL=off`: the game doesn't look for a wheel.

Nobody has tried it with a real wheel on Linux yet. If a pedal is another one than it should be or a force pushes the wrong
way (`export PS3_WHEEL_FFB_INVERT=1`), please report it with `GT5/logs/play.err`.

<a id="psp"></a>
**A PSP for the Portable Garage** ([what that is](MODS-AND-SAVES.md#psp-garage)): Linux gives a PSP to the administrator only. Put
this line into `/etc/udev/rules.d/70-psp.rules` (as root), then plug the PSP in again:
`SUBSYSTEM=="usb", ATTR{idVendor}=="054c", ATTR{idProduct}=="01cb", TAG+="uaccess"`
The game's notice "PSP found, but this user can't open it" means that this line is missing. Not yet tried on Linux.

**Steering with a controller's stick or by tilting it** (`export PS3_PAD_STEER=1`, `export PS3_TILT_STEER=1`, or F1 >
Controls) works as on [Windows](CONTROLS.md#stick-steering). Tilting takes a controller whose motion sensors SDL can read, such
as a DualSense or DualShock 4. Not yet tried on Linux.

**Not on Linux yet:** the launcher window (its settings are in the settings program above) and installer,
Photo Mode's photos, framed screenshots and recording, steering with the mouse, monitor choice. Movies and the on-screen
keyboard are untried. Please report picture bugs with a screenshot. `play.sh` names any setting in
`settings.sh` that the Linux build doesn't use, at the start and at the top of `GT5/logs/play.err`.

**When the game crashes or stands still** it writes a file into `GT5/logs` that says where it was: `crash_<date>-<time>.txt`, or
`freeze_<date>-<time>-threads.txt` and `freeze_<date>-<time>.txt`. Please attach them to your report. They hold the settings and
the beginning and end of the log, with your user name removed. `export PS3_FREEZE_REPORT=0` in `GT5/settings.sh` turns the files
off.

**Window and full screen:** the game opens full screen, F11 or Alt+Enter goes to a window and back. A window can be dragged to
any size or maximised. Graphics > Window (`export GT5_LAUNCH_WINDOW=windowed` in `GT5/settings.sh`) has it open in a window; if
the screen stays black in full screen, that line or `bash GT5/play.sh settings` in a terminal gets you out. Not yet tried on
Linux.

The race is drawn for your screen's shape, also wider than 16:9, in the game's 1080p mode. `export PS3_ASPECT=16:9` and
`export PS3_VIDEO_MODE=720` in `GT5/settings.sh` are the ways back.

**Anti-aliasing:** SMAA, but not with the Steam Deck settings or weak graphics. It smooths the
stair steps on edges of the 3D picture; menus and the race display stay sharp. All settings > Picture > Anti-aliasing changes
it, and the log's `[smaa] a picture takes` line says what it costs. DLSS, FSR and XeSS are for Windows only.

**Quality** goes by your graphics card. `export GT5_AUTO_DETAIL=1` in `GT5/settings.sh` lowers the detail one step at a time while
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

To play from Game Mode: in desktop mode close Steam (its icon in the bar > Exit), then inside the box `bash GT5/play.sh steam`. It puts
the game into Steam's list with its pictures; `bash GT5/play.sh steam off` takes it out. By hand it is Steam > *Add a Non-Steam Game* >
`/usr/bin/distrobox-enter`, with launch options
`-n gt5 -- bash /home/deck/gt5-recomp/GT5/play.sh` (setup prints the exact line). Leave full screen off.
With the Steam Deck settings below a Deck reached 59.5 frames a second on the starting grid, without them 33.5
(GitHub #44). Watch mode (`export LD_WATCH=1`) suits B-Spec races and replays.

**Steam Deck settings:** on a Deck `bash setup.sh` turns them on after its first build (it puts
`export GT5_PRESET=deck` in `GT5/settings.sh`), once: if you turn them off, they stay off. Off and on: the settings
program (`bash GT5/play.sh settings`, Graphics > Steam Deck), or `bash setup.sh --deck off` and `--deck` inside
the box. The word `deck` at the end of the launch options (`... GT5/play.sh deck`) turns them on for one start. The
window opens at the Deck's 1280x800, the game runs in its 720p mode, and the detail is low. Anything else in `GT5/settings.sh` still wins.

- **30 instead of 60:** Graphics > Frame rate > 30 (`export GT5_SPEED=30`): normal speed, about a third less work, so
  the battery lasts longer.
- **60 pictures from 30:** with it, Graphics > Frame generation > 2x puts a made picture between two drawn ones, so the
  screen shows 60 while the game runs at 30. It costs graphics time, not much processor time. Not tried on a Deck yet.

- **The Deck's graphics clock:** on Auto it can stay at 200 MHz during a race: 14.0 frames a second that
  way and 17.6 at 1100 MHz were read on one (GitHub #44). The Steam Deck settings set it to 1100 MHz while the game runs and put it
  back on Auto afterwards. They leave it alone while a clock of your own is set, and set it again when Steam puts it
  back on Auto during the game. `[deck-gpu]` in `logs/play.err` says what happened. `export GT5_DECK_GPU_CLOCK=0` in `GT5/settings.sh` turns this off, another number
  is another clock. Without the Steam Deck settings, set it yourself: Quick Access > Performance > Manual GPU Clock at
  1100 MHz (with "Use per-game profile"). 1600 MHz was no faster.

- **A faster build of your own (optional, long):** `bash GT5/scripts/pgo_linux.sh gen`, then `record`, play menus
  and a race and quit with Esc, then `use` and `install`. The game is built a second time from what your play used
  most: 92 instead of 107 ms a frame on a Deck's starting grid (GitHub #44). Each build takes an hour or more on a Deck, and it needs LLVM's `llvm-profdata` (Ubuntu: `sudo apt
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
  Throttle and brake on the triggers: Controls > Triggers (`export PAD_TRIGGERS=drive`); the shoulder buttons then shift.

**Thread priority:** the game asks for a higher priority for its busiest threads (sound, PPU, RSX) and a lower one for
housekeeping threads, as it does on Windows. SteamOS allows that up to nice -8, in the box too, and `play.sh` asks for it by
itself. The log's `[prio]` line says whether it took. Many other systems don't allow it to a normal user; a line
`<your user name> - nice -8` in `/etc/security/limits.conf` does, from the next login on.
