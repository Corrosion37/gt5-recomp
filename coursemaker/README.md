# GT5 Course Maker

Design a track for Gran Turismo 5, see it in 3D and drive it in the game.

It opens from the launcher: **Mods** > **Course Maker**. The program is `GT5CourseMaker.exe` in the install folder.

## Making a track

There are four ways to begin:

- **Draw it**: hold the mouse button and draw a line. It becomes a road the game can build.
- **From a picture**: a map, a photo or a sketch. The program finds the track in it. If it took the wrong line, click the
  road. **Length** sets how long the track becomes.
- **Real circuit**: eight circuits from the real world, ready to change ([Real circuits](#real-circuits)).
- **Random**: a new track with every roll.

Then change it on the map, with the 3D view beside it:

| Tool | What it does |
|---|---|
| Draw | A new road, or a stretch of the one there |
| Shape | Pull the road and its corners; tighter, wider, banked |
| Width | Pull the edge of the road |
| Hills | Build the road up or let it down, or make all of it flatter or steeper |
| Pieces | Put a hairpin, a chicane, esses, a banked curve, a straight, a crest or a dip on the road |

The program keeps the road buildable while you pull it. Drag the flag to move the start line. Every change can be undone.
**Ride along** drives round the track in 3D. The place, the weather and the time of day are chosen on the 3D view.

The hills on the map and in the 3D view are the place's own. The program reads them from your copy of the game once, which
takes a few seconds. The road lies on them, can be built up, and can't go below the ground. A track fits inside the dashed line on the
map. Trees and buildings stand elsewhere in the game. Without OpenGL 3.3 there is only the map.

Every track is kept by itself under **My tracks**. **⋯** opens and saves files, shares a track as a ZIP and saves a
picture of it.

## In the game

**Show in game** puts the track into the running game and sends every change you make. In the game, race on one of your own
tracks in the same place: the new road goes in a few seconds later and stays for the next race. If the game is closed, the
button starts it. **Drive here** on a corner's card sets the car down before it. Your saved tracks stay as they are. It works
with the game's version 1.00 from Europe and Asia.

**Save to game** adds the track to the game's list, or replaces one there. A copy of the replaced one is kept in the GT5
folder's `coursemaker_backups`. Close the game first.

Three things to know:

- Tracks are built in all seven of the game's Course Maker places. A track from anywhere else opens as it is, and moves to
  Toscana when you change it.
- A track opened again in the game's own Course Maker is built anew from its settings, and the shape drawn here is gone.
- In a LAN room or an online party the others get the settings too, not the shape
  ([Course Maker tracks in a room](../docs/LAN.md#course-maker-rooms)).

## Keyboard and controller

Everything can be reached without a mouse, and all but typing and the file windows with a controller. **⋯** > **Keys** lists the keys and the controller's buttons. Controllers for Xbox
and PlayStation work.

## Real circuits

| Circuit | Length | Beside the real road, at most |
|---|---|---|
| Autopolis | 4.6 km | 4 m |
| Barcelona-Catalunya | 4.7 km | 2 m |
| Circuit Gilles Villeneuve | 4.4 km | 8 m |
| Mount Panorama | 6.2 km | 4 m |
| Red Bull Ring | 4.3 km | 10 m |
| Road Atlanta | 4.1 km | 2 m |
| Silverstone | 5.9 km | 5 m |
| Willow Springs | 3.9 km | 7 m |

Their centre lines come from OpenStreetMap, their heights from public elevation models (USGS 3DEP in the United States,
EU-DEM in Europe, SRTM elsewhere, through OpenTopoData). Circuit Gilles Villeneuve is kept flat, because the elevation data
there shows trees and buildings. Where OpenStreetMap has no width, the road is 12 m wide. The start line lies on the
longest straight, which is not always where the real one is. The surroundings are the game's, not the real place's. Nothing
in them comes from a Gran Turismo game.

Map data © OpenStreetMap contributors, available under the Open Database License (ODbL) 1.0
(https://www.openstreetmap.org/copyright). Each `circuits\<id>.json` says which OpenStreetMap ways it was made from and
when. They are built into the program; files in `coursemaker\circuits` in the install folder are read too.

`GT5\scripts\course_tracks.py circuits` lists them, and `course_tracks.py circuit <id> <slot>` builds one on the start
area of the track in that slot, from the command line.

## Running it

    GT5CourseMaker.exe [track.gt5track | course0001.pwy | track.zip | picture.png]
    GT5CourseMaker.exe --game <GT5 folder>

`--game` is the GT5 folder (the one with `hdd0` in it) when the program isn't in the install folder. Adding a track to the
game's list uses `GT5\scripts\course_tracks.py` with the install's own Python; replacing one works without it.

Tracks and settings are kept in `%APPDATA%\GT5 Course Maker`. The program speaks English, Español, Português (Brasil),
Français, Italiano, Deutsch, Русский and 中文, as set in the launcher. The texts are in `lang\<code>.txt`, one
`key<TAB>text` per line; the English ones are in `Strings.cs`.

## Building it

The launcher's build (`launcher\build-launcher.ps1`, run by setup and update) builds it. By itself:

    powershell -ExecutionPolicy Bypass -File coursemaker\build-coursemaker.ps1

It uses the C# compiler that comes with Windows (.NET Framework 4), so nothing is downloaded. C# 5 only.

For testing, no window opens with these:

- `--selftest <file>` checks the road maths with 200 drawn lines, every scenery, the pictures, the game's track files, the
  controls, the languages and **Show in game** (against a stand-in), and writes the results to the file. With `--write-test`
  it also replaces and adds tracks in a temporary copy of the `--game` folder's saves.
- `--screenshot <folder>` saves pictures of the window in its states; `--only <name>` just one.

## The files

| File | What is in it |
|---|---|
| `Program.cs`, `Prefs.cs` | Start, command line, settings |
| `Shape.cs`, `Stroke.cs`, `Build.cs` | A track as corner points; a drawn line made into one; the road the game stores, made from it and read back |
| `Units.cs` | Each scenery's building units, which a track's zones name |
| `Road.cs`, `PwyFormat.cs`, `Model.cs` | The stored road and the game's rules for it; the game's track file; the `.gt5track` file |
| `Doc.cs`, `Pieces.cs`, `Generator.cs` | The open track with its undo; the ready pieces; older projects |
| `Tracer.cs`, `FromPicture.cs` | The track found in a picture; its window |
| `Circuits.cs`, `circuits\<id>.json` | Real circuits (map data © OpenStreetMap contributors, ODbL) |
| `Land.cs` | Each scenery's own hills, read from the game, and how a road is laid on them |
| `World.cs`, `Worlds.cs`, `Plants.cs`, `Theme.cs` | The landscape around the road, and how each scenery looks |
| `View3D.cs`, `Shaders.cs`, `Gl.cs`, `Stage.cs` | The 3D view |
| `MapView.cs`, `Strip.cs`, `Editor.cs` | The map, the hills under it, the editor's tools and cards |
| `Shell.cs`, `StartPage.cs`, `Look.cs`, `Pad.cs` | The window, the start page, the controls, the controller |
| `Live.cs` | Show in game |
| `GameStore.cs`, `SaveLock.cs` | The game's saves, backups, the track helper |
| `Strings.cs`, `lang\<code>.txt` | Every text the program shows |
| `SelfTest.cs`, `RoadTest.cs`, `Shots.cs` | The checks and the pictures |
