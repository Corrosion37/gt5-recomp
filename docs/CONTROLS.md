# Controls and steering wheels

Part of the [GT5 Recomp README](../README.md#contents).

<a id="controls"></a>

DualSense, DualShock 4 (USB or Bluetooth), Xbox and other XInput pads and the keyboard all work, together
or alone. Steering wheels and [mouse steering](#mouse-steering) work too.

**Pad:** the buttons are GT5's own, as on a PS3 pad (Cross / A accelerates, Square / X brakes, R2 / L2
shift); change them in the game's options. The in-game menu's Controls page has:

- **Triggers:** *Throttle and brake* makes the right and left triggers analog throttle and brake while
  driving, with the bumpers shifting. It follows your button assignment in the game. Menus and replays
  keep the PS3 layout.
- **Button symbols:** PlayStation (the game's own), Xbox, Keyboard (your bound keys) or Automatic.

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

If Steam Input or DS4Windows also shows your PlayStation controller as an Xbox pad, that copy is player
1, and the controller itself doesn't become a second player: its presses come together with the copy's.

<a id="keyboard-keys"></a>

## Your own keys

Launcher > **Controls** > **Keyboard keys**: click a row and press a key (Esc cancels), right-click to add
a second key, **×** to clear, **Reset** to start over. Or in `GT5\settings.bat`:

```bat
set "PS3_KEYS=cross:W,square:Space,l2:Q,r2:E,circle:LAlt"
```

`button:key` pairs separated by commas; `cross:W/Up` gives two keys, `l1:none` none. A key you bind stops
doing its old job. On Linux, put `export PS3_KEYS="..."` in `GT5/settings.sh`.

**Other keys**, under them, has the port's own: the settings in the game (F1), the free camera (F6), hiding the
HUD (F7), a screenshot (F8), the next (F5) and previous song (Shift+F5) of your own music, and the autopilot (no
key unless you choose one).

- **Buttons:** `cross` `circle` `square` `triangle` `l1` `r1` `l2` `r2` `l3` `r3` `start` `select`, the d-pad
  `up` `down` `left` `right`, and full stick pushes `lstick_up` `lstick_down` `lstick_left` `lstick_right`
  `rstick_up` `rstick_down` `rstick_left` `rstick_right`.
- **A wheel's buttons:** `wheel_plus` `wheel_minus` `wheel_dial_right` `wheel_dial_left` `wheel_enter`, the
  +, -, dial and Enter of a Driving Force GT. In a race GT5 uses them for the car's settings (traction control,
  ABS, stability management, brake balance and the like). They reach the game only while it sees a Driving
  Force GT: launcher > **Controls** > **Wheel model** > **Driving Force GT** (`PS3_WHEEL_MODEL=dfgt`),
  with a wheel, or with [stick](#stick-steering), [tilt](#tilt-steering) or [mouse steering](#mouse-steering)
  on. No key by default; Windows only.
- **Keys:** `A`-`Z`, `0`-`9`, `F1`-`F24`, `Num0`-`Num9`, `Space` `Enter` `Tab` `Backspace` `CapsLock`
  `LShift` `RShift` `LCtrl` `RCtrl` `LAlt` `RAlt` `Up` `Down` `Left` `Right` `Insert` `Delete` `Home` `End`
  `PageUp` `PageDown` `NumPlus` `NumMinus` `NumMultiply` `NumDivide` `NumDecimal` `Comma` `Period` `Slash`
  `Semicolon` `Apostrophe` `LBracket` `RBracket` `Backslash` `Minus` `Equals` `Grave` `IntlBackslash`
  `Mouse4` `Mouse5`, any case. Esc stays the quit key. Unknown names are skipped with a `[keys]` line in
  `logs\play.err`.

<a id="mouse-steering"></a>

## Mouse steering

Off by default. Turn on *Mouse steering* on the launcher's Controls page (or `PS3_MOUSE_STEER=1`).
In races, move the mouse to steer: **left button throttle, right button brake, middle button straightens
the wheel**. The cursor is hidden and kept in the window while you steer; Alt+Tab frees it. At the menus
the mouse clicks OK (left) and Back (right) and the wheel scrolls (`PS3_MOUSE_MENU=0` turns that off). The
keyboard and pads keep working. The game sees an emulated steering wheel, so a real wheel isn't used at
the same time.

| Setting | Default | What it does |
|---|---|---|
| Mouse sensitivity, `PS3_MOUSE_STEER_SENS` | 100 | Percent (1-1000). At 100, about a 1080p screen's width of movement goes from straight to full lock. Windows' pointer speed doesn't affect it. |
| Mouse auto-centre, `PS3_MOUSE_STEER_CENTER` | off | When the mouse stops, the wheel returns to centre at this percent of full lock per second (the launcher's Slow / Medium / Fast = 50 / 100 / 200). |

<a id="stick-steering"></a>

## Stick steering without delay

GT5 eases a controller's steering in: from straight to full lock takes it a second or more, however fast
the stick moves. A steering wheel it follows at once. Turn on *Direct stick steering* on the
launcher's Controls page (or `PS3_PAD_STEER=1`) and in races the first controller's left stick turns an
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

Off by default, Windows only. Turn on *Tilt steering* on the launcher's Controls page (or
`PS3_TILT_STEER=1`) and in races the first controller steers like a wheel: turn it to the right, and the car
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

*Vibration strength* on the launcher's Controls page (also F1 > Controls, or `PAD_RUMBLE_STRENGTH`) makes the
vibration weaker or stronger on any controller. 100 % is what the game asks for, 0 turns it off, and up to
200 % makes the weak parts stronger; what is already at full strength stays there. It changes at once, so you
can try it while you drive.

<a id="vibration-both-sides"></a>

## Vibration on both sides

GT5 only uses the large motor of a controller, the one on the left. On a controller with one motor in each
side, such as the Xbox 360 Wireless Speed Wheel, the right side therefore stays still. Turn on *Vibration on
both sides* on the launcher's Controls page (or `PAD_RUMBLE_BOTH=1`) and the right motor vibrates as strongly as the
left one. Most controllers have a smaller motor on the right, which feels more like a buzz. Off by default.

<a id="dualsense-haptics"></a>

## DualSense haptics

Off by default, Windows only, a DualSense over Bluetooth only. GT5 asks a controller for one vibration level, which a
DualSense turns into a steady buzz. With *DualSense haptics (Bluetooth)* on the launcher's Controls page (or
`PAD_DS_HAPTICS=1`) the controller plays what the car does instead:

- **Each wheel has its own voice.** The left wheels are felt on the left, the right ones on the right. The front
  wheels are a high buzz, the rear ones a low rumble.
- **Kerbs and bumps** come from that wheel's spring, first at the front, then at the rear.
- **Grip:** a tyre starts to shudder just before it lets go, and harder the further it slides. High: the front pushes
  wide. Low: the rear comes round. A locked wheel beats, a spinning one rises in pitch.
- **Grass, sand and kerbs** are rough under the wheels that are on them.
- **Gear changes** are a knock, **hits** a thud on the side they come from.

A car that rolls quietly is silent. *Vibration strength* makes it weaker or stronger. It is still in menus, while the
race is paused, in replays and while the autopilot drives. Over USB the controller vibrates as before.

<a id="dualsense-triggers"></a>

## DualSense trigger resistance

Off by default, Windows only. *DualSense trigger resistance* on the launcher's Controls page (or
`PAD_DS_TRIGGERS=light` / `strong`) uses the adaptive triggers while you drive. The brake gets harder the
further you press, and the throttle has a little weight. The brake pulses when a tyre locks or ABS works, and
the throttle when the driven wheels spin. It needs throttle and brake on the triggers: *Triggers: Throttle and
brake*, or the same set in the game's own controller settings. The triggers move freely in menus, while the
race is paused and in replays.

