# What needs a tester

Part of the [GT5 Recomp README](../README.md#contents).

These settings came in up to v0.1.221 and are off until you turn them on. They were not tried in a race here,
and no player has said how they went yet. The things added in v0.1.248, all off until you switch them on and none
of them run in a game here, are listed in [STATUS.md](../STATUS.md#opt-in), with what players have confirmed so
far. If you try one, say how it went in the Workshop Discord's #gt5-test-reports
or in the [discussions](https://github.com/MormonFTP-hub/gt5-recomp/discussions), and add your logs: launcher >
**Help** > **Save report** makes one `.zip` on the desktop, with your user name, PC name and folders
removed. The lines named below are in `GT5\logs\play.err`.

Most settings are rows in the launcher or the F1 menu. The others go in `GT5\settings.bat` as `set "NAME=value"`
lines. Your game version may not have all of them: [STATUS.md](../STATUS.md#releases) and the launcher's
**Help** > **Game version and DLC** > **Features...** say which.

## For slow PCs

Race once with the setting and once without, and say what the frame rate was at the start of the race. A log
from one of the 2.xx releases is as welcome as one from 1.00.

| What | Turn on | Send |
|---|---|---|
| Car shadows for your car and the nearest ones | Performance > **More** > **Car shadows**, **Car shadow distance** (`PS3_CAR_SHADOW_NEAR`, `PS3_CAR_SHADOW_DIST`); `GT5_CARSHADOW_PROBE=1` adds a line a second | the `[carshadow]` lines |
| Simple car shadows | Performance > **More** > **Simple car shadows** (`PS3_CAR_SHADOW_ROUGH=1`) | the `[carlod]` lines; whether the cars' shadows look wrong |
| Far shadow draw rate | Performance > **More** > **Far shadow draw rate** (`PS3_SHADOW_FAR_RATE=2`, `3` or `4`) | the `[envshadow] far shadow layers` lines; whether far shadows trail |
| Automatic detail | Performance > **Automatic detail** (`GT5_AUTO_DETAIL=1`) | the `[gov]` lines: one per step and one per race |
| 30 fps in B-Spec | Performance > **More** > **30 fps in B-Spec** (`GT5_BSPEC_LIGHT=1`), then a B-Spec race, and the lap after one of your own races | the `[bspec-light]` lines; whether it ever came on while you were driving |
| Power saving | Performance > **Power saving** 1, 2 or 3 (`GT5_COOL`), then a race and some time in the menus; for a before-and-after, the same race once with it off and `GT5_CPU_LOG=30` in `settings.bat` | the `[cool]`, `[idle]`, `[background]` and `[cpu]` lines; the processor's temperature and the frame rate with and without it |
| Menus at 30 fps | Performance > **More** > **Menu frame rate** 30 fps (`GT5_MENU_FPS=30`), then menus, a race's pause screen and a LAN room | the `[idle]` lines; whether a menu, a loading screen or a video ever felt slow |
| Background power saving | Performance > **More** > **Background power saving** (`GT5_BACKGROUND=1`), then another window in front for more than 10 s | the `[background]` lines; whether the sound stayed right |
| Suggest settings | Performance > **Suggest settings**, before and after one race | what it suggested, and whether the next race ran better (the `tune:` lines in `GT5\logs\launcher.log`) |
| Shadow layers: Off | Performance > **More** > **Shadow layers** > Off (`PS3_SHADOW_CASCADES=0`) | the `[envshadow] sun shadows off` line |
| No rear-view mirror in the bumper view | Performance > **More** > **No rear-view mirror** (`PS3_NO_MIRROR=1`), then race in the bumper view | the `[mirror]` lines |

## Picture

| What | Turn on | Send |
|---|---|---|
| HDR | Windows HDR on, then F1 > **Display** > **HDR** (`LD_HDR=1`), DirectX 12 | the `[hdr]` lines; a photo of the screen if it looks wrong (screenshots stay as they were) |
| Detail distance | Performance > **More** > **Detail distance**: Original (as it comes), Automatic, 150, 200 or 300 (`PS3_DETAIL_DIST`) | the frame rate with and without it; with Automatic, the `[extra-detail]` lines of `play.err` |
| Frame rate above 60, on any renderer | Display > **Frame rate** 120, 144 or **Match the screen**, frame generation off, a race and its replay | the `[high-rate]` lines; whether cars, wheels, shadows and the camera move evenly, and whether anything runs too fast |
| Frame rate 30 with frame generation, on Vulkan | Display > **Renderer** Vulkan, **Frame rate** 30, **Frame generation** on | the `[frame-rate]` and `[framegen]` lines; whether it looks like 60 |
| Texture packs on Vulkan | a pack in `GT5\textures\replace`, Display > **Renderer** Vulkan | the `[texpack]` lines; a photo from the game's Photo Mode |

## Sound

| What | Turn on | Send |
|---|---|---|
| 5.1 or 7.1 speakers | Game > **Speakers** (`PS3_AUDIO_CHANNELS=6` or `8`) | the `[audio]` lines; which speaker plays what. If side and back are the wrong way round on 7.1, try `AUDIO_SWAP_SIDE_BACK=1` and say so |
| Fewer sound gaps on a busy processor | on by default; `AUDIO_LEAD_ADAPT=0` and `AUDIO_CONCEAL=0` for the old way | the `[audio] late ...` line of each minute, with and without |

## Controls

| What | Turn on | Send |
|---|---|---|
| A profile for a real wheel | Controls > **Device profiles**, then **Save profile** | the `[input]` and `[wheel]` lines |
| A wheel that stops answering mid-race ([#34](https://github.com/MormonFTP-hub/gt5-recomp/issues/34)) | the same profile with its reconnect box ticked (`watch = reopen` in the file) | the `[input]` and `[wheel]` lines of the race where it stopped |
| The launcher with a controller, and its big-screen layout | a controller in the launcher; **F11** or **Play** > **More** > **Big-screen layout** | what didn't work, with a photo or screenshot |
| Looking around with the right stick in the bumper, cockpit and roof views | Camera > **Free look** (`GT5_ORBIT_CAM=1`) | the `[orbit]` lines |

## Playing together and videos

| What | Turn on | Send |
|---|---|---|
| Online parties between two PCs through the relay | **LAN play** > **Online parties (test)** | **Save report** from both PCs |
| A replay as a video file | `GT5_REC_KEY=F10`, then F10 in a replay (DirectX 12) | the `[rec]` lines and the `ffmpeg.log` in the video's folder |

## Tools

| What | Turn on | Send |
|---|---|---|
| Licences on a 2.xx save | Game > More > Save tools > **Licences...** (it keeps the save it replaces) | whether GT Mode gave the prize cars and the licence menu shows the results |
| B-Spec driver names on a 2.xx save | Game > More > Save tools > **B-Spec drivers...** (it keeps the save it replaces) | whether the new name shows under My Drivers in B-Spec |
| Garage and gifts on a real save | Game > More > Save tools > **Garage and gifts...** (it keeps the save it replaces) | what the game did with the coupon or the removed car |
| The installer on a Japanese or Chinese Windows | `GT5-Installer.bat` | `GT5\logs\install.log` (it is in **Make report**) |

## Linux and the Steam Deck

On Linux the switches go in `GT5/settings.sh` as `export NAME=value` lines.

| What | Turn on | Send |
|---|---|---|
| The Detail settings and the features that change the game's code | `bash setup.sh` (in every build since v0.1.272) | `GT5/logs/play.err` from a race |
| The Steam Deck preset | `deck` at the end of the launch options (`... GT5/play.sh deck`) | `GT5/logs/play.err` from a race |

Fixes that are on for everyone and still wait for a player's word are marked "to be confirmed by players" in
[CHANGELOG.md](../CHANGELOG.md).
