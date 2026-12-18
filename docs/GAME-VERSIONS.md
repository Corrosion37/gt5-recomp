# Game versions, game updates and DLC

Part of the [GT5 Recomp README](../README.md#contents).

<a id="which-copy-of-gt5"></a>

## Which copy of GT5

Use your disc's own executable (`PS3_GAME\USRDIR\EBOOT.BIN`, version 01.00 in `PARAM.SFO`), or a game
update's executable together with its data (see [Game updates](#game-updates)). What has been run on which copy, and
with which mods: [Compatibility](COMPATIBILITY.md).

| Release | Title ID | Status | SHA-1 |
|---|---|---|---|
| Europe | **BCES00569** | tested | `EBOOT.BIN` `1FFABF4C029CF3099579B73425C91C1FD48CAFCA`, decrypted `EBOOT.elf` `1535B865EC7DD58E7704B378B8621532ECF844E1` |
| North America | **BCUS98114** | run by players | decrypted `EBOOT.elf` `40126D2D14B0A95B9601BB11E3A6E778186067AC` |
| Asia | **BCAS20108** | tested | decrypted `EBOOT.elf` `49A3662D4B541BB4E0C2E72D2602F89FEB710E71` |
| Asia, update 2.01 | **BCAS20108** | tested | decrypted `EBOOT.elf` `96DEA35B194AA80E993CAD9EBE42E96072F3A3D5` |
| North America, update 2.17 | **BCUS98114** | tested | decrypted `EBOOT.elf` `12EF249F9B95591E08251AC85F103B1451DA23BF` |
| Europe, update 2.17 | **BCES00569** | tested | decrypted `EBOOT.elf` `306F86C62B9F03041C903BE96AC59E5C3F130452` |

The recompiled code is generated from your own executable, so most things work on any release. The few
addresses that differ are found by `GT5\scripts\version_addrs.py` (run by setup). If it prints
`NOT FOUND`, please open an issue with its output (text only, never game files). Check a hash with
`Get-FileHash <file> -Algorithm SHA1`.

<a id="game-updates"></a>

### Game updates (2.xx)

An update brings a new executable and data (in `PDIPFS`); the port needs both, matched.

<a id="game-version"></a>

**Easiest:** launcher > **Help** > **Game version and DLC**. Pick 1.00, any update up to 2.17, or 2.11 for the
[Master Mod](#game-mods). The launcher downloads Sony's official packages, checks them against Sony's list
(`GT5\scripts\gt5_updates.txt`), installs them and rebuilds the game (about 20 minutes after the download;
1.05 to 2.17 is about 4.6 GB). If anything fails, the build after it included, the game is put back as it was. Packages are kept in
`downloads\game-updates`. Remove a game mod before changing versions. Without the launcher:
`powershell -ExecutionPolicy Bypass -File GT5\scripts\game_version.ps1 -To 2.11`. On Linux: `bash setup.sh --game-version 2.11`
([more](LINUX.md#linux-game-version)).

**From your own `.pkg` files:** launcher > **Help** > **Install a game update or DLC (.pkg)**. Pick every
update from 1.05 up to the one you want (they install in order). Without the launcher:
`GT5\scripts\install_pkg.ps1 <folder with the .pkg files>`, then `Update.bat`.

**By hand:** copy `dev_hdd0\game\<title ID>` from your PS3 (or unpack each package in order with
`venv\Scripts\python GT5\scripts\ps3_unlock.py pkg <the .pkg> GT5\hdd0\game`) to `GT5\hdd0\game\<title ID>`,
then run `setup.ps1`. It unlocks the update's executable and rebuilds. With the update's data but the
disc's executable, the game stops on a black screen before the main menu.

<a id="game-mods"></a>

### Game mods (the GT5 Master Mod)

Launcher > **Mods** (or **Help**) > **GT5 Master Mod** > **Install it**. It brings the game to 2.11 if needed, downloads
the newest [Master Mod](https://gt5mm.gt-mod.site/) (by Nenkai and ddm) for your release from the mod's site
(about 400 MB), checks that it fits your game, installs it and rebuilds. When a new version comes out the
button reads **Update to x.y.z**; **Remove it** restores the game's own files. **From a zip...** installs
another `PDIPFS` mod or a zip you downloaded.

Replaced files are kept in `USRDIR\PDIPFS_before_mod`, and nothing in the zip is run. The first start
afterwards takes longer. A save made with the mod may not load without it, so the save is
[backed up](MODS-AND-SAVES.md#save-backups) by itself before the mod goes on or comes off. Without the launcher:
`GT5\scripts\master_mod.ps1 -Get` (game at 2.11) or `-Remove`. On Linux: `bash setup.sh --master-mod` or `--remove-mod`.

**Debug Cam add-on.** The Master Mod's zip also has an optional add-on: in Photo Mode during a replay, a
free debug camera takes the place of the walking camera. With the Master Mod installed, the **Mods** page
shows a **Debug Cam add-on** tick (off until you tick it). Ticking it puts the add-on's files over the
mod and keeps the mod's own in `USRDIR\PDIPFS_before_addon`; unticking puts them back. Removing or
updating the Master Mod takes the add-on off first. Without the launcher:
`GT5\scripts\install_mod.ps1 -Addon Debug_Cam_Addon` (add `-Off` to take it off).

<a id="sound-mod"></a>

**GT5 Sound mod.** [Lunard's GT5 Sound mod](https://www.gtplanet.net/forum/downloads/gran-turismo-5-sound-mod.7146/)
goes on top of the Master Mod: new engine sounds for most cars, and other music in some shops and menus.

1. Install the Master Mod as above.
2. Download the Sound mod's zip (3.1 GB) from its GTPlanet page with your browser, and leave it packed.
3. Launcher > **Mods** > **Install the Sound mod's zip...** and choose it. The zip holds a copy for each release of
   the game; the launcher takes yours.

The page then has a **GT5 Sound mod** tick to turn it off and on. It keeps a 0.4 GB copy for that, so you can delete the
download. The Sound mod and the Debug Cam add-on each bring their own list of the game's files, so only one of them can
be on. A Sound mod fits one version of the Master Mod (2.0 goes with Master Mod 2.0.1): the launcher checks this, and
updating or removing the Master Mod takes the Sound mod out. Without the launcher:
`GT5\scripts\install_mod.ps1 "<the zip>"`, then `-Addon GT5_Sound_mod -Off` and `-Addon GT5_Sound_mod`.

**Original sound for some cars.** Under the Sound mod's tick, **Original sounds...** lists the cars with their engine
sound numbers: tick the cars that should keep the game's own engine sound, save, then untick the Sound mod, start the
game once until its menu shows, close it and tick the Sound mod again. That start keeps a copy of those cars' own
sounds in `GT5\sounds_original`, and from then on they are used for those cars while the Sound mod is on. Cars that
share an engine sound number change together; only engine sounds change, the Sound mod's other sounds stay. This has
not been tried in a game yet: if a car sounds wrong, untick it there. (The Sound mod replaces one file of the game's
data, the head of its file index, so the game's own sound files are still on disk but can only be read at a start
with the Sound mod off.) The setting is `GT5_SOUND_ORIGINAL=<numbers>` (see [settings](SETTINGS.md)).

<a id="dlc"></a>

### DLC

DLC you bought works with update 2.17: the car packs, the Course Pack, Speed Test, Twin Ring Motegi and the
gift cars.

1. **Vouchers:** pick the DLC `.pkg` files in launcher > **Help** > **Install a game update or DLC (.pkg)**,
   or copy `dev_hdd0\game\<title ID>\USRDIR\vou` from your PS3 to `GT5\hdd0\game\<title ID>\USRDIR\vou`.
2. **Licence keys:** each voucher needs the 16-byte key of your licence, saved as
   `GT5\hdd0\home\00000001\exdata\<content ID>.rifkey` (the content ID is the `.rap` file's name). This
   repository holds no keys and doesn't make them.
3. Start the game. Gift cars arrive at the first start; the packs are under **Downloadable Content** on
   the main menu. The port tells the game it's signed in to PSN when it finds vouchers (nothing connects).
