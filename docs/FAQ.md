# Questions and answers

Part of the [GT5 Recomp README](../README.md#contents).

- **First questions:** [Faster than RPCS3?](#vs-rpcs3) · [Just RPCS3 inside?](#is-it-rpcs3) · [Tourline 5?](#tourline) · [Will my PC run it?](#will-it-run) · [My wheel or pad?](#my-controller) · [2.11, Master Mod, saves?](#my-copy) · [Why does it build for an hour?](#why-build) · [Is it safe?](#is-it-safe) · [120 fps?](#120-fps) · [Where do I get the game?](#get-the-game) · [Is it still worked on?](#still-worked-on)
- **The picture:** [Widescreen and ultrawide](#widescreen) · [More than one monitor](#monitors) · [Resolution](#resolution) · [Vulkan](#vulkan) · [Colour look](#colour-look) · [A slow PC or laptop](#slow-pc)
- **Cameras, screenshots and video:** [The cockpit view](#cockpit-view) · [Head tracking](#head-tracking) · [Free camera](#free-camera) · [Photos with a blurred background](#photo-mode) · [Borders and captions](#photo-looks) · [Camera paths](#camera-path) · [Autopilot](#autopilot) · [Hiding the HUD](#hide-hud) · [Screenshots](#screenshots) · [A replay as a video file](#replay-video) · [Photo Mode pictures](#photo-export)
- **In a race:** [Pedals, lap time difference, radar, sector times, fuel, spotter](#race-displays) · [Speedometer and race display on a wide screen](#game-hud) · [Moving the race display, themes](#hud-layout) · [Car data for other programs](#car-data) · [Discord](#discord)
- **Sound:** [Your own music](#own-music) · [5.1 and 7.1 sound](#surround) · [Sound gaps on a busy processor](#sound-gaps)
- **The game and its files:** [Game updates, DLC and the Master Mod](#update-dlc) · [A ready-made download](#download) · [Moving the game to another drive](#move) · [Clearing the shader cache](#shader-cache) · [Preparing shaders and asynchronous shader loading](#shaders) · [HP, CV, kW and kgf-m](#units) · [Player name](#player-name) · [Trophies](#trophies) · [Saves, and saves from RPCS3](#saves)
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

Yes, in two ways, both on the Display page:

- **Frame rate**: on **Automatic**, which it is unless you chose something, the game draws as many pictures a second as your
  screen shows, or as many as your PC can. Cars, wheels and cameras in between the race's 60 steps a second are drawn where
  they would be, and the race runs at its normal speed. You can also choose 60, 120, 144, 165, 240, **Match the screen** or
  **No limit** yourself.
- **Frame generation** makes a picture between each two, so a PC that runs the game at 60 shows 120 on a 120 Hz
  screen. It costs less. While it is on, the game itself stays at 60.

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

No. Update from the launcher's **Updates** page, or double-click `Update.bat` in the install folder
([Updating](UPDATING.md)). The installer is only for the first install, or to repair one.

<a id="firmware"></a>
**Q: Do I need the PS3's system software (firmware) or RPCS3?**

No. Older guides asked for the PS3's firmware file; the port has its own code for every system function the game
calls, and it installs game updates and unlocks the game's executable by itself.

<a id="resolution-no-change"></a>
**Q: I changed Resolution and the game looks the same, and the frame rate didn't change.**

Resolution sets how sharp the picture is drawn. On a screen smaller than the picture it is scaled down, so the
difference is small there. It costs only graphics-card time, so on a PC where the processor sets the pace the frame
rate stays the same ([Resolution](#resolution)). DLSS and FSR draw the picture smaller first and then enlarge it:
with them, *Quality* is the sharpest.

## Everything else

<a id="widescreen"></a>
**Q: Widescreen and ultrawide?**

GT5 is a 16:9 game, so 16:9 monitors are filled as on a PS3. On ultrawide monitors the port draws a wider
3D view (more of the track, nothing stretched) and keeps the HUD and menus as a 16:9 block in the middle.
**Aspect ratio** on the Display page (or `PS3_ASPECT`) picks the shape:

| Setting | Result |
|---|---|
| `set "PS3_ASPECT=auto"` | Your monitor's shape (default) |
| `set "PS3_ASPECT=21:9"` (or `32:9`, `3440x1440`, `2.37`) | That shape |
| `set "PS3_ASPECT=16:9"` | The PS3's picture |
| `set "PS3_WINDOW_SIZE=2560x1080"` | Opens the window at that size |

In the game's 1080p mode (the default), the race is drawn 1280 pixels across and widened to the screen, so on an
ultrawide it is softer across than up and down. Display > **More** > **Game video mode** > *720p*
(`set "PS3_VIDEO_MODE=720"`) has the game draw races at the screen's own shape instead, which is much
sharper across at 21:9. Not every screen is drawn wide in that mode, and the screens before a race take more
graphics card time; **Resolution** still sets how sharp it is drawn.

GT5 draws its picture inside a black border for TVs that cut off the edges (1728x972 of 1920x1080). The port
fills the window with it. When **Resolution** is as high as your screen, the picture inside the border is drawn at the
screen's own size, so nothing is enlarged; Display > **More** > **Exact screen pixels** set to *Never* enlarges it by
a ninth instead, which is softer and a fifth less work for the graphics card. **Fill the screen** set to *Off* shows the
border (`set "LD_FILL=0"`).

If a release isn't supported, the picture stays 16:9 and `logs\play.err` says so in a `[widescreen]` line.

<a id="monitors"></a>
**Q: More than one monitor?**

The game opens on the monitor the mouse is on when Play is pressed, and a window opens where it was last.
To always use one monitor, pick it in the launcher's **Display** page, **Monitor**: the list shows each
monitor's number and size, the main one marked (`set "PS3_MONITOR=2"` is the one Windows calls `DISPLAY2`;
this number can differ from the one Settings > System > Display shows). If that monitor isn't connected, the
game opens as before and `logs\play.err` says so in a `[mon]` line.

<a id="cockpit-view"></a>
**Q: Can I change the cockpit view?**

Yes: the **Camera** page of the launcher or the F1 menu. Everything is off by default. Only the cockpit view
changes, except `PS3_OUTSIDE_FOV` and the chase view's two (Europe 1.00, and 2.11).

| Setting | Effect |
|---|---|
| `set "PS3_COCKPIT_FOV=20"` | 20° wider view (default 52.4° top to bottom); negative is narrower |
| `set "PS3_COCKPIT_SEAT=10"` | Eye 10 cm forward; negative is back |
| `set "PS3_COCKPIT_HEIGHT=5"` | Eye 5 cm up; negative is down |
| `set "PS3_COCKPIT_LEVEL=1"` | Horizon stays level (the cockpit tilts around you); removes the sideways shake |
| `set "PS3_COCKPIT_LOOK=30"` | View turns toward the steering, up to 30° at full lock; follows a wheel, mouse steering or the left stick |
| `set "PS3_COCKPIT_HEAD=0"` | Percent of the driver's head movement kept (unset = all) |
| `set "PS3_OUTSIDE_FOV=20"` | Bumper, roof and chase views 20° wider; negative is narrower |
| `set "PS3_CHASE_DIST=70"` | Chase view camera 70 % as far behind the car as the game puts it (each car has its own); 25-300 |
| `set "PS3_CHASE_HEIGHT=70"` | Chase view camera 70 % as high above the car; 25-300. `68` and `72` give the closer chase view made before by editing car files |
| `set "GT5_ORBIT_CAM=1"` | In the chase view, the controller's right stick swings the camera around your car (left or right; all the way across shows the car's side); in the bumper, cockpit and roof views it turns the view to that side. Let go and it swings back. In replays, or if GT5's own controller settings don't use up and down (by default they accelerate and brake), the stick points the camera: pull it back to look behind (in the chase view, at the car's front). Windows |

`logs\play.err` has a `[cockpit]` line with the old and new values.

**Camera preset** (launcher > **Camera** > **More**) applies a set of them at once: a few
starting points (a narrow steady view for a steering wheel, a wide view, a steady view, look into turns for a
controller) and your own. Type a name next to **Save** to keep the settings as they are now; your presets
are kept in `GT5\camera_presets.txt`, one per line, and can be passed on to others.

<a id="head-tracking"></a>
**Q: Does head tracking work (OpenTrack, TrackIR, a webcam, a phone)?**

Yes, in the cockpit view: your own head turns and moves the driver's. Launcher or F1 menu,
**Camera** > **More** > **Head tracking**; off by default.

1. Install [OpenTrack](https://github.com/opentrack/opentrack) and pick your tracker as its input (a webcam
   with its neuralnet tracker, TrackIR, a phone app such as SmoothTrack, AITrack).
2. Set OpenTrack's output to **UDP over network**, address `127.0.0.1`, port `4242`, and press Start.
3. In the launcher choose **This PC**, start a race and pick the cockpit view.

A phone app that sends OpenTrack's UDP data itself can skip OpenTrack: choose **This PC and network**
and give the app this PC's address and port 4242. Windows asks once whether the game may use the network.

| Setting | Effect |
|---|---|
| `set "PS3_HEADTRACK=1"` | Head tracking from a tracker on this PC; `2` also listens on the network |
| `set "PS3_HEADTRACK_PORT=4242"` | The UDP port to listen on (unset = 4242) |

A direction that comes out backwards is turned round in OpenTrack (Options, Output, the Invert boxes);
how far the view turns for how far your head turns is OpenTrack's Mapping. When the tracker stops, the view
eases back to straight ahead. `logs\play.err` has `[headtrack]` lines: the port it listens on and the first
sample that arrived. Not tried with a real tracker here yet: say in the
[discussions](https://github.com/MormonFTP-hub/gt5-recomp/discussions) how it does with yours.

<a id="free-camera"></a>
**Q: Is there a free camera?**

Yes: **F6** in a race or replay, F6 again to return. It starts where the game's camera was; the car gets
no input while it's on. Pause first to look around a frozen moment. The F1 menu's Camera page can turn it
off or change the key.

| | Keyboard and mouse | Controller |
|---|---|---|
| Move | `W` `A` `S` `D`, `Q` / `E` down / up | Left stick, triggers down / up |
| Look | Mouse | Right stick |
| Faster / slower | `Shift` / `Ctrl` | R1 / L1 |
| Zoom | Mouse wheel, `+` / `-` | D-pad up / down |
| Reset zoom and tilt | Middle button, `R` | R3 |
| Tilt | `Z` / `C` | D-pad left / right |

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
(64 unless F1 > **Camera** > **More** > **Photo samples** says otherwise; about two seconds). What is at
the focus stays in the same place in all of them and stays sharp; what is nearer or farther moves a little and
blurs. With the lens **Off** the pictures move by less than a pixel, which only smooths the edges. Anything
that moves while the photo builds up (cars in a race that is not paused, smoke) comes out as several faint
copies, so pause first: the panel says so. There is no autofocus: the focus starts at 6 m and the keys move it.

The photo is saved as a 16-bit PNG in the `screenshots` folder (`GT5_<date>_<time>_photo.png`), for photo
editors that keep the extra shades. It is the finished picture, with the colour look if you use one. DLSS, FSR
and frame generation can soften or smear it: for photos set Display > **Anti-aliasing** to off or SMAA. The
lens settings are also in `settings.bat`: `GT5_PHOTO_APERTURE` (the f-number, unset = Off) and
`GT5_PHOTO_SAMPLES`. Not tried in the game yet: say in the
[discussions](https://github.com/MormonFTP-hub/gt5-recomp/discussions) how it does.

**Lights, steering, driver, doors.** The port changes nothing on the car for photos; this is what the game
itself allows:

- Headlights: R1 (W on the keyboard) switches them in a race, before you pause.
- Steering: the front wheels stay as they were when you paused, so turn, then pause.
- Driver: the game has no switch to leave the driver out in a race, and none was added.
- Doors: no way to open them in a race or replay was found in the game, so none was added.

<a id="photo-looks"></a>
**Q: Can a photo get a border, another shape or a caption?**

Yes, on a copy: the original file is never changed. Launcher > **Camera** > **More** > **Photo crop**, **Photo border**
and **Photo caption** (also on the F1 menu's Camera page, where the caption is none or the date). With any of
them set, every photo
from the free camera's Photo Mode and every F8 screenshot gets a second file beside it, `..._framed.png`:

- **Crop**: 4:5, 1:1, 3:2, 16:9, 21:9 or 9:16, cut from the middle of the picture.
- **Border**: white, black, or a wide white margin with more room at the bottom, like a print on a mat.
- **Caption**: `date` for the date and time, or your own words (`{date}` in them becomes the date). It goes in
  the border's bottom, or in the picture's bottom right corner when there is no border.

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

The camera takes 4 seconds to each new point (F1 > **Camera** > **More** > **Camera path timing**: 2 to 12;
a point keeps the time it was added with), moving smoothly and slowing down into each point. The path plays
in real time from the moment you press L: start the replay where you want it, then press L. Points are places
on the track, so a path fits the track it was made on. Keyboard only for now.

The path is a small text file, `GT5\camera\path.txt`, saved at every change. To share a path, send that file.
To use one someone sent, put it in `GT5\camera` and give its name in launcher > **Camera** > **More** > **Camera path file**
(`GT5_CAMERA_PATH` in `settings.bat`). Recording works with DirectX 12, as the video
key does. Not tried in the game yet.

<a id="autopilot"></a>
**Q: Can the AI drive my car, in a long race for example?**

Yes: **F1** > **Game** > **Autopilot**. The game's own AI then drives your car, as it does after the finish line,
until you switch it off: you can take over and hand back at any moment. It starts a moment after the start of
the race. It stays on for the next races, and is off again the next time you start the game.

- At a standing start the car is yours until the lights go: it doesn't rev on the grid by itself. Rev and get
  away yourself, and the AI takes over a moment later.
- A key for it: *Autopilot key* in the same place, or launcher > **Controls** > **Other keys**. There is none
  unless you choose one.
- `set "GT5_AUTOPILOT=1"` in `settings.bat` has it on from the start. On Linux that is the way to use it
  (`export GT5_AUTOPILOT=1` in `settings.sh`), as there is no F1 menu there.
- How fast it drives and whether it goes to the pits by itself is up to the game's AI and has not been tried in
  a long race here. Watch the tyres and the fuel the first time.
- Not in LAN play and online parties. With two players on one screen it drives both cars.

<a id="hide-hud"></a>
**Q: Can I hide the HUD for a video or a screenshot?**

Yes: **F7**, and F7 again to bring it back (or **Hide HUD** on the F1 menu's Game page). While it is
hidden, the speedometer, map and lap times go, and so do the game's own menus over a race or replay, its
pause bar too. Only the bumper view's mirror stays; the cockpit and chase views don't have it. Screens
without a 3D picture are not touched. It is never saved: the HUD is there again at the next start.
Launcher > Controls > *Other keys* picks another key or none. If F7 is one of your driving
keys, it stays yours. Together with the [free camera](#free-camera) it gives clean replay shots and clean
shots of a paused race.

Pausing is not the same thing. The game's own pause screen takes away the dials, tyres and fuel at the
bottom and keeps the position, times, map and standings if they were on screen when you paused. They come
on as the race starts: pause before that, while the game still shows the cars from outside, and the
pause bar is all there is. For a clean picture of a paused race at any time, pause first and then press
F7; F7 again brings the pause screen back. On 2.11 the game has its own switches too, on the pause bar's
third button (**Quick Options**): **Race Info Display** and **Track Map Display Mode**, both with an
**Off** that the game keeps until you change it back.

<a id="screenshots"></a>
**Q: How do I take a screenshot?**

**F8** saves the picture as a PNG file in the folder named `screenshots` beside the game, named by date
and time (`GT5_2026-12-04_18-30-05.png`); nothing is ever overwritten, and a few words in the corner say
that it was saved. The file is the finished picture at the size of the window's picture (a 4K window gives
a 4K file), with the colour look if you use one and without the port's own menu and notices. For a clean
shot hide the HUD first ([F7](#hide-hud)); in a race or a replay the [free camera](#free-camera) puts the
camera where you want it. Launcher > Controls > *Other keys* picks another key or none, and
`GT5_SHOT_DIR` names another folder. If F8 is one of your driving keys, it stays yours. DirectX 12 only for
now: with Vulkan a notice says so. Photo Mode's own pictures are another thing
([where those go](#photo-export)). A copy with a crop, a border or a caption can be saved beside it:
[borders and captions](#photo-looks).

<a id="replay-video"></a>
**Q: Can I turn a replay (or a race) into a video file?**

Yes, off until you ask for it. GT5's replays are not video files — they are the race's instructions, which
the game rebuilds on the fly — so there is no folder of replay videos to find, and the game's own "export as
a video" needs the PS3's recorder, which this port does not have (it is told at once that it failed). The
port can make the video for you instead:

1. `set "GT5_REC_KEY=F10"` in `settings.bat` (or any key that is not one of your driving keys; `none` for
   no key).
2. In the game, watch the replay (or race), and press the key: a corner notice says the recording started.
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
DirectX 12 only. With frame generation the pictures the game drew are recorded, not the made ones between them.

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

Yes, as an option. Discord wants every game that does this to have an application ID, and the port has
none of its own yet, so you make one (free, a minute):

1. On [discord.com/developers/applications](https://discord.com/developers/applications) press
   **New Application** and name it. The name is what Discord shows after "Playing", so `Gran Turismo 5`
   is the obvious one.
2. Copy its **Application ID** (on the General Information page).
3. Paste it into launcher > **Game** > **More** > **Discord application ID**
   (or `set "GT5_DISCORD_APP=<the id>"` in `settings.bat`).

From the next start of the game, with Discord running on the same PC, your profile shows the game and the
time played, and while you drive "On track" with the lap and your position (where the
[car's data](#car-data) can be read). A picture named `gt5` among the application's Rich Presence art
assets is shown with it. The port only talks to the Discord program on your PC, and Discord's own
Activity Privacy setting still decides who sees it. Windows only for now. Empty box: off, and nothing of
this runs. Not yet tried with the real Discord: say how it does.

<a id="car-data"></a>
**Q: Can dashboards, rev lights or bass shakers read the car (SimHub and the like)?**

Yes, as an option: launcher > **Game** > **More** > **Telemetry (UDP)** (or the Game
page of the F1 menu). GT5 has no such feed of its own, so the port reads the car from the game while you
drive and sends it over UDP in a format those programs already know:

| Choice | What is sent | Set the other program to |
|---|---|---|
| DiRT Rally format | 264 bytes, the "extradata 3" packet, to port 20777 | DiRT Rally 2.0 (in SimHub: that game, UDP port 20777) |
| OutGauge format | 92 bytes, Live for Speed's OutGauge packet, to port 4444 | Live for Speed / OutGauge |
| Gran Turismo 7 format | GT7's own packet (296, 316 or 344 bytes, encrypted as GT7's is), to each program that asks | Gran Turismo 7, with this PC's address as the PlayStation's |

It carries revs, speed, gear, the pedals, steering, sideways and forward acceleration, the shift light and
its revs, fuel, and in a race the lap, lap times and position. In the DiRT Rally format it also carries the
four wheels' speeds (for wheel-slip effects on a haptic pad or shaker) once the port has checked them against
the car's speed: found on Europe 1.00, and the log's `[telemetry] the wheels' speeds are read` line says
whether your version has them. The suspension in that format is an estimate: the game keeps no plain number
for it, so the port takes how the car's body moves up and down over bumps and kerbs (hills left out) and sends
it for all four wheels alike. The game keeps no plain numbers for the car's place on the track or the road
surface, so those stay zero: motion rigs have only the accelerations and that estimate. Nothing is sent outside a
race, in a replay or in B-Spec, and with the setting off nothing is read and no socket is opened.

It goes to this PC unless **Telemetry address** names another address on your network (a second PC, a phone or
tablet with a dashboard app): `192.168.1.20`, or `192.168.1.20:20777` for another port.

The Gran Turismo 7 format works the other way round, as GT7 does: the other program asks for the data
(it sends a small "heartbeat" to UDP port 33739) and the game answers it on its port 33740 for 30 seconds
after each heartbeat, up to four programs at once. In the program, choose Gran Turismo 7 and give this PC's
address as the PlayStation's (`127.0.0.1` on this PC). With **Telemetry address** empty only programs on this PC
are answered; `0.0.0.0` answers programs anywhere on your network (Windows may then ask whether the game
may use the network): addresses of your own networks such as `192.168.x` or `10.x`, and Tailscale's `100.x`.
A program at any other address (a VPN like Hamachi's `25.x`) needs `GT5_TELEMETRY_ANY=1` as well; without it
the log says once that one was not answered. The packet carries what GT5 has: revs, speed, gear, the pedals, boost, oil pressure,
fuel, the shift light and its revs, the handbrake, the lap and lap count, best and last lap times, and the
car's speed in each direction. GT7's other fields (the car's place and rotation, tyre temperatures, the
suspension, the gear ratios, the car's GT7 number) are zero, and fuel shows a full tank when the race uses no
fuel, as GT7 sends it. The layout and its encryption follow what the GT7 community published (MacManley's
gt7-udp and the GTPlanet thread "Overview of GT7 Telemetry Software"); the port's code is its own. Checked
here with a test that decodes the packets as those programs do; not tried with a real GT7 program yet.

| `settings.bat` | Effect |
|---|---|
| `set "GT5_TELEMETRY=dirt"` | Send the DiRT Rally format; `outgauge` for OutGauge; `gt7` for Gran Turismo 7's; unset = off |
| `set "GT5_TELEMETRY_ADDR=192.168.1.20"` | Where to (unset = this PC, the format's usual port); with `gt7`, where to listen: unset = this PC, `0.0.0.0` = every network |
| `set "GT5_TELEMETRY_ANY=1"` | With `gt7`: answer programs at any address, not only those of your own networks (private, link-local, this PC, `100.64.x`-`100.127.x`) |

`logs\play.err` has `[telemetry]` lines: whether the car's data was found in your game version, where it
goes, and the first packet. Lap times and position are not there on the Asian 2.01 game. Not tried with
SimHub or a real device here yet: say in the
[discussions](https://github.com/MormonFTP-hub/gt5-recomp/discussions) what yours shows.

<a id="race-displays"></a>
**Q: Can it show my pedals, how this lap compares with my best, or the cars around me?**

Yes, all off until switched on: launcher > **Game** > **More** > **HUD**, or the Game page of the F1 menu.

- **Pedals and steering**: bottom right, two bars that grow from the middle. Above, the steering to
  the left and right; under it the brake to the left and the accelerator to the right. They show what the
  car got, after the game's own assists and smoothing. The steering bar's end is the most the wheel has
  turned in this race, so turn fully each way once before judging it.
- **Lap time difference**: top centre, this lap against your best whole lap of this drive at the same
  place on the track; green when ahead, amber when behind. It needs one whole lap first (from the line to
  the line, so not the lap of a standing start) and shows from the lap after it. A restart begins again.
- **Radar**: a small view from above, your car in the middle and the cars around it out to the range (20, 30,
  50 or 80 m), each turned the way it points. Three styles: *Standard* (your car red, the others blue, amber
  while one is beside you, rings at half the range and at the range), *Crosshair* (lines crossing at your car,
  faint rings, light grey cars and an orange cone toward any car close beside, behind or ahead of you, stronger
  the closer it is) and *Minimal* (no background, only the cars and a red cone). Left, right, bottom middle,
  top middle (under the game's lap time) or *Custom*, set in percent of the picture from the left and from
  the top; the whole radar always stays on the picture. *Only near other cars* shows it only then.
  `GT5_HUD_RADAR=1` (or `near`), `GT5_HUD_RADAR_STYLE=cross` (or `minimal`), `GT5_HUD_RADAR_RANGE=30`,
  `GT5_HUD_RADAR_POS=right` (`bottom`, `top` or `custom`), `GT5_HUD_RADAR_X=50` and `GT5_HUD_RADAR_Y=30`
  (both set, they win over the position), `GT5_HUD_RADAR_SIZE=140`. Not on the Asian 2.01 game. Cars more
  than about 6 m above or below the road you're on (a bridge) are left out.
- **Sector times** (`GT5_HUD_SECTORS=1`): top left, under the game's position. The lap is cut in three
  by distance, from the length of your last whole lap, so the times start on the lap after one whole lap (a
  restart begins again). Each part shows when you pass its end: green when it is your best for that part in
  this drive, amber when slower; after the line the last lap's three stay lit for five seconds, then grey.
  These are the port's own thirds, not the track's official sectors. Not on the Asian 2.01 game.
- **Drift angle and points** (`GT5_HUD_DRIFT=1`): top centre, under the lap time difference. The angle
  between where the car points and where it goes (grey below 10° or 30 km/h, green, amber past 60°), a bar
  that leans the way the tail is out, the points of the drift going on (angle times speed over its time) and
  your best since the game started. A drift ends one second after the angle drops; a spin (past 100°) loses its
  points. These are the display's own points, not the game's drift trial score. Not on the Asian 2.01 game.
- **Fuel per lap** (`GT5_HUD_FUEL=1`): bottom left, only in a race where the car uses fuel: what is
  left in percent of the tank, what your last whole lap took and about how many laps that is.
- **Spotter** (`GT5_SPOTTER=voice` or `beep`): says "car left", "car right", "three wide" and "clear"
  when a car comes alongside or leaves, from the radar's data (the radar itself can stay off). *Voice* uses
  Windows' own voice, an English one when the PC has one; *Beeps* plays two short beeps on the side the car
  is on and one lower beep for clear. It has its own volume (`GT5_SPOTTER_VOLUME`, 50 % when unset);
  changing either row in the F1 menu plays one call so you can hear it. Linux: beeps only. Not on the Asian
  2.01 game. The log's `[spotter]` lines say what it uses.

The port doesn't read the tyres' wear and temperatures yet: the game keeps them for its own tyre display, and
that has only been traced in Europe 1.00 so far. So there is no tyre piece of the port's own; GT5's own tyre
display shows them and can be moved and sized like the rest ([below](#hud-layout)).

They are drawn by the port over the game's picture, like the F1 menu, and go away with the HUD
([F7](#hide-hud)), in replays and in the menus. Which way is left is taken from your controller the first
time you steer; with a wheel it starts with a guess, so tell us if the steering bar is mirrored.

<a id="game-hud"></a>
**Q: Can I have the round speedometer in every view, or the race display at the edges of a wide screen?**

Yes, in the same places (launcher > **Game** > **More** > **HUD**, or the Game page of the F1 menu). Both change
the game's own display, also while you drive.

- **Speedometer** (`GT5_HUD_METER`): the game shows two round dials in the bumper view and a
  digital row in the cockpit, roof and chase views. *Round dials* (`dials`) or *Digital* (`digital`) picks
  one of them for every view.
- **HUD width** (`GT5_HUD_WIDE`): with a picture wider than 16:9, *Screen edges* (`1`)
  moves the position, the lap, the map, the tyres, the fuel and the speed out to the left edge, and the times,
  the list of drivers, the gear and the rev counter to the right edge. The round dials, the mirror and the
  messages stay in the middle. *Halfway* (`half`) is meant for 32:9. Nothing changes at 16:9, in
  the menus, or in a two-player race on one screen.

<a id="hud-layout"></a>
**Q: Can I move the race display's pieces, make them bigger or smaller, or hide some?**

Yes, one by one: F1 > **Game** > **More** > **Edit HUD** > *Change...* opens the HUD
editor. The picture stays in view with an outline over every piece (the picked one in red) and a small panel
at one side.

- Pick a piece in the panel's list, with L1/R1 (Page Up/Down), or by clicking its outline.
- Move it with the right stick, with *Move* and then the arrows or the d-pad (Enter or Cross stops), or by
  dragging it with the mouse. L2/R2 or Shift moves it faster.
- *Size* (25-300 %, also the mouse wheel over the piece), *Opacity* (0-100 %) and *Shown*.
- *Reset piece* and *Reset all* return to the theme's places.

The pieces, with the names used in theme files: GT5's own `position` (position and lap), `times` (race
and lap times), `drivers` (the list of drivers), `laptime` (the lap time in the middle), `map`,
`dials` (the round dials), `row` (the whole digital row) and its parts `tyres`, `fuel`, `pedals`,
`speed`, `gear` (with the warning lights), `revs`, `boost` and `gbar`, and `messages` (the
wrong-way sign); the port's own `radar`, `inputs` (pedals and steering), `delta` (lap time
difference), `sectors` and `fuelinfo`. The rear-view mirror is part of the 3D picture, not of the
display, and can't be moved. The list of drivers sits inside the times: moving the times moves it too.

GT5's own pieces change on the picture when the race goes on: while the F1 menu is open the game is paused
and may show its pause screen. Their outlines are worked out from the game's places at 16:9, so they are
close, not exact; the course map's has no outline.

**Themes** (launcher > **Game** > **More** > **HUD theme**, or the row of the same name in
F1): *GT5* (the game's own places), *Clean* (no list of drivers, G bar, pedals or boost, a fainter lap time),
*Corner meter* (the round dials and the speed in the bottom right corner), *Photo* (everything hidden but the
wrong-way sign) and *Wide centre* (the side pieces nearer the middle, for a wide screen). Your own changes go
on top of the theme. *Save as a theme* on the Race display screen writes what is on screen to
`GT5\hud\My theme 1.txt` (then 2, 3, ...) and picks it; rename the file as you like and pick it again. A
theme is a small text file you can share, one piece a line, `piece = across, down, size, opacity` or
`piece = hide` (across and down in points of the game's 1920 x 1080 display, + right and down; size and
opacity in percent), for example `dials = 555, 5, 80, 100` or `map = hide`. Pieces it doesn't name stay
where the game has them. The launcher's **Open themes folder** opens `GT5\hud`; **Reset
positions** clears your own places (`GT5_HUD_LAYOUT`).

GT5's own pieces can be moved, sized, faded and hidden on Europe 1.00, 2.11 and 2.17, US 2.11 with Master
Mod, and Asia 1.00 and 2.01; the port's own pieces wherever the F1 menu is (Windows, DirectX 12 and Vulkan).
Linux has no F1 menu: a theme or `GT5_HUD_LAYOUT` in `settings.bat` still moves GT5's own pieces. The
log's `[hud]` lines say what was found.

<a id="colour-look"></a>
**Q: Can I change the colours of the picture?**

Yes: the **Camera** page of the launcher or the F1 menu, where a change shows at once. The rows
besides **Colour look** are under **More** > **Colours**. Nothing is changed until you pick something.

- **Colour look**: Vivid, Warm, Cool, Soft, Black and white, Film, Dramatic, Faded, Vintage or Bleach bypass.
- **Saturation**, **Contrast**, **Brightness** and **Warmth**: four numbers that work on top of the
  look, or on their own. 100 (the first two) and 0 (the last two) are the game's own picture.

It is one pass over the finished picture, so the game's HUD and menus change with it; the F1 menu does
not. It works with DirectX 12 and not together with frame generation; with Vulkan the launcher greys the
rows. Screenshots the game saves itself (Photo Mode) keep the game's own colours. In `settings.bat` the
keys are `GT5_LOOK` (`vivid`, `warm`, `cool`, `soft`, `mono`, `film`, `dramatic`, `faded`, `vintage`, `bleach`),
`GT5_LOOK_COLOUR`, `GT5_LOOK_CONTRAST`, `GT5_LOOK_BRIGHT` and `GT5_LOOK_WARM`.

**Film grain**, **Vignette** and **Sharpen** (Light, Medium, Strong) go with any look. **Colour table**
takes a colour table as photo and video editors make them (3D, up to 64 steps): put the `.cube` file in
the `looks` folder (`GT5\looks`; the launcher's **Add .cube file...** copies one there), pick it, and choose how
much of it to use. In the launcher, **Save look** writes all these rows to a small text file in `GT5\looks` that
you can share; **Saved look** picks one, and while one is picked it decides the colours (a colour table it names
must be in your `looks` folder too). Keys: `GT5_LOOK_GRAIN`, `GT5_LOOK_VIGNETTE`, `GT5_LOOK_SHARPEN`,
`GT5_LOOK_LUT`, `GT5_LOOK_LUT_MIX`, `GT5_LOOK_FILE`.

**Retro pixels** in the same place cuts the finished picture into big square pixels (480, 360, 240
or 144 lines) with fewer colours, like a late-1990s console: `GT5_LOOK_PIXELS`. It is only a look; the game
draws what it drew and does not run faster with it.

<a id="own-music"></a>
**Q: Can the game play my own music?**

Yes, as an option. On a PS3, GT5 could play songs from the console's music library in races and menus;
the port gives it a folder of your files instead.

1. Launcher > **Game** > **More** > **Sound** > **My own music**.
2. Put music in the folder named `music` beside the game (**Open music folder** makes and opens
   it), or name another folder in **Music folder**. Folders inside it are played too.
3. In the game: **Options** > **Sound**. Menus, races and slideshows each have a row there for your own
   music. Press its button to pick the music (on a PS3 that opened the console's music list; the port
   takes the whole folder at once, with no list to pick from), then tick its box. The game keeps both in
   your save. Until this is done the game plays its own music, and the log has no `[music] selected` or
   `[music] saved selection` line.

Files play in name order (`2 - song` before `10 - song`), or mixed with **Shuffle**, and begin
again after the last one. MP3, M4A and AAC, FLAC, OGG, Opus, WAV, WMA and most other kinds FFmpeg reads
work; a file that can't be read is skipped and named in the log. Surround files are mixed down to
stereo.

| In `GT5\settings.bat` | What it does |
|---|---|
| `set "GT5_MUSIC=1"` | Your own music is on (unset = the game is told there is none, as before) |
| `set "GT5_MUSIC_DIR=<folder>"` | The folder, with its full path (unset = `music` beside the game) |
| `set "GT5_MUSIC_SHUFFLE=1"` | Mixed order |
| `set "GT5_MUSIC_MENU_DIR=<folder>"`, `GT5_MUSIC_RACE_DIR`, `GT5_MUSIC_SLIDESHOW_DIR` | A folder for menus, races or slideshows (unset = the music folder) |
| `set "GT5_MUSIC_PRERACE_DIR=<folder>"`, `GT5_MUSIC_POSTRACE_DIR` | A folder for the screens just before or after a race (unset = the menu one) |
| `set "GT5_MUSIC_FINISH_DIR=<folder>"` | Played once your car has finished a race, in B-Spec too (unset = the race music plays on) |
| `set "GT5_MUSIC_NEXT_KEY=PageDown"` | The key that skips to the next song of your own music, in races and menus (unset = F5, `none` = no key; never one of your driving keys). Shift with it goes back to the previous song; `GT5_MUSIC_PREV_KEY` gives that a key of its own. Both are on the launcher's Controls page too, under *Other keys*. A wheel can have a button for the next song and one for the previous: F1 > Controls > Wheel, the last two rows |
| `set "GT5_MUSIC_FINISH_AT=line"` | The finish music starts as your car goes over the finish line: the game's queued race music (about 2.5 seconds) is dropped there (unset: the queued music plays out and the finish music fades in as the results come up) |
| `set "GT5_MUSIC_DEALER_DIR=<folder>"`, `GT5_MUSIC_USEDCAR_DIR`, `GT5_MUSIC_GTAUTO_DIR`, `GT5_MUSIC_TUNING_DIR`, `GT5_MUSIC_REWARD_DIR` | A folder for the new car dealerships, the used car dealership (with the Master Mod also the Online Collector's Dealership), GT Auto, the tuning shop, and the car reward screen (after buying a car or opening a car ticket). Unset = the game's own music there; a folder with no music in it = the menu one. Needs your own music for menus in the game's options. Works with the shop songs of a music mod too, such as the GT5 Sound mod |
| `set "GT5_MUSIC_DEALER_KEEP=1"`, `GT5_MUSIC_USEDCAR_KEEP`, `GT5_MUSIC_GTAUTO_KEEP`, `GT5_MUSIC_TUNING_KEEP`, `GT5_MUSIC_REWARD_KEEP` | The menu music that is playing goes on there instead of that screen's own music, and the same song goes on after it (wins over the folder). At GT Auto, and on the car reward screen reached from the GT Mode menu, it plays on while the game loads that screen; if the load takes longer than usual it can still fade and come back. Only your own music can be kept, not the game's |

**A folder per situation.** Below **Music folder**, menus, races and slideshows can each have a folder of
their own, and so can the screens just before and after a race (the game plays its menu music there) and
the moment your car has finished a race (the race music fades out, then that folder plays in place of the
game's own short finish tune; in B-Spec races, where nobody drives your car, it starts with the game's finish
tune, which it replaces). An empty row
uses the music folder; before and after a race, the menu one. Each plays only where the game's own options
use your own music for that choice: menus for the menus and the screens around a race, races for the race
and its finish. Europe 1.00 and 2.11, and the American 2.11, which has the same code in the same places;
on other releases the menu folder plays everywhere. The log's
`[music] the game starts its music for ...` lines say which folder each one took.

**Sharing a layout.** **Save music layout...**, under the music rows, writes which folder plays where (and the
switches: shuffle, finish music at the line, keep the menu music) to a small text file. It holds folder names
only: no songs and no paths of your PC, so it can be shared. **Load music layout...** reads one: its folders
are set inside your music folder, any that are missing are made (empty: put your own songs in them) and
**My own music** is ticked. A folder outside your music folder is saved by its name only.

Reading and decoding the files was tested on its own with about thirty kinds of file. Players have used
the folders in menus, races and at the finish on Europe 2.11; say in the
[discussions](https://github.com/MormonFTP-hub/gt5-recomp/discussions) how it goes on yours. On Linux the build
needs FFmpeg's libavformat development files (Debian and Ubuntu: `libavformat-dev`, which
`setup.sh --install` adds); without them the option does nothing.

<a id="surround"></a>
**Q: Does it play 5.1 or 7.1 surround sound?**

Launcher > **Game** > **Speakers** (also on the F1 menu's Sound page; it counts from the next start).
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
beside the game, named by date and time (`GT5_2026-12-04_18-30-05.jpg`); nothing is ever overwritten.
Launcher > **Game** > **More** > **Sound** has **Photo folder** just under the music rows to put them elsewhere
(`GT5_PHOTO_DIR`). Not tried in the game yet.

<a id="resolution"></a>
**Q: What resolution does it render at?**

The game runs its own 1080p mode (`PS3_VIDEO_MODE=1080`, the default; Display > **More** > **Game video mode** can pick
its 720p mode, see [Widescreen and ultrawide](#widescreen)) and the picture is drawn at the
launcher's **Resolution**: 720p, 1080p, 1440p, 4K or 5K. A new install starts with your screen's own height when the
graphics card is strong enough for it: 1440p from about a GTX 1660, 4K from about an RTX 4070 or an RX 6800, else
1080p. An install you already had keeps what it has. Higher costs only graphics card time. On a
screen smaller than the picture it is scaled down, which smooths edges further. For slow graphics chips
the list also goes down to 540p, 480p, 360p and 240p: the picture is drawn that small and stretched.

The reflections in the cars' paint have a size of their own, the PS3's is small and looks blocky on a big screen.
Performance > **More** > **Reflection quality** is on **Automatic**: twice that size on a graphics card with 6 GB
or more, and then larger or smaller by how busy the card was in your races. It changes only while a track
loads. **Original**, **2x** and **4x** are fixed (`LD_REFLECTIONS`). **Shadow quality** and **Detail distance** have
an Automatic of the same kind; it's off there unless you choose it.

<a id="vulkan"></a>
**Q: Vulkan instead of DirectX 12?**

Launcher > **Display** > **Renderer**. DirectX 12 is the default and is faster on Windows; Vulkan is what
the Linux build uses. A few settings are DirectX 12 only, and the launcher greys them with Vulkan. Both
renderers are built by default; if Vulkan's parts couldn't be downloaded, the next update retries.
`add_vulkan.ps1` adds Vulkan by hand, `add_vulkan.ps1 -Remove` leaves it out.

<a id="update-dlc"></a>
**Q: My copy has a game update (2.xx). What about DLC and the Master Mod?**

Updates up to 2.17 work. Launcher > **Help** > **Game version and DLC** brings the game to any version
from Sony's servers, and **Help** > **GT5 Master Mod** installs the Master Mod. See
[Game updates](GAME-VERSIONS.md#game-updates), [Game mods](GAME-VERSIONS.md#game-mods) and [DLC](GAME-VERSIONS.md#dlc).

<a id="download"></a>
**Q: Is there a ready-made download?**

No, and there can't be: a built `gt5.exe` contains GT5's code, so sharing it would mean sharing the game.
Please don't ask for builds or share them. The [installer](../README.md#install) builds it for you.

<a id="slow-pc"></a>
**Q: It's slow on my PC or laptop.**

On most PCs the CPU sets the pace, so lower graphics settings rarely help. The launcher's **Performance** page
has what takes work off the CPU (the same rows are in the F1 menu). Its first row, **Detail preset**, sets the
others in one step, and Original puts everything back:

- *Lighter*: simpler cars sooner, plain shadows.
- *Light*: also a simpler track, shorter shadows, no cars in reflections, no spectators.
- *Very light*: also no car shadows, fewer shadow layers, no rain on the glass, reflections redrawn less often,
  720p, half-size textures, the 30 fps game.
- *1999*: the lowest of everything, no mirror, 240p, big pixels.

The parts are under **More** on the same page. In races with many cars,
**Car detail** at 50 % does most: on one 6-core processor a
16-car race went from 19 to 39 fps; it goes down to 10 %. **Track detail** does the same for the track's
own objects, **Shadow distance**, **Shadow layers** and **Lamp shadows** shrink the track's shadow
passes, **Simplest models** draws everything in its simplest form, and **No car shadows** and
**No cars in reflections** leave the cars out of two of the game's passes. **Cars in a race** starts races
with fewer cars (12, 8, 6 or 4; licence tests and missions keep their own), **No rear-view mirror** stops the second drawing of the track for the
cockpit view's mirrors, and **No spectators** and **No rain or dirt on glass** leave those out. **Shadow draw
rate** and **Reflection draw rate** make the game redraw those two extra pictures of the scene less often
(30, 15 or 8 times a second), and **No car interiors** loads the cars without their cockpits. **Texture detail** and the lower **Resolution** steps (down to 240p), both on the Display page,
help a slow graphics chip. There are also
**Less detail on city tracks** (less drawn only while you drive Rome, London, Madrid, Tokyo R246, Côte d'Azur
and Special Stage Route 5), a shorter **Draw distance** for the tracks that set one and a lower **Anisotropic
filtering** for a weak graphics chip; **Original** puts those back too. **Frame rate: 30 fps** (Display page) runs the game at its own 30 frames a second
at full speed and takes about a third of the work off the CPU: a steady 30 instead of a rate that swings
below 60. **Frame generation**, the row under it, can make a picture between each two so the screen shows 60
again (DirectX 12 and Vulkan); **Only in replays** leaves your races as they are. On a laptop, plug it in and set Windows' power mode to
*Best performance* (and the maker's performance mode): a tester's laptop CPU was held at 2.9 GHz instead of
4.2 by its power limit. On a CPU with few cores the race itself keeps real time: when it falls behind, its
thread is put first.

<a id="setup-errors"></a>
**Q: Setup says "venv\Scripts\python.exe is not recognized" or "cannot find analysis\version.json".**

Setup hasn't finished. Run `powershell -ExecutionPolicy Bypass -File setup.ps1` in the install folder (the
one with `setup.ps1`): it lists anything missing and builds once everything is there.

<a id="black-window"></a>
**Q: The window stays black.**

The very first start can stay black for a few minutes while the game prepares itself: wait before closing
it. When the game ends or hangs without a picture, the line next to **Play** in the launcher names the
likely reason when the log shows one (DirectX 12 or Vulkan couldn't start, no graphics driver, a missing
Visual C++ file, an overlay such as RivaTuner or OBS, Windows Security) and offers **Save report**.

The game uses Microsoft's Visual C++ runtime files. Each build puts them beside `gt5.exe` from the compiler's own
copy, so the game starts without Microsoft's Visual C++ Redistributable too; when the launcher still names a missing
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
removed. The launcher then shows one line with a **Make report** button that puts it in a `.zip` for
you to attach; nothing is sent anywhere by itself. A report that ends with `== after` was only a long
stall: the game went on.

<a id="attach-log"></a>
**Q: How do I attach my log? GitHub won't take it.**

Launcher > **Help** > **Save report** (or **Make report** / **Save report** after a crash or a
freeze) makes a `.zip` on the desktop that GitHub accepts, with your user name, PC name and folders removed.
For a graphics problem, say the mode, track and weather too.

<a id="move"></a>
**Q: Can I move the game to another drive?**

Yes. Close the launcher and game, move the whole install folder, and start `GT5Launcher.exe` from the new
place once (it fixes the desktop shortcut). The next update rebuilds the parts that remember the old path.

<a id="shader-cache"></a>
**Q: How do I clear the shader cache?**

Launcher > **Help** > **Clear shader cache**, or `ClearShaders.bat` (close the game first). Shaders are
cached in `GT5\scratch\rsx_shader_cache_v2` (Linux: `GT5/shadercache`) so they're built once. Clearing frees
space; the first visit to each car and track then stutters again. A stale cache can't cause a wrong
picture. Saves and settings are untouched.

<a id="shaders"></a>
**Q: What are "Preparing shaders" and "Asynchronous shader loading"?**

Two ways to keep new shaders from pausing the game.

- **Preparing shaders:** after an update or a setting that changes shaders, the launcher builds the shaders
  your game has used before, in a short step before the game starts (`GT5\logs\prepare.log`). Shaders used
  with other settings are made for the new ones too. Performance > **More** > **Prepare shaders** > **Off**
  skips the step (DirectX 12; Vulkan keeps its own list).
- **Asynchronous shader loading** (Performance > **More**, on by default, DirectX 12): a part whose shader isn't ready is
  drawn with a stand-in until it is, instead of pausing. **Off** waits. Vulkan always works this way.

<a id="units"></a>
**Q: Can power be shown in CV or kW, and torque in kgf-m or Nm?**

Yes: launcher > **Game** > **Power unit** and **Torque unit**, or the Game page of the F1 menu (under Game
language). With *Original* GT5 picks them by its language: HP and ft-lb in American English, BHP and kgf-m in
British English, CV and Nm in Spanish and Italian, CV and kgf-m in Portuguese, kW and Nm in German. GT5's own
Options > Units only shows kilometres or miles.

- **Power unit** (`GT5_UNIT_POWER`): `hp`, `ps`, `cv`, `ch` or `kw`. PS, CV and CH are the same unit (metric
  horsepower) under its German, Spanish / Portuguese / Italian and French names.
- **Torque unit** (`GT5_UNIT_TORQUE`): `ftlb`, `kgfm` or `nm`.

A page that is already open shows the change when you open it again. Weight is always in kg: GT5 has no other unit
for it.

<a id="player-name"></a>
**Q: The game calls me "User". Can I change it?**

Launcher > **Game** > **Player name** (up to 16 characters, from the next start), or
`set "PS3_USER_NAME=Jess"` in `settings.bat`. It changes what GT Life and races show, not your save.
With DLC installed the game shows it as an online name: only letters, digits, `-` and `_` (3 to 16),
starting with a letter, so "Jess K." shows as "JessK"; a name that can't be written that way shows as
"PS3Player".

<a id="trophies"></a>
**Q: Does the game still give trophies?**

Yes. It hands them out as on the console and they are kept on this PC, in `GT5\gamedata\trophies`. Nothing
is sent to PlayStation Network. The launcher's **Play** page says how many you have, and **Trophies...**
lists all of them with their pictures, grades and the day you earned each; hidden ones stay hidden until
you earn them. In the game, **Trophy earned** and the trophy's name show in the top right corner for a few
seconds (`set "GT5_NOTICES=0"` in `settings.bat` for no corner notices). The platinum comes with the last of
the others. Updates never touch them.

<a id="saves"></a>
**Q: Where are my saves? Can I use an RPCS3 save?**

```
GT5\gamedata\dev_hdd0\home\00000001\savedata\BCES00569-GAME     (Europe)
GT5\gamedata\dev_hdd0\home\00000001\savedata\BCUS98114-GAME     (US)
```

Same layout as a PS3 and RPCS3. To bring a save over, close the game, back up the port's folder, and copy
the whole `<title ID>-GAME` folder (and `-BKUP` if there is one) from RPCS3's
`dev_hdd0\home\00000001\savedata`. Copy the folder, not the files in it; the title ID must match your disc.
Updates never touch `GT5\gamedata`.

The pictures of your garage's cars are kept apart from the save, in RPCS3's
`dev_hdd0\game\<title ID>\USRDIR\car`. Copy that `car` folder into `GT5\hdd0\game\<title ID>\USRDIR` as well;
without it your cars show only their maker's badge in car lists.

Use the save with the game version RPCS3 had (RPCS3's game list shows it, for example 02.11). If that is an
update, bring the port to the same version first: Launcher > **Help** > **Game version and DLC**. A save from
a later version does not work fully on 1.00: a 2.11 save loads and shows your progress, cars and credits, but
GT Mode does not respond to the controller or the keyboard (the game says so on screen when it starts). A 2.11
save with the Master Mod is not read at all, and the game's first autosave replaces it with a new game. Keep
your copy from RPCS3, and copy it over again once the port has the same version.

<a id="processor-check"></a>
**Q: The launcher says some processors gave wrong answers. What does that mean?**

The install checks the PC before it builds: every logical processor does the same small jobs (git packing
files, the compiler compiling one file, Python work like the code conversion) while the others are busy too,
and all must give the same answer. One that doesn't is calculating wrongly. On such a PC git says a download
is damaged ("inflate: data stream error", "bad object"), a tool stops with an error that makes no sense, or
the compiler crashes. It happens most on Intel's 13th and 14th generation desktop processors.

The port then keeps off those processors (each with the other half of its core): the install, updates, the
build and the game all run on the rest, and nothing else changes. The check runs again every 30 days, and at
once when git or the compiler fails that way. **Check again** on the launcher's Play page runs it afresh
(under a minute); when they pass, they are used again. `GT5\logs\play.err` names them in a `[cpu]` line, and
`set "GT5_USE_ALL_CPUS=1"` in `settings.bat` lets the game use them anyway. To run the check by hand:
`powershell -ExecutionPolicy Bypass -File pc-check.ps1` in the install folder.

The fault is in the PC, and these usually cure it:

- the newest BIOS for your motherboard (for Intel's 13th and 14th generation it includes Intel's fix),
- the processor maker's default settings: no overclock, no raised power limits or "multi-core enhancement",
  and the memory at its standard speed (XMP or EXPO off, as a test),
- if it stays: the processor maker's warranty (Intel extended it for 13th and 14th generation desktop
  processors because of this fault).

