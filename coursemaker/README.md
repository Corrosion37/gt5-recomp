# GT5 Course Maker

A track editor for the tracks made in Gran Turismo 5's own Course Maker. It opens the tracks in the game's save,
shows their road as the game stores it, lets you reshape that road and change the track's settings, and saves
the track back into the game.

It opens from the launcher: **Mods** > **Create** > **Tracks**. The program is `GT5CourseMaker.exe` in the install
folder, next to `GT5Launcher.exe`.

## What it does

- When it opens, a start card over the map offers the ways to begin: open a track from the game, build a real
  circuit, or start from the preview it shows; tracks opened lately are listed under them. **Help > Get started**
  shows it again.
- **Open from game** lists the tracks in the game's save with their pictures, titles and lengths.
- The map shows the stored road: its sections, corners, start and finish, and the elevation profile under it.
  The numbers under the map (length, corners, longest straight, height difference) are worked out from the road.
- **Pull**: drag the road and the stretch around it follows. **Reach** sets how far along the road the pull
  spreads. **Smooth**: rub along the road to even out its bends. Drag the elevation profile up or down to raise
  or lower the road. Every change can be undone (Ctrl+Z) as far back as you like.
- The settings the game made the track from can be changed too: title, author, circuit or point to point,
  length type and length, seed, weather, time of day, and each section's curviness, sharpness, width and banking.
- A new track starts as a preview drawn from those settings. **Make the road editable** turns it into a road of
  its own.
