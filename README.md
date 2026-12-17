<p align="center">
  <img src="docs/banner.png" alt="GT5 Recomp: Gran Turismo 5, PS3 to PC static recompilation" width="100%">
</p>

<p align="center">
  <a href="https://github.com/MormonFTP-hub/gt5-recomp/releases"><img src="https://img.shields.io/github/v/release/MormonFTP-hub/gt5-recomp?style=for-the-badge&color=34C759&label=version" alt="Newest version"></a>
  <img src="https://img.shields.io/badge/Windows_x64-Direct3D_12_/_Vulkan-5CC8FF?style=for-the-badge" alt="Windows x64, Direct3D 12 or Vulkan">
  <img src="https://img.shields.io/badge/Linux_x64-Vulkan-5CC8FF?style=for-the-badge" alt="Linux x64, Vulkan">
  <img src="https://img.shields.io/badge/license-MIT-E8312F?style=for-the-badge" alt="MIT license">
  <a href="https://discord.gg/9cVPS7r5Ha"><img src="https://img.shields.io/badge/Discord-join_the_Workshop-5865F2?style=for-the-badge&logo=discord&logoColor=white" alt="Discord: join the Workshop"></a>
</p>
<p align="center">
  <a href="#install"><b>Install</b></a> ·
  <a href="docs/LAUNCHER.md"><b>Launcher</b></a> ·
  <a href="docs/UPDATING.md"><b>Updating</b></a> ·
  <a href="#faq"><b>FAQ</b></a> ·
  <a href="CHANGELOG.md"><b>Changelog</b></a> ·
  <a href="STATUS.md"><b>Status</b></a> ·
  <a href="MODDING.md"><b>Modding</b></a> ·
  <a href="https://discord.gg/9cVPS7r5Ha"><b>Discord</b></a>
</p>
<p align="center">
  <a href="https://discord.gg/9cVPS7r5Ha"><img src="docs/discord.png" width="100%" alt="Join MormonFTP's Workshop on Discord: install help, test reports, new releases and racing talk"></a>
</p>

# GT5 Recomp

An unofficial PC port of **Gran Turismo 5** (PS3), made by static recompilation. The game's PowerPC and
SPU code is translated to C++ and compiled for x64; the PS3's graphics, sound, input and system calls are
reimplemented (Direct3D 12 or Vulkan for the RSX). It runs on Windows, and a native [Linux build](docs/LINUX.md)
is available.

