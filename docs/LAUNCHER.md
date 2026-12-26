# The launcher

Part of the [GT5 Recomp README](../README.md#contents).

<a id="launcher"></a>

<p align="center">
  <img src="launcher.png" alt="The GT5 launcher" width="80%">
</p>

The desktop shortcut (or `GT5Launcher.exe` in the install folder) opens it. It has five pages:

- **Play:** starts the game. When there is an update, its button is here ([Updating](UPDATING.md)). If the game crashed or didn't
  start, a line says so and **Report** makes the file to send. If an earlier game still runs and doesn't answer, **End it**
  closes it.
- **Settings:**
  - **Graphics:** quality, resolution, upscaling, frame rate, frame generation, window.
  - **Controls:** controller, [wheel](CONTROLS.md#wheels), [keyboard keys](CONTROLS.md#keyboard-keys),
    [mouse](CONTROLS.md#mouse-steering) and [tilt steering](CONTROLS.md#tilt-steering).
  - **Game:** language, units, volume, [your own music](FAQ.md#own-music), field of view, HUD.
  - **All settings:** the rest, by subject. The box at the top searches the other three pages too.
- **Mods:** the mods you have and those other players shared ([mods](MODS-AND-SAVES.md#sharing-mods)). **Create** has the car
  stats, engine swaps, events, [races](MODS-AND-SAVES.md#own-races), [Seasonal Events](MODS-AND-SAVES.md#seasonal-events),
  [tracks](MODS-AND-SAVES.md#course-maker-tracks), [HD textures](../MODDING.md) and
  [pictures of your own](../MODDING.md#own-pictures).
- **Save:** [profiles](MODS-AND-SAVES.md#save-profiles), [backups](MODS-AND-SAVES.md#save-backups), [saves from RPCS3](FAQ.md#saves),
  and **Edit save**: [money and levels](MODS-AND-SAVES.md#save-edit), [cars](MODS-AND-SAVES.md#garage-edit),
  [licences](MODS-AND-SAVES.md#licence-edit), [drivers](MODS-AND-SAVES.md#driver-names) and more.
- **Online:** [parties and LAN play](LAN.md#lan-play), and your name in the game.

**?** at the top right has **Save report** (one `.zip` on the desktop, with your Windows user name, PC name and folders removed),
**Report a problem**, **Discord**, **Game version** ([updates and DLC](GAME-VERSIONS.md)), the version before,
**Test builds**, **Folders** (screenshots, photos, music, mods, backups, logs) and **Reset settings**.

What each setting does: [SETTINGS.md](SETTINGS.md). The same settings are in the game's own menu: **F1**, or hold **Select +
Start** on a controller. Both write `GT5\settings.bat`, which `play.bat` reads, so `play.bat` works without the launcher. A
running game reads the file again when it changes; settings that need a restart count from the next start.

The launcher and the F1 menu are in English, Spanish, Portuguese (Brazil), French, Italian, German, Russian and Chinese, and follow
**Language** under Game when the game has it, else Windows. The game's own text comes from your disc. The translations are in
[`launcher/app/Texts.cs`](../launcher/app/Texts.cs), [`GT5/lang`](../GT5/lang) (the F1 menu) and
[`GT5/config/settings_text.txt`](../GT5/config/settings_text.txt) (the settings of both); corrections are welcome.

<a id="launcher-sofa"></a>

**Controller and keyboard.** Either is enough:

| Controller | Keyboard | Does |
|---|---|---|
| D-pad or left stick | Arrow keys | Move, change a value |
| A | Enter | Open, press |
| B | Esc | Back |
| X | Del | Put the row back |
| LB / RB | Ctrl+Page Up / Ctrl+Page Down | The page before / after |
| Start | | Play |
| | Ctrl+F | Search |

The controller is read only while the launcher is the window in front and the game isn't running.
