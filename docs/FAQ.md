# Questions and answers

Part of the [GT5 Recomp README](../README.md#contents).

- **First questions:** [Faster than RPCS3?](#vs-rpcs3) · [Just RPCS3 inside?](#is-it-rpcs3) · [Tourline 5?](#tourline) · [Will my PC run it?](#will-it-run) · [My wheel or pad?](#my-controller) · [2.11, Master Mod, saves?](#my-copy) · [Why does it build for an hour?](#why-build) · [Is it safe?](#is-it-safe) · [120 fps?](#120-fps) · [Where do I get the game?](#get-the-game) · [Is it still worked on?](#still-worked-on)
- **The picture:** [Widescreen and ultrawide](#widescreen) · [More than one monitor](#monitors) · [Resolution](#resolution) · [Vulkan](#vulkan) · [Colour look](#colour-look) · [A slow PC or laptop](#slow-pc)
- **Cameras, screenshots and video:** [The cockpit view](#cockpit-view) · [Head tracking](#head-tracking) · [Free camera](#free-camera) · [Photos with a blurred background](#photo-mode) · [Borders and captions](#photo-looks) · [Camera paths](#camera-path) · [Autopilot](#autopilot) · [Hiding the HUD](#hide-hud) · [Screenshots](#screenshots) · [A replay as a video file](#replay-video) · [Photo Mode pictures](#photo-export)
- **In a race:** [Pedals, lap time difference, radar, sector times, fuel, spotter](#race-displays) · [Speedometer and race display on a wide screen](#game-hud) · [Moving the race display, themes](#hud-layout) · [Car data for other programs](#car-data) · [Discord](#discord)
- **Sound:** [Your own music](#own-music) · [5.1 and 7.1 sound](#surround) · [Sound gaps on a busy processor](#sound-gaps)
- **The game and its files:** [Game updates, DLC and the Master Mod](#update-dlc) · [A ready-made download](#download) · [Moving the game to another drive](#move) · [Clearing the shader cache](#shader-cache) · [Preparing shaders](#shaders) · [Stopping in an endurance race](#endurance-save) · [HP, CV, kW and kgf-m](#units) · [Player name](#player-name) · [Trophies](#trophies) · [Saves, and saves from RPCS3](#saves)
- **Problems:** [Setup errors](#setup-errors) · [A black window](#black-window) · [The picture froze](#picture-froze) · [Attaching a log](#attach-log)

<a id="first-questions"></a>

## First questions

<a id="vs-rpcs3"></a>
**Q: Is it faster than RPCS3?**

Not on every PC yet. RPCS3 has run GT5 for years, and on a strong processor it can be as fast or faster in races;
players with older 6-core processors have reported it both ways. In races the processor sets the pace for both,
and making the port lighter on ordinary processors is its [first aim](ROADMAP.md#aims). Where the port is ahead,
players name fewer crashes, no shader build-up and its settings; no side-by-side measurement on the same PC has
been published yet.

<a id="is-it-rpcs3"></a>
**Q: Is it just RPCS3 with a launcher? Is it really native?**

No. The game's code is translated into C++ and compiled into a Windows program on your PC, and the PS3's system
libraries, graphics, sound and controllers are written anew for the PC; no emulator runs while you play. RPCS3's
public key files are read once at install, and its patch format can be read on the Mods page:
[what this is, and what it isn't](../README.md#what-this-is).

<a id="tourline"></a>
**Q: Is this Project Tourline 5? Or the GT5 Prologue port?**

No. [Project Tourline 5](https://github.com/mathewdouglas/Project-Tourline-5) is another GT5 port by another
author, also built on ps3recomp, with its own installer and releases. This port has taken a few fixes from it,
named in the [credits](../README.md#credits). The
[GT5 Prologue port](https://github.com/sp00nznet/GT5P) is for the earlier game, Gran Turismo 5 Prologue, by
ps3recomp's author; this port borrows from it.

<a id="will-it-run"></a>
**Q: Will my PC run it?**

Almost any Windows 10 or 11 PC with a DirectX 12 card starts it, but races need a good processor: an older
6-core gets about 30 to 35 in a full 16-car race. [Will it run on my PC?](WILL-IT-RUN.md) has what players got,
and `check-my-pc.ps1` reads your PC before you install.

<a id="my-controller"></a>
**Q: Does my wheel, shifter or pad work?**

Most do: Logitech, Thrustmaster T-GT, MOZA, PXN and Genius wheels, separate pedals and shifters, Xbox and
PlayStation pads, and the keyboard and mouse. The list, with what is reported broken or not tried:
[Wheels and pads](COMPATIBILITY.md#wheels-and-pads).

<a id="my-copy"></a>
**Q: Does it work with update 2.11, the Master Mod, my RPCS3 save?**

Yes: the launcher brings the game to any update up to 2.17 and installs the Master Mod with one button, and
saves from RPCS3 or a PS3 can be copied over ([saves](#saves)). Which copies and mods have been run:
[Compatibility](COMPATIBILITY.md).

<a id="why-build"></a>
**Q: Why does it take an hour and need compiler tools? Do I need Visual Studio?**

The game is built on your PC from your own disc, because a built game contains Sony's code and can't be shared:
translating it takes about 10 minutes and compiling it 20 to 50. Visual Studio isn't needed: without it the
installer fetches the same compiler tools (about 1.5 GB) into the install folder. Keep the tools (or Visual Studio,
if you used it): every update compiles again. There is no official install video yet; the
[three steps](../README.md#install) are all there is to do.

<a id="is-it-safe"></a>
**Q: Is it safe? My antivirus complains.**

The installer is plain text you can read, downloads only from the places listed in
[Is it safe?](SAFETY.md#downloads), checks each download, and installs nothing into Windows. Antivirus programs
can warn about a script that downloads and compiles, and about a `gt5.exe` no other PC has: [why](SAFETY.md#antivirus).

<a id="120-fps"></a>
**Q: Can I get 120 frames a second?**

Yes, in two ways, both under **Settings** > **Graphics**:

- **Frame rate** is the screen's own unless you choose another one. When the PC can't reach it, the game draws as many as it
  can. The race always runs at its normal speed.
- **Frame generation** makes a picture between each two, so 60 drawn become 120 shown. 3x and 4x work with the built-in
  generator, and with NVIDIA's on an RTX 50 series card. AMD's files, an RTX 40 with NVIDIA's and Vulkan make 2x.
  It needs a screen that shows more than the game draws: at 60 Hz and 60 drawn there is nothing to add. With DirectX 12 the
  row in the F1 menu says so then (*no room at 60 Hz*).

<a id="get-the-game"></a>
**Q: Where do I get the game?**

From your own disc: dump it with a PS3 (or a Blu-ray drive that can read PS3 discs) to a folder or a decrypted
`.iso`. This project never hands out the game, and downloads that come with it are not from here
([repacks](SAFETY.md#repacks)).

<a id="still-worked-on"></a>
**Q: Is it still worked on?**

Yes: releases come out most days, and the [changelog](../CHANGELOG.md) and [Releases page](https://github.com/MormonFTP-hub/gt5-recomp/releases)
show the newest. Where it is going: [the roadmap](ROADMAP.md).

<a id="new-installer"></a>
**Q: Do I need a new GT5-Installer.bat for each update?**

No. The launcher's **Play** page updates the game, and so does `Update.bat` in the install folder
([Updating](UPDATING.md)). The installer is only for the first install, or to repair one.

<a id="firmware"></a>
**Q: Do I need the PS3's system software (firmware) or RPCS3?**

No. Older guides asked for the PS3's firmware file; the port has its own code for every system function the game
calls, and it installs game updates and unlocks the game's executable by itself.

<a id="resolution-no-change"></a>
**Q: I changed Resolution and the game looks the same, and the frame rate didn't change.**

Resolution sets how sharp the picture is drawn. On a screen smaller than the picture it is scaled down, so the
difference is small there. It costs only graphics-card time, so on a PC where the processor sets the pace the frame
rate stays the same ([Resolution](#resolution)). DLSS, FSR and XeSS draw the picture smaller first and then enlarge it:
with them, *Quality* is the sharpest.

## Everything else

<a id="widescreen"></a>
**Q: Widescreen and ultrawide?**

GT5 is a 16:9 game. On wider screens the port draws a wider 3D view (more of the track, nothing stretched). The menus' bars
and pictures reach the screen's edges, and what stands at their sides moves there; lists and dialogs stay in the middle.
**Menu width** (`GT5_MENU_FILL`, Settings > All settings > HUD) on **16:9** (`0`) keeps the menus as a 16:9 block.
**HUD width**, in the same place, moves the race display to the sides.
`PS3_ASPECT` in `settings.bat` picks another shape:

| Setting | Result |
|---|---|
| `set "PS3_ASPECT=auto"` | Your monitor's shape (default) |
| `set "PS3_ASPECT=21:9"` (or `32:9`, `3440x1440`, `2.37`) | That shape |
| `set "PS3_ASPECT=16:9"` | The PS3's picture |
| `set "PS3_WINDOW_SIZE=2560x1080"` | Opens the window at that size |

In the game's 1080p mode (the default) a race has about as many columns as a 21:9 screen; on 32:9 it is softer across than
up and down. `set "PS3_VIDEO_MODE=720"` has the game draw races at the screen's own shape instead, which is sharper across
at 32:9. Not every screen is drawn wide in that mode.

GT5 draws its picture inside a black border for TVs that cut off the edges. The port fills the window with it;
`set "LD_FILL=0"` shows the border.

If a release isn't supported, the picture stays 16:9 and `logs\play.err` says so in a `[widescreen]` line.

<a id="monitors"></a>
**Q: More than one monitor?**

The game opens on the monitor the mouse is on when Play is pressed, and a window opens where it was last.
**Settings** > **Graphics** > **Monitor** picks one for good (`set "PS3_MONITOR=2"` is the one Windows calls `DISPLAY2`;
this number can differ from the one in Windows' own settings). The row is there with two monitors or more. If the chosen
one isn't connected, the game opens as before and `logs\play.err` says so in a `[mon]` line.

<a id="cockpit-view"></a>
**Q: Can I change the cockpit view?**

Yes: **Settings** > **All settings** > **Camera**, or the same place in the F1 menu, where a change shows at once. The view
from outside has two rows of its own under **Settings** > **Game**: **Field of view** and **Chase camera distance**.

| Setting | Effect |
|---|---|
| `set "PS3_COCKPIT_FOV=20"` | 20° wider view (default 52.4° top to bottom); negative is narrower |
| `set "PS3_COCKPIT_SEAT=10"` | Eye 10 cm forward; negative is back |
| `set "PS3_COCKPIT_HEIGHT=5"` | Eye 5 cm up; negative is down |
| `set "PS3_COCKPIT_LEVEL=1"` | Horizon stays level (the cockpit tilts around you); removes the sideways shake |
| `set "PS3_COCKPIT_STEADY=2"` | Bumps and kerbs move the car around the view instead of the view with the car: 1 low, 2 medium, 3 high |
| `set "PS3_COCKPIT_LOOK=30"` | View turns toward the steering, up to 30° at full lock |
| `set "PS3_COCKPIT_HEAD=0"` | Percent of the driver's head movement kept (unset = all) |
| `set "PS3_OUTSIDE_FOV=20"` | Bumper, roof and chase views 20° wider; negative is narrower |
| `set "PS3_CHASE_DIST=70"` | Chase camera 70 % as far behind the car as the game puts it (each car has its own); 25-300 |
| `set "PS3_CHASE_LAG=250"` | Chase camera trails the car by 250 ms in a turn (the game: 100); 50-1000. The row **Chase camera movement** has 250 and 500 |
| `set "PS3_CHASE_ANGLE=30"` | With it: in fast turns and spins the camera stays within about 30 degrees of the car's direction; 5-90 |
| `set "PS3_CHASE_HEIGHT=70"` | Chase camera 70 % as high above the car; 25-300 |
| `set "GT5_ORBIT_CAM=1"` | The controller's right stick swings the camera around your car in the chase view, and turns the view in the others. Not while GT5's own controller settings use the stick to accelerate and brake |

`logs\play.err` has a `[cockpit]` line with the old and new values.

<a id="head-tracking"></a>
**Q: Does head tracking work (OpenTrack, TrackIR, a webcam, a phone)?**

Yes, in the cockpit view: your own head turns and moves the driver's. **Settings** > **All settings** > **Camera** >
**Head tracking**.

1. Install [OpenTrack](https://github.com/opentrack/opentrack) and pick your tracker as its input (a webcam
   with its neuralnet tracker, TrackIR, a phone app such as SmoothTrack, AITrack).
2. Set OpenTrack's output to **UDP over network**, address `127.0.0.1`, port `4242`, and press Start.
3. Set **Head tracking** to **This PC**, start a race and pick the cockpit view. **Mods** > **Head tracking** in the
   launcher shows it before that: the view there turns with your head as soon as OpenTrack sends it.

A phone app that sends OpenTrack's UDP data itself can skip OpenTrack: choose **Network**
and give the app this PC's address and port 4242. Windows asks once whether the game may use the network.
`PS3_HEADTRACK_PORT` is another port.

A direction that comes out backwards is turned round in OpenTrack (Options, Output, the Invert boxes);
how far the view turns for how far your head turns is OpenTrack's Mapping. When the tracker stops, the view
eases back to straight ahead. `logs\play.err` has `[headtrack]` lines: the port it listens on and the first
sample that arrived. Not tried with a real tracker yet: say in the
[discussions](https://github.com/MormonFTP-hub/gt5-recomp/discussions) how it does with yours.

<a id="free-camera"></a>
**Q: Is there a free camera?**

Yes: **F6** in a race or replay, F6 again to return. It starts where the game's camera was; the car gets
no input while it's on. Pause first to look around a frozen moment. **Keyboard keys** (Settings > Controls) has another key
for it.

| | Keyboard and mouse | Controller |
|---|---|---|
| Move | `W` `A` `S` `D`, `Q` / `E` down / up | Left stick, triggers down / up |
| Look | Mouse | Right stick |
| Faster / slower | `Shift` / `Ctrl` | R1 / L1 |
| Zoom | Mouse wheel, `+` / `-` | D-pad up / down |
| Reset zoom and tilt | Middle button, `R` | R3 |
| Tilt | `Z` / `C` | D-pad left / right |
| Go along with the car, or stay | `F` | Square |

**F** has the camera go along with the game's own view from where you put it: beside the car, in front of it or
above it, in a race or a replay. Use a view that follows the car (in a replay, not the trackside cameras).

In the free camera, **P** opens [Photo Mode](#photo-mode), and **K** and **L** make and play a
[camera path](#camera-path).

<a id="photo-mode"></a>
**Q: Can I take a photo with a blurred background in any race, as in Photo Mode?**

Yes, from the [free camera](#free-camera), with DirectX 12 and frame generation off. The game's own Photo Mode
works only in its photo places and replays; this one works wherever the free camera does: any race (Arcade
too) or replay.

1. Pause the race or the replay, press **F6** and put the camera where you want it. **F7** hides the HUD.
2. Press **P** (Triangle on a controller). A small panel opens at the bottom and the picture starts to build up
   into the photo.
3. **1** / **2** (Square / Circle) move the focus nearer / farther, **3** / **4** (Select) open or close the
   lens: a wider opening blurs more of what is nearer or farther than the focus. **Z** / **C** (d-pad left /
   right) tilt the camera.
4. When the bar is full, **Enter**, **F8** or Cross saves it. **P** again, or Esc, closes the panel.

As in the game's own Photo Mode, a photo is many pictures added up, each seen from another point of the lens
(64, or what `GT5_PHOTO_SAMPLES` says; about two seconds). What is at
the focus stays in the same place in all of them and stays sharp; what is nearer or farther moves a little and
blurs. With the lens **Off** the pictures move by less than a pixel, which only smooths the edges. Anything
that moves while the photo builds up (cars in a race that is not paused, smoke) comes out as several faint
copies, so pause first: the panel says so. The focus starts at about your car (as seen from the view behind it), and the keys
move it from there.

The photo is saved as a 16-bit PNG in the `screenshots` folder (`GT5_<date>_<time>_photo.png`), for photo
editors that keep the extra shades. It is the finished picture, with the colour look if you use one. DLSS, FSR
and frame generation can soften or smear it: turn them off for photos. The lens is also in the F1 menu while the free camera
is on (**All settings** > **Camera** > **Photo aperture**, `GT5_PHOTO_APERTURE`).

**Lights, steering, driver, doors.** The port changes nothing on the car for photos; this is what the game
itself allows:

- Headlights: R1 (W on the keyboard) switches them in a race, before you pause.
- Steering: the front wheels stay as they were when you paused, so turn, then pause.
- Driver: the game has no switch to leave the driver out in a race, and none was added.
- Doors: no way to open them in a race or replay was found in the game, so none was added.

<a id="photo-looks"></a>
**Q: Can a photo get a border, another shape or a caption?**

Yes, on a copy: the original file is never changed. While the free camera is on, the F1 menu has **Photo shape** and
**Photo border** under **All settings** > **Camera**. With one of them set, every photo from the free camera's Photo Mode and
every F8 screenshot gets a second file beside it, `..._framed.png`:

- **Shape**: 4:5, 1:1, 3:2, 16:9, 21:9 or 9:16, cut from the middle of the picture.
- **Border**: white, black, or a wide white margin with more room at the bottom.
- **Caption**, in `settings.bat`: `set "GT5_PHOTO_CAPTION=date"` for the date and time, or your own words (`{date}` in them
  becomes the date). It goes in the border's bottom, or in the picture's bottom right corner when there is no border.

The framed copy is 8-bit; a photo's 16-bit original stays beside it for editing. In `settings.bat`:
`GT5_PHOTO_CROP`, `GT5_PHOTO_BORDER`, `GT5_PHOTO_CAPTION`.

<a id="camera-path"></a>
**Q: Can the camera follow a path of my own in a replay?**

Yes, from the [free camera](#free-camera): you mark points, and the camera flies through them.

| In the free camera | What it does |
|---|---|
| `K` | Adds the camera's place, turn and zoom as the next point |
| `Shift`+`K` | Adds a point the camera cuts to, with no move |
| `Backspace` | Takes the last point away |
| `Shift`+`Backspace` | Starts a new path; the old one is kept as `path_<date>_<time>.txt` |
| `L` | Plays the path from its start, or stops it |
| `Shift`+`L` | Plays it and records it as a video, as the [video key](#replay-video) does; the video stops at the path's end |

The camera takes 4 seconds to each new point, moving smoothly and slowing down into each. The path plays
in real time from the moment you press L: start the replay where you want it, then press L. Points are places
on the track, so a path fits the track it was made on. Keyboard only for now.

The path is a small text file, `GT5\camera\path.txt`, saved at every change; each point's time is in it. To share a path,
send that file. To use one someone sent, put it in `GT5\camera` and give its name in `settings.bat`:
`set "GT5_CAMERA_PATH=<name>"`. Recording works on Windows, as the video key does. Not tried in the game yet.

<a id="autopilot"></a>
**Q: Can the AI drive my car, in a long race for example?**

Yes: **F1** > **All settings** > **Race** > **Autopilot**. The game's own AI then drives your car, as it does after the finish
line, until you switch it off: you can take over and hand back at any moment. It starts a moment after the start of
the race. It stays on for the next races, and is off again the next time you start the game.

- At a standing start the car is yours until the lights go: it doesn't rev on the grid by itself. Rev and get
  away yourself, and the AI takes over a moment later.
- **Keyboard keys** (Settings > Controls) can give it a key.
- `set "GT5_AUTOPILOT=1"` in `settings.bat` has it on from the start (Linux: `export GT5_AUTOPILOT=1` in
  `settings.sh`).
- How fast it drives and whether it goes to the pits by itself is up to the game's AI and has not been tried in
  a long race. Watch the tyres and the fuel the first time.
- Not in LAN play and online parties. With two players on one screen it drives both cars.

<a id="hide-hud"></a>
**Q: Can I hide the HUD for a video or a screenshot?**

Yes: **F7**, and F7 again to bring it back. While it is hidden, the speedometer, map and lap times go, in a replay the pause
bar too. Only the bumper view's mirror stays. The game's own menus stay as well: the pause screen, and the pages before and
after a race. Press F7 there to hide those too, for a clean shot. The HUD is there again at the next start; **Settings** > **Game** > **HUD** > **Off**
hides it for good. **Keyboard keys** (Settings > Controls) has another key for it. If F7 is one of your driving
keys, it stays yours. Together with the [free camera](#free-camera) it gives clean replay shots and clean
shots of a paused race.

The game's own pause screen takes away the dials, tyres and fuel at the
bottom and keeps the position, times, map and standings. For a clean picture of a paused race, pause first and then press
F7. On 2.11 the game has its own switches too, on the pause bar's
third button (**Quick Options**): **Race Info Display** and **Track Map Display Mode**.

<a id="screenshots"></a>
**Q: How do I take a screenshot?**

**F8** saves the picture as a PNG file in the folder named `screenshots` beside the game, named by date
and time (`GT5_2026-12-04_18-30-05.png`); nothing is ever overwritten. The file is the finished picture at the size of the
window's picture (a 4K window gives a 4K file), without the port's own menu and notices. For a clean
shot hide the HUD first ([F7](#hide-hud)); in a race or a replay the [free camera](#free-camera) puts the
camera where you want it. **Keyboard keys** (Settings > Controls) has another key for it, and
`GT5_SHOT_DIR` names another folder. If F8 is one of your driving keys, it stays yours. Without a keyboard: **F1** menu >
**All settings** > **PC** > **Screenshot**.

It works with DirectX 12 and Vulkan, on Linux too (the folder is `GT5/screenshots`; the key is `export GT5_SHOT_KEY=<key>` in
`GT5/settings.sh`). Photo Mode's own pictures are another thing ([where those go](#photo-export)). A copy with another shape,
a border or a caption can be saved beside it: [borders and captions](#photo-looks).

<a id="replay-video"></a>
**Q: Can I turn a replay (or a race) into a video file?**

Yes, off until you ask for it. GT5's replays are not video files — they are the race's instructions, which
the game rebuilds on the fly — so there is no folder of replay videos to find, and the game's own "export as
a video" needs the PS3's recorder, which this port does not have (it is told at once that it failed). The
port can make the video for you instead:

1. `set "GT5_REC_KEY=F10"` in `settings.bat` (or any key that is not one of your driving keys; `none` for
   no key).
2. In the game, watch the replay (or race), and press the key: a corner notice says the recording started. With **Record
   video** in the F1 menu it starts once the menu is closed, and the time the menu is open is left out.
   Press it again to stop. There is no time limit unless you set one (`GT5_REC_MAX_MIN`, in minutes).
3. The video is `GT5\screenshots\replays\<date>_<time>\<date>_<time>.mp4`, with a `rec_info.txt` beside it.
   The game writes it while you record, with the FFmpeg the install already has, so there is nothing to do
   afterwards.

The video is the window's picture at its own size (scaled down if it is bigger than 4K), with the colour look
if you use one and without the port's menu and notices, at 60 pictures a second (`GT5_REC_FPS`, 5 to 60), with
the game's sound. It runs in real time: when the game draws fewer pictures than that, a picture is shown
longer. The sound is at full volume whatever your volume setting is (`GT5_REC_SOUND=0`: no sound). While the
window is minimized nothing is drawn, so a longer pause than 10 seconds is cut out.

It is H.264 at about 17 Mbit/s for 1080p, roughly 130 MB a minute (more for a bigger window). The graphics card
makes it with its own video encoder, which costs the game next to nothing; if that doesn't start, the processor
does, at below-normal priority. `GT5_REC_CODEC=cpu` leaves the card out, `nvenc` (NVIDIA), `amf` (AMD) or `qsv`
(Intel) asks for that one. Below 1 GB free the recorder takes no more pictures until there is room, and says so.
It works with DirectX 12 and with Vulkan, on Windows. With frame generation the pictures the game drew are recorded, not
the made ones between them.

**Highlights** (`set "GT5_HIGHLIGHTS=1"`): after a race against other cars, up to five short clips of it are in
`GT5\screenshots\clips`: overtakes, close fights, contacts, the fastest corner, the finish. A race you restart leaves none.
They need a graphics card that can record. Windows only. The launcher shows them under **Mods > Vertical video** together with the
videos you recorded: a press plays one, its menu makes a tall one of it for phones (1080 x 1920) in `GT5\screenshots\vertical`.

**Career card** in the launcher makes a picture of your career from your save: levels, wins, golds, cars, distance. Copy it, or keep
it in `GT5\screenshots\cards`. The save is only read.

**Twitch chat votes** (`set "GT5_CHAT=1"` and `set "GT5_CHAT_CHANNEL=yourchannel"`): in a race three words stand at the right, and
whoever watches writes one of them, or its number, in the chat. After 90 seconds the one with the most votes happens for 30:

| | |
|---|---|
| `power`, `slow` | 30 % more or less power |
| `heavy` | 300 kg more |
| `camera` | the camera turned a little |
| `hud` | the HUD off |
| `mirror` | left is right, the steering too |

It needs no account, and no viewer's name is kept. Never in online or LAN races; in a time trial the car stays as it is.

When no FFmpeg is found (`GT5_REC_FFMPEG` can name an `ffmpeg.exe`), or with `GT5_REC_CODEC=png`, a recording
is PNG pictures (`frame_000001.png` and so on) instead, and from the GT5 folder
`powershell -ExecutionPolicy Bypass -File scripts\encode_replays.ps1 -All` makes them into a video afterwards
(`-List` shows the recordings, the sound goes in from `sound.wav`, `-DeleteFrames` takes the pictures away after a good encode). Pictures are
slow to write, so at 1080p and above a picture recording repeats more pictures than a video one.

`logs\play.err` has `[rec]` lines: recording started (the folder, the frame rate), the encoder, stopped (the
pictures, the seconds, the repeats), and anything that went wrong. FFmpeg's own messages are in
`ffmpeg.log` beside the video. Tried here in the menus, not yet in a race or replay: say how it does in the
discussions.

<a id="discord"></a>
**Q: Can the game show on my Discord profile ("Playing Gran Turismo 5")?**

Yes. Discord wants every game that does this to have an application ID, and the port has
none of its own yet, so you make one (free, a minute):

1. On [discord.com/developers/applications](https://discord.com/developers/applications) press
   **New Application** and name it. The name is what Discord shows after "Playing".
2. Copy its **Application ID** (on the General Information page).
3. Put it in `settings.bat`: `set "GT5_DISCORD_APP=<the id>"`.

From the next start of the game, with Discord running on the same PC, your profile shows the game and the
time played, and while you drive "On track" with the lap and your position (where the
[car's data](#car-data) can be read). A picture named `gt5` among the application's Rich Presence art
assets is shown with it. The port only talks to the Discord program on your PC, and Discord's own
Activity Privacy setting still decides who sees it. Windows only for now. Not yet tried with the real Discord.

<a id="car-data"></a>
**Q: Can dashboards, rev lights or bass shakers read the car (SimHub and the like)?**

Yes: **Settings** > **All settings** > **PC** > **Telemetry**. GT5 has no such feed of its own, so the port reads the car from the game while you
drive and sends it over UDP in a format those programs already know:

| Choice | What is sent | Set the other program to |
|---|---|---|
| DiRT Rally | 264 bytes, the "extradata 3" packet, to port 20777 | DiRT Rally 2.0, UDP port 20777 (works with the HF8 haptic pad; for SimHub take the last row) |
| OutGauge | 92 bytes, Live for Speed's OutGauge packet, to port 4444 | Live for Speed / OutGauge |
| Gran Turismo 7 | GT7's own packet (296, 316 or 344 bytes, encrypted as GT7's is), to each program that asks | Gran Turismo 7, with this PC's address as the PlayStation's: `127.0.0.1` (works with SimHub) |

**Mods** > **Telemetry** in the launcher tries it without the game: **Send a test drive** sends two minutes of a made-up drive,
and says whether a program on this PC is listening.

It carries revs, speed, gear, the pedals, steering, sideways and forward acceleration, the shift light and
its revs, fuel, and in a race the lap, lap times and position. In the DiRT Rally and Gran Turismo 7 formats it also carries the
four wheels' speeds (for wheel-slip effects on a haptic pad or shaker) once the port has checked them against
the car's speed: found on Europe 1.00, and the log's `[telemetry] the wheels' speeds are read` line says
whether your version has them. The suspension in those formats is an estimate: the game keeps no plain number
for it, so the port takes how the car's body moves up and down over bumps and kerbs (hills left out) and sends
it for all four wheels alike. The game keeps no plain numbers for the car's place on the track or the road
surface, so those stay zero: motion rigs have only the accelerations and that estimate. Nothing about a car is sent outside a
race, in a replay or in B-Spec, and with the setting off nothing is read and no socket is opened.

**Bump strength** (`GT5_BUMPS=150`, `200` or `300`) makes bumps, kerbs, gear changes and crashes stronger: in the telemetry (each
wheel's own spring then, where the game's numbers can be read), in the controller's vibration and in the wheel's force. 100 % is the game as it is.

It goes to this PC unless `GT5_TELEMETRY_ADDR` in `settings.bat` names another address on your network (a second PC, a phone or
tablet with a dashboard app): `192.168.1.20`, or `192.168.1.20:20777` for another port.

The Gran Turismo 7 format works the other way round, as GT7 does: the other program asks for the data
(it sends a small "heartbeat" to UDP port 33739) and the game answers it on its port 33740 for 30 seconds
after each heartbeat, up to four programs at once. In the program, choose Gran Turismo 7 and give this PC's
address as the PlayStation's (`127.0.0.1` on this PC). Without `GT5_TELEMETRY_ADDR` only programs on this PC
are answered; `0.0.0.0` answers programs anywhere on your network (Windows may then ask whether the game
may use the network): addresses of your own networks such as `192.168.x` or `10.x`, and Tailscale's `100.x`.
A program at any other address (a VPN like Hamachi's `25.x`) needs `GT5_TELEMETRY_ANY=1` as well; without it
the log says once that one was not answered. The packet carries what GT5 has: revs, speed, gear, the pedals, boost, oil pressure,
fuel, the shift light and its revs, the handbrake, the lap and lap count, best and last lap times, the
car's speed in each direction, how fast each wheel turns, and one estimate of the springs' travel for all
four wheels. GT7's other fields (the car's place and rotation, tyre temperatures, the gear ratios, the car's
GT7 number) are zero, and fuel shows a full tank when the race uses no fuel, as GT7 sends it. In menus, the
pause and replays the packets go on with a standing car. The layout and its encryption follow what the GT7
community published (MacManley's gt7-udp and the GTPlanet thread "Overview of GT7 Telemetry Software"); the
port's code is its own.

| `settings.bat` | Effect |
|---|---|
| `set "GT5_TELEMETRY=dirt"` | Send the DiRT Rally format; `outgauge` for OutGauge; `gt7` for Gran Turismo 7's; unset = off |
| `set "GT5_TELEMETRY_ADDR=192.168.1.20"` | Where to (unset = this PC, the format's usual port); with `gt7`, where to listen: unset = this PC, `0.0.0.0` = every network |
| `set "GT5_TELEMETRY_ANY=1"` | With `gt7`: answer programs at any address, not only those of your own networks (private, link-local, this PC, `100.64.x`-`100.127.x`) |

`logs\play.err` has `[telemetry]` lines: whether the car's data was found in your game version, where it
goes, and the first packet. Lap times and position are not there on the Asian 2.01 game. There is no such
device here to try it with, so if an effect feels wrong, say in the
[discussions](https://github.com/MormonFTP-hub/gt5-recomp/discussions) what yours shows.

<a id="phone-dashboard"></a>
**Q: Can my phone show the speed, the lap times and the tyres?**

Yes: **Mods** > **Phone dashboard**, or the F1 menu's **All settings** > **Mods**. The window has a code to scan; the game itself
shows the address when you turn it on while it runs, and on Linux at each start (`http://`, this PC's address, `:5505`).
The phone has to be in the same network. Only addresses of a home network are answered, nothing can be changed from
the page, and nothing leaves the network. If the phone finds nothing, press **Allow** beside
**Windows Firewall** in the same window: it keeps the phone out until then. `GT5_DASHBOARD_PORT` is the port.

<a id="lap-comparison"></a>
**Q: Where do I lose time against my best lap, or against a friend?**

**Mods** > **Lap comparison**. Turn it on, drive whole laps, then choose two laps of a track: the track is red where the first
one loses time and green where it gains, with speed, brakes and time beside it. Move the mouse over it, or press left and
right. The 20 quickest laps of each car on each track are kept in `GT5/laps/lines`. Laps that the autopilot drove don't count.
A ghost's lap is kept when you race it in Time Trial and it reaches the line before you do. A friend can also send a lap as
a file: the **...** button saves one and adds one. Not on the Asian 2.01 game.

<a id="steam"></a>
**Q: Can I start it from Steam?**

Yes: **Mods** > **Add to Steam**, with Steam closed. It goes into the list of every Steam account on this PC, with its own
pictures for Big Picture. Your other games there stay as they are, and Steam's list from before is kept beside it as
`shortcuts.gt5-backup.vdf`. The same window takes it out again. Linux: `bash GT5/play.sh steam` ([more](LINUX.md#steam-deck)).

<a id="race-displays"></a>
**Q: Can it show my pedals, how this lap compares with my best, or the cars around me?**

Yes: **Settings** > **All settings** > **HUD**, or the same place in the F1 menu.

- **Pedals and steering** (`GT5_HUD_INPUTS`): bottom right, two bars that grow from the middle: the steering above, brake
  and accelerator under it. They show what the car got, after the game's own assists and smoothing. The steering bar's end
  is the most the wheel has turned in this race, so turn fully each way once before judging it.
- **Lap time difference** (`GT5_HUD_DELTA`): under the lap time, this lap against your best whole lap of this drive at the same
  place on the track; green when ahead, amber when behind. It shows after one whole lap.
- **Sector times** (`GT5_HUD_SECTORS`): bottom left, the lap cut in three by distance; green for your best in this drive, amber
  when slower. These are the port's own thirds, not the track's official sectors. They start after one whole lap.
- **Fuel per lap** (`GT5_HUD_FUEL`): bottom left, in a race where the car uses fuel: what is left in percent of the tank,
  what your last whole lap took and about how many laps that is.
- **Names of overtaken cars** (`GT5_HUD_OVERTAKE`): right, for 4 seconds: the maker and model of the car you have just
  passed, and your new place. Cars in the pits don't count. Not in replays.
- **Names in the running order** (`GT5_HUD_NAMES`): the game's own list of drivers in a race can name their cars instead.
- **Drift score** (`GT5_HUD_DRIFT`): beside the mirror: the angle between where the car points and where it goes, the points
  of the drift going on and your best on this track, kept from one day to the next. Each change from one side to the other
  makes what follows count more, up to three times as much. A spin (past 100°) loses the points. They are not the game's own
  drift trial score.
- **Radar** (`GT5_HUD_RADAR`): the cars around you, seen from above, always or only while a car is near. **Radar position**,
  **Radar size** and **Radar range** come with it. The cars are drawn to scale: a range of 10 or 15 m makes them large
  enough to see how far one overlaps yours. The launcher's **Mods** page has two more looks (`GT5_HUD_RADAR_STYLE=cross` or
  `minimal`). In `settings.bat` also, with `GT5_HUD_RADAR_POS=custom`, `GT5_HUD_RADAR_X` and `GT5_HUD_RADAR_Y` in percent of the picture. Cars more than about 6 m above or below the road you're on (a bridge) are left out, and so are ghosts. **Radar with the HUD hidden**
  (`GT5_HUD_RADAR_KEEP=1`) keeps it on the picture when F7 hides the rest.
- **Spotter** (`GT5_SPOTTER`, under **Sound**) tells you when a car comes alongside. **Lights** (`light`) marks the edge of the
  picture on the side it is on. **Notes** (`beep`) plays two soft notes on that side, and two going down when it's clear. **Voice**
  (`voice`) says "car left", "car right", "three wide" and "clear", at its own **Voice volume**. Linux has no voice.
- **Race engineer** (`GT5_ENGINEER`): a card with the laps to go, how long the fuel lasts, "box this lap", worn tyres, your
  position and the finish. **Everything** (`talkative`) adds lap times and the gaps to the cars around you. **Engineer's messages**
  (`GT5_ENGINEER_VOICE=voice` or `both`) has them spoken, in the menus' language if Windows has a voice for it, else in
  English. They wait until you are off the brakes. Linux: on screen only. Not on the Asian 2.01 game.

**Rain on any track** (All settings > Mods; `GT5_RAIN=rain` or `changing`): from the next race on it rains on the tracks GT5 keeps dry, with
drops on the glass and less grip for everybody. **May rain** starts on a dry road and rain comes and goes. The sky and the road's look
stay the track's own: GT5 has a grey sky and a shiny road only for its wet tracks. A replay keeps the weather. Races with weather of their own, online
races, time trials, drift trials and overtaking challenges stay as they are.

Sector times, overtaken cars, the cars' names, the drift score, the radar and the spotter don't work on the Asian 2.01 game. The tyres' wear
and temperatures are in GT5's own tyre display, which can be moved and sized like the rest ([below](#hud-layout)).

They go away with the HUD ([F7](#hide-hud)), in replays and in the menus. Which way is left is taken from your controller the
first time you steer; with a wheel it starts with a guess, so tell us if the steering bar is mirrored.

<a id="game-hud"></a>
**Q: Can I have the round speedometer in every view, or the race display at the edges of a wide screen?**

Yes, in the same place (**Settings** > **All settings** > **HUD**). Both change the game's own display, also while you drive.

- **Speedometer** (`GT5_HUD_METER`): the game shows two round dials in the bumper view and a digital row in the others.
  **Round** (`dials`) or **Digital** (`digital`) picks one of them for every view.
- **HUD width** (`GT5_HUD_WIDE`), on a picture wider than 16:9: **Screen** (`1`) moves the position, the lap, the map, the
  tyres, the fuel and the speed to the left edge, and the times, the list of drivers, the gear and the rev counter to the
  right edge. The round dials, the mirror and the messages stay in the middle. **Between** (`half`) is meant for 32:9.
  Nothing changes in the menus, or in a two-player race on one screen.

<a id="hud-layout"></a>
**Q: Can I move the race display's pieces, make them bigger or smaller, or hide some?**

Yes, one by one: **F1** > **All settings** > **HUD** > **Move HUD parts**. The picture stays in view with an outline over every
piece (the picked one in red) and a small panel at one side.

- Pick a piece in the panel, with L1/R1 (Page Up/Down), or by clicking its outline.
- Move it with the right stick, with **Move** and then the arrows or the d-pad (Enter or Cross stops), or by
  dragging it with the mouse. L2/R2 or Shift moves it faster.
- **Size** (25-300 %, also the mouse wheel over the piece), **Opacity** (0-100 %) and **Shown**.
- **Reset** and **Reset all** put them back.

GT5's own pieces change on the picture when the race goes on: while the F1 menu is open the game is paused
and may show its pause screen. Their outlines are worked out from the game's places at 16:9, so they are
close, not exact; the course map's has no outline. The rear-view mirror is part of the 3D picture and can't be moved. The
list of drivers sits inside the times: moving the times moves it too.

**Settings** > **Game** > **HUD** has whole layouts: **Full**, **No driver list** (also no G bar, pedals or boost, a fainter lap
time) and **Off**. A layout of your own is a small text file in `GT5\hud` that you can share, one piece a line:
`piece = across, down, size, opacity` or `piece = hide` (across and down in points of the game's 1920 x 1080 display, + right
and down; size and opacity in percent), for example `dials = 555, 5, 80, 100` or `map = hide`. Pick it in `settings.bat` with
`set "GT5_HUD_THEME=<file name without .txt>"`. The names: GT5's own `position` (position and lap), `times` (race
and lap times), `drivers` (the list of drivers), `laptime` (the lap time in the middle), `map`,
`dials` (the round dials), `row` (the whole digital row) and its parts `tyres`, `fuel`, `pedals`,
`speed`, `gear` (with the warning lights), `revs`, `boost` and `gbar`, and `messages` (the
wrong-way sign); the port's own `radar`, `inputs` (pedals and steering), `lapdiff` (lap time
difference), `drift`, `splits` (sector times) and `fuelinfo`.

GT5's own pieces can be moved, sized, faded and hidden on Europe 1.00, 2.11 and 2.17, US 2.11 with Master
Mod, and Asia 1.00 and 2.01; the port's own pieces wherever the F1 menu is. The
log's `[hud]` lines say what was found.

<a id="colour-look"></a>
**Q: Can I change the colours of the picture?**

Yes: **Settings** > **All settings** > **Picture**, or the same place in the F1 menu, where a change shows at once: **Look**
(Vivid, Warm, Cool, Soft, Black and white, Film, Dramatic, Faded, Vintage, Bleach bypass), **Brightness**, **Contrast**,
**Saturation**, **Warmth** and **Sharpness**.

It is one pass over the finished picture, so the game's HUD and menus change with it; the F1 menu does
not.
Screenshots the game saves itself (Photo Mode) keep the game's own colours. In `settings.bat` the
keys are `GT5_LOOK` (`vivid`, `warm`, `cool`, `soft`, `mono`, `film`, `dramatic`, `faded`, `vintage`, `bleach`),
`GT5_LOOK_COLOUR`, `GT5_LOOK_CONTRAST`, `GT5_LOOK_BRIGHT`, `GT5_LOOK_WARM` and `GT5_LOOK_SHARPEN`.

These are only in `settings.bat`:

| Setting | Effect |
|---|---|
| `set "GT5_LOOK_GRAIN=60"` | Film grain |
| `set "GT5_LOOK_VIGNETTE=60"` | Darker corners |
| `set "GT5_LOOK_LUT=<name>.cube"` | A colour table as photo and video editors make them (3D, up to 64 steps), in `GT5\looks`; `GT5_LOOK_LUT_MIX=50` uses half of it |
| `set "GT5_LOOK_FILE=<name>"` | A look saved as a text file in `GT5\looks`; it decides the colours alone |
| `set "GT5_LOOK_PIXELS=240"` | The picture in big square pixels with fewer colours, like a late-1990s console: 480, 360, 240 or 144 lines. Not faster |

<a id="own-music"></a>
**Q: Can the game play my own music?**

Yes. On a PS3, GT5 could play songs from the console's music library in races and menus;
the port gives it a folder of your files instead.

1. **Settings** > **Game** > **Music from a folder** > **On**.
2. Put music in the folder named `music` beside the game. Folders inside it are played too. **Folders**, the button
   beside the switch in the launcher, opens the folder or names another.
3. Start the game. Your music plays in place of the game's from its first song on, and goes on through loading, races and
   shops without starting over. Nothing has to be chosen in the game.

**Your music plays** (All settings > Sound) > **As the game's options say** has it only where the game's own sound options
use your music: open their sound page (game version 1.00: **Hardware** > **Audio Settings**, further down), press the button of
the row for your own music, then tick its box and choose **OK**. Later game versions have such a row for menus, races and
slideshows each, 1.00 only for races. The Asian releases always need this step.

Files play in name order (`2 - song` before `10 - song`), or mixed with **Shuffle music** (All settings > Sound), and begin
again after the last one. MP3, M4A and AAC, FLAC, OGG, Opus, WAV, WMA and most other kinds FFmpeg reads
work; a file that can't be read is skipped and named in the log. Surround files are mixed down to
stereo. **F5** goes to the next song (with the game's own music too), Shift+F5 to the one before; **Keyboard keys** (Settings > Controls) has other keys, and
a wheel can have a button for each. Shift+F5 is only for music from a folder; in the Asian 2.01 release F5 is too.

**Folders** gives races, menus, slideshows, the time before and after a race, the finish, the dealerships, GT Auto, the
tuning shop and the prize car screen a folder of their own. Without one, a shop plays on with your menu music. Races, finish and shops need Europe 1.00 or 2.11 or the American 2.11;
on other releases the menu folder plays everywhere. The log's `[music] the game starts its music for ...` lines say which
folder each one took.

**Export** writes which folder plays where to a small text file with folder names only, no songs, so it can be shared.
**Import** reads one and makes the folders that are missing, for you to fill.

| In `GT5\settings.bat` | What it does |
|---|---|
| `set "GT5_MUSIC=1"` | Your own music is on |
| `set "GT5_MUSIC_DIR=<folder>"` | The folder, with its full path (unset = `music` beside the game) |
| `set "GT5_MUSIC_SHUFFLE=1"` | Mixed order |
| `GT5_MUSIC_MENU_DIR`, `GT5_MUSIC_RACE_DIR`, `GT5_MUSIC_SLIDESHOW_DIR` | A folder for menus, races or slideshows (unset = the music folder) |
| `GT5_MUSIC_PRERACE_DIR`, `GT5_MUSIC_POSTRACE_DIR` | A folder for the screens just before or after a race (unset = the menu one) |
| `GT5_MUSIC_FINISH_DIR` | Played once your car has finished a race, in B-Spec too (unset = the race music plays on) |
| `set "GT5_MUSIC_FINISH_AT=line"` | The finish music starts as your car goes over the line, not when the results come up |
| `GT5_MUSIC_DEALER_DIR`, `GT5_MUSIC_USEDCAR_DIR`, `GT5_MUSIC_GTAUTO_DIR`, `GT5_MUSIC_TUNING_DIR`, `GT5_MUSIC_REWARD_DIR` | A folder for that shop or screen (unset = the game's own music there) |
| `GT5_MUSIC_DEALER_KEEP`, `GT5_MUSIC_USEDCAR_KEEP`, `GT5_MUSIC_GTAUTO_KEEP`, `GT5_MUSIC_TUNING_KEEP`, `GT5_MUSIC_REWARD_KEEP` = `1` | The menu music goes on there. Only your own music can be kept, not the game's |
| `GT5_MUSIC_NEXT_KEY`, `GT5_MUSIC_PREV_KEY` | The keys for the next and the previous song; `none` = no key |
| `set "GT5_MUSIC_NONSTOP=0"` | Your music only where the game's own sound options say so |
| `set "GT5_MUSIC_NONSTOP_VOLUME=70"` | How loud that is, 0 to 100. In the game: Ctrl + Page Up and Ctrl + Page Down |
| `set "GT5_SONG_CARD=1"` | Title and artist when a song starts. `stay` = the card stays on screen, with nonstop music |

On Linux the build needs FFmpeg's libavformat development files (Debian and Ubuntu: `libavformat-dev`, which
`setup.sh --install` adds); without them the option does nothing.

<a id="surround"></a>
**Q: Does it play 5.1 or 7.1 surround sound?**

Yes: **Settings** > **All settings** > **Sound** > **Speakers**. It counts from the next start.
**Stereo** is the default and suits headphones and two speakers. **5.1** or **7.1** tells the game that the
console's output has that many channels, as a PS3 on a surround receiver would: the game then mixes its sound
for those speakers, and the PC gets all of them. Set your speakers up in Windows first (Sound settings > your
output > Speaker setup). If the output has fewer channels than you chose, the sound is mixed down for it
(7.1 to 5.1, or to stereo).

The game's own Sound options have a speaker setting too. As far as the game's code reads, with **7.1** it puts
sound on the back speakers only when that setting includes them; otherwise it mixes for 5.1 and the back
speakers stay quiet. Not tried with real surround speakers yet: if the side and back speakers sound swapped on 7.1, set
`AUDIO_SWAP_SIDE_BACK=1` in `GT5\settings.bat` and say so in the
[discussions](https://github.com/MormonFTP-hub/gt5-recomp/discussions).

<a id="sound-gaps"></a>
**Q: The sound has short gaps or crackles when the processor is busy.**

The game makes its sound in small blocks, one every 5.3 ms. When the processor is too busy, a block comes
late. The port deals with that by itself:

- The speakers play on from what is already waiting for them (about 15 ms), and the port catches up when the
  block is there. You don't hear those at all.
- A longer wait is filled with the last bit of sound, played backwards and forwards and fading out, and joined
  to the new sound without an edge. A wait of up to about 25 ms on top of the first 15 is hardly noticeable, a longer one is a
  short dropout without a click.
- When a gap was long enough to hear, the sound runs a little further ahead for a while, up to 48 ms more, so
  that the next one is bridged. After 20 seconds without a gap it comes back step by step. With no late blocks
  nothing changes, and nothing is delayed.

If you still hear gaps, the game's sound work is slower than real time on your PC, and only a less busy
processor helps. The log (`GT5\logs\play.err`) has one line a minute about it:
`[audio] late 31, longest gap 16 ms, ring 30 ms (...)`: how many blocks were late, the longest wait, and how far
ahead of the speakers the sound was. If `ring` stays well under 30 ms, that is the case.

`AUDIO_CHAIN_PRIO=2` lets the game's sound work run ahead of the other busy parts of the port (on 4-core
processors), and `AUDIO_CHAIN_CORE=3` asks Windows to prefer that processor for it. The old way, a hard gap for every
late block: `AUDIO_LEAD_ADAPT=0` and `AUDIO_CONCEAL=0`. `AUDIO_LEAD_MAX_MS` is the most the sound may run further ahead (48).
All of these go into `GT5\settings.bat`.

<a id="photo-export"></a>
**Q: Where do exported Photo Mode pictures go?**

Photo Mode's export (to the PS3's photo library) saves the picture as a file in the folder named `photos`
beside the game, named by date and time (`GT5_2026-12-04_18-30-05.jpg`); nothing is ever overwritten. **?** > **Folders** >
**Photos** opens it, and `GT5_PHOTO_DIR` in `settings.bat` names another. Not tried in the game yet.

<a id="resolution"></a>
**Q: What resolution does it render at?**

**Settings** > **Graphics** > **Resolution**: 240p to 5K. A new install starts at what your graphics card should manage: 4K from
about an RTX 4070 or an RX 6800, 1440p from about a GTX 1660, 1080p from about a GTX 1050, less on slower ones, and never more
than your screen shows. From then on your races decide: a card that was too slow draws fewer lines from the next track on, one
with time to spare draws more. It never changes while you drive. A resolution you choose stays.

Higher costs only graphics card time. On a screen smaller than the picture it is scaled down, which smooths edges further.
The game itself runs its own 1080p mode, see [Widescreen and ultrawide](#widescreen) for the other one.

Car reflections, shadows and detail go by the graphics card in the same way until you choose a value:
[What the PC decides](SETTINGS.md#automatic).

<a id="vulkan"></a>
**Q: Vulkan instead of DirectX 12?**

**Settings** > **All settings** > **PC** > **Renderer**. DirectX 12 is faster on Windows; Vulkan is what
the Linux build uses. Settings that need DirectX 12 aren't shown with Vulkan. Both
renderers are built by default; if Vulkan's parts couldn't be downloaded, the next update retries.
`add_vulkan.ps1` adds Vulkan by hand, `add_vulkan.ps1 -Remove` leaves it out.

<a id="endurance-save"></a>
**Q: Can I stop in the middle of an endurance race and go on another day?**

With an update of the game from 2.00 on, yes: GT5 does it itself
([Polyphony's notes for 2.00](https://www.gran-turismo.com/us/news/02_0006025.html)). The disc's own 1.00 can't.

1. Drive into the pits. Beside tyres and fuel the pit menu has a button **Suspend**.
2. Choose it and confirm. When the game says that you can switch off, close it.
3. At the next start it asks whether to go on with that race. Say yes: if you say no, the race is gone.

The button is there in A-Spec and B-Spec races of 60 minutes and more, and of 50 laps and more. If you made the
race shorter (All settings > Race > **Endurance length**), its new length counts: at one hour the races by time still have the
button, at 30 minutes none has it. A saved race goes on with the length it was started with.
[How to update the game](#update-dlc).

The steps and lengths are from the game's scripts (update 2.11). Nobody has told us yet how it goes in the port:
try it on a race you can afford to lose, and tell us. Shorter races and the [autopilot](#autopilot) work on every
version.

<a id="update-dlc"></a>
**Q: My copy has a game update (2.xx). What about DLC and the Master Mod?**

Updates up to 2.17 work. **?** > **Game version** in the launcher brings the game to any version
from Sony's servers, and **Mods** > **GT5 Master Mod** installs the Master Mod. See
[Game updates](GAME-VERSIONS.md#game-updates), [Game mods](GAME-VERSIONS.md#game-mods) and [DLC](GAME-VERSIONS.md#dlc).

<a id="download"></a>
**Q: Is there a ready-made download?**

No, and there can't be: a built `gt5.exe` contains GT5's code, so sharing it would mean sharing the game.
Please don't ask for builds or share them. The [installer](../README.md#install) builds it for you.

<a id="slow-pc"></a>
**Q: It's slow on my PC or laptop.**

**Settings** > **Graphics** > **Quality** sets the picture in one step. On most PCs the processor sets the pace in races, so a
lower **Resolution** often doesn't help; these do, all under **All settings**:

- **Cars** > **Car detail** does most: at 50 % a 16-car race on a 6-core processor went from 19 to 39 fps.
- **Track** > **Track detail**, **View distance** and **Spectators**.
- **Shadows** > **Car shadows**, **Scenery shadows** and **Headlight shadows**.
- **Cars** > **Mirror** and **Rain and dirt on glass**.
- **Race** > **Cars in a race**: 12, 8, 6 or 4. Licence tests and missions keep their own.

**Frame rate** 30 (Graphics) takes about a third of the work off the processor: a steady 30 instead of a rate that swings
below 60. **Frame generation** makes a picture between each two, so the screen shows 60 again.

More switches are only in `settings.bat`, such as `PS3_NO_INTERIOR`, `PS3_SHADOW_RATE`, `PS3_ENVMAP_RATE`, `GT5_HEAVY_TRACKS`
and `PS3_WORLD_ROUGHEST`: [In no menu](SETTINGS.md#in-no-menu).

On a laptop, plug it in and set Windows' power mode to *Best performance* (and the maker's performance mode): one
laptop's processor was held at 2.9 GHz instead of 4.2 by its power limit.

<a id="setup-errors"></a>
**Q: Setup says "venv\Scripts\python.exe is not recognized" or "cannot find analysis\version.json".**

Setup hasn't finished. Run `powershell -ExecutionPolicy Bypass -File setup.ps1` in the install folder (the
one with `setup.ps1`): it lists anything missing and builds once everything is there.

<a id="black-window"></a>
**Q: The window stays black.**

The very first start can stay black for a few minutes while the game prepares itself: wait before closing
it. When the game ends without a picture, the launcher's **Play** page says what stopped it if the log shows it
(DirectX 12 or Vulkan couldn't start, no graphics driver, a missing Visual C++ file, an overlay such as RivaTuner or OBS,
Windows Security) and has a **Report** button.

The game uses Microsoft's Visual C++ runtime files. Each build puts them beside `gt5.exe` from the compiler's own
copy; when the launcher still names a missing
file such as `VCRUNTIME140_1.dll`, install the latest
[Visual C++ Redistributable (x64)](https://learn.microsoft.com/cpp/windows/latest-supported-vc-redist) and play again.

Otherwise, look in `GT5\logs\play.err` for `open FAIL '/dev_bdvd/PS3_GAME/USRDIR/GT.VOL'`: the game's 12 GB data file
isn't in `GT5\vfs\PS3_GAME\USRDIR`. Copy it from your dump (pieces from a FAT32 drive, `GT.VOL.66600` and
so on, are joined automatically). Otherwise, [report it](https://github.com/MormonFTP-hub/gt5-recomp/issues/new?template=2-problem.yml)
with `play.err`.

<a id="picture-froze"></a>
**Q: The picture froze, but the menu sounds still react.**

Restart, then attach that run's log to [issue #10](https://github.com/MormonFTP-hub/gt5-recomp/issues/10)
with your graphics card. After a restart it's `GT5\logs\play.prev.err`. Its `[d3d-fail]`, `[HANG]` or
`[SLOW]` lines say what happened.

When the game stops for more than 12 seconds, crashes, or loses the graphics card, it also writes one
report file, `GT5\logs\freeze_<date>-<time>.txt` (or `crash_...`): what every thread of the game was doing
and waiting for, the graphics state, your settings and the last lines of the log, with your user name
removed. The launcher then has a **Report** button that puts it in a `.zip` for
you to attach; nothing is sent anywhere by itself. A report that ends with `== after` was only a long
stall: the game went on.

<a id="attach-log"></a>
**Q: How do I attach my log? GitHub won't take it.**

**?** > **Save report** in the launcher makes a `.zip` on the desktop that GitHub accepts, with your user name, PC name and
folders removed. For a graphics problem, say the mode, track and weather too.

<a id="move"></a>
**Q: Can I move the game to another drive?**

Yes: **?** > **Folders** > **Move the game** in the launcher. Choose an empty folder or a drive. Everything is copied there,
saves and settings too, and each copy is compared with its original. Then open the launcher in the new place: the
desktop shortcut leads there from now on. Try the game first; **Delete the old folder** is in the same menu. The old folder
stays when something in it is newer than the move, such as a save.

- The new drive needs room for the whole install and 1 GB more. FAT32 and network drives don't work.
- If a copy differs, a file changes meanwhile or you cancel, the unfinished copy is removed and nothing has moved.
- Folders you linked in from elsewhere stay where they are and stay linked.
- The next update builds the whole game once more, because the build remembers its folder.

By hand: close the launcher and the game, copy or move the whole install folder, and open `GT5Launcher.exe` in the new
place. On Linux: `python3 GT5/scripts/move_install.py copy <new folder>`, then in the new place
`python3 GT5/scripts/move_install.py delete-old`.

<a id="shader-cache"></a>
**Q: How do I clear the shader cache?**

`ClearShaders.bat` in the install folder, with the game closed. Shaders are
cached in `GT5\scratch\rsx_shader_cache_v2` (Linux: `GT5/shadercache`) so they're built once. Clearing frees
space; the first visit to each car and track then stutters again. A stale cache can't cause a wrong
picture. Saves and settings are untouched.

<a id="shaders"></a>
**Q: What does "Preparing" before the start do?**

After an update or a setting that changes shaders, the launcher builds the shaders your game has used before, so that they
don't pause the race (`GT5\logs\prepare.log`). `set "GT5_PREPARE_SHADERS=0"` in `settings.bat` skips it (DirectX 12; Vulkan
keeps its own list).

While you drive, a part whose shader isn't ready yet is drawn with a stand-in until it is. `set "LD_SHADERS=wait"` has the
game wait instead (DirectX 12).

<a id="units"></a>
**Q: Can power be shown in PS or kW, and torque in kgf-m or Nm?**

Yes: **Settings** > **Game** > **Units**. Until you choose, GT5 picks them by its language.
`settings.bat` can set each one alone:

- `GT5_UNIT_SPEED`: `kmh` or `mph`.
- `GT5_UNIT_POWER`: `hp`, `ps`, `cv`, `ch` or `kw`. PS, CV and CH are the same unit (metric
  horsepower) under its German, Spanish / Portuguese / Italian and French names.
- `GT5_UNIT_TORQUE`: `ftlb`, `kgfm` or `nm`.

A page that is already open shows the change when you open it again. Weight is always in kg: GT5 has no other unit
for it.

<a id="player-name"></a>
**Q: The game calls me "User". Can I change it?**

**Settings** > **Game** > **Player name** in the launcher (up to 16 characters, from the next start), or
`set "PS3_USER_NAME=Jess"` in `settings.bat`. It changes what GT Life and races show, not your save.
With DLC installed the game shows it as an online name: only letters, digits, `-` and `_` (3 to 16),
starting with a letter, so "Jess K." shows as "JessK"; a name that can't be written that way shows as
"PS3Player".

<a id="trophies"></a>
**Q: Does the game still give trophies?**

Yes. They are kept on this PC, in `GT5\gamedata\trophies`; nothing
is sent to PlayStation Network. **Save** > **Edit save** > **Trophies** in the launcher
lists all of them; hidden ones stay hidden until
you earn them. In the game, **Trophy earned** and the trophy's name show in the top right corner for a few
seconds (`set "GT5_NOTICES=0"` in `settings.bat` for no corner notices). The platinum comes with the last of
the others. Updates never touch them.

<a id="saves"></a>
**Q: Where are my saves? Can I use an RPCS3 save?**

```
GT5\gamedata\dev_hdd0\home\00000001\savedata\BCES00569-GAME     (Europe)
GT5\gamedata\dev_hdd0\home\00000001\savedata\BCUS98114-GAME     (US)
```

**From RPCS3 by a button:** **Save** > **Import** in the launcher looks for RPCS3 in the usual
places (or you choose its folder), lists the GT5 saves in it with version, date and progress, and brings the one you
pick over: the save, the garage pictures, replays, ghosts and Course Maker tracks. **Choose zip** takes one out of a
`.zip` instead: a `<title ID>-GAME` folder at any depth, a zipped `dev_hdd0`, another copy of this port, or a backup it made.
A save copied from a PS3 is encrypted and can't be used. The folder or zip is only read. Your
save here stays as a [save profile](MODS-AND-SAVES.md#save-profiles), with a backup besides, so you can switch back.
Every copied file is compared with the original; when one differs, nothing changes. A save that doesn't fit is
named: one from another release of the game, one from an update while yours is 1.00, one of the Master Mod without
that mod. On Linux: `python3 GT5/scripts/save_import.py find`, then `bring`.

**By hand:** same layout as a PS3 and RPCS3. Close the game, back up the port's folder, and copy
the whole `<title ID>-GAME` folder (and `-BKUP` if there is one) from RPCS3's
`dev_hdd0\home\00000001\savedata`. Copy the folder, not the files in it; the title ID must match your disc.
Updates never touch `GT5\gamedata`.

The pictures of your garage's cars are kept apart from the save, in RPCS3's
`dev_hdd0\game\<title ID>\USRDIR\car`. Copy that `car` folder into `GT5\hdd0\game\<title ID>\USRDIR` as well;
without it your cars show only their maker's badge in car lists.

Use the save with the game version RPCS3 had (RPCS3's game list shows it, for example 02.11). If that is an
update, bring the port to the same version first: **?** > **Game version** in the launcher. A save from
a later version does not work fully on 1.00: a 2.11 save loads and shows your progress, cars and credits, but
GT Mode does not respond to the controller or the keyboard (the game says so on screen when it starts). A 2.11
save with the Master Mod is not read at all, and the game's first autosave replaces it with a new game. Keep
your copy from RPCS3, and copy it over again once the port has the same version.

<a id="processor-check"></a>
**Q: A processor that calculates wrongly: what does that mean?**

The install checks the PC before it builds: every logical processor does the same small jobs (git packing
files, the compiler compiling one file, Python work like the code conversion) while the others are busy too,
and all must give the same answer. One that doesn't is calculating wrongly. On such a PC git says a download
is damaged ("inflate: data stream error", "bad object"), a tool stops with an error that makes no sense, or
the compiler crashes. It happens most on Intel's 13th and 14th generation desktop processors.

The port then keeps off those processors (each with the other half of its core): the install, updates, the
build and the game all run on the rest, and nothing else changes. The check runs again every 30 days, and at
once when git or the compiler fails that way; when they pass, they are used again. `GT5\logs\play.err` names them in a `[cpu]` line, and
`set "GT5_USE_ALL_CPUS=1"` in `settings.bat` lets the game use them anyway. To run the check by hand:
`powershell -ExecutionPolicy Bypass -File pc-check.ps1` in the install folder.

The fault is in the PC, and these usually cure it:

- the newest BIOS for your motherboard (for Intel's 13th and 14th generation it includes Intel's fix),
- the processor maker's default settings: no overclock, no raised power limits or "multi-core enhancement",
  and the memory at its standard speed (XMP or EXPO off, as a test),
- if it stays: the processor maker's warranty (Intel extended it for 13th and 14th generation desktop
  processors because of this fault).
