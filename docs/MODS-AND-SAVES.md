# Mods and saves

Part of the [GT5 Recomp README](../README.md#contents).

<a id="mods"></a>
## The mods

Each is a card on the launcher's **Mods** page. All are off until you switch them on.

<!-- list of mods: made by GT5/scripts/mods_table.py --write; do not edit by hand -->

**Career**

- **Race maker:** Your own races, in the game's menus
- **Seasonal Events:** The online events, back and offline
- **Rivals:** Beat twelve drivers, win their cars
- **One-car run:** Ten wins in a row with one car
- **Collections:** 33 garage goals, each with a prize
- **Traffic:** A Nürburgring lap through slow cars
- **Hard mode:** Opponents push harder in faster cars
- **Hardcore career:** ABS only, no restarts, no selling
- **Event editor:** Prizes, opponents and rules
- **Shuffled career:** Every event in a new place
- **New Game+:** Start over and keep your garage
- **Race length:** Shorter or longer, with fewer cars

**Cars**

- **Car editor:** Power, weight, gears and price
- **Engine swaps:** Any car's engine in any other car
- **Livery editor:** Paint numbers, stripes and shapes on cars
- **Original engine sounds:** Pick cars that keep their old sound
- **PSP cars:** Drive your PSP cars in GT Mode
- **Standard car cockpits:** A real cabin for 250 standard cars
- **Headlights:** On whenever you like, and brighter
- **Tyre grip:** More grip, or much less

**Driving**

- **Radar:** See the cars around you
- **Spotter:** Lights show who is beside you
- **Race engineer:** Fuel, tyres, gaps and laps to go
- **Race the ghosts:** Seven ghost laps drive along with you
- **Lap comparison:** See where you win or lose time
- **HUD extras:** Pedals, lap difference, sectors and fuel
- **Drift score:** Angle and points on any track
- **Rain anywhere:** Drops and less grip on dry tracks
- **Stronger bumps:** Feel kerbs, bumps and hits more
- **Detailed vibration:** Feel front and rear wheels, gears and hits
- **Autopilot:** The AI drives your car
- **Head tracking:** Look around by turning your head
- **Telemetry:** For dashboards, shakers and motion seats

**Look and sound**

- **HD textures:** Sharper textures, made on this PC
- **Custom pictures:** Your photos in the game's menus
- **Finer raindrops:** Sharp drops on the windscreen
- **Dirt and scratches:** Choose how fast cars get dirty
- **Menu style:** Bright, night or classic game menus
- **Colours:** Vivid, warm, film, black and white
- **Free camera:** Fly anywhere in races and replays
- **Photo tools:** Blur, borders and picture shapes
- **HUD layout:** Drag every part where you want it
- **Your music:** Songs from your own folders

**Together**

- **Online parties:** Race with others over the internet
- **LAN races:** Several PCs in one home
- **Player card:** Your picture, flag and levels in rooms
- **Party games:** Tag, hide and seek, cat and mouse
- **Split screen opponents:** Up to ten more cars for two
- **Pink slips:** The winner takes the other's car
- **Shared ghosts:** Send your best lap as a code

**Extras**

- **GT5 Master Mod:** The community's big mod for GT5
- **Save sync:** One career on all your PCs
- **Phone dashboard:** Revs, gear and laps on your phone
- **Add to Steam:** Start it from Steam, pictures included
- **Course Maker:** Draw your own tracks and race them
- **Highlights:** Your best race moments as clips
- **Vertical video:** Turn a clip into a phone video
- **Career card:** Your career in one picture
- **Twitch chat:** Your viewers vote on your race
- **Record video:** Films races and replays

<!-- end of the list of mods -->

The 250 cars of **Standard car cockpits** and whose cabin each gets: [the list](STANDARD-CABINS.md).

<a id="sharing-mods"></a>
## Installing and sharing mods

A mod for `GT5\mods` (a game-code, data, car-stats or events mod; [MODDING.md](../MODDING.md#3-game-code-mods-gt5mods)
says how to make one) travels as a zip with its `mod.json` in it. Two pages of the launcher's **Mods** are for them:

- **Installed:** the Master Mod with its add-ons, your mods, textures and themes, and under **Switched on** the cards you turned on.
  Each mod has a switch; it counts from the next start of the game. A mod that changes the game's code has a
  **Build** button first. A mod for another game version, or a damaged one, says so under its name.
  - **Add file** installs a zip and switches the mod on. It is checked against your copy of the game first. Only the `mod.json`, text files and a
    preview picture are taken out of a zip, and nothing in it is ever run. A mod with a mistake that would stop the game being
    built is refused with the reason.
  - **Mod sets** keeps sets of mods under names of your own.
  - **⋯** at the top has **Rebuild the game**, for after you changed a mod's code by hand.
  - **⋯** beside a mod has **Edit** (for mods made here), **Move up** and **Move down**, **Share** (a zip for someone else),
    **Open folder** and **Remove**. RPCS3 patches aren't shared this way: anyone can add the same patch.
  - When two mods that are on change the same thing (the same car value, event value, file or piece of the game's data), the
    higher one wins. The order is kept in `GT5\mods\order.txt` (one folder a line, top first). For the game's code the name
    first in the alphabet wins instead, whatever the order.
- **Downloads:** the [GT5 Master Mod](GAME-VERSIONS.md#game-mods), the GT5 Sound Mod (**Get** shows its steps), the mods other
  players have shared ([`mods-index.json`](../mods-index.json) in this repository) and [RPCS3's patches](#rpcs3-patches). **Install** downloads one mod's zip
  (https only), checks that it is exactly the file the list names (its size and SHA-256), keeps it in `downloads\mods` and
  installs it. To have your mod in the list, open a pull request
  ([MODDING.md, Getting your mod into the list](../MODDING.md#get-listed)) or post it in the Workshop Discord's #gt5-mods forum.

Some of the cards make a mod: car stats, engine swaps, events, [races](#own-races), [a shuffled career](#career),
[Seasonal Events](#seasonal-events), [tracks](#course-maker-tracks), HD textures,
[pictures of your own](../MODDING.md#own-pictures) and liveries.

A mod with a `files` folder (its own copies of files of the game) is not carried in a zip: its folder is copied into `GT5\mods`
by hand.

**Race code:** 8 characters made from what the mods that are on change in a race (car values, the game's code and data, game
files). Players with the same code have the same cars and the same rules. It is under **Online** > **Player**, where **Compare**
says which mods differ ([MODDING.md](../MODDING.md#race-code)).

Without the launcher: `venv\Scripts\python.exe GT5\scripts\mod_tool.py status` (also `check`, `install` and
`export`; its first lines say how), and `GT5\scripts\mod_profile.py` for sets and the race code.

<a id="real-prices"></a>
## Real-world car prices

The mod **Real-world car prices** (`GT5\mods\real-prices`) comes with the port, off until you switch it on under **Mods**. With
it, the dealers ask what the cars cost in the real world, at one credit to the US dollar (the game's own prices for new cars are
already close to that, so the prize money still fits): a new car its list price around 2010, an older or collector car what a
good one sells for now. That makes a Toyota 2000GT 1,000,000 credits, a Ferrari F40 3,000,000 and a 1990s small car a few
thousand. The game holds 20,000,000 credits at most, so the McLaren F1 is set to that.

- About 410 cars have a price; the others keep the game's own (race cars, concept and tuner cars, and
  cars whose price was already about right). `prices.txt` in the mod's folder lists every price with a
  note, and marks the estimates: most collector prices are, since those cars rarely sell.
- Nothing in the game's files or your save changes: with the mod off, the game's own prices are back, and
  the cars you bought stay yours.
- It is a car-stats mod, so in LAN play and online parties your name ends in `-mod` while it is on.
- Prices of your own: **Mods** > **Car editor** ([MODDING.md](../MODDING.md#3-game-code-mods-gt5mods)); put
  its mod above this one and its prices win.
- The prices are for the cars of the first release of the game (1.00). With a game update, cars added later
  (and the DLC cars) keep the game's prices.

<a id="save-backups"></a>
## Save backups

Launcher > **Save** > **Backups** > **Back up** writes your whole save (progress, garage, replays, ghosts and Course Maker tracks)
as one zip in `GT5\save_backups`, with a name if you give it one. It can be done while the game runs. **Restore** puts one back, with the game closed: the save as
it is at that moment is backed up first, so a restore can be undone.

A backup is also made by itself before a change in **Edit save** and before a mod for the game's files (the Master Mod) is
installed or removed; the newest 10 of those are kept. The ones you make yourself stay until you choose **⋯** > **Delete**. Updating
the port doesn't touch the folder. The list shows what is in each one: its car, the A-Spec level, the credits, how many cars, and
why an automatic one was made. Without the launcher:
`venv\Scripts\python.exe GT5\scripts\save_backup.py backup` (also `list`, `restore <zip>` and `delete <zip>`).

<a id="save-profiles"></a>
## Save profiles

Launcher > **Save** > **Profiles** keeps several saves side by side, for example one to play with and one to try cheats or mods
in. One profile is in the game at a time. It is the card at the top: who drives (the name from **Online** > **Player** and the
profile picture you chose in the game), the levels, credits, wins, golds and cars, when it was last played, and the cars you drive most, in the pictures
the game itself drew of them. A car the game has not drawn yet is an outline.

- **New save** makes an empty one and puts it in the game, which then starts from the beginning. Your save stays in its own
  profile, and **Use** brings it back.
- **⋯** on the profile in the game has **Make a copy**, [**New Game+**](#career) and **Career card**.
- **Delete** first writes the profile's save to a backup, then removes it. The profile in the game can't be deleted.
- The game must be closed for any change. A profile holds what a backup holds; the other save windows work on the profile that is
  in the game.

A switch only renames folders on the same drive (the saves aside are in `GT5\save_profiles`), so nothing is copied and nothing
can be half written. If the PC crashes or loses power half-way, the switch is finished the next time the launcher or the game
starts. Something found in the way then (a new save the game made meanwhile) is never overwritten: it is kept in
`GT5\save_profiles\kept-<date>`.

Without the launcher: `venv\Scripts\python.exe GT5\scripts\save_profiles.py list` (also `new`, `copy`, `rename`,
`delete`, `switch`, `fresh "New game"` and `repair`; its first lines say how). On Linux, `play.sh` finishes a cut-short switch before
the game starts.

<a id="save-sync"></a>
## Save sync

One save on several PCs, through any folder they share (OneDrive, Dropbox, Syncthing, a network drive). Turn it on on each PC
and choose the same folder: the launcher's **Save sync**, or `bash GT5/play.sh sync` on Linux and a Steam Deck.

- The save goes to the folder when the game closes and comes from there before the next start. The folder is
  `GT5 Save Sync` inside the one you chose; it keeps the newest 4 saves.
- Both PCs played since the last sync: you are asked once which save goes on, with time, levels and credits of both. The other
  one goes to `GT5\save_backups`. Which one is newer is never guessed from the PCs' clocks.
- Before a save comes in, the one it replaces is backed up too; the newest 5 of those are kept.
- The folder isn't there, or is full: the game starts with the save on this PC, and the next sync catches up.
- **Settings too** takes the game, race, HUD, camera and sound settings along, never those of screen, controls and network.
- It works on the save profile that was in the game when you turned it on. Another profile isn't synced.
- Both PCs need the same release of the game (Europe, US ...), and the same game update or mod if the save needs it.

Without the launcher: `venv\Scripts\python.exe GT5\scripts\save_sync.py setup` (its first lines list the other commands).

<a id="save-edit"></a>
## Edit save: money and levels

Launcher > **Save** > **Profiles** > **Edit save** opens the windows for the save in the game: Money and levels, Cars, Licences,
Drivers, Trophies, Laps, Ghosts ([more](LAN.md#ghost-laps)) and Pictures. Changes need the game closed. Every change backs the
whole save up first, so **Backups** > **Restore** undoes it.

**Money and levels:** credits up to 20,000,000 (the
most the game lets you hold), A-Spec and B-Spec levels from 0 to 40. With a higher level in the save, the game tells you level by
level what it opens the next time you go into GT Mode, with its own messages. A level also gets the
experience points it needs, because the game works the level out from the points after every race. Event results can't be
changed yet.

Without the launcher: `venv\Scripts\python.exe GT5\scripts\save_edit.py show`, and
`... save_edit.py set --credits 500000 --aspec-level 20` (also `--bspec-level`, `--aspec-exp` and
`--bspec-exp`). Its first lines say how the save file is laid out.

Tried so far in the game's menus on the European 1.00 release only; a race after a level change, and a
2.xx save in the game after an edit, have not been tried. If the game does something odd after a change,
put the backup back and please report it.

<a id="licence-edit"></a>
## Licences

**Edit save** > **Licences** shows the medal you have in each of the 60 licence tests (B, A, IC, IB, IA and S, ten each). Click a
test to go from not done to bronze, silver and gold, or set all ten tests of a licence in one step.

A licence is complete when all ten of its tests have a medal. The game does the rest itself the next time you
go into GT Mode: it gives the prize cars you have not had yet (one for all bronze, one for all silver or
better, one for all gold) and opens the next licence. Each licence still needs its A-Spec level, as in the game:
A 3, IC 6, IB 9, IA 12 and S 15. Your best times stay as they are; a test
set back to not done loses its time.

Without the launcher: `venv\Scripts\python.exe GT5\scripts\save_edit.py licences`, and
`... save_edit.py set-licences --set B=gold --set A-3=silver` (`--set all=bronze` for everything, `none` for not
done).

Tried in the game on the European 1.00 release: the prize cars arrived and the licence menu showed the new
results. A 2.xx save in the game after a change, and driving a test again afterwards, have not been tried.

<a id="driver-names"></a>
## B-Spec drivers

**Edit save** > **Drivers** changes the names of the B-Spec drivers in your team, up to 24 letters each. A driver has to be in your
team already: take one on in GT Mode's B-Spec first.

Without the launcher: `venv\Scripts\python.exe GT5\scripts\save_edit.py drivers`, and
`... save_edit.py name-drivers --name "1=M. Silva"`.

<a id="garage-edit"></a>
## Cars and gifts

**Edit save** > **Cars** has four parts:

- **Garage:** your cars. **⋯** has **Paint** ([below](#car-colour)), **Share** and **Give away** ([cars for friends](LAN.md#cars-for-friends)),
  **Save file** and **Remove**. Not the car you drive, a car lent online, or the last one.
- **Gifts:** what waits in GT Mode > **Gifts**. **Add** puts a car or one of the game's 278 horns there. A car arrives as a Special
  Car Coupon, the way the game gives its own prize cars, in a colour of the game's choosing; a horn is fitted from Gifts to the car
  you drive. **One more** doubles a gift, **Remove** takes one out. **Paint stays after use** keeps a paint item in Gifts after you
  paint a car with it. The rule is in the save itself (an SQLite trigger in its database), so it works on every game version;
  while it is on, throwing a paint item away in the game does nothing either.
- **All cars** and **Used cars:** [below](#car-collection).

Several at once, in Garage and Gifts: **⋯** > **Select**, or Ctrl+click, Shift+click and Ctrl+A; then **Remove**. The list beside the
search sorts them: **Newest first**, **By name**, and in the garage **By PP**.

Without the launcher: `save_edit.py garage`, `cars`, `add-car --label <label>`,
`remove-car --id <n>`, `add-paint --gift <n>`, `add-horn --horn 12 [--count 2]`, `keep-paint --on` (or `--off`) and
`remove-gift --id <n>` (several cars or gifts: `--ids 3,7-900`).

Not tried in the game yet: whether the game opens a coupon written this way, the game after a car was
taken out, painting a car with the rule on, and fitting a horn from Gifts. Painting with a paint item's colour
and paint of a new colour are not worked out.

<a id="car-colour"></a>
**A car's colour.** **Paint** lists the colours the game has for that car (their names as the game has them) and saves the one you
pick, as if the car came in it. The car you drive keeps its colour (pick another car in the game first). The list comes from the
game itself, which writes it beside its first start (`GT5\mods\car_colours.txt`). Without the launcher:
`save_edit.py colours --id N`, `save_edit.py set-colour --id N --colour C [--any]`; `--any` also takes a number the game doesn't
list for that car (0 to 30), and what the game shows then is not known.
What is known: the colour is kept twice in the save (the garage's colour and the car's own data), and it is the
car's colour row in the game's car database less one (seen on Europe 1.00 with two cars, whose paint items, given
with them, name the same colour). Checked here on a copy of a 1.00 save with a made-up colour list. Not tried
yet: a car in the game after its colour was changed, and 2.xx saves.

<a id="career"></a>
## Career

- **New Game+** (Mods, or Save > Profiles > **⋯** on the profile in the game): a new career that keeps what you own. Every A-Spec, B-Spec
  and special event goes back to not done, and their prizes (cars and credits) can be won again. The garage, the gifts, the
  credits, the levels and the licences stay, unless you choose **Licences too**, **Levels too** or **Money: From nothing**.
  The window counts what starts over and what stays before you begin, and can switch on Shuffled career, Hard mode and
  Hardcore career with it. Without the launcher:
  `career_tool.py new-game-plus [--licences] [--levels] [--credits N]`. The backup made first is kept until you delete it.
- **Event editor** (Mods): prize money, experience, the opponents' skill, the catch-up and the start for every race at once, and
  for each A-Spec event of its own, with its laps. An event is called by its series and its place in it ("Beginner 2").
  An event's own choice counts before the one for every race. It is saved as the mod `event-changes`.
- **Hard mode** pays an A-Spec race half as much again, **Brutal** twice as much; the **Hardcore career** pays half as much
  again too. With both on, both count.
- **Rivals**, **One-car run** and **Traffic** (Mods) stand behind the races of the first A-Spec event, Sunday Cup, while they are
  switched on. A beaten rival's car, and a stronger car for ten wins in a row, come once, under Gifts.
- **Collections** (Mods): 33 goals for the garage. A goal lists its cars, those you have first, and what the others cost.
- **Shuffled career** (Mods): the A-Spec and B-Spec events change places, among places with the same number of races
  and a required level close by (the same band of five levels). Every event keeps its own rules and is there
  once, so the career can still be finished; the same number gives the same career, and the window shows where each
  event goes. It is saved as the mod `shuffled-career`,
  and switching that mod off brings the game's order back. Results stay with the places, so it suits a new career best.
  **Prize cars** also mixes the prize cars still to be won among the events, in the save (backed up first, and that
  backup is kept until you delete it). Switching the mod off doesn't move the prize cars back: restoring that
  backup does. Without the launcher: `career_tool.py shuffle --seed 1234 [--prize-cars]`, `career_tool.py shuffle --off`.
  How it works: [MODDING.md](../MODDING.md#3-game-code-mods-gt5mods), **Events**, `shuffle`.

Checked here, on copies of a 1.00 and a 2.11 save: New Game+ and the shuffled career's mod and prize cars; the shuffle itself
against the game's own code and the 1.00 game's list of events. Not tried in the game yet: a career after New Game+ (the event list and its prizes), and
a shuffled career.

<a id="car-collection"></a>
## All cars and used cars

**Edit save** > **Cars** > **All cars** lists every car of the game against the cars in your garage; **Missing** shows only those you
don't have. A click on a car says where to get it: the dealership and the level it needs, the used cars and the next
day it is there, the event, licence or special event that gives it, random gifts, bonus codes and DLC. **Add to Gifts** gives it to you.

**Used cars** shows the 30 cars the game's used car lot has today and on the next days, with their kilometres and price. **Next
day** moves the game's day on by one, as a race does: 6 of the 30 cars leave and 6 new ones come; nothing else in the save
changes. The lot is worked out the way the game draws it (its scripts and its random numbers; the port's network address is
part of it, so a player name or LAN play changes the lot). Checked against a 1.00 save (the car it bought, its kilometres, the
cars marked new). On 2.xx it is worked out from the code only and has not been checked yet.

Everything comes from your own save and game files. The game names a car by its short name in some places and by
a number in others; to match the two, it writes its list of cars beside its first start (`GT5\mods\car_codes.txt`,
`car_facts.txt`), and again when a mod or a game version changed it. When a window of the launcher needs the list
before the game was ever started, the launcher has it written, without a window. Cars are not
matched by guessing from names: that was tried, and it matched only part of them and some wrongly.
Without the launcher: `save_tracker.py cars [--missing] [--find "skyline gt-r"]`,
`career_tool.py used-cars --days 30 --look-for skyline`, `career_tool.py next-day`.

Checked here on copies of a 1.00 and a 2.11 save. Not tried yet: a save with many cars.

<a id="progress"></a>
## Trophies and medals

**Edit save** > **Trophies** shows each trophy of the game (its name and text from the game's own trophy file), whether you have
earned it in this port, and what the save says is left for it: golds, races, tests, levels, wins, cars. Hidden trophies stay
hidden until you choose to see them. **Medals** counts gold, silver and bronze for each licence, special event and series. It only
reads the save, so the game may be running.

Some trophies are about things the save does not keep: photos, top speeds, the distance you have driven, money
spent on tuning, how close a finish was, B-Spec drivers' class, paint colours collected and the like. Those have no count. A series
and "gold everywhere" are judged on the A-Spec races, so the window never says "done" for them early.
Without the launcher: `save_tracker.py progress`.

Works with saves of Europe 1.00 and 2.xx (the same tables). Checked here on copies of a 1.00 and a 2.11 save,
with made-up medals written by `save_edit.py` and a made-up trophy file. Not tried yet: a save far into the
game.

<a id="profile-pictures"></a>
## Profile pictures of your own

The game makes profile pictures only from its own driver shots, but any picture can take one's place (a way
Keroppi found). In the game, **GT Mode** > **Basic Information** > **Take Profile Picture**, and pick any of
the nine. Then launcher > **Save** > **Profiles** > **Edit save** > **Pictures** > **Replace**, and pick a picture file. Its middle
square is scaled to the game's size and saved over the game's two files (`photoNNNN.jpg` and the thumbnail `photoNNNN_t.jpg` in
`GT5\hdd0\game\<game ID>\USRDIR\photo`). Leave GT Mode and go back in to see it. The game's files are kept in
`GT5\photo-backup`, and **⋯** > **Original** puts them back. The game can stay open while you do this.

<a id="psp-garage"></a>
## Cars from Gran Turismo for the PSP

Gran Turismo 5 can take over the garage of Gran Turismo for the PSP. The cars go into the Portable Garage, for Arcade Mode. It
needs a real PSP with that game and a USB cable to the PC:

1. In Gran Turismo 5: **Options** > **Miscellaneous** > **PSP™ System**. The first time it asks for the PSP straight away, later the
   button "Synch with PSP™ System" does.
2. On the PSP: start Gran Turismo and its transfer of the garage to Gran Turismo 5. Plug the cable in. The PSP's own USB mode
   (the memory stick) is something else and doesn't work for this.
3. Windows, the first time: it asks whether GT5Launcher.exe may make changes. Choose Yes. The launcher then gives the PSP
   Windows' own WinUSB driver; nothing is downloaded and no other device is touched. On Linux see
   [the PSP on Linux](LINUX.md#psp).
4. When it is through, tick the cars you want in the list (up to 50) and import them. They are then under **Portable Garage**, in
   Arcade Mode's car list too. Cars that Gran Turismo 5 doesn't have (three at most) are named and left out.
5. Leave Options the normal way and let the game save before you close it.

If the transfer stops, start it again on both sides without closing GT5, up to three times: each try is a different one. If it still
stops, send the launcher's report (**?** > **Save report**): the lines with `[psp]` in its log show each step. They hold no serial
number and no name.

**In GT Mode:** close the game, then launcher > **Mods** > **Cars** > **PSP cars**. Choose the cars: each one waits under Gifts as a
coupon, in its own colour, once. **More than 50 in Arcade Mode:** the same card, 100, 200 or 400, from the game's next start.

To take the driver away again: Device Manager, "WinUsb Device" (while the PSP is connected), Uninstall device.

<a id="rpcs3-patches"></a>
## RPCS3 patches

Launcher > **Mods** > **Downloads** > **RPCS3** has the patches made for your exact copy of the game (release and update), from the
patch list RPCS3 itself uses (rpcs3.net, the address RPCS3's own patch manager asks). Only those that can work in this port are
there: a patch that adds code of its own can't be brought over to code that was converted ahead of time. A patch with settings
(Aspect Ratio's screen shape, for one) has them under **⋯** > **Settings** once it is installed.

A patch that changes data takes effect the next time you start the game. One that changes the game's
code is built into it: it has a **Build** button (about 10 minutes). The patches are
their authors' work, named with each; they stay on your PC. [MODDING.md](../MODDING.md#3-game-code-mods-gt5mods)
has the details.

<a id="course-maker-tracks"></a>
## Course Maker tracks

Launcher > **Mods** > **Course Maker** lists the tracks you made in the game's Course Maker
(`GT5\hdd0\game\<title ID>\USRDIR\course`), with their length and corners. **Share** saves one as a `.zip`. **Add file** adds a
track from such a `.zip` as your next free track and puts it in the game's track list (`db\system.db`; a copy of it is kept
first as `system.db.backup-<date>-<time>`); anything else is refused, and your own tracks are never written
over. Close the game first. The window uses `GT5\scripts\course_tracks.py` (it can also be run by hand; its
first lines say how). Adding a track hasn't been tried in the game yet.

New tracks are made in [GT5 Course Maker](../coursemaker/README.md), which opens from the same page: draw one, take one
from a picture, change a real circuit (Silverstone, Mount Panorama, Red Bull Ring, Barcelona and more) or roll one, then
drive it in the running game. The circuits' shapes come from OpenStreetMap (map data © OpenStreetMap contributors,
ODbL): [the list](../coursemaker/README.md#real-circuits).

<a id="own-races"></a>
## Your own races

Launcher > **Mods** > **Race maker** makes a race of your own: the track (from your game's own track list),
reverse, laps, the weather and time of day where the track has them, a grid or rolling start, the prize money,
the cars you race against (**Pick by power** chooses them from the cars' figures) and how many, where you start,
and the rules for your car (most power, most PP, softest tyres, drive). Up to six races make one event.

The game can't take new events yet, so your race takes the place of one A-Spec event you choose
(**Replaces** lists the events with the same number of races). **Add to A-Spec** saves it as a mod,
`GT5\mods\race-<name>`: from the next start the game loads your races instead of that event's. In the menus the
event keeps its old name and picture, its results stay with it, and any prize car the game gives for it is still
given. Switch the mod off under **Installed** and the game's own event is back.

With the GT5 Master Mod, **Add to My Game** puts each race in the Master Mod's **My Game** list as a new event
instead (`USRDIR\mygame\NNN.xml`), and takes no career event's place.

**⋯** has **Copy code**, which puts the race on the clipboard as a code that starts with `GT5R-` (a few hundred letters) to
paste to a friend, **Paste code**, and **Save file** and **Open file** for a `.gt5race` file. Without the launcher:
`race_maker.py tracks`, `places`, `check my.gt5race`, `install my.gt5race
--place 106`, `mygame my.gt5race`, `code my.gt5race`, `open GT5R-...`, `list`, `remove <name>`
(`GT5\scripts\race_maker.py`; its first lines say more).

- A PP limit needs game version 2.00 or later; on 1.00 use the power limit.
- Weather and night: only on the tracks that have a wet or day-and-night version in the game.
- Close the game before you put a race in or take one out.
- Europe 1.00 and 2.11, US 2.11, and with the Master Mod. Checked here: every event file it writes against the
  game's own 220 event files of the European 1.00 game (each tag it writes is one the game's files use, in their
  order), the mods and My Game files it writes, and the share codes. Not tried in the game yet: a race made this
  way, on any version. To be confirmed by players.

<a id="seasonal-events"></a>
## Seasonal Events

Gran Turismo 5's Seasonal Events were online-only and ended when its servers closed. Launcher > **Mods** > **Seasonal Events** brings back their rules and prize money as packs (`GT5\seasonal\*.txt`): each pack is a set
of races with the rules for your car, prize money and, for some, a prize car. One pack is this week's (the same week on every PC,
a new one each Monday), and you can play any of them whenever you like.

**With the GT5 Master Mod (game version 2.x)**, **In the game: On** puts the pack on the game's own page, GT Mode >
**Seasonal Events**: a card with a picture and text, prize money, trophies and stars kept in your save, and the prize car
from the game once every race is won. You need a car in your garage. **Off** takes the event off; your trophies stay.

**Without the Master Mod**, its races take the place of A-Spec events of your level that aren't championships (as in
[Your own races](#own-races), one mod per event), and **Off** brings the game's own events back.

- Your results stay on this PC (`.gt5\seasonal\results.json` in the install folder): a race counts as won when
  the save says you won the event it took the place of. If you had already won that event before, mark it with
  **Won** or **Not won**.
- Win every race of a pack and **Get it** gives its prize car once, as a Special Car Coupon in GT
  Mode's **Gifts** (the save is backed up first).
- Game version 2.x can show the real page too: in the `GT5` folder run
  `..\venv\Scripts\python.exe scripts\seasonal_page.py setup` once (the game starts by itself; quit it at the title
  screen), then `seasonal_page.py add <pack>`. Before you install the Master Mod later, run `setup --off`.

**Your own event:** copy `GT5\seasonal\page\track-day-1.txt`, give the copy another file name and `pack:` line, take
its `number:` line out, and change the tracks, cars, rules, prizes and texts. A `picture:` line names a PNG (480 x 270)
beside the text file. The launcher lists it with the others; `seasonal_page.py add <pack>` says which line is wrong, and
with `--test` every race is one lap from pole.

- Six packs are written from public lists of the original events' rules and prize money; the sources are
  in each pack's file, with a `choice:` line naming what the port had to choose itself (the opponents, for one).
  Nine more are the port's own events: their files say `choice: everything`.
  A pack is a plain text file that you can write too (the first lines of `GT5\scripts\seasonal.py` give the
  format), and `seasonal.py build my-pack.txt` checks one.
- Without the launcher: `seasonal.py list`, `week`, `show <pack>`, `install <pack> [--places 106,203]`,
  `remove <pack>`, `results`, `mark <pack> <race> won`, `claim <pack>`.
- The page was tried on North America 2.11, with and without the Master Mod. The A-Spec way: as for
  [Your own races](#own-races), not tried in the game yet.
