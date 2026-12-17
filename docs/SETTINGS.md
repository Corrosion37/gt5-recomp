# Switches

Part of the [GT5 Recomp README](../README.md#contents).

<a id="switches"></a>

`play.bat` sets defaults, then reads `GT5\settings.bat` (what the launcher and F1 menu write), so those
settings win. Put your own `set "NAME=value"` lines in `settings.bat`; updates keep them. Most are also in
the launcher.

| Variable | Effect |
|---|---|
| `PS3_VIDEO_MODE=1080` | The game's 1080p mode (default). `720`: its 720p mode, which draws races at the screen's own shape on an ultrawide (launcher: Display > Game's video mode). |
| `LD_RES_TARGET=2160` | Render resolution in lines (launcher: Resolution): `240`, `360`, `480`, `540`, `720`, `1440`, `2160`, `2880`; unset = 1080. |
| `GT5_FSR_UP_VERSION=auto` | AMD FSR anti-aliasing uses the newest version AMD's file offers for the graphics card: FSR 4 on a Radeon RX 6000, 7000 or 9000 with AMD's driver 26.10.1 or newer (launcher and F1 menu: Display > **AMD FSR version** > *FSR 4*, shown while an FSR choice is on). Unset is FSR 3.1. A card without the newer one, or on which it can't start, stays on 3.1; the F1 menu's line under Anti-aliasing and the log's `[fsr]` lines say which one is used. Frame generation is not changed by this. |
| `LD_CONV_FILTER=point` | The game's last copy of the 3D picture to the screen is read sharp instead of smoothed (launcher: Display > **Sharp final picture**). Smoothed is the default, as RPCS3 reads it: read sharp, small bright details such as distant lamp posts or rain drops on the windscreen break into dots and hard squares. With DLSS, FSR or SMAA there is no difference. |
| `LD_A2C=0.5` | Hard edges on fences and tree leaves, as before v0.1.140 (`0`: drawn solid). |
| `LD_REFLECTIONS=2` | The reflections in the cars' paint drawn at 2x (`2`) or 4x (`4`) the PS3's size each way, so they look less blocky on a big screen (launcher and F1 menu: Display > **Car reflections**). Unset is the game's size. DirectX 12 only; with Vulkan the row is greyed. The log's `[refl]` lines say which size is used, and why the game's size is kept if graphics memory runs short. |
| `PAD_BACKGROUND=1` | Pads keep working when another window has focus. |
| `PAD_TRIGGERS=drive` | Triggers as analog throttle and brake while driving (launcher: Triggers). `PAD_TRACE=2` logs what the game reads. |
| `PAD_STICK_DEADZONE=8` | Round stick dead zone in percent (0-30). Try 12-15 for a drifting stick. Below 0 (to -30): no dead zone, and the stick starts at that much as soon as it moves, for a wheel seen as a pad (like the Xbox 360 Wireless Speed Wheel) that turns a long way before the car does. For the Xbox 360 Wireless Speed Wheel a player found `-15` right (`-14` works too). |
| `PAD_STICK_RANGE=100` | How much of a stick's travel reaches full, in percent (30-100). At `50`, half the travel steers to full lock (and the rest stays at full). For a wheel seen as a pad, or a stick you'd rather barely move. Works with any `PAD_STICK_DEADZONE` except `old`. On the Xbox 360 Wireless Speed Wheel a player uses `75`. |
| `PAD_MENU_ALL_PADS=0` | The F1 menu reads only the first controller. |
| `PAD_RUMBLE_GUARD=0` | Don't stop rumble while the F1 menu is open or the game pauses. `PAD_DS_RUMBLE=0`: no rumble on DualSense / DualShock 4. |
| `PAD_RUMBLE_STRENGTH=60` | [Vibration strength](CONTROLS.md#vibration-strength) in percent (0-200, default 100). |
| `PAD_RUMBLE_BOTH=1` | [Vibration on both sides](CONTROLS.md#vibration-both-sides): the right motor follows the left one, the only one GT5 uses. |
| `PAD_CURSOR_CLIP=1` | Keep the mouse in the window while a controller is used. |
| `PS3_KEYS=...` | Your own keys, see [Your own keys](CONTROLS.md#keyboard-keys). |
| `PS3_KEYS_ARROWS=split` | Left/Right push the left stick (full lock at once) instead of the d-pad. `both`: always both. |
| `PS3_KEYS_WITH_PAD=0` | Keyboard off while a pad is connected. |
| `PS3_ESC_CONFIRM=0` | Esc quits without asking. |
| `PS3_WHEEL=off` | Don't look for a wheel. Other wheel settings: [wheels](CONTROLS.md#wheels). |
| `PS3_MOUSE_STEER=1` | [Mouse steering](CONTROLS.md#mouse-steering). |
| `PAD_DS_TRIGGERS=light` | [DualSense trigger resistance](CONTROLS.md#dualsense-triggers) while driving; `strong` for more of it. |
| `PS3_TILT_STEER=1` | [Steering by tilting a DualSense or DualShock 4](CONTROLS.md#tilt-steering). `PS3_TILT_STEER_ANGLE=40`: degrees of tilt for full lock. |
| `PS3_PAD_STEER=1` | [Stick steering without delay](CONTROLS.md#stick-steering). `PS3_PAD_STEER_LOCK=70`: the wheel turns 70 % as far with the stick all the way over. |
| `PS3_COCKPIT_*`, `PS3_OUTSIDE_FOV`, `PS3_CHASE_DIST`, `PS3_CHASE_HEIGHT`, `GT5_ORBIT_CAM` | Camera settings, see [Cockpit view](FAQ.md#cockpit-view). |
| `PS3_ASPECT`, `PS3_WINDOW_SIZE` | Screen shape and window size, see [Widescreen and ultrawide](FAQ.md#widescreen). |
| `PS3_MONITOR=2` | The monitor the game opens on (`DISPLAY2`, as the launcher's Display > Monitor list numbers them); empty = the one the mouse is on. |
| `PS3_USER_NAME=Jess` | Player name instead of "User". |
| `GT5_LAN=1`, `GT5_LAN_IP`, `GT5_LAN_PEERS`, `GT5_LAN_ID`, `GT5_LAN_PASSWORD` | [LAN play](LAN.md#lan-play): on, this PC's address, other PCs' addresses, your name in the room, the shared password. |
| `PS3_MUTE=1` | No sound. |
| `PS3_AUDIO_CHANNELS=6`, `8` | [5.1 or 7.1 sound](FAQ.md#surround) (launcher > Game > Speakers). `AUDIO_SWAP_SIDE_BACK=1` swaps 7.1's side and back pairs. |
| `AUDIO_LEAD_ADAPT=1`, `AUDIO_CONCEAL=1`, `AUDIO_CHAIN_PRIO=2` | Fewer [sound gaps on a busy processor](FAQ.md#sound-gaps). |
| `PS3_CAR_DETAIL=50` | Cars switch to their simpler models at half the game's distance: less work for the processor in races with many cars. `200` = at twice the distance (more detail); 10-400. Also in the F1 menu, Performance page. |
| `PS3_WORLD_DETAIL=50` | The same for the track's own objects (launcher > Detail > Track detail); 10-400. |
| `PS3_SHADOW_DIST=50`, `PS3_SHADOW_CASCADES=1`, `PS3_LIGHT_SHADOWS=0` | On a track: the sun shadow's reach in percent (10-100), at most this many shadow layers (`0` = no sun shadows: the shadow drawing is left out), at most this many lamps casting shadows (launcher > Detail). |
| `PS3_WORLD_ROUGHEST=1` | On a track every model, the cars too, in its simplest form (launcher > Detail > Simplest models). |
| `PS3_RACE_CARS=8` | At most this many cars in a race where the game makes up the opponents (2-16), from the next race; licence tests, missions and other events that name their own cars keep them; not in LAN play (launcher > Detail > Cars in a race). Outside career events on Europe 1.00 and 2.11 only. |
| `PS3_NO_MIRROR=1` | No rear-view mirrors in the cockpit view (Europe 1.00 and 2.11) or the bumper view. The log says `[mirror] the car's rear-view mirrors are left out` and `[mirror] the bumper view's mirror is left out` once each acts. |
| `PS3_NO_CROWD=1`, `PS3_NO_WINDOW_FX=1` | No spectators: the game's own crowd drawing is left out (at Daytona, the waving flags on the stands); the people in the stands are part of the track's model and stay. No rain drops and dirt on the car windows in the cockpit view. |
| `PS3_SHADOW_RATE=4`, `PS3_ENVMAP_RATE=4` | The sun's shadows / the reflections in the cars' paint redrawn at most 60/N times a second (2-8); between redraws the last shadow picture stays, so in a race the shadows of moving cars jump at each redraw and can look like they flicker; for racing leave the shadows at every frame. Reflections: Europe 1.00 and 2.11. |
| `PS3_NO_INTERIOR=1` | Cars enter a race without their cockpit interior (the game's own lighter setting; Europe 1.00 and 2.11, experimental). The log says `[race-cars] car interiors: left out as the cars enter the race` once it is. |
| `GT5_LOBBY_CAR=0` | Turns off the rental car that a LAN room starts with when the save has no current car in GT Mode (on by default; without it such a room ends the game). |
| `GT5_ONEMAKE_FIX=0` | Turns off the One Make fix (on by default). The *One Make Race* box, ticked in an Arcade Single Race, is saved and also handed to Time Trial and Drift Trial, which have no other cars to choose, so they never started. With the fix they start as if the box were unticked; a Single Race keeps its One Make Race. The log says `[one-make]` the first time. Europe 1.00 and 2.11, and North America 2.11 where its code is the same. |
| `GT5_ARRAY_GUARD=0` | Turns off the guard against impossible script list sizes (on by default). With it, a game script that asks for a list of -1 entries gets an empty list instead of closing the game. The log says `[array-guard]` when it acts. Europe 1.00 and 2.11. |
| `PS3_DRAW_DIST=50` | On a track that sets its own far distance: only this percentage of it is drawn (10-100). Experimental; no launcher row. The log's `[carlod] draw distance` line says whether the track has one. |
| `PS3_DETAIL_DIST=200` | For fast PCs: cars and the track keep their detailed models twice as far away (`150`, `200`, `300`; up to 400). Multiplies Car detail and Track detail; the result stays within 10-400 %. Launcher > Detail and F1 > Performance: **Detail distance**. |
| `LD_HDR=1` | HDR output on a screen with Windows HDR switched on, DirectX 12, from the next start (F1 > Display > **HDR**). `LD_HDR_PAPER=200`: how bright white is, in nits (80-500). `LD_HDR_PEAK=1000`: the brightest highlights, in nits (empty: what the screen reports). Only the 3D picture's brightest parts are widened; the HUD and menus stay at the white level (`LD_HDR_HUD=0` widens them too; `LD_HDR_KNEE=60`: widening starts at this percent of white, 30-90). Screenshots and videos stay SDR. Frame generation is not used while HDR is on. The log's `[hdr]` lines say what happened. |
| `LD_AA_VIEW=1` | Test view for the anti-aliasing modes that use motion vectors (DLSS, DLAA, FSR): `1` the motion vectors as colours, `2` the depth (near white, far black, sky purple), `3` where each vector comes from (green: the object's own, blue: the camera, purple: sky), `4` what a car has just uncovered (yellow) and what moves by itself (green), with DLSS. Shown in place of the 3D picture, HUD on top; F8 saves it. Changes at once. |
| `LD_FRAMEGEN=replay` | Frame generation only while a replay is on; in races and menus the game shows its own pictures. Launcher and F1: Display > Frame generation > **Only in replays**. `1` is on everywhere. The log says `[framegen] ... a replay: on` and `no replay: off`. DirectX 12 and Vulkan. |
| `LD_FG_EVEN=0` | Frame generation shows its pictures the way it did before v0.1.235. On by default, the new way shows them at more even distances, which matters most on G-Sync and FreeSync screens. `LD_FG_SPACING=1` writes how far apart the pictures were to the log every 5 seconds (`[fgpace]`). DirectX 12. |
| `LD_FG_ROOM=1` | With frame generation: the port sends the card less work just before a picture is due, so that the card is free to show it on time. For a frame rate number that still jumps in races. It can cost a little speed. Off by default, and not tried on a real G-Sync screen yet. DirectX 12. |
| `LD_AA_UNCOVER=0` | Turns off the fix for faint copies of the car on the road behind it with DLSS or DLAA (on by default, since v0.1.237). `2` uses it with FSR too, which doesn't need it in version 3.1. Changes at once. DirectX 12. |
| `LD_MV_GLASS=0` | Turns off the fix for the cockpit view with DLSS, DLAA or FSR (on by default). With it, the anti-aliasing gets the movement of the road you see through the car's own windows and in its mirrors, not that of the glass. `0` is how it was before. Changes at once; nothing changes with those modes off. |
| `GT5_HUD_METER`, `GT5_HUD_WIDE` | The game's own race display: which speedometer, and its place on a wide screen, see [Race display](FAQ.md#game-hud). |
| `GT5_UNIT_POWER=cv`, `GT5_UNIT_TORQUE=kgfm` | Power in `hp`, `ps`, `cv`, `ch` or `kw`, torque in `ftlb`, `kgfm` or `nm`, instead of the units the game picks by its language, see [Units](FAQ.md#units). |
| `LD_HUD_SCALE=80`, `LD_HUD_SIDES=edges` | Test switches: the race HUD at 50-150 % of its size, each part kept at its corner or edge; on a screen wider than 16:9, `edges` moves the left and right parts out to the screen's edges. Leave it out when `GT5_HUD_WIDE` is on: both would move them. `LD_HUD_PROBE=1` writes what the HUD's draws are to the log (`[hud-probe]`). DirectX 12. |
| `GT5_DETAIL=light` | The step picked in the launcher's Detail list (`lighter`, `light`, `vlight`, `1999`, or `custom` after a change by hand). The launcher and the F1 menu write the step's settings next to it; on its own in `settings.bat` it changes nothing. |
| `LD_TEX_CAP=4096` | How many textures the port keeps ready. Unset: 4096, and up to 8192 while the graphics card has at least 1 GB to spare. DirectX 12. |
| `LD_TEX_DETAIL=half`, `LD_TEX_FILTER=sharp` | Textures of cars and tracks read one (`half`), two (`quarter`) or three (`eighth`) sizes down, and unsmoothed. From the next start. |
| `PS3_CAR_NO_SHADOW=1`, `PS3_CAR_NO_REFLECT=1` | For slow processors: the cars are left out of the shadow pass (they cast no shadow) and out of the reflection pass (other cars don't show in a car's paint and glass). Also in the F1 menu, Performance page. |
| `PS3_CAR_SHADOW_NEAR=<n>`, `PS3_CAR_SHADOW_DIST=<m>` | For slow processors: only your car (the one nearest the camera) and the n nearest others cast shadows (`0` = only yours), and no car further than m metres does. Cars the camera sees come first; a car behind the camera gets a shadow only when places are left over. Unset: every car. Changes at once (F1 menu: **Car shadows**, **Car shadow distance**). |
| `PS3_CAR_SHADOW_ROUGH=1` | For slow processors: the cars' shadows are drawn from their simplest models (F1 menu and launcher: **Simplest cars in shadows**). The shadow's outline is a little coarser; the cars themselves are unchanged. Off by default. |
| `PS3_SHADOW_FAR_RATE=2` | For slow processors: the nearest shadow layer is redrawn every time, each farther layer only every 2nd (`3`, `4`: 3rd, 4th) time and kept in between (**Far shadows redrawn**). Far shadows of moving cars can trail a little. Off by default. |
| `GT5_AUTO_DETAIL=1` | Automatic detail: while you drive, lowers the least noticeable detail when the PC can't keep up and gives it back when it can. Your settings and the frame rate mode are not changed. Off by default. |
| `GT5_SPEED=30` | Frame rate 30: the game draws 30 pictures a second and runs at real speed (its own half rate; changes at once). Launcher: Display > Frame rate; F1: Performance. Needs the half-rate mod (`GT5\mods\half-rate`, there by default); without it, or on a release where its place isn't found, there is no 30. With frame generation on (`LD_FRAMEGEN=1`) the screen shows 60 again, on DirectX 12 and Vulkan (`LD_FRAMEGEN_FILL=0`: no frames made for it). The log says `[frame-rate] 30 fps: the game waits two refreshes a frame (half rate)`. |
| `LD_CPOOL_QUIET=0`, `LD_VERTEX_THREADS=6` | The old behaviour of two things that now follow the CPU: shader compiles at normal priority during a race, and six vertex helper threads on any CPU. |
| `GT5_LOOK_PIXELS=240` | [Old-console picture](FAQ.md#colour-look): big square pixels and fewer colours; `480`, `360`, `240` or `144` lines. Only a look. DirectX 12. |
| `LD_WATCH=1` (or **F9**) | Watch mode for B-Spec and replays: draws every other frame, nothing while minimized, lower priority. Turns on after 10 s without input. |
| `LD_SHADERS=wait` | Asynchronous shader loading off. |
| `LD_ASYNC_SHADERS=0` | Build new shaders one at a time on the graphics thread. |
| `LD_FG_ALWAYS=0` | Frame generation only on 3D scenes (by default on every screen). |
| `RSX_SHADER_CACHE_DIR=<dir>` | Shader cache folder (default `scratch\rsx_shader_cache_v2`). |
| `PS3_TEX_DUMP=1` | Dump every texture to `GT5\textures\dump` for texture packs (DirectX 12 and Vulkan on Windows). See [MODDING.md](../MODDING.md#2-textures-and-hd-texture-packs). |
| `PS3_TEX_REPLACE=0` | Ignore `GT5\textures\replace` (HD texture packs). |
| `GT5_MOD_<NAME>=1` | Turn on a game-code mod from `GT5\mods` ([MODDING.md](../MODDING.md)). |
| `GT5_AUTOPILOT=1` | The [autopilot](FAQ.md#autopilot) on from the start of the game. |
| `GT5_AUTOPILOT_KEY=<key>` | A key that switches the autopilot on and off (none unless set). |
| `GT5_SHOT_KEY=<key>` | The screenshot key instead of F8 (`none`: no key). [More](FAQ.md#screenshots). |
| `GT5_SHOT_DIR=<folder>` | Where screenshots go instead of the `screenshots` folder beside the game. |
| `GT5_DISCORD_APP=<id>` | Shows the game on your Discord profile, with the Application ID of a Discord application of your own. [More](FAQ.md#discord). |
| `GT5_MODS_DUMP=1` | For mod makers: write every file the game loads whole to `GT5\mods_dump`, unpacked, to start a `files` mod from, and list in `GT5\mods_dump\paths.txt` every file of the game it opens ([MODDING.md](../MODDING.md#3-game-code-mods-gt5mods)). `paths` writes only the list. |
| `GT5_MODS_LOG=1` | List each mod file in `play.err` as the game takes it. `2` also lists every path the game looks up. |
| `GT5_MODS_STREAM=1` | A mod's `files` folder also reaches the files the game streams or reads in pieces (models, textures, sounds, scripts), not only the ones it loads whole; still experimental, tried with scripts and a menu pack only ([MODDING.md](../MODDING.md#3-game-code-mods-gt5mods)). |
| `GT5_MODS_FETCH=<path>;<path>` | With `GT5_MODS_DUMP=1`: have the game load these files once at the start, so the dump has them. For files it does not load whole. |
| `GT5_EVENTS_LOG=1` | A line in `play.err` for each event file a mod's `"events"` part changed. |
| `PS3_THREAD_STATS=0` | No `[threads]` line in `play.err` (by default every 5 s: how busy each kind of thread is; a number sets the period). |
| `GCM_DRAIN_STAT=1` | Timing lines every 5 s in `play.err`. |
| `GT5_BENCH=1` | For comparing settings: each time you drive, from the start until the race view goes away (or the next start, or closing the game), one line in `play.err`: `[benchmark] frames rendered: N in S seconds (F fps); slowest 1 %: X fps; longest frame M ms`, then what it covered (driving, a replay after it, the pause screen). Pictures shown, as the `[fps]` line counts them (made frames of frame generation not counted); the pause screen counts too. |
| `GT5_DRAWLESS=1` | For testers; off by default and no faster in a race yet. The car geometry job makes the same vertex block again and again on some screens (the car selection page); `1` keeps blocks by content so the renderer does not convert one twice, `2` does that and compares every reuse, `3` also lets the job itself skip the conversion, `4` is `3` with every skip converted anyway and compared. The log has `[drawless]` lines every 5 seconds with the counts; `DIFFERENT 0` is what they should say. `3` and `4` take 64 MB more memory. |
| `PS3_HANG_S=8` | Seconds without a new picture before a `[HANG]` report (`0` = none). |
| `PS3_FREEZE_REPORT=0`, `PS3_FREEZE_S=12` | No problem report files (`GT5\logs\freeze_*.txt`, `crash_*.txt`); or the seconds without any progress before one is written (3 or more; a load that still reads files or builds shaders gets three times as long). `PS3_FREEZE_SYMBOLS=0` leaves the function names out. |
| `PS3_LOG_ASYNC=0` | Write `play.err` and `play.out` as before, by the thread that prints each line. By default (Windows) they are written by a thread of their own, so a busy or slow drive does not hold the game up; a drive that takes nothing for a long time can cost lines, and `play.err` says how many. |
| `PS3_SLOW_FPS=6` / `PS3_SLOW_S=6` | A `[SLOW]` report below that frame rate for that long (`PS3_SLOW_FPS=0` = none). |
| `PS3_VBLANK_THREAD=0` | Frame timing from the drawing loop instead of its own thread. |
| `GT5_TICK_PRIO=0` | Don't put the race's own thread first when the race falls behind real time on a small CPU (`1` = always first). `GT5_TICK_LOG=1` logs the race clock's speed in `play.err`. |
| `SPURS_SLOT_WAKE=0` | Wake every SPU worker for each job. |
| `GT5_NATIVE_MIXER=0`, `GT5_NATIVE_SND=0`, `GT5_NATIVE_GEO=0` | Use the translated PS3 code instead of native PC code for the sound mixer, reverb/EQ or geometry jobs. `=2` runs both and logs differences. |
| `LD_VX_RUN=0`, `LD_REC_BATCH=0`, `LD_REC_WAKE=0` | Turn off three drawing speed-ups (same result, slower). |
| `LD_VX_ASYNC=1`, `LD_VC_RANGE=1` | Two extra drawing speed-ups, off by default. |

Most speed-ups in the patch can be switched off one by one to rule them out; each is described next to its
`getenv` in the patch.
