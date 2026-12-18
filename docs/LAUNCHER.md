# The launcher

Part of the [GT5 Recomp README](../README.md#contents).

<a id="launcher"></a>

<p align="center">
  <img src="launcher.png" alt="The GT5 launcher: Display settings, with a big Play button" width="80%">
</p>

The desktop shortcut (or `GT5Launcher.exe` in the install folder) opens the launcher: all settings in one
window, then **Play**.

- **Display:** renderer, resolution (up to 5K), anti-aliasing (SMAA and AMD FSR on any card, NVIDIA DLSS
  on RTX cards), shadows, [car reflections](FAQ.md#resolution) at 2x or 4x, frame generation, borderless
  full screen or a window, the monitor it opens on (with two or more), screen shape (ultrawide), frame rate
  (60 or 30) and [asynchronous shader loading](FAQ.md#shaders).
- **Detail:** for [slow PCs](FAQ.md#slow-pc): one setting from Original down to 1999, and each part of it on its own
  (cars in a race, car and track detail, shadows, reflections, mirror, spectators, resolution, textures), and
  under them **More speed options**, closed until you open it (lighter detail on heavy tracks, draw distance, texture
  sharpness at an angle).
- **Controls:** trigger layout, steering wheel, force feedback, [mouse steering](CONTROLS.md#mouse-steering),
  [keyboard keys](CONTROLS.md#keyboard-keys).
- **Game:** [cockpit and outside camera](FAQ.md#cockpit-view), [player name](FAQ.md#player-name), language, volume,
  speakers ([stereo, 5.1 or 7.1](FAQ.md#surround)).
- **Mods:** the mods in `GT5\mods` with their settings and their order ([install one from a zip, find one
  other players have shared, or share yours](MODS-AND-SAVES.md#sharing-mods)), [save backups](MODS-AND-SAVES.md#save-backups) and [save profiles](MODS-AND-SAVES.md#save-profiles) (with
  [credits and levels](MODS-AND-SAVES.md#save-edit), [licences](MODS-AND-SAVES.md#licence-edit), [B-Spec drivers' names](MODS-AND-SAVES.md#driver-names), [garage and gifts](MODS-AND-SAVES.md#garage-edit), [the career](MODS-AND-SAVES.md#career) and [the car collection](MODS-AND-SAVES.md#car-collection), [progress and trophies](MODS-AND-SAVES.md#progress)), [RPCS3's community patches](MODS-AND-SAVES.md#rpcs3-patches), the
  [Master Mod](GAME-VERSIONS.md#game-mods) and other mods for the game's files (with the Master Mod's Debug Cam add-on as a
  tick), texture packs, **Car stats** (a car's weight, power, torque, rev limit, drag, weight split and
  price; [MODDING.md](../MODDING.md) has the details), **Events** (prize money, experience, laps, the opponents' skill and
  the game's catch-up for every event of the career, and grid or rolling starts for the A-Spec races), mods that bring their own copy of a file of the game
  (a `files` folder in the mod; [MODDING.md](../MODDING.md#3-game-code-mods-gt5mods)), [Course Maker tracks](MODS-AND-SAVES.md#course-maker-tracks) to export and import, [your own races](MODS-AND-SAVES.md#own-races)
  and [Seasonal Events](MODS-AND-SAVES.md#seasonal-events).
- **LAN play:** [racing other PCs on your network](LAN.md#lan-play).
- **Updates:** your version, your channel's release and what changed. **Update now** installs it; the
  [update channel](UPDATING.md#update-channels) and **Back to** the version before are on the same page.
- **Help:** **Save logs for a report** (one `.zip` on the desktop, with your Windows user name, PC name and
  folders removed), the shader cache, game updates, DLC and the Master Mod.

The same settings are in the game's own menu: **F1**, or hold **Select + Start** on a controller. Both write
`GT5\settings.bat`, which `play.bat` reads, so `play.bat` still works. The launcher is compiled on your PC
from [`launcher/GT5Launcher.cs`](../launcher/GT5Launcher.cs) each time the game is built.

The launcher and the F1 menu are in English, Spanish, Portuguese (Brazil), French, Italian, German and Chinese. They start in
your Windows language when it is one of these; **Game > Launcher language** changes it. The game's own text
follows **Game language** and comes from your disc. The translations are in
[`GT5/lang`](../GT5/lang); corrections are welcome.

<a id="launcher-sofa"></a>

**Basics, search, controller and big screen.** The **Basics** page at the top of the page list has the main
settings in one place: Detail, renderer, resolution, game and launcher language, trigger layout and button
symbols. They are the same settings as on their own pages, so a change in one place shows in the other. A new
install shows only **Basics** and **Advanced** in the page list; **Advanced** (or **Show every page** on
Basics) brings back every other page, and that choice is kept (`GT5_LAUNCHER_SIMPLE=1` is the short list).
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
before, and Basics and the search box stay.

The **big-screen layout** fills the whole screen with larger text, for a TV or a small handheld screen. Turn it
on with **Basics > Big-screen layout**, with **F11**, or with `GT5_LAUNCHER_BIG=1` in `GT5\settings.bat`.
The launcher offers it once on a screen of 1280 x 800 or smaller, or at the first controller press; it is never
turned on without asking. In the big-screen layout, **B** in the page list asks whether to close the launcher.
