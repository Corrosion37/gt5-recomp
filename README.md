<p align="center">
  <img src="docs/banner.png" alt="GT5 Recomp: Gran Turismo 5, PS3 to PC static recompilation" width="100%">
</p>

<p align="center">
  <a href="https://github.com/MormonFTP-hub/gt5-recomp/releases"><img src="https://img.shields.io/github/v/release/MormonFTP-hub/gt5-recomp?style=for-the-badge&color=34C759&label=version" alt="Newest version"></a>
  <img src="https://img.shields.io/badge/Windows_x64-Direct3D_12_/_Vulkan-5CC8FF?style=for-the-badge" alt="Windows x64, Direct3D 12 or Vulkan">
  <img src="https://img.shields.io/badge/Linux_x64-Vulkan-5CC8FF?style=for-the-badge" alt="Linux x64, Vulkan">
  <a href="#master-mod"><img src="https://img.shields.io/badge/GT5_Master_Mod-supported-34C759?style=for-the-badge" alt="The GT5 Master Mod is supported"></a>
  <img src="https://img.shields.io/badge/license-MIT-E8312F?style=for-the-badge" alt="MIT license">
  <a href="https://discord.gg/xvhGcuD7Kk"><img src="https://img.shields.io/badge/Discord-join_the_Workshop-5865F2?style=for-the-badge&logo=discord&logoColor=white" alt="Discord: join the Workshop"></a>
  <a href="https://ko-fi.com/mormonftp"><img src="https://img.shields.io/badge/Ko--fi-tip_any_amount-FF5E5B?style=for-the-badge&logo=kofi&logoColor=white" alt="Ko-fi: tip any amount"></a>
</p>
<p align="center">
  <a href="#install"><b>Install</b></a> ·
  <a href="docs/LAUNCHER.md"><b>Launcher</b></a> ·
  <a href="#master-mod"><b>Master Mod</b></a> ·
  <a href="#mods"><b>Mods</b></a> ·
  <a href="docs/UPDATING.md"><b>Updating</b></a> ·
  <a href="#faq"><b>FAQ</b></a> ·
  <a href="CHANGELOG.md"><b>Changelog</b></a> ·
  <a href="STATUS.md"><b>Status</b></a> ·
  <a href="MODDING.md"><b>Modding</b></a> ·
  <a href="https://discord.gg/xvhGcuD7Kk"><b>Discord</b></a>
</p>
<p align="center">
  <a href="https://discord.gg/xvhGcuD7Kk"><img src="docs/discord.png" width="100%" alt="Join MormonFTP's Workshop on Discord: install help, test reports, new releases and racing talk"></a>
</p>

# GT5 Recomp

[Español](docs/README.es.md) · [Português (Brasil)](docs/README.pt-br.md) · [Français](docs/README.fr.md) · [Italiano](docs/README.it.md) · [Deutsch](docs/README.de.md) · [Русский](docs/README.ru.md) · [中文（简体）](docs/README.zh.md)

