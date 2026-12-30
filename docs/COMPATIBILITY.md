# Compatibility: game copies, mods, wheels and pads

Part of the [GT5 Recomp README](../README.md#contents).

What has been run with the port, as players and the development PC report it. "Not tried" means nobody has said
either way: it may well work. For processors and graphics cards, see [Will it run on my PC?](WILL-IT-RUN.md)
Tried something that isn't here? Tell us on the [Discord](https://discord.gg/xvhGcuD7Kk) or with the
[tried-it form](https://github.com/MormonFTP-hub/gt5-recomp/issues/new?template=1-tried-it.yml).

<a id="game-copies"></a>

## Game copies

You need a dump of your own disc: a folder with `PS3_GAME` in it, or a decrypted `.iso`. An encrypted disc image
(a "Redump" `.iso`) has to be decrypted first. The disc's version 1.00 is enough to start: game updates and the
Master Mod are added from the launcher.

| Copy | Title ID | Disc (1.00) | Game updates | GT5 Master Mod |
|---|---|---|---|---|
| Europe | BCES00569 | Runs; the copy most tried here | 2.11 runs here; 2.17 reaches a 16-car Arcade race | Runs here on 2.11 |
| North America | BCUS98114 | Raced by players | 2.11 is the same code as Europe's; 2.17 runs menus, GT Mode, an Arcade race and DLC (a contributor) | Raced by players on 2.11 |
| Asia | BCAS20108 | Raced by a player, with Chinese text | 2.01 starts, loads a long career save and races in Arcade; other updates not tried | Not tried |
| Japan | BCJS30001 | Not tried | 2.11 runs with the Master Mod | GT Mode's Practice driven by a player on 2.11 |

- **Game updates:** launcher > **?** > **Game version** fetches Sony's own update packages, checks them
  and rebuilds; a failed change goes back by itself. Versions from 1.00 to 2.17 are there;
  2.11 is the one for the Master Mod, and LAN play and online parties need 2.11 with the Master Mod
  ([Game updates](GAME-VERSIONS.md#game-updates)).
- **DLC** works with update 2.17, from your own packages ([DLC](GAME-VERSIONS.md#dlc)).
- **Special editions:** the Academy Edition installs. Other editions: not tried.
- **Features by copy:** a few of the port's features change the game's code in known places, so they are only on
  some copies: [STATUS.md](../STATUS.md#releases) has the table. What your copy can't do isn't in the menus.
- **Saves** from a PS3 or from RPCS3 can be copied over ([saves](FAQ.md#saves)). A save from 2.11 doesn't work on
  1.00: the game says so.

<a id="mods"></a>

## Mods

| Mod | Works? | Notes |
|---|---|---|
| [GT5 Master Mod](https://gt5mm.gt-mod.site/) (Nenkai and ddm) | Yes, on update 2.11 | One button: launcher > **Mods** > **GT5 Master Mod** ([how](GAME-VERSIONS.md#game-mods)). Runs here on the European copy; raced by players on the North American one. Copying it in by hand broke several installs in November: use the button. Runs on the Japanese one; Asia: not tried. |
| Master Mod's Debug Cam add-on | A switch on the Mods page | From the mod's own zip. No player has said how it went. |
| [GT5 Sound mod](https://www.gtplanet.net/forum/downloads/gran-turismo-5-sound-mod.7146/) (Lunard) | Yes, on Master Mod 2.0.1 | Confirmed by players, with your own music in the shops too. One Sound mod version fits one Master Mod version ([how](GAME-VERSIONS.md#sound-mod)). |
| RPCS3's community patches | Turned into mods under Mods > Downloads | Each patch is matched to your game's code by its hash; only the ones that fit are offered ([RPCS3 patches](MODS-AND-SAVES.md#rpcs3-patches)). Not every patch has been tried. |
| `half-rate` (comes with the port) | Yes | Used by **Frame rate** 30. |
| `unlock-fps` (comes with the port) | Experimental, off | Europe 1.00 only. For more than 60 in races use Graphics > **Frame rate** instead: with this mod some menus can run too fast. Turn it off if the LAN room list doesn't scroll. |
| `real-prices` (comes with the port) | Not tried in a game | Real-world car prices ([more](MODS-AND-SAVES.md#real-prices)). |
| Car stats mods, event changes, mod zips | The port's own mod format | Europe 1.00 and 2.11 mostly ([STATUS.md](../STATUS.md#releases)); how to make one: [MODDING.md](../MODDING.md). |
| Course Maker tracks | Yes | Your own tracks, shared as zips or with GT5 Course Maker ([more](MODS-AND-SAVES.md#course-maker-tracks)). |
| Other mods that replace game files | Through **Add file** | Not tried beyond the Master Mod. |

<a id="wheels-and-pads"></a>

## Wheels and pads

The game is shown a Logitech G27 for any wheel, and the game's force feedback is played on it. Most fixes are in
the launcher's **Settings** > **Controls** > **Wheel**, and in the game under **F1** > **Controls**. Settings and fixes for each problem: [Steering wheels](CONTROLS.md#wheels).

**Wheels**

| Wheel | State | Notes |
|---|---|---|
| Logitech G29 | Works | +, -, the red dial and Enter reach the game with **Wheel type: Driving Force GT** (confirmed). |
| Logitech G923 | Works | The clutch works (confirmed). The same Driving Force GT setting for its buttons. |
| Logitech Driving Force Pro | Works | Also without a clutch pedal. |
| Logitech G27-class pedals on their own USB | Works with a setting | Pedals and buttons on separate devices: Controls > **Wheel**. |
| Thrustmaster T-GT | Works | Force feedback too. |
| MOZA R16, MOZA R5 | Works | Force feedback on the R16. The R5 needed a settings line at first. |
| PXN VD4 with an ODDOR shifter on its own USB | Works | The shifter on its own USB too (confirmed). |
| Paddles or a sequential shifter on their own USB | Works | ([#120](https://github.com/MormonFTP-hub/gt5-recomp/issues/120), confirmed). |
| Genius Speed Wheel 3 | Works | One report of the steering and a pedal sticking mid-race ([#34](https://github.com/MormonFTP-hub/gt5-recomp/issues/34)): fixed, not confirmed. |
| Xbox 360 Wireless Speed Wheel | Works with a setting | It is a controller, not a wheel: use the stick steering settings ([how](CONTROLS.md#stick-steering)). |
| Simagic wheel, shifter and pedals | Reported broken | After an update the shifter and pedals were no longer seen, and full throttle put the car in neutral (one player, open). |
| Thrustmaster T300 with its shifter | Reported broken | One player said the shifter did nothing. Shifters on their own USB work by now; not tried with a T300 again. |
| Fanatec, Simucube, Thrustmaster T150, T248, TMX, Logitech G25, G920 | Not tried | |

**Pads**

| Controller | State | Notes |
|---|---|---|
| Xbox One, Series, 360, Elite 2 | Works | The trigger layout on updates 2.xx too (confirmed). |
| DualSense, by USB or Bluetooth | Works | Tilt steering and trigger resistance (confirmed). Vibration over Bluetooth: fixed, not confirmed ([#114](https://github.com/MormonFTP-hub/gt5-recomp/issues/114)). |
| DualShock 4, by USB | Works | Up to four PlayStation controllers, each its own player in split screen (confirmed). |
| DualShock 4, by Bluetooth | Fixed, not confirmed | ([#58](https://github.com/MormonFTP-hub/gt5-recomp/issues/58)). Steam's controller support works for it meanwhile. |
| GameSir G7 SE | Works | |
| Cheap vibration pads | Works | A crash with one such pad is fixed. |
| Keyboard and mouse | Works | Built in, with mouse steering ([keys](CONTROLS.md#keyboard-keys), [mouse steering](CONTROLS.md#mouse-steering)). One early report of the keyboard doing nothing while a pad was plugged in. |
| Two players | Works | Split screen with two controllers ([two players](CONTROLS.md#two-players)). |