It is built on [ps3recomp](https://github.com/sp00nznet/ps3recomp) and borrows from the
[GT5 Prologue port](https://github.com/sp00nznet/GT5P), both by Ned Heller (sp00nznet).

**You need your own GT5 disc.** Nothing from the game is in this repository: the installer builds the game
on your PC from your own dump. The Europe (BCES00569), North America (BCUS98114) and Asia (BCAS20108)
releases run, on the disc version 1.00 or with game updates up to 2.17. See
[Which copy of GT5](docs/GAME-VERSIONS.md#which-copy-of-gt5).

## Contents

- **Start here:** [Install](#install) · [The launcher](#launcher) · [Updating](#updating) · [Feedback](#feedback) · [FAQ](#faq)
- **Pages:** [The launcher](docs/LAUNCHER.md) · [Updating](docs/UPDATING.md) · [Controls and steering wheels](docs/CONTROLS.md) · [LAN play, online parties and ghost laps](docs/LAN.md) · [Questions and answers](docs/FAQ.md) · [Linux and the Steam Deck](docs/LINUX.md) · [Game versions, game updates and DLC](docs/GAME-VERSIONS.md) · [Mods and saves](docs/MODS-AND-SAVES.md) · [Requirements and setup by hand](docs/SETUP.md) · [Switches](docs/SETTINGS.md) · [What needs a tester](docs/TESTING.md)
- **More:** [Status](STATUS.md) · [Changelog](CHANGELOG.md) · [Version history](VERSIONS.md) · [Modding guide](MODDING.md) · [Contributing](CONTRIBUTING.md)
- **About:** [What this repository contains](#repo-contents) · [Modding](#modding) · [Credits](#credits) · [License](#license)

<a id="install"></a>

## Install

On Windows 10 or 11:

1. Download **[GT5-Installer.bat](https://github.com/MormonFTP-hub/gt5-recomp/releases/latest/download/GT5-Installer.bat)**
   and double-click it. If Windows warns about a downloaded file, choose **More info**, then **Run anyway**.
2. Pick your GT5 game (the folder of your disc dump with `PS3_GAME` in it, or an `.iso`) and press **Install**.

The installer downloads this code and puts everything it needs in the install folder: Git (only if the
PC has none), Python and the compiler tools (about 1.5 GB). Nothing is installed into Windows, and Visual
Studio is not installed or changed. It unlocks your game's executable with the port's own tool (no RPCS3,
no PS3 system software file), builds the game (about an hour the first time), adds AMD FSR and, on an
NVIDIA RTX card, NVIDIA DLSS, and puts **Gran Turismo 5 (PC)** on your desktop. Nothing from the game is
uploaded. The line next to **Install** names the third-party licences that apply (Microsoft's C++
libraries, NVIDIA DLSS); pressing Install accepts them.

To do it by hand, see [Setup](docs/SETUP.md#setup). For Linux, see [Linux](docs/LINUX.md).

<a id="launcher"></a><a id="play"></a>

## The launcher

<p align="center">
  <img src="docs/launcher.png" alt="The GT5 launcher: Display settings, with a big Play button" width="80%">
</p>

To play, double-click **Gran Turismo 5 (PC)** on the desktop (or `GT5Launcher.exe` in the install folder):
the launcher opens with every setting in one window, then press **Play**. The same settings are in the game's
own menu: **F1**, or hold **Select + Start** on a controller. The launcher and the F1 menu are in English,
Spanish, Portuguese (Brazil), French, Italian, German and Chinese. What each page has:
[The launcher](docs/LAUNCHER.md).

<a id="launcher-sofa"></a>**Basics, search, controller and big screen:** the launcher can be used with a
controller or the keyboard alone, and has a big-screen layout for a TV
([more](docs/LAUNCHER.md#launcher-sofa)).

<a id="updating"></a><a id="-updating"></a>

## Updating

Releases are numbered (v0.1.0, v0.1.1, ...) and listed on the
[Releases page](https://github.com/MormonFTP-hub/gt5-recomp/releases). The launcher's **Updates** page shows a
new version when there is one: **Update now** installs it and opens the launcher again (or double-click
`Update.bat`). Saves, game update data, game files, shader cache and settings are kept. The commands, and what
to do with an install older than v0.1.0: [Updating](docs/UPDATING.md).

<a id="update-channels"></a>

### Update channels

Newest, Weekly or Stable, chosen on the **Updates** page: [Update channels](docs/UPDATING.md#update-channels).

<a id="going-back"></a>

### Going back

**Back to vX** on the **Updates** page returns to the version you had before: [Going back](docs/UPDATING.md#going-back).

<a id="test-builds"></a>

### Test builds

Changes still being tried, installed only if you ask: [Test builds](docs/UPDATING.md#test-builds).

<a id="controls"></a>

## Controls

DualSense, DualShock 4, Xbox and other XInput pads, the keyboard, steering wheels and the mouse all work,
together or alone. The buttons are GT5's own. A second controller is player 2 in Arcade's 2P Split
Screen ([Two players](docs/CONTROLS.md#two-players)). Every key and setting: [Controls and steering wheels](docs/CONTROLS.md).

<a id="keyboard-keys"></a>

### Your own keys

Launcher > **Controls** > **Keyboard keys**, or `PS3_KEYS`: [Your own keys](docs/CONTROLS.md#keyboard-keys).

<a id="mouse-steering"></a>

### Mouse steering

*Steer with the mouse* on the launcher's Controls page: [Mouse steering](docs/CONTROLS.md#mouse-steering).

<a id="stick-steering"></a>

### Stick steering without delay

*Steer with the stick, without delay* on the launcher's Controls page: [Stick steering](docs/CONTROLS.md#stick-steering).

### DualSense: tilt steering and trigger resistance

Both are on the launcher's Controls page, off by default: [tilt steering](docs/CONTROLS.md#tilt-steering) (a DualShock 4
too) and [trigger resistance](docs/CONTROLS.md#dualsense-triggers).

<a id="input-profiles"></a>

### Profiles for a wheel or controller

Your own buttons, axes and response curves for one device: [Profiles](docs/CONTROLS.md#input-profiles).

<a id="lan-play"></a>

## LAN play

PCs on one network race each other in the game's **LAN Battle**; online parties (a test version) do the same
over the internet: [LAN play and online parties](docs/LAN.md#lan-play).

<a id="ghost-laps"></a>

## Ghost laps

Share a Time Trial ghost lap with a short code, and race other players' ghosts: [Ghost laps](docs/LAN.md#ghost-laps).
Send a car from your garage to a friend the same way: [Cars for friends](docs/LAN.md#cars-for-friends).

<a id="current-state"></a>

## Current state

<p align="center">
  <img src="docs/status.png" alt="Playable: 45 to 58 fps in races on an i9-14900KF and RTX 4070 Ti SUPER" width="100%">
</p>

**Playable.** Most of the game's modes work. [STATUS.md](STATUS.md) has what works on each release of the
game, what doesn't and the known problems; [CHANGELOG.md](CHANGELOG.md) has every change with dates.
[What needs a tester](docs/TESTING.md) lists the settings nobody has tried in a race yet. Releases are also
posted in [Announcements](https://github.com/MormonFTP-hub/gt5-recomp/discussions/categories/announcements).

<a id="feedback"></a>

## Feedback

Every report helps, good or bad, especially from laptops, integrated graphics and AMD cards.

| To... | Use |
|---|---|
| Say how it went | [Tried it](https://github.com/MormonFTP-hub/gt5-recomp/issues/new?template=1-tried-it.yml) |
| Report a problem | [Something's broken](https://github.com/MormonFTP-hub/gt5-recomp/issues/new?template=2-problem.yml) |
| Suggest a change | [Suggest a change](https://github.com/MormonFTP-hub/gt5-recomp/issues/new?template=3-idea.yml) |
| Share results or ask for help | [Discussions](https://github.com/MormonFTP-hub/gt5-recomp/discussions/1) |
| Chat | [The Workshop Discord](https://discord.gg/9cVPS7r5Ha): #gt5-help, #gt5-test-reports, #gt5-chat (**mormonftp** there) |

To attach your logs, use launcher > **Help** > **Save logs for a report**: it makes a `.zip` on the desktop
that GitHub accepts ([more](docs/FAQ.md#attach-log)).

<a id="faq"></a>

## FAQ

| Question | Short answer |
|---|---|
| Steering wheels and force feedback? | Yes. Several wheels run ([more](docs/CONTROLS.md#wheels)). |
| Ultrawide (21:9, 32:9)? | Yes: a wider 3D view, HUD kept 16:9 in the middle ([more](docs/FAQ.md#widescreen)). |
| Resolution above 1080p? | Yes: up to 5K (launcher, Display, Resolution). |
| Cockpit field of view, seat position, level horizon? | Yes: launcher, Game, Camera ([more](docs/FAQ.md#cockpit-view)). |
| Free camera? | Yes: **F6** in a race or replay ([more](docs/FAQ.md#free-camera)). |
| Can the AI drive my car? | Yes: **F1**, Game, Autopilot ([more](docs/FAQ.md#autopilot)). |
| Hide the HUD? | Yes: **F7** ([more](docs/FAQ.md#hide-hud)). |
| Screenshots? | Yes: **F8** saves the picture as a PNG ([more](docs/FAQ.md#screenshots)). |
| Change my credits, level or licences? | Yes: launcher, Mods, Credits and levels ([more](docs/MODS-AND-SAVES.md#save-edit)) and Licences ([more](docs/MODS-AND-SAVES.md#licence-edit)). |
| Rename my B-Spec drivers? | Yes: launcher, Mods, B-Spec drivers ([more](docs/MODS-AND-SAVES.md#driver-names)). |
| Real-world car prices? | Yes, as a mod you tick: launcher, Mods, Real-world car prices ([more](docs/MODS-AND-SAVES.md#real-prices)). |
| Several saves side by side (one to play, one to test)? | Yes: launcher, Mods, Save profiles ([more](docs/MODS-AND-SAVES.md#save-profiles)). |
| A profile picture of my own? | Yes: launcher, Mods, Profile pictures ([more](docs/MODS-AND-SAVES.md#profile-pictures)). |
| Show the game on my Discord profile? | Yes, as an option, with an application ID of your own ([more](docs/FAQ.md#discord)). |
| SimHub dashboards, rev lights, bass shakers? | Yes, as an option: car data over UDP ([more](docs/FAQ.md#car-data)). |
| Pedal display, lap time difference, radar? | Yes, as options ([more](docs/FAQ.md#race-displays)). |
| Colour presets (vivid, warm, black and white)? | Yes, as an option with DirectX 12 ([more](docs/FAQ.md#colour-look)). |
| My own music in races and menus? | Yes, as an option: a folder of your files ([more](docs/FAQ.md#own-music)). |
| Photo Mode export? | Yes: the picture is saved as a file ([more](docs/FAQ.md#photo-export)). |
| Trophies? | Yes: kept on this PC and listed in the launcher ([more](docs/FAQ.md#trophies)). |
| US or Asian copy? | Yes. Japanese untried. What each release has: [STATUS.md](STATUS.md#releases). |
| Game updates (2.xx), DLC, Master Mod? | Yes: the launcher installs them ([more](docs/GAME-VERSIONS.md#game-updates)). |
| Vulkan? | Yes, as an option. DirectX 12 is the default and faster ([more](docs/FAQ.md#vulkan)). |
| Linux, Steam Deck? | Yes, native build ([Linux](docs/LINUX.md), [Steam Deck](docs/LINUX.md#steam-deck)). Proton and Wine untried. |
| Online? | LAN play, and online parties as a test version ([more](docs/LAN.md#lan-play)). Sony's online services: no. |
| A ready-made download? | No. The [installer](#install) builds it from your disc ([why](docs/FAQ.md#download)). |
| Slow PC or laptop? | See [A slow PC or laptop](docs/FAQ.md#slow-pc). |
| A processor without AVX2? | Yes, more slowly ([older processors](docs/SETUP.md#older-processors)). |
| "Processors gave wrong answers"? | The PC calculates wrongly on them; the port keeps off them ([more](docs/FAQ.md#processor-check)). |

Every answer in full: [Questions and answers](docs/FAQ.md). Where the longer answers are:

- <a id="wheels"></a>**Steering wheels:** found automatically; fixes in **F1** > **Controls** or `settings.bat` ([more](docs/CONTROLS.md#wheels)).
- <a id="cockpit-view"></a>**Cockpit view:** field of view, seat, height, level horizon, chase camera ([more](docs/FAQ.md#cockpit-view)).
- <a id="head-tracking"></a>**Head tracking:** OpenTrack, TrackIR, a webcam or a phone, in the cockpit view ([more](docs/FAQ.md#head-tracking)).
- <a id="free-camera"></a>**Free camera:** **F6** in a race or replay ([more](docs/FAQ.md#free-camera)).
- <a id="autopilot"></a>**Autopilot:** the game's AI drives your car ([more](docs/FAQ.md#autopilot)).
- <a id="hide-hud"></a>**Hide the HUD:** **F7** ([more](docs/FAQ.md#hide-hud)).
- <a id="screenshots"></a>**Screenshots:** **F8** ([more](docs/FAQ.md#screenshots)).
- <a id="replay-video"></a>**A replay as a video:** a key that records the window ([more](docs/FAQ.md#replay-video)).
- <a id="discord"></a>**Discord:** the game on your Discord profile ([more](docs/FAQ.md#discord)).
- <a id="car-data"></a>**Car data for other programs:** SimHub and the like, over UDP ([more](docs/FAQ.md#car-data)).
- <a id="race-displays"></a>**Race displays:** pedals and steering, lap time difference, radar ([more](docs/FAQ.md#race-displays)).
- <a id="colour-look"></a>**Colour look:** Vivid, Warm, Cool, Soft, Black and white, Old-console picture ([more](docs/FAQ.md#colour-look)).
- <a id="own-music"></a>**Your own music:** a folder of your files in races and menus ([more](docs/FAQ.md#own-music)).
- <a id="surround"></a>**5.1 and 7.1 sound:** launcher > **Game** > **Sound** > **Speakers** ([more](docs/FAQ.md#surround)).
- <a id="sound-gaps"></a>**Sound gaps on a busy processor:** three switches to try ([more](docs/FAQ.md#sound-gaps)).
- <a id="photo-export"></a>**Photo Mode pictures:** saved in the `photos` folder ([more](docs/FAQ.md#photo-export)).
- <a id="slow-pc"></a>**A slow PC or laptop:** the launcher's **Detail** page ([more](docs/FAQ.md#slow-pc)).
- <a id="move"></a>**Moving the game to another drive:** move the whole folder, start the launcher once ([more](docs/FAQ.md#move)).
- <a id="shaders"></a>**Preparing shaders and asynchronous shader loading** ([more](docs/FAQ.md#shaders)).
- <a id="player-name"></a>**Player name:** launcher > **Game** > **Player name** ([more](docs/FAQ.md#player-name)).
- <a id="trophies"></a>**Trophies:** kept on this PC ([more](docs/FAQ.md#trophies)).
- <a id="saves"></a>**Saves, and saves from RPCS3** ([more](docs/FAQ.md#saves)).
- <a id="processor-check"></a>**"Some processors gave wrong answers":** the PC calculates wrongly on them and the port keeps off them ([more](docs/FAQ.md#processor-check)).

<a id="linux"></a>

## Linux

A native x86-64 build with Vulkan and SDL2: `bash setup.sh --install-deps`, your game files in
`GT5/vfs/PS3_GAME`, `bash setup.sh`, then `bash GT5/play.sh`. Every step: [Linux](docs/LINUX.md).

<a id="steam-deck"></a>

### Steam Deck

The Linux build runs on a Steam Deck in a distrobox: [Steam Deck](docs/LINUX.md#steam-deck).

<a id="requirements"></a>

## Requirements

Windows 10 or 11 (x64) or a 64-bit Linux, a 64-bit processor with SSE4.2, 16 GB of RAM for the first build,
about 25 GB free (30 GB on Linux) and your own GT5 disc dump: [Requirements](docs/SETUP.md#requirements).

<a id="older-processors"></a>

### Older processors

A processor without AVX2 gets a build made for it, which runs more slowly: [Older processors](docs/SETUP.md#older-processors).

<a id="pc-check"></a>

### A processor that calculates wrongly

Setup tests every processor first and leaves out any that give wrong results; `pc-check.ps1` runs the test by
hand: [A processor that calculates wrongly](docs/SETUP.md#pc-check).

<a id="no-visual-studio"></a>

### No Visual Studio needed

Without Visual Studio, setup puts its own compiler tools in the install folder: [No Visual Studio needed](docs/SETUP.md#no-visual-studio).

<a id="which-copy-of-gt5"></a>

## Which copy of GT5

Your disc's own executable, or a game update's executable together with its data. The releases and their
hashes: [Which copy of GT5](docs/GAME-VERSIONS.md#which-copy-of-gt5). What each release has:
[STATUS.md](STATUS.md#releases).

<a id="game-updates"></a>

### Game updates (2.xx)

<a id="game-version"></a>Launcher > **Help** > **Game version and DLC** brings the game to 1.00 or any update
up to 2.17: [Game updates](docs/GAME-VERSIONS.md#game-updates).

<a id="game-mods"></a>

### Game mods (the GT5 Master Mod)

Launcher > **Mods** > **GT5 Master Mod** > **Install it**: [Game mods](docs/GAME-VERSIONS.md#game-mods).

<a id="dlc"></a>

### DLC

DLC you bought works with update 2.17; each voucher needs its licence key: [DLC](docs/GAME-VERSIONS.md#dlc).

<a id="mods-and-saves"></a>

## Mods and saves

The launcher's **Mods** page: [Mods and saves](docs/MODS-AND-SAVES.md).

<a id="sharing-mods"></a>

### Installing and sharing mods

Install a mod from a zip, find mods other players have shared, share yours: [Installing and sharing mods](docs/MODS-AND-SAVES.md#sharing-mods).

<a id="real-prices"></a>

### Real-world car prices

The dealers ask real-world prices, one credit to the US dollar: [Real-world car prices](docs/MODS-AND-SAVES.md#real-prices).

<a id="save-backups"></a>

### Save backups

Your whole save as one zip, and back again: [Save backups](docs/MODS-AND-SAVES.md#save-backups).

<a id="save-profiles"></a>

### Save profiles

Several saves side by side, one in the game at a time: [Save profiles](docs/MODS-AND-SAVES.md#save-profiles).

<a id="save-edit"></a>

### Credits and levels

Change the credits and the A-Spec and B-Spec levels in your save: [Credits and levels](docs/MODS-AND-SAVES.md#save-edit).

<a id="licence-edit"></a>

### Licences

Change the medals of your licence tests: [Licences](docs/MODS-AND-SAVES.md#licence-edit).

<a id="garage-edit"></a>

### Garage and gifts

Add a car as a gift, take one out, more paint items: [Garage and gifts](docs/MODS-AND-SAVES.md#garage-edit).

<a id="career"></a>

### Career

Which cars the used car lot has today and on the next days, paint items that are not used up, any of the game's horns on any car, New Game+
(a new career that keeps your garage), a shuffled career: [Career](docs/MODS-AND-SAVES.md#career).

<a id="profile-pictures"></a>

### Profile pictures of your own

Any picture as a profile picture: [Profile pictures](docs/MODS-AND-SAVES.md#profile-pictures).

<a id="rpcs3-patches"></a>

### RPCS3 patches

RPCS3's community patches for your copy of the game: [RPCS3 patches](docs/MODS-AND-SAVES.md#rpcs3-patches).

<a id="course-maker-tracks"></a>

### Course Maker tracks

Export and import the tracks you made in the game's Course Maker: [Course Maker tracks](docs/MODS-AND-SAVES.md#course-maker-tracks).

<a id="setup"></a>

## Setup

To install by hand, `setup.ps1` (or `setup.bat`) checks your files, says what's missing and builds once
everything is there: [Setup](docs/SETUP.md#setup).

<a id="switches"></a>

## Switches

Your own `set "NAME=value"` lines go in `GT5\settings.bat` (on Linux, `export` lines in `GT5/settings.sh`);
updates keep them. Every switch: [Switches](docs/SETTINGS.md).

<a id="repo-contents"></a>

## What this repository contains

Only code and scripts written for the port:

- `GT5/patches/ps3recomp.patch`: the changes to ps3recomp (runtime, graphics, SPU, audio, input).
- `GT5/CMakeLists.txt`, `GT5/play.bat`, `GT5/src/`, `GT5/config/`, `launcher/`: the GT5 build and launcher.
- `GT5/scripts/`: the lift, build, test and analysis tools.
- `docs/`: the pages this one links to.

It does **not** contain, and must never be given: any part of the game (executables, disc or installed
files, music, textures, models, shaders, save data); code generated from the game (`generated/`, `spu/`,
`src/gen/`); PS3 firmware, system modules or decryption keys. It doesn't link to or explain how to get
any of those.

**Never share what you build.** `gt5.exe` and the generated code contain code recompiled from the game.
Use this only with a game you own. Questions about downloaded copies won't be answered.

**Gran Turismo** is a trademark of Sony Interactive Entertainment. This project is not affiliated with,
endorsed by or connected to Sony Interactive Entertainment or Polyphony Digital.

<a id="modding"></a>

## Modding

Forks are welcome (MIT license). If you make something good, open a pull request or
[show it here](https://github.com/MormonFTP-hub/gt5-recomp/issues/new?template=4-my-fork-or-mod.yml).
[MODDING.md](MODDING.md) covers texture dumps and HD texture packs, game-code and data mods in `GT5\mods`,
car-stats mods, RPCS3 patches, and the graphics, controller and sound code. [CONTRIBUTING.md](CONTRIBUTING.md) has the rules.

<a id="credits"></a>

## Credits

- [ps3recomp](https://github.com/sp00nznet/ps3recomp) and [GT5P](https://github.com/sp00nznet/GT5P) by Ned
  Heller (sp00nznet), MIT licensed; licences in `licenses/`.
- ps3recomp's live D3D12 renderer began as caner (canersaka)'s work for Yakuza: Dead Souls.
- [Project Tourline 5](https://github.com/mathewdouglas/Project-Tourline-5) by Mathew Douglas, another GT5
  port built on ps3recomp, MIT licensed (licence and authors in `licenses/`). From it: freeing the runtime's
  lock slots in long sessions (adapted from its fix), the job system's state in the `[HANG]` report (after
  its stall dump), full hashing of textures the game keeps (after its finding), and the size of the help
  bars' button pictures used by Button symbols. Each place says so in its source.
- [SMAA](https://github.com/iryoku/smaa) by Jorge Jimenez, Jose I. Echevarria, Belen Masia, Fernando Navarro
  and Diego Gutierrez, MIT licensed, unmodified in `GT5/third_party/smaa`.
- [Dear ImGui](https://github.com/ocornut/imgui) by Omar Cornut, MIT licensed, unmodified in
  `GT5/third_party/imgui`: the in-game menu.
- RPCS3, envytools and Mesa's nv30 driver were consulted as references for hardware behaviour.

<a id="license"></a>

## License

MIT (`LICENSE`). The patch modifies ps3recomp, also MIT licensed. FFmpeg is not included; setup downloads an
LGPL build.
