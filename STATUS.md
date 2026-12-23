# Current state

What works, what doesn't, and what each release of the game has, as of v1.0.0 (22 December 2026). Every change,
with dates, is in [CHANGELOG.md](CHANGELOG.md); settings nobody has tried in a race yet are in
[What needs a tester](docs/TESTING.md).

<a id="playable"></a><a id="-playable"></a><a id="-works"></a>

## Playable

Gran Turismo 5 starts, plays and saves on PC, and most of the game works: A-Spec and B-Spec, licence tests,
special events, Arcade with Time Trial and Drift Trial, replays, Photo Mode and Photo Travel, Course Maker, GT TV
with sound, the Music Library, the dealerships, GT Auto, the tuning shop, the garage, the manual and the
on-screen keyboard. Trophies are kept on the PC. LAN play and online parties work on update 2.11 with the GT5
Master Mod.

In races the processor sets the pace, not the graphics card. On the tested PC below, races run at 45 to 60 frames
a second (measured before v1.0.0). Players' numbers with the test builds that became v1.0.0:

| | before | v1.0.0's test builds |
|---|---|---|
| Steam Deck with its own settings, full starting grid | not measured | 59.5, the limit is 60 |
| Steam Deck with the game's settings, full starting grid | 17.6 | 33.5 |
| Ryzen 5 7600X3D, IC-10 at Rome, 2.11 | 35.4 | 50.1 |
| i5-9400F, 2.11 | 27.2 | 38.3 |

4-core processors and laptops stay well under 30 in races. More PCs: [Will it run on my PC?](docs/WILL-IT-RUN.md)

<a id="tested-pc"></a><a id="-results-on-that-rig"></a>

## The tested PC

| Part | |
|---|---|
| Processor | Intel Core i9-14900KF (8 performance and 16 efficient cores, 32 threads) |
| Graphics | NVIDIA GeForce RTX 4070 Ti SUPER, 16 GB |
| Memory | 32 GB DDR5-6000 |
| Storage | 1 TB NVMe SSD |
| System | Windows 11 Home |
| Monitors | 2560x1440 at 164 Hz, and a 21:9 second monitor |
| Controller | DualSense over Bluetooth |
| Game | Europe BCES00569: the disc's 1.00, and 2.11 with the GT5 Master Mod |

Slow PCs are tried on the same PC held to a few of its efficient cores. There is one PC here: no AMD or Intel
graphics card, no laptop, no Steam Deck and no North American or Japanese copy of the game. Since early December
most changes are built and checked with tests that run without the game, then released for players to try; each
changelog entry says what was checked and what was not.

<a id="releases"></a>

## What each release has

Which releases have been run:

- **Europe** (BCES00569): 1.00 is the one most tried here; 2.11 with the GT5 Master Mod runs here; 2.17 reaches a
  16-car Arcade race.
