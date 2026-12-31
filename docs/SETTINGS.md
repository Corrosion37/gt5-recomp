# Settings

Part of the [GT5 Recomp README](../README.md#contents).

<a id="switches"></a>

The launcher and the F1 menu write `GT5\settings.bat`. Lines of your own (`set "NAME=value"`) go in the same file; updates keep them.
What is changed in the file while the game runs counts at once, or from the next start.
A setting that isn't in the file is chosen for this PC.

<!-- made by GT5/scripts/settings_gen.py -->

## Graphics

| | `settings.bat` | |
|---|---|---|
| Quality |  | Low, Medium, High, Ultra |
| Resolution | `LD_RES_TARGET` | lines, `240` to `4320`; empty: the screen's |
| Upscaling | `LD_AA` | empty Off, `dlaa` DLAA, `dlss_q` DLSS Quality, `dlss_b` DLSS Balanced, `dlss_p` DLSS Performance, `dlss_u` DLSS Ultra Performance, `fsr_aa` FSR Native, `fsr_q` FSR Quality, `fsr_b` FSR Balanced, `fsr_p` FSR Performance, `xess_q` XeSS Quality, `xess_b` XeSS Balanced, `xess_p` XeSS Performance |
| Frame rate | `GT5_SPEED` | `30`, `60`, `120`, ..., `max`; empty: the screen's |
| Frame generation | `LD_FRAMEGEN`, `LD_FRAMEGEN_MULT` | Off: `LD_FRAMEGEN=0`; 2x: `LD_FRAMEGEN=1` `LD_FRAMEGEN_MULT=2`; 3x: `LD_FRAMEGEN=1` `LD_FRAMEGEN_MULT=3`; 4x: `LD_FRAMEGEN=1` `LD_FRAMEGEN_MULT=4` |
| V-sync | `LD_PRESENT_SYNC` | empty On, `0` Off |
| Window | `GT5_LAUNCH_WINDOW` | `borderless` Fullscreen, `windowed` Window |
| Monitor | `PS3_MONITOR` | its number |
| FPS counter | `GT5_OSD` | empty Off, `1` FPS, `2` Details |

## Controls

| | `settings.bat` | |
|---|---|---|
| Controller | `PS3_WHEEL` | empty: a wheel, if there is one; `off`: no wheel; a part of a wheel's name: that one |
| Triggers | `PAD_TRIGGERS` | empty Gears, `drive` Throttle and brake |
| Button symbols | `GT5_BUTTON_SYMBOLS` | empty PlayStation, `xbox` Xbox, `keys` Keyboard |
| Vibration | `PAD_RUMBLE_STRENGTH` | `0` to `200` % |
| Wheel force | `PS3_WHEEL_FFB` | `0` to `100` % |
| Mouse steering | `PS3_MOUSE_STEER` | `1` On, empty Off |
| Tilt steering | `PS3_TILT_STEER` | `1` On, empty Off |

## Game

| | `settings.bat` | |
|---|---|---|
| Player name | `PS3_USER_NAME` | text |
| Volume | `GT5_VOLUME` | `0` to `100` % |
| Music from a folder | `GT5_MUSIC` | `1` On, empty Off |
| Field of view | `PS3_OUTSIDE_FOV` | `-10`, `-5`, empty Original, `5` +5°, `10` +10°, `15` +15°, `20` +20°, `25` +25°, `30` +30°, `40` +40° |
| Chase camera distance | `PS3_CHASE_DIST` | `50`, `60`, `70`, `80`, `90`, empty 100 %, `110`, `125`, `150`, `200` |
| HUD | `GT5_HUD_THEME` | empty Full, `clean` No driver list, `photo` Off |
| Opening movie | `PS3_SKIP_INTRO` | `once` Once, empty Always, `1` Never |
| Units | `GT5_UNIT_POWER`, `GT5_UNIT_SPEED`, `GT5_UNIT_TORQUE` | mph, hp: `GT5_UNIT_SPEED=mph` `GT5_UNIT_POWER=hp` `GT5_UNIT_TORQUE=ftlb`; km/h, kW: `GT5_UNIT_SPEED=kmh` `GT5_UNIT_POWER=kw` `GT5_UNIT_TORQUE=nm`; km/h, PS: `GT5_UNIT_SPEED=kmh` `GT5_UNIT_TORQUE=kgfm`; km/h, PS: `GT5_UNIT_SPEED=kmh` `GT5_UNIT_POWER=ps` `GT5_UNIT_TORQUE=kgfm`; km/h, hp: `GT5_UNIT_SPEED=kmh` `GT5_UNIT_POWER=hp` `GT5_UNIT_TORQUE=ftlb` |
| Language | `PS3_LANG` | `en`, `en-gb`, `ja`, `fr`, `it`, `de`, `es`, ... |

## All settings: Picture

| | `settings.bat` | |
|---|---|---|
| Anti-aliasing | `LD_AA` | empty SMAA, `off` Off |
| Anisotropic filtering | `LD_ANISO` | `1` Off, `2`, `4`, `8`, `16` |
| Textures | `LD_TEX_DETAIL` | `quarter` Low, `half` Medium, empty High |
| HDR | `LD_HDR` | `1` On, empty Off |
| HDR brightness | `LD_HDR_PAPER` | `80` to `500` nits |
| Look | `GT5_LOOK` | empty Original, `vivid` Vivid, `warm` Warm, `cool` Cool, `soft` Soft, `mono` Black and white, `film` Film, `dramatic` Dramatic, `faded` Faded, `vintage` Vintage, `bleach` Bleach bypass, `golden` Golden hour, `night` Night, `teal` Teal and orange, `console` Old console |
| Brightness | `GT5_LOOK_BRIGHT` | `-20` to `20` |
| Contrast | `GT5_LOOK_CONTRAST` | `50` to `150` % |
| Saturation | `GT5_LOOK_COLOUR` | `0` to `200` % |
| Warmth | `GT5_LOOK_WARM` | `-20` to `20` |
| Sharpness | `GT5_LOOK_SHARPEN` | empty Original, `30` +30 %, `60` +60 %, `100` +100 % |
| Sun glare | `PS3_SUN_GLARE` | `0` Off, `25`, `50`, `75`, empty 100 % |

## All settings: Shadows

| | `settings.bat` | |
|---|---|---|
| Shadows | `LD_SHADOWS` | `standard` 1024, `high` 2048, `ultra` 4096 |
| Car shadows | `PS3_CAR_NO_SHADOW` | empty On, `1` Off |
| Scenery shadows | `PS3_TRACK_SHADOWS` | `1` On, `0` Off |
| Headlight shadows | `PS3_LIGHT_SHADOWS` | empty On, `0` Off |

## All settings: Cars

| | `settings.bat` | |
|---|---|---|
| Car detail | `PS3_CAR_DETAIL` | `10`, `20`, `35`, `50`, `70`, empty 100 %, `140`, `200` |
| Car reflections | `LD_REFLECTIONS` | `1` Low, `2` Medium, `4` High, `8` Ultra |
| Mirror | `PS3_NO_MIRROR` | empty On, `1` Off |
| Rain and dirt on glass | `PS3_NO_WINDOW_FX` | empty On, `1` Off |
| Standard car cockpits | `GT5_STD_COCKPIT` | `1` On, empty Off |
| Headlights | `PS3_HEADLIGHTS` | empty Automatic, `1` On, your car, `2` On, all cars |
| Headlight strength | `PS3_HEADLIGHT_POWER` | empty 100 %, `300` 300 %, `600` 600 %, `1000` 1000 % |

## All settings: Track

| | `settings.bat` | |
|---|---|---|
| Track detail | `PS3_WORLD_DETAIL` | `10`, `20`, `35`, `50`, `70`, empty 100 %, `140`, `200` |
| Less detail in cities | `GT5_HEAVY_TRACKS` | empty Off, `1` Low, `2` Medium, `3` High |
| View distance | `PS3_DRAW_DIST` | `25`, `50`, `75`, empty 100 % |
| Spectators | `PS3_NO_CROWD` | empty On, `1` Off |

## All settings: Race

| | `settings.bat` | |
|---|---|---|
| Cars in a race | `PS3_RACE_CARS` | `4`, `6`, `8`, `12`, empty Original |
| Laps in a race | `GT5_RACE_LAPS` | `1`, `3`, `5`, `x0.5` Half, empty Original, `x2` Double |
| Endurance length | `GT5_ENDURANCE` | `30`, `60` 1 h, `120` 2 h, `240` 4 h, empty Original |
| Autopilot | `GT5_AUTOPILOT` | `1` On, empty Off |
| Tyre grip | `GT5_GRIP_COMFORT`, `GT5_GRIP_RACING`, `GT5_GRIP_SPORTS` | `50` to `200`, the same in each |

## All settings: HUD

| | `settings.bat` | |
|---|---|---|
| Speedometer | `GT5_HUD_METER` | empty Original, `dials` Round, `digital` Digital |
| HUD width | `GT5_HUD_WIDE` | empty 16:9, `half` Between, `1` Screen |
| Menu width | `GT5_MENU_FILL` | `0` 16:9, empty Screen |
| Pedals and steering | `GT5_HUD_INPUTS` | `1` On, empty Off |
| Lap time difference | `GT5_HUD_DELTA` | `1` On, empty Off |
| Sector times | `GT5_HUD_SECTORS` | `1` On, empty Off |
| Fuel per lap | `GT5_HUD_FUEL` | `1` On, empty Off |
| Names of overtaken cars | `GT5_HUD_OVERTAKE` | `1` On, empty Off |
| Names in the running order | `GT5_HUD_NAMES` | empty Drivers, `cars` Cars |
| Drift score | `GT5_HUD_DRIFT` | `1` On, empty Off |
| Radar | `GT5_HUD_RADAR` | empty Off, `near` Near cars, `1` On |
| Radar look | `GT5_HUD_RADAR_STYLE` | empty Round, `cross` Crosshair, `minimal` Only cars |
| Radar position | `GT5_HUD_RADAR_POS` | empty Left, `right` Right, `bottom` Bottom, `top` Top |
| Radar size | `GT5_HUD_RADAR_SIZE` | `75`, empty 100 %, `140`, `200`, `300` |
| Radar range | `GT5_HUD_RADAR_RANGE` | `10`, `15`, empty 20 m, `30`, `50`, `80` |

## All settings: Camera

| | `settings.bat` | |
|---|---|---|
| Cockpit field of view | `PS3_COCKPIT_FOV` | `-10`, `-5`, empty Original, `5` +5°, `10` +10°, `15` +15°, `20` +20°, `25` +25°, `30` +30°, `40` +40° |
| Seat position | `PS3_COCKPIT_SEAT` | `-30`, `-20`, `-10`, `-5`, empty Original, `5` +5 cm, `10` +10 cm, `20` +20 cm, `30` +30 cm |
| Seat height | `PS3_COCKPIT_HEIGHT` | `-10`, `-5`, empty Original, `5` +5 cm, `10` +10 cm |
| Head movement | `PS3_COCKPIT_HEAD` | `0` Off, `25`, `50`, `75`, empty 100 % |
| Level horizon | `PS3_COCKPIT_LEVEL` | `1` On, empty Off |
| Steady view | `PS3_COCKPIT_STEADY` | empty Off, `1` Low, `2` Medium, `3` High |
| Look into turns | `PS3_COCKPIT_LOOK` | empty Off, `10`, `20`, `30`, `45`, `60` |
| Chase camera height | `PS3_CHASE_HEIGHT` | `50`, `60`, `70`, `80`, `90`, empty 100 %, `110`, `125`, `150`, `200` |
| Chase camera movement | `PS3_CHASE_MOVE` | empty Normal, `1` Loose, `2` Looser |
| Right stick looks around | `GT5_ORBIT_CAM` | `1` On, empty Off |
| Head tracking | `PS3_HEADTRACK` | empty Off, `1` This PC, `2` Network |
| Free camera | `GT5_FREECAM` | `1` On, empty Off |
| Photo aperture | `GT5_PHOTO_APERTURE` | empty Off, `1.4` f/1.4, `2` f/2, `2.8` f/2.8, `4` f/4, `5.6` f/5.6, `8` f/8, `11` f/11, `16` f/16 |
| Photo shape | `GT5_PHOTO_CROP` | empty Screen, `4:5`, `1:1`, `3:2`, `16:9`, `21:9`, `9:16` |
| Photo border | `GT5_PHOTO_BORDER` | empty Off, `white` White, `black` Black, `gallery` Wide |

## All settings: Sound

| | `settings.bat` | |
|---|---|---|
| Speakers | `PS3_AUDIO_CHANNELS` | empty Stereo, `6` 5.1, `8` 7.1 |
| Sound in the background | `GT5_MUTE_BACKGROUND` | empty On, `1` Off |
| Engines in menus | `GT5_REVS` | `1` On, empty Off |
| Engine volume in menus | `GT5_REVS_VOLUME` | `0` to `100` % |
| Headlights in menus | `GT5_REVS_LIGHTS` | empty On, `0` Off |
| Shuffle music | `GT5_MUSIC_SHUFFLE` | `1` On, empty Off |
| Your music plays | `GT5_MUSIC_NONSTOP` | empty Everywhere, `0` As the game's options say |
| Your music's volume | `GT5_MUSIC_NONSTOP_VOLUME` | `0` to `100` % |
| Song card | `GT5_SONG_CARD` | empty Off, `1` Fades away, `stay` Stays on screen |
| Spotter | `GT5_SPOTTER` | empty Off, `light` Lights, `beep` Notes, `voice` Voice |
| Voice volume | `GT5_SPOTTER_VOLUME` | `0` to `100` % |

## All settings: Wheel

| | `settings.bat` | |
|---|---|---|
| Wheel rotation | `PS3_WHEEL_RANGE` | `270`, `540`, `720`, empty 900°, `1080` |
| Reverse wheel force | `PS3_WHEEL_FFB_INVERT` | `1` On, empty Off |
| Pedal dead zone | `PS3_WHEEL_PEDAL_DEADZONE` | `0` to `30` % |
| Wheel type | `PS3_WHEEL_MODEL` | empty Logitech G27, `dfgt` Driving Force GT |

## All settings: Controller

| | `settings.bat` | |
|---|---|---|
| Long vibration | `GT5_VIBRATION_STEADY` | empty Fades, `1` Stays strong |
| Direct stick steering | `PS3_PAD_STEER` | `1` On, empty Off |
| Stick steering lock | `PS3_PAD_STEER_LOCK` | `10` to `100` % |
| Direct keyboard steering | `PS3_KEYS_STEER` | `1` On, empty Off |
| Keyboard sensitivity | `PS3_KEYS_STEER_SENS` | `50` 50 %, empty 75 %, `100` 100 % |
| Trigger resistance | `PAD_DS_TRIGGERS` | empty Off, `light` Light, `strong` Strong |
| Trigger vibration | `PAD_XB_TRIGGERS` | `1` On, empty Off |
| Detailed vibration | `PAD_DS_HAPTICS` | `1` On, empty Off |
| Tilt for full lock | `PS3_TILT_STEER_ANGLE` | `10` to `120`° |
| Mouse sensitivity | `PS3_MOUSE_STEER_SENS` | `5` to `1000` % |
| Mouse returns to centre | `PS3_MOUSE_STEER_CENTER` | empty Off, `50` Slow, `100` Medium, `200` Fast |
| Keep mouse in window | `PAD_CURSOR_CLIP` | `1` On, empty Off |
| Controller in the background | `PAD_BACKGROUND` | `1` On, empty Off |
| Menu buttons | `GT5_MENU_PAD` | empty Select + Start, `l3r3` L3 + R3, `guide` PS or Xbox button, `off` Off |
| Controller shortcuts | `GT5_PAD_SHORTCUTS` | empty Off, `1` Hold Select |

## All settings: PC

| | `settings.bat` | |
|---|---|---|
| Renderer | `GT5_RENDERER` | empty DirectX 12, `vulkan` Vulkan |
| Fast drawing | `RSX_SCENE` | empty On, `0` Off |
| Country | `PS3_NP_COUNTRY` | empty Automatic, `ae` AE, `ar` AR, `at` AT, `au` AU, `be` BE, `bg` BG, `bh` BH, `br` BR, `ca` CA, `ch` CH, `cl` CL, `co` CO, `cy` CY, `cz` CZ, `de` DE, `dk` DK, `es` ES, `fi` FI, `fr` FR, `gb` GB, `gr` GR, `hk` HK, `hr` HR, `hu` HU, `id` ID, `ie` IE, `il` IL, `in` IN, `is` IS, `it` IT, `jp` JP, `kr` KR, `kw` KW, `lb` LB, `lu` LU, `mc` MC, `mt` MT, `mx` MX, `my` MY, `nl` NL, `no` NO, `nz` NZ, `om` OM, `pe` PE, `ph` PH, `pl` PL, `pt` PT, `qa` QA, `ro` RO, `ru` RU, `sa` SA, `se` SE, `sg` SG, `si` SI, `sk` SK, `th` TH, `tr` TR, `tw` TW, `us` US, `vn` VN, `za` ZA |
| Telemetry | `GT5_TELEMETRY` | empty Off, `dirt` DiRT Rally, `outgauge` OutGauge, `gt7` Gran Turismo 7 |
| Check for updates | `GT5_LAUNCHER_AUTOCHECK` | `1` On, empty Off |
| Play page picture | `GT5_LAUNCHER_PICTURE` | empty Automatic, `own` Custom picture..., `none` Drawing |

## All settings: Mods

| | `settings.bat` | |
|---|---|---|
| Phone dashboard | `GT5_DASHBOARD` | `1` On, empty Off |
| Lap comparison | `GT5_LAP_LINES` | `1` On, empty Off |
| Race engineer | `GT5_ENGINEER` | empty Off, `important` Important, `talkative` Everything |
| Engineer's messages | `GT5_ENGINEER_VOICE` | empty On screen, `voice` Voice, `both` Both |
| Bump strength | `GT5_BUMPS` | empty 100 %, `150` 150 %, `200` 200 %, `300` 300 % |
| Radar with the HUD hidden | `GT5_HUD_RADAR_KEEP` | `1` On, empty Off |
| Rain on any track | `GT5_RAIN` | empty Original, `changing` May rain, `rain` Rain |
| Hard mode | `GT5_HARD_MODE` | empty Off, `1` Hard, `2` Brutal |
| Hardcore career | `GT5_HARDCORE` | `1` On, empty Off |
| PSP cars in Arcade Mode | `GT5_PSP_CARS` | empty 50, `100`, `200`, `400` |
| Race the ghosts | `GT5_GHOST_RACE` | `1` On, empty Off |
| Player card | `GT5_ROOM_CARD` | `1` On, empty Off |
| Party game | `GT5_PARTY` | empty As the host, `off` Off, `tag` Tag, `hide` Hide and seek, `cat` Cat and mouse |
| Split screen opponents | `GT5_SPLIT_BOTS` | empty Off, `2`, `4`, `6`, `8`, `10` |
| Finer raindrops | `GT5_FINE_GLASS` | `1` On, empty Off |
| Dirt on cars | `GT5_CAR_DIRT` | `0` Off, empty Original, `3` 3x, `10` 10x, `30` 30x |
| Dirt limit | `GT5_DIRT_LIMIT` | `25` 25 %, `50` 50 %, empty 100 %, `200` 200 % |
| Scratches | `GT5_CAR_MARKS` | `0` Off, empty Original, `2` More, `3` Many |
| Menu style | `GT5_MENU_STYLE` | empty Original, `bright` Bright, `night` Night, `classic` Classic |
| Highlights | `GT5_HIGHLIGHTS` | `1` On, empty Off |
| Twitch chat votes | `GT5_CHAT` | `1` On, empty Off |
| Twitch channel | `GT5_CHAT_CHANNEL` | text |

## In no menu

| `settings.bat` | Values | |
|---|---|---|
| `GT5_AUTOPILOT_KEY` | text | Key of the autopilot. Not set: none. |
| `GT5_AUTO_DETAIL` | `1` | Lowers detail while the PC can't keep up. |
| `GT5_BACKGROUND` | `1`, `0` | Saves power while another window is in front. Not set: on battery. |
| `GT5_BSPEC_LIGHT` | `1` | B-Spec races at 30 fps. |
| `GT5_CAMERA_PATH` | text | File of the camera path. Not set: camera\path.txt. |
| `GT5_COOL` | `1`, `2`, `3` | Saves power: 1 a little, 2 more, 3 also 30 fps. |
| `GT5_CURSOR_HIDE` | `0` to `60` s | The mouse pointer goes after so many seconds. |
| `GT5_DASHBOARD_PORT` | `1024` to `65535` | The port of the phone dashboard's page. |
| `GT5_DETAIL` | `lighter`, `light`, `vlight`, `1999`, `custom` | The detail step of older versions. Nothing reads it but the automatic quality; Quality takes its place. |
| `GT5_DISCORD_APP` | text | Application ID for the Discord status. |
| `GT5_FREECAM_KEY` | text | Key of the free camera. Not set: F6. |
| `GT5_FSR_UP_VERSION` | `auto` | FSR 4 on graphics cards that have it. |
| `GT5_GRIP_COMFORT` | `50` to `200` % | Grip of the comfort tyres in percent, 50 to 200. Tyre grip in the menus sets all three. |
| `GT5_GRIP_RACING` | `50` to `200` % | The same for the racing tyres. |
| `GT5_GRIP_SPORTS` | `50` to `200` % | The same for the sports tyres. |
| `GT5_HUD_HIDDEN` | `1` | HUD off until the game ends (F7). |
| `GT5_HUD_KEY` | text | Key that hides the HUD. Not set: F7. |
| `GT5_HUD_LAYOUT` | text | Places of the HUD parts, as Move HUD parts writes them. |
| `GT5_HUD_RADAR_X` | `0` to `100` % | Place of the radar with GT5_HUD_RADAR_POS=custom. |
| `GT5_HUD_RADAR_Y` | `0` to `100` % | Place of the radar with GT5_HUD_RADAR_POS=custom. |
| `GT5_LAN` | `1` | LAN play. |
| `GT5_LAN_ID` | text | Your ID in LAN play. |
| `GT5_LAN_IP` | text | This PC's address for LAN play. |
| `GT5_LAN_PASSWORD` | text | Password for LAN play. |
| `GT5_LAN_PEERS` | text | Addresses of the other PCs. |
| `GT5_LAP_POST` | `1` | Laps are written down for a Discord post. |
| `GT5_LAUNCHER_FIRST` | text | What the launcher has done at its first start. |
| `GT5_LAUNCHER_HIDE` | `1` | The launcher goes out of the way while the game runs. |
| `GT5_LAUNCHER_LANG` | `en`, `zh`, `es`, `pt-br`, `fr`, `it`, `de`, `ru` | Another language for the launcher. |
| `GT5_LAUNCHER_MORE` | text | Not used any more. |
| `GT5_LAUNCHER_REV` | text | Which of the launcher's changes to this file are done. |
| `GT5_LAUNCHER_TEST` | `1` | The launcher takes test versions too. |
| `GT5_LOGOS` | `1` | 1: the logos at the start in full. |
| `GT5_LOOK_FILE` | text | A look saved in GT5\looks. |
| `GT5_LOOK_GRAIN` | `30`, `60`, `100` | Film grain. |
| `GT5_LOOK_LUT` | text | A colour table (.cube) in GT5\looks. |
| `GT5_LOOK_LUT_MIX` | `75`, `50`, `25` | Strength of the colour table in percent. |
| `GT5_LOOK_PIXELS` | `480`, `360`, `240`, `144` | The picture in large pixels, so many lines. |
| `GT5_LOOK_VIGNETTE` | `35`, `60`, `100` | Darker corners. |
| `GT5_MENU_FPS` | `30`, `60` | Frame rate in the game's menus. |
| `GT5_MENU_KEY` | text | Key of the F1 menu. |
| `GT5_MENU_LANG` | `en`, `zh`, `es`, `pt-br`, `fr`, `it`, `de`, `ru` | Another language for the F1 menu. |
| `GT5_MENU_MORE` | text | Not used any more. |
| `GT5_MENU_SCALE` | `80`, `125`, `150` | Size of the F1 menu in percent. |
| `GT5_MUSIC_DEALER_DIR` | text | Folder for the new car dealership. |
| `GT5_MUSIC_DEALER_KEEP` | `1` | The menu music goes on in the new car dealership. |
| `GT5_MUSIC_DIR` | text | Folder with your music. |
| `GT5_MUSIC_FINISH_AT` | `line` | line: the finish music starts at the finish line. |
| `GT5_MUSIC_FINISH_DIR` | text | Folder for the finish. |
| `GT5_MUSIC_GTAUTO_DIR` | text | Folder for GT Auto. |
| `GT5_MUSIC_GTAUTO_KEEP` | `1` | The menu music goes on in GT Auto. |
| `GT5_MUSIC_MENU_DIR` | text | Folder for the menus. |
| `GT5_MUSIC_NEXT_KEY` | text | Key of the next song. Not set: F5. |
| `GT5_MUSIC_POSTRACE_DIR` | text | Folder for the time after a race. |
| `GT5_MUSIC_PRERACE_DIR` | text | Folder for the time before a race. |
| `GT5_MUSIC_PREV_KEY` | text | Key of the song before. Not set: none. |
| `GT5_MUSIC_RACE_DIR` | text | Folder for races. |
| `GT5_MUSIC_REWARD_DIR` | text | Folder for the car reward screen. |
| `GT5_MUSIC_REWARD_KEEP` | `1` | The menu music goes on at the car reward screen. |
| `GT5_MUSIC_SLIDESHOW_DIR` | text | Folder for the slideshow. |
| `GT5_MUSIC_TUNING_DIR` | text | Folder for the tuning shop. |
| `GT5_MUSIC_TUNING_KEEP` | `1` | The menu music goes on in the tuning shop. |
| `GT5_MUSIC_USEDCAR_DIR` | text | Folder for the used car dealership. |
| `GT5_MUSIC_USEDCAR_KEEP` | `1` | The menu music goes on in the used car dealership. |
| `GT5_PARTIES` | `1` | Online parties. |
| `GT5_PHOTO_CAPTION` | text | A line of text under photos. |
| `GT5_PHOTO_DIR` | text | Folder for photos. Not set: GT5\photos. |
| `GT5_PHOTO_SAMPLES` | `16`, `32`, `128`, `256` | Pictures a photo with an aperture is made of. Not set: 64. |
| `GT5_PREPARE_SHADERS` | `0` | Shaders are made before the first start. |
| `GT5_RADAR_KEY` | text | Key that switches the radar off and on. Not set: none. |
| `GT5_RADAR_WAS` | text | Written by the radar's key: how the radar comes back on. |
| `GT5_REC_KEY` | text | Key of the video recorder. Not set: none. |
| `GT5_SHOT_KEY` | text | Key of the screenshot. Not set: F8. |
| `GT5_SOUND_ORIGINAL` | text | Cars that keep their own engine sound with a sound mod. |
| `GT5_SPOTTER_KEY` | text | Key that switches the spotter off and on. Not set: none. |
| `GT5_SPOTTER_WAS` | text | Written by the spotter's key: how the spotter comes back on. |
| `GT5_TELEMETRY_ADDR` | text | Address and port the telemetry goes to. Not set: this PC. |
| `GT5_UNIT_POWER` | `hp`, `ps`, `cv`, `ch`, `kw` | hp, ps, cv, ch or kw. |
| `GT5_UNIT_SPEED` | `kmh`, `mph` | kmh or mph. Units in the menus sets all three. |
| `GT5_UNIT_TORQUE` | `ftlb`, `kgfm`, `nm` | ftlb, kgfm or nm. |
| `GT5_UPDATE_NEWS` | text | Not used any more. |
| `GT5_VOICE` | text | Name of the Windows voice for spotter and engineer. Not set: the first one. |
| `LD_AA_PLAIN` | text | The anti-aliasing that comes back when Upscaling is switched off. |
| `LD_CONV_FILTER` | `point` | The finished picture without smoothing. |
| `LD_DLSS_PRESET` | `K`, `M`, `J`, `L` | DLSS model. |
| `LD_DLSS_SCALE` | `33` to `100` % | Size of the picture DLSS works from with LD_AA=dlss_c. |
| `LD_FG_METHOD` | `dlss`, `fsr`, `2` | Who makes the pictures between: NVIDIA's DLSS, AMD's FSR 3, the built-in one (2). Not set: the best one that works. |
| `LD_FILL` | `0` | The picture fills the window without a border. |
| `LD_FRAMEGEN` | `1`, `replay` | Frame generation: on, or only in replays. |
| `LD_FRAMEGEN_FILL` | text | How the built-in frame generation fills holes. |
| `LD_FRAMEGEN_MULT` | `2`, `3`, `4` | Pictures shown for each one drawn. |
| `LD_HDR_PEAK` | `400`, `600`, `1000`, `1500`, `2000`, `4000` | Peak brightness of the HDR screen. Not set: what the screen says. |
| `LD_RES_FILL` | `1`, `0` | Pictures at the window's own size: always, never. Not set: when the PC has time. |
| `LD_RES_FIRST` | text | The launcher's first guess of the resolution. |
| `LD_SHADERS` | `wait` | wait: a picture waits for a new shader instead of leaving the part out. |
| `LD_TEX_FILTER` | `sharp` | Textures without smoothing. |
| `LD_WATCH` | text | Skips drawing of pictures. |
| `LD_WATCH_DRAW` | text | Skips drawing of pictures: how many. |
| `LD_WATCH_PRIORITY` | text | Skips drawing of pictures: priority. |
| `PAD_RUMBLE_BOTH` | `1` | Vibration on both sides of the controller. |
| `PS3_ASPECT` | `auto`, `16:9`, `21:9`, `32:9` | Shape of the picture. auto: the screen's. |
| `PS3_CAR_NO_REFLECT` | `1` | No other cars in car reflections. |
| `PS3_CAR_SHADOW_DIST` | `80`, `50`, `30`, `15` | Car shadows only so many metres away. |
| `PS3_CAR_SHADOW_FADE` | `1`, `2` | How far car shadows end: 1 shrink, 2 fade. |
| `PS3_CAR_SHADOW_NEAR` | `5`, `3`, `1`, `0` | Shadows only for your car and so many nearest ones. |
| `PS3_CAR_SHADOW_ROUGH` | `1` | Car shadows from simpler models. |
| `PS3_DETAIL_DIST` | `auto`, `150`, `200`, `300` | How far cars and track keep their finer models, in percent. |
| `PS3_ENVMAP_RATE` | `2`, `4`, `8` | Car reflections drawn anew only every 2nd, 4th or 8th picture. |
| `PS3_HEADTRACK_PORT` | `1024` to `65535` | Port for head tracking. |
| `PS3_KEYS` | text | The keyboard as a controller, as Keyboard keys writes it. |
| `PS3_NO_INTERIOR` | `1` | Car interiors aren't loaded. |
| `PS3_SHADOW_CASCADES` | `2`, `1`, `0` | Shadow layers. |
| `PS3_SHADOW_DIST` | `10`, `25`, `50`, `75`, `100` | How far the track's and the cars' shadows reach, in per cent. |
| `PS3_SHADOW_FAR_RATE` | `2`, `3`, `4` | Far shadows drawn anew only every 2nd, 3rd or 4th picture. |
| `PS3_SHADOW_RATE` | `2`, `4`, `8` | Shadows drawn anew only every 2nd, 4th or 8th picture. |
| `PS3_SHADOW_REACH` | `sharp`, `long`, `longer2` | How far the sun's shadows reach. |
| `PS3_SPIN_SLEEP` | text | How waiting threads wait. |
| `PS3_TEX_DUMP` | `1` | Saves the game's textures into GT5\textures\dump. |
| `PS3_VIDEO_MODE` | `1080`, `720` | The game's own video mode. |
| `PS3_WHEEL_BRAKE_DEVICE` | text | A brake that is a device of its own. |
| `PS3_WHEEL_BUTTONS` | text | Buttons of the wheel, as its set-up writes them. |
| `PS3_WHEEL_BUTTON_DEVICE` | text | Buttons that are a device of their own. |
| `PS3_WHEEL_CLUTCH_DEVICE` | text | A clutch that is a device of its own. |
| `PS3_WHEEL_PEDALS` | text | Pedals of the wheel, as its set-up writes them. |
| `PS3_WHEEL_PEDAL_DEVICE` | text | Pedals that are a device of their own. |
| `PS3_WHEEL_SHIFTER_DEVICE` | text | A shifter that is a device of its own. |
| `PS3_WHEEL_THROTTLE_DEVICE` | text | A throttle that is a device of its own. |
| `PS3_WINDOW_SIZE` | text | Size of the window, such as 1920x1080. |
| `PS3_WORLD_ROUGHEST` | `1` | Track and cars in their simplest models. |
| `PS3_YIELD_NAP` | text | How long waiting threads sleep. |
| `SPURS_EXTRA_SPUS` | text | More threads for the PS3's helper processors. |

<!-- end -->

## For tests

| `settings.bat` | |
|---|---|
| `AUDIO_CHAIN_PRIO=2` | The sound's work goes first on a [busy processor](FAQ.md#sound-gaps). |
| `AUDIO_CONCEAL=0`, `AUDIO_LEAD_ADAPT=0` | [Late sound](FAQ.md#sound-gaps) is a gap. |
| `GCM_DRAIN_STAT=1` | Timing lines in `play.err`, every 5 s. |
| `GT5_ARRAY_GUARD=0` | No guard against impossible list sizes in the game's scripts. |
| `GT5_BENCH=1` | A line in `play.err` for each drive, to compare settings. |
| `GT5_CAMERA_PATH_SECS=6` | Seconds between two points of a [camera path](FAQ.md#camera-path). |
| `GT5_CARS=1` | [Cars for friends](LAN.md#cars-for-friends). |
| `GT5_CAR_LIST=0` | The game doesn't write its lists of cars and its pictures for the launcher (`GT5\mods\car_*.txt`, `pictures.pak`). |
| `GT5_CPU_LOG=30` | A `[cpu]` line in `play.err` every 30 s. |
| `GT5_DRAWLESS=1` | Leaves out car vertex blocks that are the same as the last. |
| `GT5_EVENTS_LOG=1` | A line for each event file that a mod changed. |
| `GT5_FAST_LOAD=0` | Races load at the game's own pace. |
| `GT5_GAME_30FPS=1` | The screens the game holds at 30 pictures a second stay there. |
| `GT5_HEAVY_TRACK_LIST=rome,c065` | The tracks for `GT5_HEAVY_TRACKS`. |
| `GT5_HIGH_REFLECT=1` | Above 60 pictures a second, reflections are drawn anew for each one. |
| `GT5_LOBBY_CAR=0` | A LAN room has no rental car. |
| `GT5_MENU_CLOCK=0` | Menus count pictures, not time. |
| `GT5_MODEL_FIRST=0`, `SPURS_OPEN_LOOK=0`, `SPURS_SLOT_WAKE=0` | The game's own order of its work. |
| `GT5_MODS_DUMP=1`, `GT5_MODS_FETCH=<path>;<path>` | Writes the files the game loads to `GT5\mods_dump` ([modding](../MODDING.md)). |
| `GT5_MODS_LOG=1` | Lists each mod file as the game takes it; `2`: every file it looks for. |
| `GT5_MODS_STREAM=1` | Mods reach streamed files too. |
| `GT5_MOD_<NAME>=1` | Turns on a mod from `GT5\mods` ([modding](../MODDING.md)). |
| `GT5_NATIVE_GEO=0`, `GT5_NATIVE_MIXER=0`, `GT5_NATIVE_SND=0` | The translated PS3 code for geometry, mixer, sound effects. |
| `GT5_ONEMAKE_FIX=0` | Time Trial and Drift Trial don't start with One Make Race ticked. |
| `GT5_PAD_LATE=0` | The controller is read when the PS3 did, about 5 ms earlier. |
| `GT5_PAGE_SPEED=1` | The fade between two menu pages at the game's speed; up to `4`. |
| `GT5_PHOTO_HOLD=2` | Pictures each lens point is held for in [Photo Mode](FAQ.md#photo-mode), 1 to 8. |
| `GT5_PRESET=deck` | The [Steam Deck](LINUX.md#steam-deck)'s settings on Linux. |
| `GT5_SHOT_DIR=<folder>` | Where screenshots go. |
| `GT5_SMOKE_FULL=0`, `LD_SMOKE_EDGE=0` | Smoke as on a PS3; its outline as on a PS3. |
| `GT5_TELEMETRY_ANY=1` | [Car data](FAQ.md#car-data) for programs at any address. |
| `GT5_TEXPACK_ONLY=world`, `GT5_TEXPACK_SCALE=4`, `GT5_TEXPACK_UPSCALER=esrgan` | What a [texture pack](../MODDING.md#2-textures-and-hd-texture-packs) is made of, and with what. |
| `GT5_TICK_PRIO=0`, `GT5_UNPARK=0` | Windows alone decides which thread runs where. |
| `GT5_UNPACK=0` | Packed files are unpacked the PS3's way. |
| `LD_A2C=0.5` | Hard edges on fences and leaves; `0`: solid. |
| `LD_AA_UNCOVER=0`, `LD_MV_GLASS=0` | Without two corrections for DLSS and FSR: copies behind the car, the road through the windscreen. |
| `LD_AA_VIEW=1` | Shows motion vectors; `2`: depth. |
| `LD_ASYNC_SHADERS=0` | Shaders are made one at a time. |
| `LD_CPOOL_QUIET=0`, `LD_VERTEX_THREADS=6` | Shader threads at normal priority; how many vertex threads. |
| `LD_FG_ALWAYS=0`, `LD_FG_EVEN=0`, `LD_FG_ROOM=0` | Frame generation: 3D scenes only; without even distances; without room kept on the graphics card. |
| `LD_FINER=0`, `LD_RIM=0`, `PS3_SHADOW_STEADY=0` | Without: finer picture on fast cards, soft leaves, steady shadows. |
| `LD_HUD_SCALE=80`, `LD_HUD_SIDES=edges` | The size of the display in a race, and its place on a wide screen. |
| `LD_KNOWN_TEXTS=0`, `PS3RECOMP_VK_KNOWN=0` | Shader texts are written anew. |
| `LD_MATERIALS=0`, `LD_PSO_AHEAD_LATE=0` | No shaders made ahead: from cars and tracks; from the last time. |
| `LD_NAN_SHOW=1` | Broken colours are drawn magenta. |
| `LD_OWN_COMPILER=0`, `LD_OWN_FOLLOW=1` | Shaders by Windows' or glslang's compiler; optimised ones made in races too. |
| `LD_PICK=1` | **F2** writes what was drawn under the mouse. |
| `LD_SCENE_COPY=0` | The last copy of the 3D picture as the game has it. |
| `LD_TEX_CAP=4096` | How many textures are kept. |
| `LD_REC_BATCH=0`, `LD_REC_WAKE=0`, `LD_VC_RANGE=1`, `LD_VX_ASYNC=1`, `LD_VX_RUN=0` | Parts of the drawing's speed. |
| `MSGDIALOG_ANSWER=default` | The PS3's messages answer themselves; `yes`, `no`. |
| `PAD_MENU_ALL_PADS=0` | F1 reads the first controller only. |
| `PAD_DS_RUMBLE=0`, `PAD_RUMBLE_GUARD=0` | No vibration on PlayStation controllers; it goes on in menus. |
| `PAD_STICK_DEADZONE=8`, `PAD_STICK_RANGE=100` | The sticks' dead zone (-30 to 30) and range (30 to 100), in per cent. |
| `PS3_ESC_CONFIRM=0` | Esc quits without asking. |
| `PS3_FREEZE_REPORT=0`, `PS3_FREEZE_S=12`, `PS3_HANG_S=8` | Reports of a standstill: none; after how many seconds. |
| `PS3_KEYS_ARROWS=split` | Left and right are the stick, not the d-pad; `both`. |
| `PS3_KEYS_WITH_PAD=0` | No keyboard while a controller is connected. |
| `PS3_LOG_ASYNC=0`, `PS3_SLOW_FRAMES=0`, `PS3_THREAD_STATS=0` | The log: written at once; without `[hitch]`; without `[threads]`. |
| `PS3_MIRROR_TREES=100` | Metres to which trees show in mirrors. |
| `PS3_MUTE=1` | No sound. |
| `PS3_SLOW_FPS=6`, `PS3_SLOW_S=6` | A `[SLOW]` report below that many pictures a second for so many seconds. |
| `PS3_TEX_REPLACE=0`, `PS3_TEX_UPLOAD_MB=16` | No texture packs; how many MB of them load for each picture. |
| `PS3_VBLANK_THREAD=0` | The screen's clock runs in the drawing thread. |
| `RSX_SHADER_CACHE_DIR=<folder>` | Where shaders are kept. |
| `SPURS_NATIVE_WORK=0`, `SPURS_PROBE_PACE=0`, `SPU_SN_ONCE=0` | Without three savings in the PS3's job system. |

The rest is described beside its `getenv` in the patch.

<a id="automatic"></a>

## What the PC decides

Resolution, shadows, reflections, detail distance and anisotropic filtering follow the graphics card where nothing is set. They change
only while a track loads, after at least 45 seconds of racing. The log says what was chosen and why (`[auto] a track loads:`).
`GT5\scratch\measured_pc.txt` holds what was measured; without it, it starts over.
