# Controls and steering wheels

Part of the [GT5 Recomp README](../README.md#contents).

<a id="controls"></a>

DualSense, DualShock 4 (USB or Bluetooth), Xbox and other XInput pads and the keyboard all work, together
or alone. Steering wheels and [mouse steering](#mouse-steering) work too.

**Pad:** the buttons are GT5's own, as on a PS3 pad (Cross / A accelerates, Square / X brakes, R2 / L2
shift); change them in the game's options, or under **Settings** > **All settings** > **Controller** > **Controller buttons**.
**Settings** > **Controls**, in the launcher and the F1 menu, has:

- **Triggers:** *Throttle and brake* makes the right and left triggers analog throttle and brake while
  driving, with the bumpers shifting. It follows your button assignment in the game. Menus and replays
  keep the PS3 layout.
- **Button symbols:** PlayStation (the game's own), Xbox or Keyboard (your bound keys).

**Keyboard defaults:** Z = Cross, X = Circle, A = Square, S = Triangle, Q / W = L1 / R1, 1 / 2 = L2 / R2,
arrow keys = d-pad, Enter = Start, Tab = Select. Esc quits after asking (`PS3_ESC_CONFIRM=0` quits at once).

| Button | GT5's default action | Default key |
|---|---|---|
| Cross | Accelerate (OK in menus) | Z |
| Square | Brake | A |
| R2 / L2 | Shift up / down | 2 / 1 |
| Circle | Handbrake (Back in menus) | X |
| Triangle | Reverse | S |
| L1 | Look back | Q |
| R1 | Headlights (flash, high/low beam) | W |
| L3 / R3 | Horn / Wipers | none |
| Select / Start | Change view / Pause | Tab / Enter |
| D-pad up | Ghost | Up |
| D-pad left / right | Steering | Left / Right |
| Right stick up / down | Accelerate / Brake | none |

The actions are GT5's own setting (**Options > Hardware > Change Button Assignments**). Left View, Right
View and the separate light controls have no button by default: assign them to a free button there
(d-pad down, left stick up/down, right stick left/right), then bind a key to that button.

<a id="two-players"></a>

## Two players

Arcade's **2P Split Screen** takes player 2 from a second controller. Up to four controllers work, of
any kind. The first one is player 1. On Windows a further PlayStation controller becomes the next free
player when you press a button on it (not Share / Create, and not a trigger alone). It keeps that
player while it is connected, and gets the same one back if it is unplugged and plugged in again.

**Split screen opponents** puts 2 to 10 more cars into the race, chosen to suit player 1's. They start in front of you. Turned on
for the first time, it needs a restart.

If Steam Input or DS4Windows also shows your PlayStation controller as an Xbox pad, that copy is player
1, and the controller itself doesn't become a second player: its presses come together with the copy's.

<a id="keyboard-keys"></a>

## Your own keys

**Settings** > **Controls** > **Keyboard keys**: choose a row and press a key. Or in `GT5\settings.bat`:

```bat
set "PS3_KEYS=cross:W,square:Space,l2:Q,r2:E,circle:LAlt"
```

`button:key` pairs separated by commas; `cross:W/Up` gives two keys, `l1:none` none. A key you bind stops
doing its old job. On Linux, put `export PS3_KEYS="..."` in `GT5/settings.sh`.

The port's own keys are there too: the settings in the game (F1), the free camera (F6), hiding the
HUD (F7), a screenshot (F8), the next song (F5) and the previous song (Shift+F5, your own music only). The radar, the
spotter and the autopilot have no key unless you choose one.

- **Buttons:** `cross` `circle` `square` `triangle` `l1` `r1` `l2` `r2` `l3` `r3` `start` `select`, the d-pad
  `up` `down` `left` `right`, and full stick pushes `lstick_up` `lstick_down` `lstick_left` `lstick_right`
  `rstick_up` `rstick_down` `rstick_left` `rstick_right`.
- **A wheel's buttons:** `wheel_plus` `wheel_minus` `wheel_dial_right` `wheel_dial_left` `wheel_enter`, the
  +, -, dial and Enter of a Driving Force GT. In a race GT5 uses them for the car's settings (traction control,
  ABS, stability management, brake balance and the like). They reach the game only while it sees a Driving
  Force GT (`PS3_WHEEL_MODEL=dfgt`, the row **Wheel type** with a wheel),
  with a wheel, or with [stick](#stick-steering), [tilt](#tilt-steering) or [mouse steering](#mouse-steering)
  on. No key by default.
- **Keys:** `A`-`Z`, `0`-`9`, `F1`-`F24`, `Num0`-`Num9`, `Space` `Enter` `Tab` `Backspace` `CapsLock`
  `LShift` `RShift` `LCtrl` `RCtrl` `LAlt` `RAlt` `Up` `Down` `Left` `Right` `Insert` `Delete` `Home` `End`
  `PageUp` `PageDown` `NumPlus` `NumMinus` `NumMultiply` `NumDivide` `NumDecimal` `Comma` `Period` `Slash`
  `Semicolon` `Apostrophe` `LBracket` `RBracket` `Backslash` `Minus` `Equals` `Grave` `IntlBackslash`
  `Mouse4` `Mouse5`, any case. Esc stays the quit key. Unknown names are skipped with a `[keys]` line in
  `logs\play.err`.

<a id="controller-shortcuts"></a>

## Shortcuts on the controller

**Settings** > **All settings** > Controller > **Controller shortcuts** (`GT5_PAD_SHORTCUTS=1`): hold Select and press
a button. Held a moment longer, Select shows the list on the screen.

| With Select | | Word |
|---|---|---|
| D-pad left, right | Previous song, next song | `songprev`, `songnext` |
| D-pad up, down | Headlight strength | `lightsup`, `lightsdown` |
| Triangle | Free camera | `freecam` |
| Circle | HUD off and on | `hud` |
| L1 | Radar | `radar` |
| R1 | Screenshot | `screenshot` |
| R3 | Record video | `record` |

A short press of Select alone still changes the view, once you let go.

Other buttons: `button:word` pairs in `GT5\settings.bat`, with the words above, `spotter`, `autopilot` or `none`. What you
don't list stays as it is.

```bat
set "GT5_PAD_SHORTCUTS=r3:none,l3:autopilot"
```

A wheel has its own buttons for the songs: **Settings** > **Controls** > **Wheel**.

<a id="mouse-steering"></a>

## Mouse steering

**Settings** > **Controls** > **Mouse steering** (`PS3_MOUSE_STEER=1`).
In races, move the mouse to steer: **left button throttle, right button brake, middle button straightens
the wheel**. The cursor is hidden and kept in the window while you steer; Alt+Tab frees it. At the menus
the mouse clicks OK (left) and Back (right) and the wheel scrolls (`PS3_MOUSE_MENU=0` turns that off). The
keyboard and pads keep working. The game sees an emulated steering wheel, so a real wheel isn't used at
the same time.

| Setting | Default | What it does |
|---|---|---|
| Mouse sensitivity, `PS3_MOUSE_STEER_SENS` | 100 | Percent (1-1000). At 100, about a 1080p screen's width of movement goes from straight to full lock. Windows' pointer speed doesn't affect it. |
| Mouse returns to centre, `PS3_MOUSE_STEER_CENTER` | off | When the mouse stops, the wheel returns to centre at this percent of full lock per second (Slow, Medium, Fast = 50, 100, 200). |

<a id="stick-steering"></a>

## Stick steering without delay

GT5 eases a controller's steering in: from straight to full lock takes it a second or more, however fast
the stick moves. A steering wheel it follows at once. Turn on **Direct stick steering** (**Settings** > **All settings** >
**Controller**, `PS3_PAD_STEER=1`) and in races the first controller's left stick turns an
emulated wheel instead, so the car steers as fast as the stick moves. The stick's dead zone and range
(`PAD_STICK_DEADZONE`, `PAD_STICK_RANGE`) still apply, and throttle, brake and the buttons work as before
(`PAD_TRIGGERS=drive` puts analog throttle and brake on the triggers). At the menus and on the pause screen
the stick works as it always did. Mouse steering wins when both are on, and a real wheel isn't used at the
same time. The controller vibrates as it does without the setting.

| Setting | Default | What it does |
|---|---|---|
| Stick steering lock, `PS3_PAD_STEER_LOCK` | 100 | Percent (10-100): how far the wheel turns with the stick pushed all the way. Lower is gentler, but never reaches full lock. |

A wheel that Windows sees as a controller, such as the Xbox 360 Wireless Speed Wheel, steers through these
settings too. A player's settings for that wheel, for karts, road cars and race cars alike
([#86](https://github.com/MormonFTP-hub/gt5-recomp/issues/86)): `PS3_PAD_STEER=1`, `PS3_PAD_STEER_LOCK=35`
(at 30 it did not reach full left and right), `PAD_STICK_DEADZONE=1`, `PAD_STICK_RANGE=70`.

<a id="tilt-steering"></a>

## Steering by tilting a DualSense or DualShock 4

**Settings** > **Controls** > **Tilt steering** (`PS3_TILT_STEER=1`; the row is there while such a controller is connected).
In races the first controller steers like a wheel: turn it to the right, and the car
goes right. It turns the same emulated wheel as [stick steering](#stick-steering), so the car follows at once
and *Stick steering lock* applies too. The left stick still steers, added to the tilt. USB and Bluetooth both
work. It also works with Steam Input or DS4Windows, as long as the port can still see the controller itself
(DS4Windows' *Hide DS4 Controller* stops that).

| Setting | Default | What it does |
|---|---|---|
| Tilt for full lock, `PS3_TILT_STEER_ANGLE` | 40 | Degrees (10-120): how far to tilt for full steering. Higher is gentler. Near the middle the steering is gentler than further out. |
| `PS3_TILT_STEER_INVERT=1` | off | The other way round, for a controller that reports its tilt mirrored. |

<a id="vibration-strength"></a>

## Vibration strength

**Settings** > **Controls** > **Vibration** (`PAD_RUMBLE_STRENGTH`) makes the
vibration weaker or stronger on any controller. 100 % is what the game asks for, 0 turns it off, and up to
200 % makes the weak parts stronger; what is already at full strength stays there. It changes at once, so you
can try it while you drive.

<a id="long-vibration"></a>

## Long vibration

When a car vibrates hard for more than five seconds without a pause of half a second, GT5 turns the vibration down to
an eighth, collisions included. It is strong again after a pause or on a kerb. With **Settings** > **All settings** >
**Controller** > **Long vibration** (`GT5_VIBRATION_STEADY=1`) on **Stays strong** it is never turned down.

<a id="vibration-both-sides"></a>

## Vibration on both sides

GT5 only uses the large motor of a controller, the one on the left. On a controller with one motor in each
side, such as the Xbox 360 Wireless Speed Wheel, the right side therefore stays still. With
`set "PAD_RUMBLE_BOTH=1"` in `settings.bat` the right motor vibrates as strongly as the
left one. Most controllers have a smaller motor on the right, which feels more like a buzz.

<a id="detailed-vibration"></a>

## Detailed vibration

GT5 asks a controller for one vibration level, on its large motor only. With **Settings** > **All settings** >
**Controller** > **Detailed vibration** (`PAD_DS_HAPTICS=1`) the controller plays what the car does instead, on both
motors:

- **Right motor, the light one: the front wheels.** Bumps, kerbs and grass under them, and a front that pushes wide.
- **Left motor, the heavy one: the rear wheels.** The same, and a rear that comes round.
- **Kerbs** are separate beats, quicker the faster you drive. **Grass and sand** are an uneven rumble.
- **A locked wheel** stutters. **Gear changes** are a knock on the right, **hits** a thud on the left.

A car that rolls quietly is still. **Vibration** makes it weaker or stronger. Nothing vibrates in menus, while the race
is paused, in replays and while the autopilot drives. In split screen only player 1's controller does this.

<a id="dualsense-haptics"></a>

### A DualSense over Bluetooth

On Windows, a DualSense over Bluetooth plays more than two motors can:

- **Each wheel has its own voice.** The left wheels are felt on the left, the right ones on the right. The front
  wheels are a high buzz, the rear ones a low rumble.
- **Kerbs and bumps** come from that wheel's spring, first at the front, then at the rear.
- **Grip:** a tyre starts to shudder just before it lets go, and harder the further it slides. A locked wheel beats, a
  spinning one rises in pitch.
- **Hits** are felt on the side they come from.

Over USB it uses its two motors.

<a id="dualsense-triggers"></a>

## DualSense trigger resistance

**Settings** > **All settings** > **Controller** > **Trigger resistance** (`PAD_DS_TRIGGERS=light` or `strong`, Windows) uses the adaptive triggers while you drive. The brake gets harder the
further you press, and the throttle has a little weight. The brake pulses when a tyre locks or ABS works, and
the throttle when the driven wheels spin. It needs throttle and brake on the triggers: *Triggers: Throttle and
brake*, or the same set in the game's own controller settings. The triggers move freely in menus, while the
race is paused and in replays.

<a id="xbox-triggers"></a>

## Xbox trigger vibration

The triggers of an Xbox One or Series controller have motors of their own. With **Settings** > **All settings** > **Controller** >
**Trigger vibration** (`PAD_XB_TRIGGERS=1`, Windows) the brake trigger beats when a tyre locks or ABS works, and the throttle trigger
hums when the driven wheels spin. **Vibration** makes it weaker or stronger. It needs throttle and brake on the triggers and one
Xbox controller.

<a id="input-profiles"></a>

## Profiles for a wheel or controller

A profile changes one device: which of its buttons gives each PS3 button, which axis steers and which is
each pedal, and how its sticks, pedals or rim respond. The launcher makes one: **Settings** > **Controls** > **Wheel** for a
wheel, **All settings** > **Controller** > **Controller buttons** for a controller.

Profiles are small text files in `GT5\controls` that you can share. A wheel's:

```
device = wheel 046d:c24f
name = My G29
throttle = rz
brake = y inverted
button cross = 3
button l2 = none
curve brake = deadzone 5 end 10 linearity 1.5 max 100
watch = reopen
```

- `device = wheel` or `device = pad` alone is for every wheel or every controller; with `vid:pid` it is for
  that model only, and a model's own profile wins.
- Wheel buttons are the wheel's own numbers (`s2`: button 2 of a separate shifter, `none`: no button); a
  controller's are PS3 names (`button cross = circle` gives Cross from the Circle button).
- `curve <steer|throttle|brake|clutch|left stick|right stick|left trigger|right trigger>`: `deadzone` and
  `end` in percent of the travel, `linearity` (above 1 gentler at first), `start` (the least a stick or the
  rim gives once it moves), `max` (the most it gives).
- `watch = reopen`: a wheel whose reading stops changing for 20 seconds in a race is closed and opened again.
- `ffb = 60` (0-100), `ffb invert = yes` and `range = 900` (90-3600 degrees): this wheel's force feedback
  strength and direction and its rotation, in place of the rows for every wheel (`PS3_WHEEL_FFB`,
  `PS3_WHEEL_FFB_INVERT`, `PS3_WHEEL_RANGE`). `rumble = 150` (0-200): a controller's vibration strength in
  place of `PAD_RUMBLE_STRENGTH`.
  Changing the strength in the F1 menu while you play still works: from then on the F1 value is used.
- The keyboard and `PS3_WHEEL_PEDALS`, `PS3_WHEEL_BUTTONS`, `PS3_WHEEL_STEER` and the F1 wheel page keep
  working; the switches and the F1 rows win over a profile. A line that can't be read is skipped with an
  `[input]` line in `logs\play.err`.

**Sharing a profile:** **Export** in the wheel's or the controller's window writes it to a file of your
choice; **Import** takes such a file in for the device it names (`device = wheel 046d:c24f`: the model,
never a serial number) and keeps the one you had as a `.bak` file.

**A wheel the game doesn't know:** add `set "PS3_INPUT_LEARN=1"` to `GT5\settings.bat`, start the game and
do what the first `[input-learn]` line in `logs\play.err` asks (each button once, each pedal once). After 30
seconds the log has draft profile lines to copy into a file in `GT5\controls`.

<a id="wheels"></a>

## Steering wheels and force feedback

Your PC wheel appears to the game as a Logitech G27 (900°, three pedals, paddles, H-shifter), and the
game's force feedback is played on it through DirectInput ([on Linux](LINUX.md#linux-wheels) through the system's own
drivers). Plug the wheel in before starting the game; it
is found automatically. Players have used a Logitech G923, a Logitech Driving Force Pro, a Thrustmaster
T-GT and a Genius Speed Wheel 3 ([which wheels and pads players have reported](COMPATIBILITY.md#wheels-and-pads)). Buttons and pedals are preset for Logitech G29 / G923 / G920;
Thrustmaster wheels get Thrustmaster's pedal layout. A wheel without a d-pad moves through the menus with
the rim (left / right) and pedals (down / up).

<a id="wheel-window"></a>**Settings** > **Controls** > **Wheel** sets up a wheel in one place, in the launcher with the game closed or
in the F1 menu. Press **Set** on a row and move that part: the wheel, pedals and shifter may each be on their own USB.
**Test** in the launcher gives the wheel a gentle push each way.

<a id="wheel-models"></a>**Wheels players have used.** None of these was tried by the author; this is what
players reported.

| Wheel | What players reported | Settings that helped |
|---|---|---|
| Logitech G29, G923, G920 | Works | For +, -, the red dial and Enter: **Wheel type** = **Driving Force GT** |
| Logitech G923 (PlayStation, G HUB) | Works; the clutch is found on a slider | None |
| Logitech G27 | Works; a brake stopped working because of a `PS3_WHEEL_PEDALS` line typed by hand | Remove the line (or **Reset** in the Wheel window) |
| Logitech Driving Force Pro | Works; hard braking used to drop into neutral | None (no clutch pedal is read on it) |
| Thrustmaster T-GT | Works; force feedback once felt too heavy, and pedals read a little pressed at rest | **Pedal dead zone** 5-10; **Wheel force** |
| Thrustmaster T300 with a TH8A shifter | The shifter didn't work; no report back | The shifter on its own USB: **Shifter** in the Wheel window |
| MOZA R5, R16 | Works, with force feedback | None |
| Simagic base with Simagic pedals and shifter | Full throttle dropped to neutral when the clutch wasn't set (the clutch read the throttle's axis) | Each pedal and the shifter set in the Wheel window |
| PD HM base with SIMSONN pedals | Works with the pedals on their own USB | Each pedal set in the Wheel window |
| PXN VD4 with an ODDOR shifter | Works | **Shifter** in the Wheel window |
| DimSim paddles on their own USB | Works as paddles | **Shifter** in the Wheel window: a device with 3 buttons or fewer is paddles |
| Genius Speed Wheel 3 Vibration | Works; throttle and brake share one axis, split by the game | None |
| Xbox 360 Wireless Speed Wheel | Windows sees it as a controller, not a wheel | [Stick steering without delay](#stick-steering), `PAD_STICK_DEADZONE`, `PAD_STICK_RANGE`, [Vibration on both sides](#vibration-both-sides) |

GT5 reads the +, - and Enter buttons, the red dial and the PS button only from a Logitech Driving Force
GT, and the clutch and H-shifter only from a G27. With the wheel shown as a G27 (the default), the + / -
buttons and the dial of a G29 or G923 reach the game only as four extra G27 buttons, not as + / - and a
dial, and Enter and PS not at all. To use them, set **Settings** > **All settings** > **Wheel** > **Wheel type** to
**Driving Force GT** (`PS3_WHEEL_MODEL=dfgt`); the clutch and the H-shifter
then do nothing, as on a real Driving Force GT. Each click of the dial is one step.

Everything can also be set by a line in `GT5\settings.bat`:

| Problem | Fix |
|---|---|
| Wheel not found | `set "PS3_WHEEL=<part of its name>"` or its VID:PID (`play.err` lists every controller in `[wheel] found` lines) |
| Forces push the wrong way | `set "PS3_WHEEL_FFB_INVERT=1"`. While the car stands, a steering force that drives the rim the wrong way is noticed and turned round until you quit; the log says so. `set "PS3_WHEEL_GUARD=0"` turns that off |
| Forces too strong or weak | `set "PS3_WHEEL_FFB=60"` (percent, 0 = off) |
| A pedal reads a little pressed with your foot off | `set "PS3_WHEEL_PEDAL_DEADZONE=5"` (percent of each pedal's travel read as released, 0-30, default 2) |
| Steering too quick or slow | Set the wheel to 900° in its software, or `set "PS3_WHEEL_RANGE=1080"` |
| Pedals or buttons on their own USB device | `set "PS3_WHEEL_PEDAL_DEVICE=<name>"`, `set "PS3_WHEEL_BUTTON_DEVICE=<name>"`; per pedal: `PS3_WHEEL_THROTTLE_DEVICE`, `PS3_WHEEL_BRAKE_DEVICE`, `PS3_WHEEL_CLUTCH_DEVICE` |
| H-shifter on its own USB device | `set "PS3_WHEEL_SHIFTER_DEVICE=<name>"` (gears 1-6 are its buttons 1-6, reverse its button 7; change them with `PS3_WHEEL_BUTTONS=gear1=..,gearr=..` and the shifter's own numbers) |
| Paddles or a sequential shifter on their own USB device | The same `PS3_WHEEL_SHIFTER_DEVICE=<name>`. A device with 3 buttons or fewer is read as paddles: its button 1 shifts up, its button 2 down. Swap them in the Wheel window or with `PS3_WHEEL_BUTTONS=r1=s2,l1=s1` (`s` = a button of that device). `PS3_WHEEL_SHIFTER_PADDLES=1` or `0` sets paddles or H-shifter by hand |
| A pedal does nothing or the wrong thing | `set "PS3_WHEEL_TRACE=1"`, see which axis moves in `play.err`, then e.g. `set "PS3_WHEEL_PEDALS=throttle=Y,brake=RZ,clutch=Z"` (`inv` reverses one: `brake=RZinv`) |
| No clutch pedal | `set "PS3_WHEEL_PEDALS=throttle=Y,brake=RZ,clutch=none"` (usually detected automatically) |
| Throttle and brake on one axis, swapped | `set "PS3_WHEEL_PEDALS=throttle=Yinv"` |
| Buttons wrong or missing | `set "PS3_WHEEL_BUTTONS=cross=1,circle=3,start=10"` with the numbers Windows' `joy.cpl` shows. Names: cross square circle triangle r1 l1 r2 l2 select start r3 l3 gear1..gear6 gearr plus minus dialcw dialccw enter ps up down left right, throttle / brake / clutch to use a button as a pedal, and songnext / songprev for the next and previous song of your own music (enter, ps, and plus, minus and the dial as such, only with `PS3_WHEEL_MODEL=dfgt`) |
| +, -, the red dial or Enter do nothing | `set "PS3_WHEEL_MODEL=dfgt"`: the game is shown a Driving Force GT, which has them (no clutch or H-shifter then) |
| No H-shifter, need reverse | `set "PS3_WHEEL_BUTTONS=gearr=6"` (manual gearbox: hold it with a little throttle) |
| Don't use the wheel | `set "PS3_WHEEL=off"` |

If something is wrong, [report it](https://github.com/MormonFTP-hub/gt5-recomp/issues/new?template=2-problem.yml)
with `GT5\logs\play.err`: its `[wheel]` lines show the wheel, its axes and what the game sent.