An unofficial PC port of **Gran Turismo 5** (PS3), built on your PC from your own copy of the game. It runs on
Windows 10 and 11, and a native [Linux build](docs/LINUX.md) is available. Not to be confused with
[Project Tourline 5](https://github.com/mathewdouglas/Project-Tourline-5), another GT5 port, or with the
GT5 Prologue ports.

<a id="master-mod"></a>

## The GT5 Master Mod works

The [GT5 Master Mod](https://gt5mm.gt-mod.site/) (by Nenkai and ddm) is supported on the European and North American
copies. In the launcher: **Mods** > **GT5 Master Mod** > **Install**. That one button brings the game to
update 2.11, downloads the newest Master Mod from its own site and builds the game again. **Installed** > **⋯** >
**Remove** takes it off. LAN play and online parties need it ([more](docs/GAME-VERSIONS.md#game-mods)).

<a id="mods"></a>

## Mods

<p align="center">
  <a href="docs/MODS-AND-SAVES.md#mods"><img src="docs/mods.jpg" width="100%" alt="24 of the cards on the launcher's Mods page, each with a drawing, a name and one line"></a>
</p>

Every mod is a card on the launcher's **Mods** page, off until you switch it on ([the whole list](docs/MODS-AND-SAVES.md#mods)).

<a id="what-this-is"></a>

## What this is, and what it isn't

**It is a static recompilation.** The game's own code is translated once, on your PC, into a Windows program:

- The code for the PS3's main processor (PowerPC) is translated into C++, and the code for its helper
  processors (the SPUs) into C, by the tools of [ps3recomp](https://github.com/sp00nznet/ps3recomp). A step of this
  port (`GT5/scripts/ppu_opt.py`) then rewrites the C++ so that it runs faster, and Clang compiles it all for your
  x64 processor.
- Everything around the game is written anew for the PC: the PS3's system libraries, its graphics chip (drawn
  with Direct3D 12 or Vulkan), sound, controllers, files and saves. No PS3 system software file is needed.
- No emulator runs the game. `gt5.exe` is the game, compiled. It starts no other program and loads nothing
  from RPCS3. One small part stays an interpreter: helper-processor code that the translation did not find
  ahead of time, or that the game writes while it runs, is run step by step until it reaches translated code
  again. The game's log counts every such step; in the runs checked here the count stayed at zero.

**Where RPCS3 comes in.** RPCS3 is the PS3 emulator. The port uses it in these places, and no others:

- At install, the port's own unlocking tool reads Sony's decryption keys from two public files of RPCS3's
  source code on GitHub, at one fixed version, checked by their SHA-256. This repository holds no keys.
- RPCS3's community game patches (its `patch.yml` format) can be turned into mods on the launcher's
  **Mods** page, if you ask for them ([RPCS3 patches](docs/MODS-AND-SAVES.md#rpcs3-patches)).
- RPCS3 was read to learn how the PS3 behaves. Its code is not copied in: RPCS3 is GPL-2.0, and ps3recomp's
  rule is to write its own.
- Saves from RPCS3 can be copied over, because the folders have the same layout ([saves](docs/FAQ.md#saves)).

**What it isn't.**

- Not the game. You need your own disc dump; the game is built from it on your PC, and what is built must
  never be shared. A download that comes with the game in it (on Telegram, Bilibili, Baidu, Yandex or
  anywhere else) is not from this project.
- Not complete. Most of the game works, but slower processors hold races below 60 frames a second
  ([Will it run on my PC?](docs/WILL-IT-RUN.md)), and a few freezes have no known cause yet
  ([known problems](STATUS.md#known-problems)).
- Not made by, or with, Sony or Polyphony Digital.

It is built on [ps3recomp](https://github.com/sp00nznet/ps3recomp) and borrows from the
[GT5 Prologue port](https://github.com/sp00nznet/GT5P), both by Ned Heller (sp00nznet). The rest of the
credits are at the [end of this page](#credits).

<a id="what-you-need"></a>

## What you need

- **Windows 10 or 11, 64-bit**, or a 64-bit Linux ([Linux](docs/LINUX.md)).
- **Your own GT5 disc dump**: Europe (BCES00569), North America (BCUS98114) or Asia (BCAS20108), as a folder
  with `PS3_GAME` in it or as a decrypted `.iso`. The disc version 1.00 is enough: game updates up to 2.17, and
  the GT5 Master Mod on the European and North American copies, are added later from the launcher
  ([what runs on which copy](docs/COMPATIBILITY.md#game-copies)).
- **A 64-bit processor with SSE4.2** (Intel from 2008, AMD from 2011). In races the processor sets the pace,
  not the graphics card: [Will it run on my PC?](docs/WILL-IT-RUN.md)
- **A graphics card with Direct3D 12** (or Vulkan).
- **8 GB of memory at the least**; the first build is quicker with 16 GB.
- **About 25 GB free** on the drive you install to, and about 2 GB more while the build tools download on a PC
  without Visual Studio.
- **An internet connection** for the install: about 1.5 GB of build tools and the port's code, from the
  places listed in [Is it safe?](docs/SAFETY.md#downloads)

[`check-my-pc.ps1`](check-my-pc.ps1) reads your PC and says in plain words what to expect, before you install
anything ([how to run it](docs/WILL-IT-RUN.md#check-my-pc)).

<a id="how-long"></a>

## How long it takes

About an hour the first time on a recent desktop PC, longer on a laptop or an older 4-core processor. The
installer works out an estimate for your PC and shows it at each step.

| Step | Time |
|---|---|
| Build tools (about 1.5 GB; only on a PC without Visual Studio) | 10 to 30 minutes, once |
| Copying your game (about 17 GB) | a few minutes |
| Converting the game's code | about 10 minutes |
| Building the game | 20 to 50 minutes the first time |

Updates rebuild only what changed: often a few minutes, as long as a first build when the game's code has
to be converted again.

<a id="install"></a>

## Install in three steps

1. Download **[GT5-Installer.bat](https://github.com/MormonFTP-hub/gt5-recomp/releases/latest/download/GT5-Installer.bat)**
   from this project's [Releases page](https://github.com/MormonFTP-hub/gt5-recomp/releases) and double-click it.
   If Windows warns about a downloaded file, choose **More info**, then **Run anyway**
   ([why it warns](docs/SAFETY.md#antivirus)).
2. Pick your GT5 game (the folder of your disc dump with `PS3_GAME` in it, or an `.iso`) and a folder to
   install to, and press **Install**. The licences it names there are accepted with it.
3. When it is done, double-click **Gran Turismo 5 (PC)** on the desktop and press **Play**.

The game is also listed on [RecompLauncher](https://recomplauncher.com/game/gt5-recomp), which starts the same
installer. This repository and RecompLauncher are the only official places to get it.

<a id="help"></a>

## Where to get help

- **First:** [Questions and answers](docs/FAQ.md), [Will it run on my PC?](docs/WILL-IT-RUN.md),
  [Is it safe?](docs/SAFETY.md) and the [known problems](STATUS.md#known-problems).
- **Ask:** the [Workshop Discord](https://discord.gg/xvhGcuD7Kk) (#gt5-help) or the
  [discussions](https://github.com/MormonFTP-hub/gt5-recomp/discussions).
- **Report a problem:** the [problem form](https://github.com/MormonFTP-hub/gt5-recomp/issues/new?template=2-problem.yml),
  with the `.zip` from the launcher's **?** > **Save report** (your user name and folders are taken
  out of it).

## Contents

- **Start here:** [What this is](#what-this-is) · [What you need](#what-you-need) · [The Master Mod](#master-mod) · [Install](#install) · [Help](#help) · [The launcher](#launcher) · [Updating](#updating) · [Feedback](#feedback) · [FAQ](#faq)
- **Before you install:** [Will it run on my PC?](docs/WILL-IT-RUN.md) · [Is it safe?](docs/SAFETY.md) · [Game versions, mods, wheels and pads](docs/COMPATIBILITY.md) · [Where it is going](docs/ROADMAP.md)
- **Pages:** [The launcher](docs/LAUNCHER.md) · [Updating](docs/UPDATING.md) · [Controls and steering wheels](docs/CONTROLS.md) · [LAN play, online parties and ghost laps](docs/LAN.md) · [Questions and answers](docs/FAQ.md) · [Linux and the Steam Deck](docs/LINUX.md) · [Game versions, game updates and DLC](docs/GAME-VERSIONS.md) · [Mods and saves](docs/MODS-AND-SAVES.md) · [Requirements and setup by hand](docs/SETUP.md) · [Switches](docs/SETTINGS.md) · [Untested parts](docs/TESTING.md)
- **More:** [Status](STATUS.md) · [Changelog](CHANGELOG.md) · [Version history](VERSIONS.md) · [Modding guide](MODDING.md) · [Contributing](CONTRIBUTING.md)
- **About:** [What this repository contains](#repo-contents) · [Modding](#modding) · [Credits](#credits) · [License](#license)

<a id="installer"></a>

## What the installer does

The three steps are [at the top](#install). The installer downloads this code and puts everything it needs in the install folder: Git (only if the
PC has none), Python and the compiler tools (about 1.5 GB). Nothing is installed into Windows, and Visual
Studio is not installed or changed. It unlocks your game's executable with the port's own tool (no RPCS3,
no PS3 system software file), builds the game (about an hour the first time), adds AMD FSR and, on an
NVIDIA RTX card, NVIDIA DLSS, and puts **Gran Turismo 5 (PC)** on your desktop. Nothing from the game is
uploaded. If it stops, start it again: it goes on where it was.

To do it by hand, see [Setup](docs/SETUP.md#setup). For Linux, see [Linux](docs/LINUX.md).

<a id="launcher"></a><a id="play"></a>

## The launcher

<p align="center">
  <img src="docs/launcher.png" alt="The GT5 launcher" width="80%">
</p>

**Gran Turismo 5 (PC)** on the desktop (or `GT5Launcher.exe` in the install folder) opens the launcher. Its pages:
**Play**, **Settings**, **Mods**, **Save** and **Online** ([The launcher](docs/LAUNCHER.md)).

In the game, **F1**, or **Select + Start** held on a controller, opens the same settings. What isn't set follows
the PC: its screen, its graphics card, its wheel or controller.

<a id="launcher-sofa"></a>Both work with the mouse, the keyboard or a controller, in English, Spanish, Portuguese
(Brazil), French, Italian, German, Russian and Chinese.

<a id="updating"></a><a id="-updating"></a>

## Updating

Releases are numbered (v0.1.0, v0.1.1, ...) and listed on the
[Releases page](https://github.com/MormonFTP-hub/gt5-recomp/releases). The launcher's **Play** page shows a
new version when there is one, with a button that installs it (or double-click `Update.bat`). Saves, game files
and settings stay. The commands, and what to do with an install older than v0.1.0: [Updating](docs/UPDATING.md).

<a id="update-channels"></a>

### Update channels

Newest, Weekly or Stable: [Update channels](docs/UPDATING.md#update-channels).

<a id="going-back"></a>

### Going back

The launcher's **?** > **Back to** returns to the version you had before: [Going back](docs/UPDATING.md#going-back).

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

**Settings** > **Controls** > **Keyboard keys**, or `PS3_KEYS`: [Your own keys](docs/CONTROLS.md#keyboard-keys).

<a id="mouse-steering"></a>

### Mouse steering

**Settings** > **Controls** > **Mouse steering**: [Mouse steering](docs/CONTROLS.md#mouse-steering).

<a id="stick-steering"></a>

### Stick steering without delay

**Settings** > **All settings** > **Direct stick steering**: [Stick steering](docs/CONTROLS.md#stick-steering).

### DualSense: tilt steering and trigger resistance

Off by default: [tilt steering](docs/CONTROLS.md#tilt-steering) (a DualShock 4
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
  <img src="docs/status.png" alt="Playable: 100 to 165 fps in a race with 12 cars at 1440p on an i9-14900KF and RTX 4070 Ti SUPER, v1.1.0" width="100%">
</p>

**Playable.** Most of the game's modes work. The picture above is the development PC; what players got on
other processors is in [Will it run on my PC?](docs/WILL-IT-RUN.md). [STATUS.md](STATUS.md) has what works on each release of the
game, what doesn't and the known problems; [CHANGELOG.md](CHANGELOG.md) has every change with dates.
[Untested parts](docs/TESTING.md) lists the settings nobody has tried in a race yet. Releases are also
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
| Chat | [The Workshop Discord](https://discord.gg/xvhGcuD7Kk): #gt5-help, #gt5-test-reports, #gt5-chat (**mormonftp** there) |

To attach your logs, use launcher > **?** > **Save report**: it makes a `.zip` on the desktop
that GitHub accepts ([more](docs/FAQ.md#attach-log)).

<a id="faq"></a>

## FAQ

| Question | Short answer |
|---|---|
| Is it just RPCS3 with a launcher? | No. The game's code is compiled for the PC; RPCS3 is only read for keys at install ([what this is](#what-this-is)). |
| Is it faster than RPCS3? | Not on every PC yet. The processor sets the pace in races ([more](docs/FAQ.md#vs-rpcs3)). |
| Will it run on my PC? | What players got on which processors: [Will it run on my PC?](docs/WILL-IT-RUN.md) |
| Is it safe? Why does my antivirus complain? | What the installer downloads, and from where: [Is it safe?](docs/SAFETY.md) |
| Where do I get the game? | From your own disc. Downloads with the game in them are not from this project ([more](docs/FAQ.md#get-the-game)). |
| Steering wheels and force feedback? | Yes. Several wheels run ([which ones](docs/COMPATIBILITY.md#wheels-and-pads)). |
| Ultrawide (21:9, 32:9)? | Yes: a wider 3D view, HUD kept 16:9 in the middle ([more](docs/FAQ.md#widescreen)). |
| Resolution above 1080p? | Yes: up to 5K (Settings, Graphics, Resolution). |
| Cockpit field of view, seat position, level horizon? | Yes: Settings, All settings, Camera ([more](docs/FAQ.md#cockpit-view)). |
| Free camera? | Yes: **F6** in a race or replay ([more](docs/FAQ.md#free-camera)). |
| Can the AI drive my car? | Yes: **F1**, All, Race, Autopilot ([more](docs/FAQ.md#autopilot)). |
| Hide the HUD? | Yes: **F7** ([more](docs/FAQ.md#hide-hud)). |
| Screenshots? | Yes: **F8** saves the picture as a PNG ([more](docs/FAQ.md#screenshots)). |
| Change my credits, level or licences? | Yes: launcher, Save, Edit save ([more](docs/MODS-AND-SAVES.md#save-edit)). |
| Rename my B-Spec drivers? | Yes: launcher, Save, Edit save, Drivers ([more](docs/MODS-AND-SAVES.md#driver-names)). |
| Real-world car prices? | Yes, as a mod you switch on: launcher, Mods ([more](docs/MODS-AND-SAVES.md#real-prices)). |
| Several saves side by side (one to play, one to test)? | Yes: launcher, Save, Profiles ([more](docs/MODS-AND-SAVES.md#save-profiles)). |
| A profile picture of my own? | Yes: launcher, Save, Edit save, Pictures ([more](docs/MODS-AND-SAVES.md#profile-pictures)). |
| Cars from Gran Turismo for the PSP? | Yes, from a real PSP over its cable ([how](docs/MODS-AND-SAVES.md#psp-garage)). |
| My own races? | Yes, in place of an A-Spec event you choose, or in My Game with the Master Mod: launcher, Mods, Race maker ([more](docs/MODS-AND-SAVES.md#own-races)). Not tried in the game yet. |
| The Seasonal Events offline? | Their rules and prize money, one pack a week: launcher, Mods, Seasonal Events ([more](docs/MODS-AND-SAVES.md#seasonal-events)). Not tried in the game yet. |
| Show the game on my Discord profile? | Yes, as an option, with an application ID of your own ([more](docs/FAQ.md#discord)). |
| SimHub dashboards, rev lights, bass shakers? | Yes, as an option: car data over UDP ([more](docs/FAQ.md#car-data)). |
| Pedal display, lap time difference, radar? | Yes, as options ([more](docs/FAQ.md#race-displays)). |
| Colour presets (vivid, warm, black and white)? | Yes, as an option ([more](docs/FAQ.md#colour-look)). |
| My own music in races and menus? | Yes, as an option: a folder of your files ([more](docs/FAQ.md#own-music)). |
| Photo Mode export? | Yes: the picture is saved as a file ([more](docs/FAQ.md#photo-export)). |
| Trophies? | Yes: kept on this PC and listed in the launcher ([more](docs/FAQ.md#trophies)). |
| US, Asian or Japanese copy? | Yes. What each release has: [STATUS.md](STATUS.md#releases). |
| The GT5 Master Mod? | Yes, on the European and North American copies: launcher, Mods, GT5 Master Mod ([more](#master-mod)). |
| Game updates (2.xx), DLC? | Yes: the launcher installs them ([more](docs/GAME-VERSIONS.md#game-updates)). |
| Vulkan? | Yes, as an option. DirectX 12 is the default and faster ([more](docs/FAQ.md#vulkan)). |
| Linux, Steam Deck? | Yes, native build ([Linux](docs/LINUX.md), [Steam Deck](docs/LINUX.md#steam-deck)). Proton and Wine untried. |
| Online? | LAN play, and online parties as a test version ([more](docs/LAN.md#lan-play)). Sony's online services: no. |
| A ready-made download? | No. The [installer](#install) builds it from your disc ([why](docs/FAQ.md#download)). |
| Slow PC or laptop? | See [A slow PC or laptop](docs/FAQ.md#slow-pc). |
| A processor without AVX2? | Yes, more slowly ([older processors](docs/SETUP.md#older-processors)). |
| "Processors gave wrong answers"? | The PC calculates wrongly on them; the port keeps off them ([more](docs/FAQ.md#processor-check)). |

Every answer in full: [Questions and answers](docs/FAQ.md). Where the longer answers are:

- <a id="wheels"></a>**Steering wheels:** found automatically; a wheel's buttons, pedals and shifter are under **Settings** > **Controls** > **Wheel** ([more](docs/CONTROLS.md#wheels)).
- <a id="cockpit-view"></a>**Cockpit view:** field of view, seat, height, level horizon, chase camera ([more](docs/FAQ.md#cockpit-view)).
- <a id="head-tracking"></a>**Head tracking:** OpenTrack, TrackIR, a webcam or a phone, in the cockpit view ([more](docs/FAQ.md#head-tracking)).
- <a id="free-camera"></a>**Free camera:** **F6** in a race or replay ([more](docs/FAQ.md#free-camera)).
- <a id="autopilot"></a>**Autopilot:** the game's AI drives your car ([more](docs/FAQ.md#autopilot)).
- <a id="hide-hud"></a>**Hide HUD:** **F7** ([more](docs/FAQ.md#hide-hud)).
- <a id="screenshots"></a>**Screenshots:** **F8** ([more](docs/FAQ.md#screenshots)).
- <a id="replay-video"></a>**A replay as a video:** a key that records the window ([more](docs/FAQ.md#replay-video)).
- <a id="discord"></a>**Discord:** the game on your Discord profile ([more](docs/FAQ.md#discord)).
- <a id="car-data"></a>**Car data for other programs:** SimHub and the like, over UDP ([more](docs/FAQ.md#car-data)).
- <a id="race-displays"></a>**Race displays:** pedals and steering, lap time difference, radar ([more](docs/FAQ.md#race-displays)).
- <a id="colour-look"></a>**Colour look:** Vivid, Warm, Cool, Soft, Black and white, Old-console picture ([more](docs/FAQ.md#colour-look)).
- <a id="own-music"></a>**Your own music:** a folder of your files in races and menus ([more](docs/FAQ.md#own-music)).
- <a id="surround"></a>**5.1 and 7.1 sound:** **All settings** > **Sound** > **Speakers** ([more](docs/FAQ.md#surround)).
- <a id="sound-gaps"></a>**Sound gaps on a busy processor** are bridged by the port ([more](docs/FAQ.md#sound-gaps)).
- <a id="photo-export"></a>**Photo Mode pictures:** saved in the `photos` folder ([more](docs/FAQ.md#photo-export)).
- <a id="slow-pc"></a>**A slow PC or laptop:** what takes work off the processor ([more](docs/FAQ.md#slow-pc)).
- <a id="move"></a>**Moving the game to another drive:** launcher > **?** > **Folders** > **Move the game** ([more](docs/FAQ.md#move)).
- <a id="shaders"></a>**Shaders:** made ready before the first race, or as they come ([more](docs/FAQ.md#shaders)).
- <a id="player-name"></a>**Player name:** launcher > **Settings** > **Game** ([more](docs/FAQ.md#player-name)).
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

Windows 10 or 11 (x64) or a 64-bit Linux, a 64-bit processor with SSE4.2, 8 GB of RAM at the least (16 GB
makes the first build quicker), about 25 GB free (30 GB on Linux) and your own GT5 disc dump:
[Requirements](docs/SETUP.md#requirements). What to expect from your processor and graphics card:
[Will it run on my PC?](docs/WILL-IT-RUN.md)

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

<a id="game-version"></a>Launcher > **?** > **Game version** brings the game to 1.00 or any update
up to 2.17: [Game updates](docs/GAME-VERSIONS.md#game-updates).

<a id="game-mods"></a>

### Game mods (the GT5 Master Mod)

Launcher > **Mods** > **GT5 Master Mod** > **Install**: [Game mods](docs/GAME-VERSIONS.md#game-mods).

<a id="dlc"></a>

### DLC

DLC you bought works with update 2.17; each voucher needs its licence key: [DLC](docs/GAME-VERSIONS.md#dlc).

<a id="mods-and-saves"></a>

## Mods and saves

The launcher's **Mods** and **Save** pages: [Mods and saves](docs/MODS-AND-SAVES.md).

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

### Money and levels

Change the credits and the A-Spec and B-Spec levels in your save: [Edit save](docs/MODS-AND-SAVES.md#save-edit).

<a id="licence-edit"></a>

### Licences

Change the medals of your licence tests: [Licences](docs/MODS-AND-SAVES.md#licence-edit).

<a id="garage-edit"></a>

### Cars and gifts

Add a car or a horn as a gift, take one out, paint that stays after use: [Cars and gifts](docs/MODS-AND-SAVES.md#garage-edit).

<a id="career"></a>

### Career

New Game+
(a new career that keeps your garage), a shuffled career: [Career](docs/MODS-AND-SAVES.md#career).

<a id="car-collection"></a>

### All cars and used cars

Every car of the game against your garage, and where to get each one (dealer, used cars and when, which prize): [All cars](docs/MODS-AND-SAVES.md#car-collection).

<a id="progress"></a>

### Trophies and medals

Your medals in every licence, special event and series, and each trophy with what the save says is left for it: [Trophies and medals](docs/MODS-AND-SAVES.md#progress).

<a id="profile-pictures"></a>

### Profile pictures of your own

Any picture as a profile picture: [Profile pictures](docs/MODS-AND-SAVES.md#profile-pictures).

<a id="rpcs3-patches"></a>

### RPCS3 patches

RPCS3's community patches for your copy of the game: [RPCS3 patches](docs/MODS-AND-SAVES.md#rpcs3-patches).

<a id="course-maker-tracks"></a>

### Course Maker tracks

Draw a line and it becomes a road, shown in 3D in the game's own scenery: [GT5 Course Maker](coursemaker/README.md).
Share your tracks, also the ones made in the game: [Course Maker tracks](docs/MODS-AND-SAVES.md#course-maker-tracks).

<a id="own-races"></a>

### Your own races and Seasonal Events

A race of your own in place of an A-Spec event, shared as a code: [Your own races](docs/MODS-AND-SAVES.md#own-races). The original Seasonal Events' rules and prize money, one pack a week: [Seasonal Events](docs/MODS-AND-SAVES.md#seasonal-events).

<a id="setup"></a>

## Setup

To install by hand, `setup.ps1` (or `setup.bat`) checks your files, says what's missing and builds once
everything is there: [Setup](docs/SETUP.md#setup).

<a id="switches"></a>

## Settings

The launcher and the F1 menu write `GT5\settings.bat` (on Linux `GT5/settings.sh`). Your own `set "NAME=value"`
lines can stand there too; updates keep them. All of them: [Settings](docs/SETTINGS.md).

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
- [GT5 Master Mod](https://gt5mm.gt-mod.site/) by Nenkai and ddm: the idea of an offline Seasonal Events page that reads
  its events from a folder, and that folder's layout, so an event works with the mod's page and with the port's. None of
  its code or files are in this repository.
- RPCS3, envytools and Mesa's nv30 driver were consulted as references for hardware behaviour.
- [RPCS3](https://github.com/RPCS3/rpcs3): at install, the port's unlocking tool (`GT5/scripts/ps3_unlock.py`)
  downloads two public files of its source, `rpcs3/Crypto/key_vault.cpp` and `key_vault.h`, at one pinned commit,
  checks their SHA-256 and reads Sony's key tables out of them. Nothing of RPCS3 is copied into this repository.
  RPCS3's community game patches can be turned into mods ([RPCS3 patches](docs/MODS-AND-SAVES.md#rpcs3-patches));
  they stay their authors' work.
- Pull requests from players: AlexWooz (Steam Deck speed, game update 2.17, DLC offline), zarif98 (Linux), Corrosion37
  (wide menus, nonstop music, the song card, events on the Seasonal Events page), wurtexxd-dot and melroy89 (docs).
- frey0r: clear cockpit glass with the game updates on Vulkan, cause and repair.
- moonphase: the launcher's top bar, with its mark and its lettering.
- Ideas from players: gt5testerZA (vibration split by front and rear wheels), KDBNR78 (controller shortcuts).

<a id="license"></a>

## License

MIT (`LICENSE`). The patch modifies ps3recomp, also MIT licensed. FFmpeg is not included; setup downloads an
LGPL build.