- **File > New from a real circuit...** builds a real circuit from another Gran Turismo game on one of your
  tracks (see [Real circuits](#real-circuits)).
- **Save to game** replaces one of the game's tracks (a copy of the old one is kept first, in the GT5 folder's
  `coursemaker_backups`) or adds a new one to the game's track list. Close the game first.
- Projects are saved as `.gt5track` files. **File > Export** also makes a track zip to share (the same zip the
  install's `GT5\scripts\course_tracks.py export` makes, so it can be imported with that script), a picture of the
  map, and the two track pictures the game uses. A track file dropped on the window opens too.
- **Help > How it works** (F1) lists the keys and what the mouse does.

One thing to know: if a track is edited again in the game's own Course Maker, the game builds the road anew from
the settings, and a shape drawn here is gone. A LAN room or online party does the same: the game sends the
others the track's settings, not its road, so a reshaped track is raced there as the game builds it from its
settings ([Course Maker tracks in a room](../docs/LAN.md#course-maker-rooms)). The shape is kept in Arcade.

## Real circuits

**File > New from a real circuit...** builds a real-world circuit from another Gran Turismo game on one of your
own tracks. Pick the circuit, and a track you made in the game's Course Maker with the circuit layout (not point
to point) to build it on. The new track keeps that track's scenery and settings. **Save to game** then adds it as
a new track; your own track stays as it is.

The start and pit area comes from your track. The game builds the grid, the start gantry, the pits and the
guardrails along them in one piece on the first 800 m of every track it makes, and they don't follow the road if
it is moved, so that stretch of road stays exactly as the game made it. The circuit's straightest 800 m is laid
along it and the rest of the circuit is joined on at both ends, so:

- the start line and the pits are on that straight, which is not always where the real start line is;
- the circuit's shape changes a little where it meets that straight (at most 40 m, smoothly), and a gentle bend
  inside those 800 m becomes straight; real corners are never straightened;
- the heights of that straight are your track's, and the rest of the circuit is raised or lowered gradually to
  meet them.

Nothing is scaled. A circuit that has no straight long enough for this is not offered.

| Circuit | In | Start line from the real one | Shape change |
|---|---|---|---|
| Autopolis | Gran Turismo Sport, 7 | 15 m | under 3 m |
| Barcelona-Catalunya (Grand Prix) | Gran Turismo Sport, 7 | 50 m | under 1 m |
| Circuit Gilles Villeneuve | Gran Turismo 7 | 960 m | up to 19 m |
| Mount Panorama | Gran Turismo 6, Sport, 7 | 630 m | under 1 m |
| Red Bull Ring | Gran Turismo 6, Sport, 7 | 890 m | up to 30 m |
| Road Atlanta | Gran Turismo 7 | 1740 m | up to 27 m |
| Silverstone (Grand Prix) | Gran Turismo 6 | 1530 m | up to 37 m |
| Willow Springs (Big Willow) | Gran Turismo 6, Sport, 7 | 220 m | up to 15 m |

Not included, because they have no straight long enough for the start and pit area without losing a real corner
or changing by more than 40 m: Laguna Seca, Brands Hatch (Grand Prix and Indy), Interlagos, Horse Thief Mile,
Watkins Glen (its back straight ends in the Bus Stop chicane) and Ascari. Yas Marina is taken out for now: the game
doesn't finish loading it. Their circuit files are kept with the development files in case a way round this is found.

Good to know: the computer cars don't get round the real circuits yet (on Silverstone they stopped partway round),
so race them on your own or in Time Trial. On a point-to-point track the finish line counts as a lap, so the race
doesn't end there yet.

How they are made: each circuit's centre line comes from OpenStreetMap, and its heights from public elevation
models (USGS 3DEP in the United States, EU-DEM in Europe, SRTM elsewhere, through OpenTopoData), smoothed along
the road. Circuit Gilles Villeneuve is kept flat, because the elevation data there is trees and buildings,
not the road. Where OpenStreetMap has no width for a circuit, its road is 12 m wide. The shapes,
lengths and hills are close to the real ones, but this is not a laser scan: kerbs, run-off and buildings come
from the game's scenery, not from the real place. Nothing in them comes from any Gran Turismo game.

The same from the command line: `GT5\scripts\course_tracks.py circuits` lists them, and
`course_tracks.py circuit <id> <slot>` builds one on the track in that slot and adds it to the game's track list.

Map data © OpenStreetMap contributors, available under the Open Database License (ODbL) 1.0
(https://www.openstreetmap.org/copyright). The circuits are the `circuits\<id>.json` files; each one says which
OpenStreetMap ways it was made from and when. They are built into the program, and files in `coursemaker\circuits`
in the install folder are read too (a file with the same `id` takes the place of the built-in one).

## Running it

    GT5CourseMaker.exe [track.gt5track | course0001.pwy | track.zip]
    GT5CourseMaker.exe --game <GT5 folder>

`--game` is the GT5 folder (the one with `hdd0` in it) when the program isn't in the install folder. Adding a
new track to the game's track list uses the install's track helper (`GT5\scripts\course_tracks.py`, run with the
install's own Python in `venv`); replacing a track works without it.

Settings (window size, recent files, view choices) are kept in `%APPDATA%\GT5 Course Maker\settings.txt`.
Languages: English, Español, Português (Brasil), Français, Italiano, Deutsch, Русский and 中文. The Course Maker uses the
launcher's language setting, or the Windows language when that isn't set. The texts are in `lang\<code>.txt`, one
`key<TAB>text` per line (the English keys are in `Strings.cs`); the build puts them inside the exe.

## Building it

The launcher's build (`launcher\build-launcher.ps1`, run by setup and update) builds it. By itself:

    powershell -ExecutionPolicy Bypass -File coursemaker\build-coursemaker.ps1

It uses the C# compiler that comes with Windows (.NET Framework 4), so nothing is downloaded. C# 5 only.

For testing: `--selftest <file>` checks the game's track files (read and written back byte for byte), the road
tools and the preview, and writes the results to the file. `--write-test` with it also replaces and adds tracks,
in a temporary copy of the `--game` folder's saves that is deleted afterwards. `--screenshot <folder>` saves
pictures of the window in a few states.

## The files

| File | What is in it |
| --- | --- |
| `Program.cs` | Start, command line, self-test |
| `MainForm.cs` | The main window: menus, toolbar, undo, files, save to game |
| `Panels.cs` | Settings panel, road tools bar, sections list and editor, the start card |
| `Canvas.cs` | The map |
| `Profile.cs` | Elevation profile and the numbers under the map |
| `Road.cs` | The stored road: its geometry, and the pull, smooth and lift tools |
| `Generator.cs` | The preview drawn from the settings, and the checks |
| `PwyFormat.cs` | The game's track file (`courseNNNN.pwy`): its cipher and layout |
| `GameStore.cs` | The game's save folders, track pictures, backups, the track helper |
| `GameDialogs.cs` | Open from game, Save to game, About, Help |
| `Model.cs` | The track and its `.gt5track` file |
| `Look.cs`, `Widgets.cs` | Colours and the controls |
| `Strings.cs` | Every text the program shows |
| `Circuits.cs` | Real circuits: their files, building one on a track, the window |
| `circuits\<id>.json` | The real circuits (map data © OpenStreetMap contributors, ODbL) |