- **North America** (BCUS98114): 1.00 is raced by players; 2.11 with the Master Mod by players (its code is the
  same as Europe's 2.11); 2.17 runs menus, GT Mode and a 16-car Arcade race (found by a contributor), and DLC.
- **Asia** (BCAS20108): 1.00 by a player, with the launcher and the game's own text in Chinese; 2.01 starts,
  loads a long-played career save and races in Arcade.
- **Japan** (BCJS30001): not tried.

More on copies, updates, the Master Mod, other mods, wheels and pads: [Compatibility](docs/COMPATIBILITY.md).

Most of the port works the same on every release, because it is made from your own copy of the game. A few
features change the game's code in fixed places, and those places are only known for some releases:

| Feature | Europe 1.00 | Asia 1.00 | 2.11 | Europe 2.17 | Asia 2.01 |
|---|---|---|---|---|---|
| Car stats mods | yes | no | yes | no | no |
| Cars in a race (Arcade races) | yes | no | yes | no | no |
| No car interiors | yes | no | yes | no | no |
| No rear-view mirror in the cockpit view | yes | no | yes | no | no |
| No rear-view mirror in the bumper view | yes | yes | yes | yes | yes |
| Chase view distance and height | yes | no | yes | no | no |
| Reflections redrawn | yes | yes ¹ | yes | no | no |
| Your own music per situation (menus, races, after a race) | yes | yes ¹ | yes | no | no |
| Your own music in the GT Mode shops | yes | not checked | yes | no | no |
| Your finish music at the line | yes | not checked | yes | yes | no |
| One Make Race fix for Time Trial and Drift Trial | yes | no | yes | no | no |
| Time Trial script error catch | yes | no | yes | no | no |
| Guard against impossible script list sizes | yes | yes ¹ | yes | no | no |
| Mods with their own copy of a game file, event changes | yes | yes ¹ | yes | yes ² | yes ² |
| Radar; lap times and position in car data | yes | yes | yes | yes | no |
| Tyre grip (v0.1.248) | yes | yes ² | yes | no | no |
| Engine swaps (v0.1.248) | yes | no | yes | no | no |
| LAN play and online parties | no | no | with the Master Mod | no | no |

"2.11" is Europe's and North America's: they have the same code. DLC works with update 2.17.
¹ The same code as Europe 1.00 in the same place, found by reading the game's code; not run on Asia 1.00 here.
² Found by the game's code; not run on that release here.

Everything else that depends on the game's code is found on all five: ultrawide, the cockpit view settings,
the outside views' field of view, the orbit camera, the free camera, the pedal display and lap time difference,
car data for other programs, Car and Track detail, every shadow setting (distance, layers, lamps, sun shadows
redrawn, far shadows, car shadows, simplest cars in shadows), Automatic detail, No spectators, No rain and dirt
on the glass, Cars cast no shadows and No cars in reflections. North America 1.00 and 2.17 were not checked one
by one. For your own copy, the launcher's **Help** > **Game version and DLC** > **What this version has...**
lists every such feature and whether your release has it; the game writes the same list at each start
(`[features]` lines in `GT5\logs\play.err`, and `GT5\logs\features.txt`).

<a id="renderers"></a>

## DirectX 12, Vulkan and Linux

- **DirectX 12** is the default on Windows and has everything.
- **Vulkan on Windows** (launcher > **Display** > **Renderer**) is slower than DirectX 12
  ([#38](https://github.com/MormonFTP-hub/gt5-recomp/issues/38)). The launcher greys what it lacks: the colour
  look rows, frame generation's Generator and Multiplier, Asynchronous shader loading, Prepare shaders before
  playing, Save the game's textures and Car reflections 2x / 4x. Screenshots (F8), Photo Mode in any race,
  recording a video, SMAA and HDR are DirectX 12 only. Texture packs work with both.
- **Linux** is a native build with Vulkan and SDL2 ([Linux](docs/LINUX.md)). Players have raced on it. It has no
  launcher, installer or F1 menu, so nothing the F1 menu draws over the game: no radar, pedal display, lap time
  difference or colour looks. Also not on Linux: screenshots and recording, steering wheels, mouse and stick
  steering, monitor choice, ultrawide, Automatic detail and car-stats mods. The Detail settings and the parts
  that hook into the game's code (mirrors, reflections, the chase camera, mods that replace game files) are in
  every build since v0.1.272. `play.sh` names any
  setting the Linux build doesn't use.
- **Steam Deck**: the Linux build runs in a distrobox. On a full starting grid AlexWooz measured 59.5 frames a second
  with the [Steam Deck settings](docs/LINUX.md#steam-deck) and 33.5 without them, and about 59 while driving
  ([#44](https://github.com/MormonFTP-hub/gt5-recomp/pull/44)). `setup.sh` turns those settings on by itself.

<a id="opt-in"></a><a id="-being-worked-on"></a>

## Off until you turn them on, and not tried in a game

v0.1.248 added about fifty things players asked for. **All of them are off until you switch them on, and none of
them has been run in a game here**: each was checked with tests, copies of saves, stand-in servers or the
launcher's windows, and its changelog entry says which. If you try one, say how it went
([what players said so far](#confirmed)).

- **Settings help:** Suggest settings (Performance page), Watching B-Spec (a lighter game while nobody drives),
  More speed options (draw distance, texture sharpness at an angle, Lighter detail on heavy tracks).
- **Saves and career:** save profiles, real-world car prices, grid or rolling starts and the opponents' skill and
  catch-up per event, the used car lot by day, paint items that aren't used up, horns as gifts, New Game+, a
  shuffled career.
- **Race display:** your own places for every piece of the display, display themes, sector times, fuel per lap,
  a spotter (voice or beeps), drift angle and points.
- **Together:** cars for friends (a code or a `.gt5car` file), pink slips, cruise parties, Who should host?,
  posting laps to the Workshop Discord.
- **Textures and cars:** an HD texture pack made on your PC with one button (x2 or x4; Real-ESRGAN since
  v0.1.250), liveries, theme packs, loading big packs a little at a time, engine swaps, cockpits for standard
  cars (experimental), original engine sounds with the Sound mod.
- **Controls:** profiles you can export and import, keyboard keys for a wheel's +, -, dial and Enter, tyre grip
  for Comfort, Sports and Racing tyres, wheel speeds in car data for SimHub.
- **Mods:** updates and Remove in Find mods, mod profiles, the race code that LAN players compare.
- **Photos and picture:** Photo Mode in any race from the free camera, framed copies, camera paths, colour looks
  (Film, Dramatic, Faded, Vintage, Bleach bypass), film grain, darker corners, sharpen, your own colour table, sun
  glare, sun shadow reach, Shadows: Ultra, fading car shadows, your own picture for a texture, music layouts,
  What's new while updating.

The faster helper-processor scheduling in v0.1.248 is **on** for everyone: one player measured 34.2 to 35.9 and
34.4 to 35.6 frames a second at Rome on a slow PC; other PCs are still to be confirmed.

Older settings that are off by default and still untried in a race are in [What needs a tester](docs/TESTING.md).

<a id="confirmed"></a>

## Confirmed, still waiting, reported broken

This goes through the "to be confirmed by players" lines since v0.1.212 and what players have said since, on
GitHub and in the [Workshop Discord](https://discord.gg/9cVPS7r5Ha).

**Confirmed by players:**

- Controls: DualSense tilt steering and trigger resistance (v0.1.240), steadier tilt steering (v0.1.242),
  vibration with stick steering and on both sides ([#154](https://github.com/MormonFTP-hub/gt5-recomp/issues/154),
  v0.1.239 and v0.1.241), two PlayStation controllers in split screen (v0.1.238), G29 buttons with Wheel the game
  sees: Driving Force GT (v0.1.225), paddles on their own USB cable
  ([#120](https://github.com/MormonFTP-hub/gt5-recomp/issues/120), v0.1.212), looking around with the right stick
  in the bumper, cockpit and roof views (v0.1.206), the launcher's own keys (v0.1.244).
- Picture: no copies of the car on the road and no second tail light with DLSS and frame generation (v0.1.236,
  v0.1.237), a sharper cockpit view with DLSS (v0.1.235), frame generation only in replays and the sky on 2.11
  (v0.1.237), the car no longer mixing with the road in made frames and the round dials (v0.1.232), FSR 4 shown on
  a Radeon RX 9060 XT (v0.1.233), ultrawide text in lists (v0.1.231), car lamps after a photo
  ([#128](https://github.com/MormonFTP-hub/gt5-recomp/issues/128), v0.1.219), helmet and suit colours on 2.xx
  (v0.1.219), rainbow paint after a long session (v0.1.210), Shadow layers Off and no mirror in the bumper view
  (v0.1.215).
- Game and saves: car stats on North America 2.11 (v0.1.213), Arcade Time Trial with One Make Race ticked
  (v0.1.213), the notice for a save from a later version (v0.1.226), licence results and Select all in the
  launcher's save windows (v0.1.228, v0.1.229), B-Spec driver names (v0.1.231), Original in the Detail list
  (v0.1.224), a failed game version change going back by itself
  ([#144](https://github.com/MormonFTP-hub/gt5-recomp/issues/144), v0.1.232).
- Sound and music: the GT5 Sound mod on the Master Mod (v0.1.235), your own music in the GT Mode shops, with and
  without the Sound mod (v0.1.215, v0.1.239), at the B-Spec finish and after a race (v0.1.214).
- Together and extras: LAN rooms open without a current car (v0.1.244), online parties through the relay between
  two networks, the replay recorder (F10), the autopilot, B-Spec included (v0.1.245; it doesn't rev the engine
  at the start of a grid race), the Master Mod on Linux in one command (v0.1.245), the faster helper-processor
  scheduling on one slow PC (v0.1.248), a first livery painted by a player (v0.1.248).

**Fixed, still waiting for a player's word:**

- New in v1.0.0: the crash after long play ([#196](https://github.com/MormonFTP-hub/gt5-recomp/issues/196)), a mod
  switch that stopped half-way ([#193](https://github.com/MormonFTP-hub/gt5-recomp/issues/193)), DLSS frame generation
  jumping between 90 and 180 on a G-Sync screen, weak vibration on a DualSense
  ([#159](https://github.com/MormonFTP-hub/gt5-recomp/issues/159)), Vulkan drawing with colours or parts missing
  ([#82](https://github.com/MormonFTP-hub/gt5-recomp/issues/82),
  [#99](https://github.com/MormonFTP-hub/gt5-recomp/issues/99)).
- Levels you set in the save stay set (v0.1.251), the Real-ESRGAN button (v0.1.250), car reflections 2x and 4x
  ([#164](https://github.com/MormonFTP-hub/gt5-recomp/issues/164), v0.1.247), the installer trying a broken
  download from Microsoft again ([#162](https://github.com/MormonFTP-hub/gt5-recomp/issues/162), v0.1.246),
  vibration strength ([#159](https://github.com/MormonFTP-hub/gt5-recomp/issues/159), v0.1.243), wheel buttons
  for your own music (v0.1.231), FSR 4 on a Radeon RX 6000 or 7000 (v0.1.234), Vulkan with DLSS no longer going
  black (v0.1.233), the graphics stopping on AMD cards at 1440p and up or with FSR
  ([#129](https://github.com/MormonFTP-hub/gt5-recomp/issues/129), v0.1.230;
  [#140](https://github.com/MormonFTP-hub/gt5-recomp/issues/140) was closed by its reporter without a word),
  vibration on a DualSense over Bluetooth ([#114](https://github.com/MormonFTP-hub/gt5-recomp/issues/114),
  v0.1.207), a DualShock 4 over Bluetooth ([#58](https://github.com/MormonFTP-hub/gt5-recomp/issues/58)), the
  Genius wheel reconnecting mid-race ([#34](https://github.com/MormonFTP-hub/gt5-recomp/issues/34)), split screen
  with DLSS ([#50](https://github.com/MormonFTP-hub/gt5-recomp/issues/50)), the install on Japanese Windows
  ([#66](https://github.com/MormonFTP-hub/gt5-recomp/issues/66)), the profile name
  ([#78](https://github.com/MormonFTP-hub/gt5-recomp/issues/78)), car data for SimHub
  ([#94](https://github.com/MormonFTP-hub/gt5-recomp/issues/94)), vibration on both sides with an Xbox 360
  Speed Wheel (v0.1.241), Linux on AMD (RADV) after v0.1.208
  ([#82](https://github.com/MormonFTP-hub/gt5-recomp/issues/82),
  [#99](https://github.com/MormonFTP-hub/gt5-recomp/issues/99)), and most of [v0.1.248](#opt-in).

**Reported broken or not yet fixed:** the [known problems](#known-problems) below.

<a id="not-supported"></a><a id="-not-supported-yet"></a>

## Not supported

- Sony's online services: PlayStation Network, rankings, online races other than LAN play and online parties,
  voice and text chat.
- The Japanese release, Proton and Wine: not tried.
- Encrypted disc images (a "Redump" `.iso`): decrypt it first, or use a folder dump of the disc.
- The game's own "export as a video": it needs the PS3's recorder. The port's own recorder makes the video
  instead ([A replay as a video file](docs/FAQ.md#replay-video)).
- Event results can't be changed in a save, and the garage editor can't pick a car's colour.
- VR, new car models and the Spec II career: not planned now ([Roadmap](docs/ROADMAP.md#not-planned)).
- A ready-made download: there can't be one ([why](docs/FAQ.md#download)).

<a id="known-problems"></a>

## Known problems

- **Races stay below 60 on slower processors.** The processor sets the pace in races, and full grids are the hardest
  case: [Will it run on my PC?](docs/WILL-IT-RUN.md) Known slow places: Rome near the Colosseum
  ([#158](https://github.com/MormonFTP-hub/gt5-recomp/issues/158)), the Le Mans finish. Several players report a hot processor in races.
- **Freezes with no cause found yet:** at the start or after the logo
  ([#74](https://github.com/MormonFTP-hub/gt5-recomp/issues/74), [#146](https://github.com/MormonFTP-hub/gt5-recomp/issues/146)),
  in a race ([#83](https://github.com/MormonFTP-hub/gt5-recomp/issues/83)), in the menus
  ([#93](https://github.com/MormonFTP-hub/gt5-recomp/issues/93)), after buying a car or an oil change
  ([#95](https://github.com/MormonFTP-hub/gt5-recomp/issues/95)), and [#10](https://github.com/MormonFTP-hub/gt5-recomp/issues/10).
  None of these came with a log. When the game stops for 12 seconds, crashes or loses the graphics card, it writes
  one report file (`GT5\logs\freeze_<date>-<time>.txt`, or `crash_...`), and the launcher's **Make a report** puts
  it in a zip to attach.
- **Intel built-in graphics (Iris Xe):** the game stopped or froze for several players
  ([#130](https://github.com/MormonFTP-hub/gt5-recomp/issues/130), [#165](https://github.com/MormonFTP-hub/gt5-recomp/issues/165));
  one laptop closed at the first frame with screen-recording or frame-counter overlays loaded (OBS, RivaTuner;
  [#40](https://github.com/MormonFTP-hub/gt5-recomp/issues/40)). Cause not found.
- **Intel Arc:** an Arc A380 stopped when the car lists were scrolled fast
  ([#143](https://github.com/MormonFTP-hub/gt5-recomp/issues/143)). The likely cause is switched off since v1.0.0; to be
  confirmed.
- **Black building walls** at Madrid and on the Fuji bridge, with DirectX 12 and Vulkan
  ([#157](https://github.com/MormonFTP-hub/gt5-recomp/issues/157)).
- **Frame generation** was not even on a 180 Hz G-Sync screen for one player with DLSS (changed in v1.0.0, to be
  confirmed); on 60 Hz screens it can switch off or halve the rate
  ([#53](https://github.com/MormonFTP-hub/gt5-recomp/issues/53)).
- **Steering wheels:** a Simagic shifter and pedals were no longer seen after an update, and full throttle put the
  car in neutral (one player, open). Weaker vibration with one player's Asian save
  ([#69](https://github.com/MormonFTP-hub/gt5-recomp/issues/69)).
- **Other picture faults reported by one player each:** the second attempt at a race overexposed
  ([#69](https://github.com/MormonFTP-hub/gt5-recomp/issues/69)), bright lights at Special Stage Route 7 at night in
  the rain ([#14](https://github.com/MormonFTP-hub/gt5-recomp/issues/14)), PlayStation symbols on two dealership
  buttons with an Xbox controller ([#69](https://github.com/MormonFTP-hub/gt5-recomp/issues/69)), the picture
  jittering a pixel or two sideways (the game's own *Reduce flickering* option helps), the Live Timing Monitor off
  centre on an ultrawide screen, split screen looking soft at 4K, shadows flickering with **Sun shadows
  redrawn** below every frame.
- **Other:** one A-Spec race crashed on its third lap; sound crackles when the processor is fully busy; the LAN
  room list doesn't scroll with the Unlock FPS mod on; an update from the launcher failed for one player.
- **Linux on AMD (RADV):** the road and cars missing ([#82](https://github.com/MormonFTP-hub/gt5-recomp/issues/82)),
  or a black picture late in a long session ([#99](https://github.com/MormonFTP-hub/gt5-recomp/issues/99)).
  The most likely cause, a full table of graphics pipelines, is handled since v0.1.208; to be confirmed by
  players.
- **Vulkan is slower than DirectX 12 on Windows** ([#38](https://github.com/MormonFTP-hub/gt5-recomp/issues/38)).
- **The first visit to a car or track** can stutter briefly while its shaders are made. Prepare shaders before
  playing and Asynchronous shader loading (both on by default with DirectX 12) keep it short.
- **Some graphics glitches remain.** If a track looks wrong,
  [report it](https://github.com/MormonFTP-hub/gt5-recomp/issues/new/choose) with the track, its time and
  weather, and a screenshot.

<a id="-recent-changes"></a>

## Recent changes

The last releases; all of them are in [CHANGELOG.md](CHANGELOG.md) and [VERSIONS.md](VERSIONS.md).

- **v1.0.1** (23 Dec): the menus and scenes GT5 itself holds at 30 fps, like the one before a race, run at 60;
  the quit question says when the game last saved.
- **v1.0.0** (22 December 2026): races run faster on every PC measured so far; the Steam Deck's own settings are on from the start, at
  about 60; races no longer stay at 30 on Windows; Vulkan draws parts of the scene it used to leave out; one page order
  in all menus. Your PC builds the whole game again once.
- **v0.1.272** (21 Dec): short menus; Linux gets the native parts and Detail settings it lacked; Vulkan draws faster;
  updates that build the whole game again ask first.
- **v0.1.271** (21 Dec): old save backups restore; cut-off updates finish; the launcher notices a game that closed by
  itself; more textures kept on Vulkan (#82, #99, #143, #183).
- **v0.1.270** (21 Dec): the coloured noise on garage pictures is gone (#157).
- **v0.1.269** (21 Dec): gear ratios in the car stats mod.
- **v0.1.267 and v0.1.268** (20-21 Dec): gentler DualSense vibration (#159); the mouse pointer hides while you play
  (#185); assigning wheel buttons no longer works the menu too (#177).
- **v0.1.262 to v0.1.266** (18-19 Dec): black walls and boards (#157); fewer texture stutters; start a new game from
  the launcher (#181).
- **v0.1.259 to v0.1.261** (18 Dec): the F1 menu takes the first click; no game update over the Master Mod (#170).
- **v0.1.252 to v0.1.258** (18 Dec): the wheel and pedals window, Run cooler, the race maker, the Linux settings
  program; fixes for what v0.1.248 added; no Visual C++ Redistributable needed.
- **v0.1.251** (17 Dec): levels set in the save stay set.
- **v0.1.250** (17 Dec): the Real-ESRGAN button of the HD pack maker works.
- **v0.1.249** (17 Dec): Linux and the Steam Deck build again.
- **v0.1.248** (17 Dec): a little faster on slow processors; about fifty things players asked for, all off until
  you switch them on ([list](#opt-in)).
- **v0.1.247** (17 Dec): car reflections at 2x or 4x (#164).
- **v0.1.246** (16 Dec): the installer tries a broken download from Microsoft again (#162).
- **v0.1.245** (16 Dec): the autopilot (the game's AI drives your car); frame generation paced by the graphics
  card's time in races.
- **v0.1.244** (16 Dec): LAN rooms open without a current car; more room for textures; the port's keys in the
  launcher.
- **v0.1.243** (16 Dec): vibration strength (#159); one music fade; more even frame generation in races.
- **v0.1.240 to v0.1.242** (15 Dec): DualSense tilt steering and trigger resistance; vibration on both sides
  (#154).
- **v0.1.238 and v0.1.239** (14-15 Dec): two PlayStation controllers in split screen; vibration with stick
  steering; own shop music with the Sound mod.
- **v0.1.232 to v0.1.237** (13-14 Dec): cleaner made frames and DLSS; FSR 4; the GT5 Sound mod; the sky on 2.11;
  frame generation only in replays.

---

Tried it? Say how it went in the [discussions](https://github.com/MormonFTP-hub/gt5-recomp/discussions)
or in the [Workshop Discord](https://discord.gg/9cVPS7r5Ha) (#gt5-test-reports).