<a id="input-profiles"></a>

## Profiles for a wheel or controller

A profile changes one device: which of its buttons gives each PS3 button, which axis steers and which is
each pedal, and how its sticks, pedals or rim respond. Make one on the launcher's Controls page under
**Device profiles**: pick the device, click a row and press the button, tick a row under
*Response* to give it a curve of its own (*Least* and *Most* are `start` and `max` below), then **Save profile**. Nothing changes until you save. The game
reads profiles when it starts; the F1 menu's wheel page shows the one in use. Without a profile everything
works as before.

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
  strength and direction and its rotation, in place of the launcher's rows for every wheel (`PS3_WHEEL_FFB`,
  `PS3_WHEEL_FFB_INVERT`, `PS3_WHEEL_RANGE`). `rumble = 150` (0-200): a controller's vibration strength in
  place of `PAD_RUMBLE_STRENGTH`. The launcher's profile page has them under **Force feedback and vibration**.
  Changing the strength in the F1 menu while you play still works: from then on the F1 value is used.
- The keyboard and `PS3_WHEEL_PEDALS`, `PS3_WHEEL_BUTTONS`, `PS3_WHEEL_STEER` and the F1 wheel page keep
  working; the switches and the F1 rows win over a profile. A line that can't be read is skipped with an
  `[input]` line in `logs\play.err`.

