# What needs a tester

Part of the [GT5 Recomp README](../README.md#contents).

These settings are off until you turn them on. They were not tried in a race here, and no player has said how they went yet.
[STATUS.md](../STATUS.md#opt-in) lists more of them, with what players have confirmed so far. If you try one, say how it went in
the Workshop Discord's #gt5-test-reports
or in the [discussions](https://github.com/MormonFTP-hub/gt5-recomp/discussions), and add your logs: launcher >
**?** > **Save report** makes one `.zip` on the desktop, with your user name, PC name and folders
removed. The lines named below are in `GT5\logs\play.err`.

The rows are in the launcher's **Settings** and in the F1 menu, most of them under **All settings**. The rest are lines for
`GT5\settings.bat`, as `set "NAME=value"`. Rows your game version doesn't have aren't there.

## For slow PCs

Race once with the setting and once without, and say what the frame rate was at the start of the race. A log
from one of the 2.xx releases is as welcome as one from 1.00.

| What | Turn on | Send |
|---|---|---|
| Car shadows for your car and the nearest ones | `PS3_CAR_SHADOW_NEAR`, `PS3_CAR_SHADOW_DIST`; `GT5_CARSHADOW_PROBE=1` adds a line a second | the `[carshadow]` lines |
| Simple car shadows | `PS3_CAR_SHADOW_ROUGH=1` | the `[carlod]` lines; whether the cars' shadows look wrong |
| Far shadows drawn less often | `PS3_SHADOW_FAR_RATE=2`, `3` or `4` | the `[envshadow] far shadow layers` lines; whether far shadows trail |
| Automatic detail | `GT5_AUTO_DETAIL=1` | the `[gov]` lines: one per step and one per race |
| 30 fps in B-Spec | `GT5_BSPEC_LIGHT=1`, then a B-Spec race, and the lap after one of your own races | the `[bspec-light]` lines; whether it ever came on while you were driving |
| Power saving | `GT5_COOL=1`, `2` or `3`, then a race and some time in the menus; for a before-and-after, the same race once with it off and `GT5_CPU_LOG=30` | the `[cool]`, `[idle]`, `[background]` and `[cpu]` lines; the processor's temperature and the frame rate with and without it |
| Menus at 30 fps | `GT5_MENU_FPS=30`, then menus, a race's pause screen and a LAN room | the `[idle]` lines; whether a menu, a loading screen or a video ever felt slow |
| Less work in the background | `GT5_BACKGROUND=1`, then another window in front for more than 10 s | the `[background]` lines; whether the sound stayed right |
| No sun shadows | `PS3_SHADOW_CASCADES=0` | the `[envshadow] sun shadows off` line |
| No mirror in the bumper view | Cars > **Mirror** Off, then race in the bumper view | the `[mirror]` lines |

## Picture

| What | Turn on | Send |
|---|---|---|
| HDR | Windows HDR on, then Picture > **HDR**, DirectX 12 | the `[hdr]` lines; a photo of the screen if it looks wrong (screenshots stay as they were) |
| Intel XeSS (v1.2.0) | Graphics > **Upscaling** > **XeSS Quality**, best on an Intel Arc card, DirectX 12 | the `[upscale]` lines; whether the picture is right (here it ran on an NVIDIA card only) |
| Fast drawing (v1.2.0) | on by default; PC > **Fast drawing** Off for the old way | the frame rate with and without at the same place, and whether anything flickers or is missing: Photo Mode, split screen and 2.17 weren't looked at |
| A frame limiter outside the game (NVIDIA's, RTSS) (v1.2.0) | the limiter, a few frames below your screen's rate | the `[pace]` lines; whether it feels even |
| Frame rate above 60, on any renderer | Graphics > **Frame rate**, frame generation off, a race and its replay | the `[high-rate]` lines; whether cars, wheels, shadows and the camera move evenly, and whether anything runs too fast |
| Frame rate 30 with frame generation, on Vulkan | PC > **Renderer** Vulkan, **Frame rate** 30, **Frame generation** 2x | the `[frame-rate]` and `[framegen]` lines; whether it looks like 60 |
| Texture packs on Vulkan | a pack in `GT5\textures\replace`, PC > **Renderer** Vulkan | the `[texpack]` lines; a photo from the game's Photo Mode |

## Sound

| What | Turn on | Send |
|---|---|---|
| 5.1 or 7.1 speakers | Sound > **Speakers** | the `[audio]` lines; which speaker plays what. If side and back are the wrong way round on 7.1, try `AUDIO_SWAP_SIDE_BACK=1` and say so |
| Fewer sound gaps on a busy processor | on by default; `AUDIO_LEAD_ADAPT=0` and `AUDIO_CONCEAL=0` for the old way | the `[audio] late ...` line of each minute, with and without |

## Controls

| What | Turn on | Send |
|---|---|---|
| A wheel that stops answering mid-race ([#34](https://github.com/MormonFTP-hub/gt5-recomp/issues/34)) | Controls > **Wheel** > More > **Reconnect a frozen wheel** | the `[input]` and `[wheel]` lines of the race where it stopped |
| The launcher with a controller | a controller, and no mouse | what didn't work, with a photo or screenshot |
| Looking around with the right stick in the bumper, cockpit and roof views | Camera > **Right stick looks around** | the `[orbit]` lines |

## Playing together and videos

| What | Turn on | Send |
|---|---|---|
| Online parties between two PCs through the relay | Online > **Parties** | **Save report** from both PCs |
| A replay as a video file | F1 > All > PC > **Record video** in a replay | the `[rec]` lines and the `ffmpeg.log` in the video's folder |

## Cars from a PSP

| What | Turn on | Send |
|---|---|---|
| Cars from a PSP (v1.2.0) | a real PSP by USB, then in the game Options > Miscellaneous > **PSP™ System** ([how](MODS-AND-SAVES.md#psp-garage)) | the `[psp]` lines; which cars came over |

## Tools

All in the launcher under **Save** > **Profiles** > **Edit save**; each keeps the save it replaces.

| What | Turn on | Send |
|---|---|---|
| Licences on a 2.xx save | **Licences** | whether GT Mode gave the prize cars and the licence menu shows the results |
| B-Spec driver names on a 2.xx save | **Drivers** | whether the new name shows under My Drivers in B-Spec |
| Cars and gifts on a real save | **Cars** | what the game did with the coupon or the removed car |
| The installer on a Japanese or Chinese Windows | `GT5-Installer.bat` | `GT5\logs\install.log` (it is in **Save report**) |

## Linux and the Steam Deck

On Linux the switches go in `GT5/settings.sh` as `export NAME=value` lines.

| What | Turn on | Send |
|---|---|---|
| The Detail settings and the features that change the game's code | `bash setup.sh` | `GT5/logs/play.err` from a race |
| The Steam Deck settings | `deck` at the end of the launch options (`... GT5/play.sh deck`) | `GT5/logs/play.err` from a race |
| Full screen, and a screen wider than 16:9 | nothing: both are on | whether the picture fills the screen; `GT5/logs/play.err` if not |

Fixes that are on for everyone and still wait for a player's word are marked "to be confirmed by players" in
[CHANGELOG.md](../CHANGELOG.md).
