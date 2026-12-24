# The launcher

Part of the [GT5 Recomp README](../README.md#contents).

<a id="launcher"></a>

<p align="center">
  <img src="launcher.png" alt="The GT5 launcher: Display settings, with a big Play button" width="80%">
</p>

The desktop shortcut (or `GT5Launcher.exe` in the install folder) opens the launcher: all settings in one
window, then **Play**.

Each page shows the settings most people change. The rest is under **More** at the bottom of the page; the
launcher remembers which pages have it open. The **?** beside a page's title opens its page of this guide.

- **Play:** the main settings of the other pages in one place.
- **Display:** renderer, resolution (up to 5K), frame rate (Automatic, 30, 60 or more), V-sync, window mode, aspect ratio
  (ultrawide), monitor, anti-aliasing (SMAA and AMD FSR on any card, NVIDIA DLSS on RTX cards) and frame
  generation. More: the game's video mode and textures.
- **Performance:** for [slow PCs](FAQ.md#slow-pc): a detail preset from Original down to 1999, automatic detail,
  shadow quality, cars in a race and power saving. **Suggest settings...** reads your last drives and names
  settings that fit this PC. More: each part on its own (shadows, [reflections](FAQ.md#resolution) at 2x or 4x,
  cars, scenery) and what the processor does ([asynchronous shader loading](FAQ.md#shaders), menu frame rate).
- **Camera:** [field of view](FAQ.md#cockpit-view), chase view, free look and [colour look](FAQ.md#colour-look). More:
  camera presets, seat, [head tracking](FAQ.md#head-tracking), colours, sun glare and [photos](FAQ.md#photo-looks).
- **Controls:** triggers, vibration, button symbols, steering wheel and force feedback. More: steering with the
  [stick, by tilting](CONTROLS.md#stick-steering) or with the [mouse](CONTROLS.md#mouse-steering), dead zones,
  [keyboard keys](CONTROLS.md#keyboard-keys) and [device profiles](CONTROLS.md#input-profiles).
- **Game:** new game, [save profiles](MODS-AND-SAVES.md#save-profiles) and [backups](MODS-AND-SAVES.md#save-backups), language, units,
  [player name](FAQ.md#player-name), volume and speakers
  ([stereo, 5.1 or 7.1](FAQ.md#surround)). More: save tools ([credits and levels](MODS-AND-SAVES.md#save-edit),
  [licences](MODS-AND-SAVES.md#licence-edit), [B-Spec drivers' names](MODS-AND-SAVES.md#driver-names), [garage and gifts](MODS-AND-SAVES.md#garage-edit),
  [career](MODS-AND-SAVES.md#career), [car collection](MODS-AND-SAVES.md#car-collection), [progress and trophies](MODS-AND-SAVES.md#progress)),
  [race displays](FAQ.md#race-displays), telemetry, tyre grip and music.
- **Mods:** the mods in `GT5\mods` with their settings and their order ([install one from a zip, find one
  other players have shared, or share yours](MODS-AND-SAVES.md#sharing-mods)), the [Master Mod](GAME-VERSIONS.md#game-mods) and other
  mods for the game's files. More: [RPCS3's community patches](MODS-AND-SAVES.md#rpcs3-patches), **Car stats** (weight, power, torque, rev
  limit, drag, weight split and price; [MODDING.md](../MODDING.md)), **Engine swap**, **Events** (prize money,
  experience, laps, the opponents' skill and catch-up, grid or rolling starts), [your own races](MODS-AND-SAVES.md#own-races),
  [Seasonal Events](MODS-AND-SAVES.md#seasonal-events), [Course Maker tracks](MODS-AND-SAVES.md#course-maker-tracks), [ghost laps and cars for friends](LAN.md#cars-for-friends),
  texture packs, liveries and theme packs.
- **LAN play:** [racing other PCs on your network](LAN.md#lan-play).
- **Updates:** your version, your channel's release and what changed. **Update now** installs it; the
  [update channel](UPDATING.md#update-channels) and **Back to** the version before are on the same page.
- **Help:** **Save report** (one `.zip` on the desktop, with your Windows user name, PC name and
  folders removed), the shader cache, game updates, DLC and the Master Mod.

The same settings are in the game's own menu: **F1**, or hold **Select + Start** on a controller. There, too, the rest is
under **More** on each page. Both write
`GT5\settings.bat`, which `play.bat` reads, so `play.bat` still works. The launcher is compiled on your PC
from [`launcher/GT5Launcher.cs`](../launcher/GT5Launcher.cs) each time the game is built.

The launcher and the F1 menu are in English, Spanish, Portuguese (Brazil), French, Italian, German and Chinese. They start in
your Windows language when it is one of these; **Game > Launcher language** changes it. The game's own text
follows **Game language** and comes from your disc. The translations are in
[`GT5/lang`](../GT5/lang); corrections are welcome.

<a id="launcher-sofa"></a>

**Search, controller and big screen.** The settings on **Play** are the same as on their own pages, so a
change in one place shows in the other. **Play** > **More** > **Only Play in the page list** hides the other pages
(`GT5_LAUNCHER_SIMPLE=1`).
The search box at the top right finds any setting on any page by its name, its help text, its choices or its
switch name (such as `LD_RES_TARGET`), in the launcher's language; pick a result to go to it.

The launcher also works with a controller or with the keyboard alone:

| Controller | Keyboard | Does |
|---|---|---|
| D-pad or left stick | Arrow keys | Move |
| A | Enter | Change or open the setting, press the button |
| B | Esc | Back (from a page to the page list) |
| LB / RB | Page Up / Page Down | The page before / after |
| Start | Ctrl+Enter | Play |
| Y | Ctrl+F | Search |
| View | F11 | Big-screen layout on or off |

A blue outline shows where you are, and a line of button hints appears above the Play bar. The mouse works as
before; a click puts the outline away. The controller (any XInput controller, such as an Xbox pad) is read only
while the launcher is the window in front and the game isn't running. If the keys or a controller get in the
way, the line `set "GT5_LAUNCHER_NAV=0"` in `GT5\settings.bat` turns both off: the keys then work as they did
before, and the search box stays.

The **big-screen layout** fills the whole screen with larger text, for a TV or a small handheld screen. Turn it
on with **Play** > **More** > **Big-screen layout**, with **F11**, or with `GT5_LAUNCHER_BIG=1` in `GT5\settings.bat`.
The launcher offers it once on a screen of 1280 x 800 or smaller, or at the first controller press; it is never
turned on without asking. In the big-screen layout, **B** in the page list asks whether to close the launcher.