**Sharing a profile:** **Export...** on the profile page saves the profile and copies it to a file of your
choice; **Import...** takes such a file in for the device it names (`device = wheel 046d:c24f`: the model,
never a serial number) and keeps the one you had as a `.bak` file. A wheel's page also has rows for a Driving
Force GT's +, -, dial, Enter and PS buttons; they reach the game only with **Wheel model** set to
**Driving Force GT**.

**A wheel the game doesn't know:** add `set "PS3_INPUT_LEARN=1"` to `GT5\settings.bat`, start the game and
do what the first `[input-learn]` line in `logs\play.err` asks (each button once, each pedal once). After 30
seconds the log has draft profile lines to copy into a file in `GT5\controls`.

<a id="wheels"></a>

## Steering wheels and force feedback

Your PC wheel appears to the game as a Logitech G27 (900°, three pedals, paddles, H-shifter), and the
game's force feedback is played on it through DirectInput. Plug the wheel in before starting the game; it
is found automatically. Players have used a Logitech G923, a Logitech Driving Force Pro, a Thrustmaster
T-GT and a Genius Speed Wheel 3 ([which wheels and pads players have reported](COMPATIBILITY.md#wheels-and-pads)). Buttons and pedals are preset for Logitech G29 / G923 / G920;
Thrustmaster wheels get Thrustmaster's pedal layout. A wheel without a d-pad moves through the menus with
the rim (left / right) and pedals (down / up).

<a id="wheel-window"></a>**Wheel and pedals** (the launcher's Controls page, with the game closed) sets up a
wheel in one place. It lists every game controller Windows sees, with each axis and button moving live.
Press **Set** on a row (steering, throttle, brake, clutch, shifter, handbrake button) and move that part: the
wheel, pedals and shifter may each be on their own USB. **What the game reads** shows each part as the
game will get it, **Test force feedback** gives the wheel a gentle push each way, **Save as profile** keeps
it all in `GT5\controls` to share, and **Undo all** undoes everything done since the window
opened. A profile's rotation or force feedback line counts over the Controls page's rows for that wheel, so
**Save as profile** writes those two only when you picked them in the window (or the profile had them); the
line it shows after saving says what the profile holds. It writes the same settings as the table further down. The first time a wheel is connected and
nothing was set up, the Play page says so once, with a button to this window.

<a id="wheel-models"></a>**Wheels players have used.** None of these was tried by the author; this is what
players reported.

| Wheel | What players reported | Settings that helped |
|---|---|---|
| Logitech G29, G923, G920 | Works | For +, -, the red dial and Enter: **Wheel model** = **Driving Force GT** |
| Logitech G923 (PlayStation, G HUB) | Works; the clutch is found on a slider | None |
| Logitech G27 | Works; a brake stopped working because of a `PS3_WHEEL_PEDALS` line typed by hand | Remove the line (or **Reset** in Wheel and pedals) |
| Logitech Driving Force Pro | Works; hard braking used to drop into neutral | None (no clutch pedal is read on it) |
| Thrustmaster T-GT | Works; force feedback once felt too heavy, and pedals read a little pressed at rest | **Pedal dead zone** 5-10; **Force feedback** |
| Thrustmaster T300 with a TH8A shifter | The shifter didn't work; no report back | The shifter on its own USB: **Shifter** in Wheel and pedals |
| MOZA R5, R16 | Works, with force feedback | None |
| Simagic base with Simagic pedals and shifter | Full throttle dropped to neutral when the clutch wasn't set (the clutch read the throttle's axis) | Each pedal and the shifter set in Wheel and pedals |
| PD HM base with SIMSONN pedals | Works with the pedals on their own USB | Each pedal set in Wheel and pedals (or F1) |
| PXN VD4 with an ODDOR shifter | Works | **Shifter** in Wheel and pedals (or F1) |
| DimSim paddles on their own USB | Works as paddles | **Shifter** in Wheel and pedals: a device with 3 buttons or fewer is paddles |
| Genius Speed Wheel 3 Vibration | Works; throttle and brake share one axis, split by the game | None |
| Xbox 360 Wireless Speed Wheel | Windows sees it as a controller, not a wheel | [Stick steering without delay](#stick-steering), `PAD_STICK_DEADZONE`, `PAD_STICK_RANGE`, [Vibration on both sides](#vibration-both-sides) |

GT5 reads the +, - and Enter buttons, the red dial and the PS button only from a Logitech Driving Force
GT, and the clutch and H-shifter only from a G27. With the wheel shown as a G27 (the default), the + / -
buttons and the dial of a G29 or G923 reach the game only as four extra G27 buttons, not as + / - and a
dial, and Enter and PS not at all. To use them, set **F1** > **Controls** > **Wheel model** (also on
the launcher's Controls page) to **Driving Force GT** (or `set "PS3_WHEEL_MODEL=dfgt"`) and restart the game; the clutch and the H-shifter
then do nothing, as on a real Driving Force GT. Each click of the dial is one step.

The game's menu has the same: **F1** > **Controls** > **Wheel buttons and pedals** (pedals and buttons
on separate USB devices, per-pedal devices, a shifter on its own USB, a reverse button). For a gear, pick its
row and put the shifter in that gear. Otherwise add a line to `GT5\settings.bat`:

| Problem | Fix |
|---|---|
| Wheel not found | `set "PS3_WHEEL=<part of its name>"` or its VID:PID (`play.err` lists every controller in `[wheel] found` lines) |
| Forces push the wrong way | `set "PS3_WHEEL_FFB_INVERT=1"` |
| Forces too strong or weak | `set "PS3_WHEEL_FFB=60"` (percent, 0 = off) |
| A pedal reads a little pressed with your foot off | `set "PS3_WHEEL_PEDAL_DEADZONE=5"` (percent of each pedal's travel read as released, 0-30, default 2; also F1 > Controls > Pedal dead zone) |
| Steering too quick or slow | Set the wheel to 900° in its software, or `set "PS3_WHEEL_RANGE=1080"` |
| Pedals or buttons on their own USB device | `set "PS3_WHEEL_PEDAL_DEVICE=<name>"`, `set "PS3_WHEEL_BUTTON_DEVICE=<name>"`; per pedal: `PS3_WHEEL_THROTTLE_DEVICE`, `PS3_WHEEL_BRAKE_DEVICE`, `PS3_WHEEL_CLUTCH_DEVICE` |
| H-shifter on its own USB device | `set "PS3_WHEEL_SHIFTER_DEVICE=<name>"` (gears 1-6 are its buttons 1-6, reverse its button 7; change them with `PS3_WHEEL_BUTTONS=gear1=..,gearr=..` and the shifter's own numbers) |
| Paddles or a sequential shifter on their own USB device | The same `PS3_WHEEL_SHIFTER_DEVICE=<name>`. A device with 3 buttons or fewer is read as paddles: its button 1 shifts up, its button 2 down. Swap them in F1 (the R1 and L1 rows take a press on it) or with `PS3_WHEEL_BUTTONS=r1=s2,l1=s1` (`s` = a button of that device). `PS3_WHEEL_SHIFTER_PADDLES=1` or `0` sets paddles or H-shifter by hand |
| A pedal does nothing or the wrong thing | `set "PS3_WHEEL_TRACE=1"`, see which axis moves in `play.err`, then e.g. `set "PS3_WHEEL_PEDALS=throttle=Y,brake=RZ,clutch=Z"` (`inv` reverses one: `brake=RZinv`) |
| No clutch pedal | `set "PS3_WHEEL_PEDALS=throttle=Y,brake=RZ,clutch=none"` (usually detected automatically) |
| Throttle and brake on one axis, swapped | `set "PS3_WHEEL_PEDALS=throttle=Yinv"` |
| Buttons wrong or missing | `set "PS3_WHEEL_BUTTONS=cross=1,circle=3,start=10"` with the numbers Windows' `joy.cpl` shows. Names: cross square circle triangle r1 l1 r2 l2 select start r3 l3 gear1..gear6 gearr plus minus dialcw dialccw enter ps up down left right, throttle / brake / clutch to use a button as a pedal, and songnext / songprev for the next and previous song of your own music (enter, ps, and plus, minus and the dial as such, only with `PS3_WHEEL_MODEL=dfgt`) |
| +, -, the red dial or Enter do nothing | `set "PS3_WHEEL_MODEL=dfgt"` (F1 > Controls > Wheel model): the game is shown a Driving Force GT, which has them (no clutch or H-shifter then) |
| No H-shifter, need reverse | `set "PS3_WHEEL_BUTTONS=gearr=6"` (manual gearbox: hold it with a little throttle) |
| Don't use the wheel | `set "PS3_WHEEL=off"` |

If something is wrong, [report it](https://github.com/MormonFTP-hub/gt5-recomp/issues/new?template=2-problem.yml)
with `GT5\logs\play.err`: its `[wheel]` lines show the wheel, its axes and what the game sent.
