# Mods and saves

Part of the [GT5 Recomp README](../README.md#contents).

<a id="sharing-mods"></a>
## Installing and sharing mods

A mod for `GT5\mods` (a game-code, data, car-stats or events mod; [MODDING.md](../MODDING.md#3-game-code-mods-gt5mods)
says how to make one) travels as a zip with its `mod.json` in it.

- **Install a mod (.zip)...** on the **Mods** page checks the zip against your copy of the game and puts the
  mod in `GT5\mods`. Only the `mod.json`, text files and a preview picture are taken out of a zip; anything
  else in it is left out, and nothing is ever run. A mod with a mistake that would stop the game being built
  is refused with the reason.
- **Share...** beside a mod saves it as a zip for someone else to install. The mod the **Car stats** window
  writes gets the zip's name as its own. RPCS3 patches aren't shared this way: anyone can add the same patch.
- A mod with a `files` folder (its own copies of files of the game) is not carried in a zip: its folder
  is copied into `GT5\mods` by hand (**Open the mods folder**).
- Under a mod's name the page says when it **can't work as it is**: made for another version of the game,
  or not built into the game yet (press **Build the game again**).
- **The order.** When two mods that are on change the same thing (the same car value, event value, file or
  piece of the game's data), the one higher on the page wins, and the page says so under both of them
  ("This mod and X both change car values; X wins."). The ▲ and ▼ beside a mod move it; the order is kept in
  `GT5\mods\order.txt` (one folder a line, top first) and is used the next time you start the game. For the
  game's code the name first in the alphabet wins instead, whatever the order.
- **Find mods...** shows the list of mods other players have shared ([`mods-index.json`](../mods-index.json)
  in this repository). Nothing is downloaded until you press a button: **Get the list** downloads that list
  from GitHub, and **Install** on a mod downloads that one mod's zip from the address the window shows
  (https only), checks that it is exactly the file the list names (its size and SHA-256), keeps it in
  `downloads\mods`, and installs it as **Install a mod (.zip)...** does. A mod of the list that is here
  shows *Installed*, or *Update* when the list has another copy of it: **Update** puts that one in its
  place, with the same checks, and **Remove** takes it out. To have your mod in the list, open a pull request
  ([MODDING.md, Getting your mod into the list](../MODDING.md#get-listed)) or post it in the Workshop Discord's
  #gt5-mods forum.
- **Mod profiles...** keeps sets of mods under names of your own (**Use** turns a set's mods on and every
  other mod off, from the next start) and shows your **race code**: 8 characters made from what the mods that
  are on change in a race (car values, the game's code and data, game files). Before a LAN race, players
  with the same code have the same cars and the same rules; **Copy my list** and **Compare** say which mods
  differ ([MODDING.md](../MODDING.md#race-code)). The LAN play page shows the code too.

Without the launcher: `venv\Scripts\python.exe GT5\scripts\mod_tool.py status` (also `check`, `install` and
`export`; its first lines say how), and `GT5\scripts\mod_profile.py` for profiles and the race code.

<a id="real-prices"></a>
## Real-world car prices

The mod **Real-world car prices** (`GT5\mods\real-prices`) comes with the port, off until you tick it on the
**Mods** page. With it on, the dealers ask what the cars cost in the real world, at one credit to the US
dollar (the game's own prices for new cars are already close to US dollars, so the prize money still
fits): a new car its list price around 2010, an older or collector car what a good one sells for now.
That makes a Toyota 2000GT 1,000,000 credits, a Ferrari F40 3,000,000 and a 1990s small car a few
thousand. The game holds 20,000,000 credits at most, so the McLaren F1 is set to that.

- About 410 cars have a price; the others keep the game's own (race cars, concept and tuner cars, and
  cars whose price was already about right). `prices.txt` in the mod's folder lists every price with a
  note, and marks the estimates: most collector prices are, since those cars rarely sell.
- Nothing in the game's files or your save changes: with the mod off, the game's own prices are back, and
  the cars you bought stay yours.
- It is a car-stats mod, so in LAN play and online parties your name ends in `-mod` while it is on.
- Prices of your own: the **Car stats** window ([MODDING.md](../MODDING.md#3-game-code-mods-gt5mods)); put
  its mod above this one on the Mods page and its prices win.
- The prices are for the cars of the first release of the game (1.00). With a game update, cars added later
  (and the DLC cars) keep the game's prices.

<a id="save-backups"></a>
## Save backups

Launcher > **Mods** > **Save backups** > **Back up the save now** writes your whole save (progress, garage,
replays, ghosts and Course Maker tracks) as one zip in `GT5\save_backups`. It can be done while the game
runs. **Restore a backup...** puts one back, with the game closed: the save as it is at that moment is
backed up first, so a restore can be undone. A backup is also made by itself before a mod for the game's
files (the Master Mod) is installed or removed; the newest 10 of those are kept, and the ones you make
yourself are never deleted. Updating the port doesn't touch the folder. Without the launcher:
`venv\Scripts\python.exe GT5\scripts\save_backup.py backup` (also `list` and `restore <zip>`).

<a id="save-profiles"></a>
## Save profiles

Launcher > **Mods** > **Save backups** > **Save profiles...** keeps several saves side by side, for example
"Main" to play with and "Testing" for a save you try cheats or mods in. One profile is in the game at a time.

To play from the beginning, press **Start a new game...** on the launcher's **Game** page: it makes an empty profile
and switches to it in one step. Your save isn't deleted: it stays in its own profile, and **Switch to this one**
brings it back.

- **Copy of the one in the game** makes a new profile that starts as a copy of your save now.
  **New empty profile** makes one with no save: switch to it and the game starts a new save, as on a first start
  (the game's installed data stays; only the save is new).
- **Switch to this one** puts the profile you picked into the game and keeps the other one aside in
  `GT5\save_profiles`. A switch only renames folders on the same drive, so nothing is copied and nothing can be
  half written. It writes down what it is going to do first; if the PC crashes or loses power half-way, the
  launcher finishes the switch the next time it starts, or before the game starts. Something found in the way
  then (a new save the game made meanwhile) is never overwritten: it is kept in `GT5\save_profiles\kept-<date>`.
- **Rename** gives the picked profile the name in the box. **Delete...** first writes the profile's save to a
  backup in `GT5\save_backups` (so **Restore a backup...** can bring it back), then removes it. The profile in
  the game can't be deleted: switch to another one first.
- The game must be closed for any change. With two or more profiles, the **Play** page says which one is in the
  game.
- A profile holds what a backup holds: the save, garage pictures, replays, ghosts and Course Maker tracks. Save
  backups, the Credits and levels window and the other save windows work on the profile that is in the game.

Without the launcher: `venv\Scripts\python.exe GT5\scripts\save_profiles.py list` (also `new`, `copy`, `rename`,
`delete`, `switch`, `fresh "New game"` and `repair`; its first lines say how). On Linux, `play.sh` finishes a cut-short switch before
the game starts.

<a id="save-edit"></a>
## Credits and levels

Launcher > **Mods** > **Save backups** > **Credits and levels...** shows the credits and the A-Spec and
B-Spec levels in your save and lets you change them, with the game closed: credits up to 20,000,000 (the
most the game lets you hold), levels from 0 to 40. The whole save is backed up first and the window names
the zip, so **Restore a backup...** undoes it. With a higher level in the save, the game tells you level by
level what it opens the next time you go into GT Mode, with its own messages. A level also gets the
experience points it needs, because the game works the level out from the points after every race. Licence results are in [Licences](#licence-edit), cars and paint in
[Garage and gifts](#garage-edit); event results can't be changed yet.

Without the launcher: `venv\Scripts\python.exe GT5\scripts\save_edit.py show`, and
`... save_edit.py set --credits 500000 --aspec-level 20` (also `--bspec-level`, `--aspec-exp` and
`--bspec-exp`). Its first lines say how the save file is laid out.

Tried so far in the game's menus on the European 1.00 release only; a race after a level change, and a
2.xx save in the game after an edit, have not been tried. If the game does something odd after a change,
put the backup back and please report it.

<a id="licence-edit"></a>
## Licences

Launcher > **Mods** > **Save backups** > **Licences...** shows the medal you have in each of the 60 licence
tests (B, A, IC, IB, IA and S, ten each) and lets you change them, with the game closed. Click a test to go
from not done to bronze, silver and gold, or use the list at the end of a row for all ten tests of that
licence; **All licences** sets every test. Nothing is written until you press **Save**, and the whole save is
backed up first, so **Restore a backup...** undoes it.

A licence is complete when all ten of its tests have a medal. The game does the rest itself the next time you
go into GT Mode: it gives the prize cars you have not had yet (one for all bronze, one for all silver or
better, one for all gold) and opens the next licence. Each licence still needs its A-Spec level, as in the game:
A 3, IC 6, IB 9, IA 12 and S 15 ([Credits and levels](#save-edit)). Your best times stay as they are; a test
set back to not done loses its time.

Without the launcher: `venv\Scripts\python.exe GT5\scripts\save_edit.py licences`, and
`... save_edit.py set-licences --set B=gold --set A-3=silver` (`--set all=bronze` for everything, `none` for not
done).

Tried in the game on the European 1.00 release: the prize cars arrived and the licence menu showed the new
results. A 2.xx save in the game after a change, and driving a test again afterwards, have not been tried. If the
game does something odd after a change, put the backup back and please report it.

<a id="driver-names"></a>
## B-Spec drivers

Launcher > **Mods** > **Save backups** > **B-Spec drivers...** shows the names of the B-Spec drivers in your
team and lets you change them, with the game closed: up to 24 letters each. The whole save is backed up first,
so **Restore a backup...** undoes it. A driver has to be in your team already: take one on in GT Mode's B-Spec
first.

Without the launcher: `venv\Scripts\python.exe GT5\scripts\save_edit.py drivers`, and
`... save_edit.py name-drivers --name "1=M. Silva"`.

<a id="garage-edit"></a>
## Garage and gifts

Launcher > **Mods** > **Save backups** > **Garage and gifts...** shows the cars in your garage and the
gifts waiting in GT Mode, with the game closed:

- **Add a car:** find it in the list of the game's cars (by its label, such as `beat_f_92`), pick how many,
  and **Add as a gift**. It arrives in GT Mode > **Gifts** as a Special Car Coupon, the way the game gives
  its own prize cars: open it there and the game puts the car in your garage, in a colour of its choosing.
- **Remove from the garage** takes a car out. Not the car you drive, a car lent online, or the last one.
- **One more** beside a paint item in Gifts gives you another of it (a paint item is used up when you paint
  a car with it, unless [Career](#career) keeps them).
- **Remove from Gifts** takes car coupons and paint items out, one or many: **Select all** (or Ctrl+A) takes the
  whole list, Ctrl+click adds or leaves out one, and Shift+click takes everything between two.

The whole save is backed up first, every time, and the window names the zip, so **Restore a backup...**
undoes any change. Without the launcher: `save_edit.py garage`, `cars`, `add-car --label <label>`,
`remove-car --id <n>`, `add-paint --gift <n>` and `remove-gift --id <n>` (several: `--ids 3,7-900`).

Not tried in the game yet: whether the game opens a coupon written this way, and the game after a car was
taken out. A car's colour from the game's own list: [below](#car-colour). Painting with a paint item's colour
and paint of a new colour are not worked out. If the
game does something odd after a change, put the backup back and please report it.

<a id="car-colour"></a>
**A car's colour.** In **Garage and gifts**, pick a car and **Colour...**: the window lists the colours the game
has for that car (their names as the game has them) and saves the one you pick, as if the car came in it. The
save is backed up first, nothing is written while the game runs, and the car you drive keeps its colour (pick
another car in the game first). The list comes from the game itself: tick **Let the game write its list of
cars** in the [Car collection](#car-collection) window and start the game once (it writes
`GT5\mods\car_colours.txt`). **Any colour number** also takes a number the game doesn't list for that car (0 to
30); what the game shows then is not known, and the backup puts it back. Without the launcher:
`save_edit.py colours --id N`, `save_edit.py set-colour --id N --colour C [--any]`.
What is known: the colour is kept twice in the save (the garage's colour and the car's own data), and it is the
car's colour row in the game's car database less one (seen on Europe 1.00 with two cars, whose paint items, given
with them, name the same colour). Checked here on a copy of a 1.00 save with a made-up colour list. Not tried
yet: a car in the game after its colour was changed, 2.xx saves, the game writing its colour list.

<a id="career"></a>
## Career

Launcher > **Mods** > **Save backups** > **Career...** works on the career in your save, with the game closed.
A change backs the whole save up first, every time, and the window names the zip, so **Restore a backup...**
undoes it.

- **Used car lot:** the 30 cars GT Mode's used car lot has today and on the next days (**Days**), with their
  kilometres and price, and the ones you bought already. **Look for** takes words of a car's name, with
  commas between (`skyline, nsx`): then only the days with such a car are listed, so you know when to go.
  **Move on one day...** moves the game's day on by one, as a race does: 6 of the 30 cars leave and 6 new
  ones come; nothing else in the save changes. The lot is worked out the way the game draws it (its scripts and its
  random numbers; the port's network address is part of it, so a player name or LAN play changes the lot).
  Checked against a 1.00 save (the car it bought, its kilometres, the cars marked new). On 2.xx it is worked
  out from the code only and has not been checked against a 2.xx save that has seen the lot yet; the window
  says so. Without the launcher: `career_tool.py used-cars --days 30 --look-for skyline`,
  `career_tool.py next-day`.
- **Paint items are not used up:** a paint item stays in **Gifts** after you paint a car with it, so one of a
  colour is enough. The rule is kept in the save itself (an SQLite trigger in the save's database), so it goes
  with the save and works on every version of the game; untick it and paint items are used up again. While it
  is on, throwing a paint item away in the game does nothing either: take it out in
  [Garage and gifts](#garage-edit). Without the launcher: `save_edit.py keep-paint --on` (or `--off`; without
  either it says which it is).
- **Horn No.** and **Put in Gifts:** one of the game's own horns (1 to 278, the numbers its horn prizes have)
  as a horn item in **Gifts**. In GT Mode, with the car you want it on as your car, pick it in Gifts: the game
  plays the horn first, then fits it, as with a horn you won (a car the game gives no horn can't take one).
  So each car can have any of the game's horns. **Garage and gifts** lists a horn item as another gift and
  leaves it in; `save_edit.py remove-gift --id <n>` takes one out. Without the launcher:
  `save_edit.py add-horn --horn 12 [--count 2]`.
- **New Game+:** a new career that keeps what you own: every A-Spec, B-Spec and special event goes back to not
  done, and their prizes (cars and credits) can be won again. The garage, the gifts, the credits, the levels
  and the licences stay, unless **Licences too** (the licence tests back to not done, their prizes to be won
  again) or **Levels back to 0** (A-Spec and B-Spec level and experience). Without the launcher:
  `career_tool.py new-game-plus [--licences] [--levels] [--credits N]`. The backup made first is kept until you
  delete it in **Save backups** (not one of the ten automatic ones, which later changes push out).
- **Shuffled career:** the A-Spec and B-Spec events change places, among places with the same number of races
  and a required level close by (the same band of five levels). Every event keeps its own rules and is there
  once, so the career can still be finished; the same **Number** gives the same career. **Make the shuffled
  career** saves it as the mod `shuffled-career` (from the next start of the game; the **Mods** page turns it
  off). Results stay with the places, so it suits a new career best (**New Game+**, or a new save). **Shuffle the prize cars too** also
  mixes the prize cars still to be won among the A-Spec and B-Spec events, in the save (backed up first, and that
  backup is kept until you delete it). Turning the shuffle off doesn't move the prize cars back: restoring that
  backup does.
  Without the launcher: `career_tool.py shuffle --seed 1234 [--prize-cars]`, `career_tool.py shuffle --off`.
  How it works: [MODDING.md](../MODDING.md#3-game-code-mods-gt5mods), **Events**, `shuffle`.

Checked here, on copies of a 1.00 and a 2.11 save: the lot, a day on, the paint rule (the three ways the game's
code uses up a paint item, read from its scripts, leave it in while the rule is on and take it out when it is
off; other gifts still go; the save's database stays sound; **Remove from Gifts** still works), horn items, New Game+ and
the shuffled career's mod and prize cars; the shuffle itself against the 1.00 game's lists of events. Not tried in the game
yet: painting a car with the rule on, fitting a horn from Gifts, a career after New Game+ (the event list and its prizes), and a
shuffled career.

<a id="car-collection"></a>
## Car collection

Launcher > **Mods** > **Save backups** > **Car collection...** lists every car of the game against the cars in
your garage, and where to get each one. It only reads the save, so the game may be running.

- At the top: the cars in your garage (the count the 1,000-car trophy goes by: two of the same car count
  twice) and how many different ones, and how many of the game's cars you have.
- **Find** takes words of a car's name, maker or short name. The lists beside it narrow it down: cars you
  have or don't have, a maker or a country (each with how many you have of how many), premium or standard, and
  the way to get it.
- **Where to get it**, and all of it in the box under the list when you click a car: the new car dealer and
  the level it needs; the used car lot and the first of the next 30 days the car is there, with its
  kilometres and price (worked out as [Career](#career)'s used car lot is); prizes, with which A-Spec or B-Spec
  event, level, licence or special event gives it and whether you had that prize; the game's lists of random
  gift cars (by their names in the game, in your language where the game has it); codes from special
  editions and offers, and downloadable cars.

Everything comes from your own save and game files when the window opens (the garage, the prizes and the used
cars you bought from the save; the cars, the used car lot and the gift lists from the game's `db\system.db`).
Prizes, the used car lot and the gift lists name a car by its short name, the garage and the list of cars by
a number. To match the two, tick **Let the game write its list of cars when it starts (only when it's missing
or the game changed)** and start the game once: it then writes `GT5\mods\car_codes.txt` (`GT5_CAR_LIST=1`; a
mod with a car-stats part on writes it too). Later starts with the box ticked read the car database again only
when the list is missing or the game's files changed (another version, a game mod put in or taken out); to
have it written again in any case, delete `car_codes.txt` and `car_colours.txt` in `GT5\mods`. Until then
those ways are at the end of the list by short name, marked **Not matched**. They are not
matched by guessing from names: that was tried, and it matched only part of the cars and some wrongly.

Europe 1.00's own list of cars has only its 236 premium cars: the standard cars show once the game has
written its list (the ones you have are counted either way). On 2.11 the list has every car.
Without the launcher: `save_tracker.py cars [--missing] [--find "skyline gt-r"]`.

Checked here on copies of a 1.00 and a 2.11 save, with a made-up car list. Not tried yet: the game writing
`car_codes.txt` (a game run), and a save with many cars.

<a id="progress"></a>
## Progress and trophies

Launcher > **Mods** > **Save backups** > **Progress and trophies...** shows what your save says about your
progress. It only reads the save, so the game may be running.

- Your A-Spec and B-Spec levels, wins, races finished and credits.
- **Medals and places**: for each licence and each special event, how many tests or races have gold, silver,
  bronze or nothing yet; for each A-Spec and B-Spec series, how many races you won, finished 2nd, 3rd or
  further back, or haven't done.
- **Trophies**: each trophy of the game (its name and text from the game's own trophy file), whether you have
  earned it in this port, and what the save says is left for it: the licence tests and special event races
  without a medal, the races of a series without bronze or better, levels, first wins, the 1,000 cars, the
  oldest car and the decades of cars you have, and for "gold everywhere" the races, tests and special event
  races without gold. Hidden trophies stay hidden until you tick **Show hidden trophies**.

Some trophies are about things the save does not keep: photos, top speeds, the distance you have driven, money
spent on tuning, how close a finish was, B-Spec drivers' class, paint colours collected and the like. Those say
**Can't tell**. A series and "gold everywhere" are judged on the A-Spec races (B-Spec is shown beside them), so
the window never says "done" for them early.
Without the launcher: `save_tracker.py progress`.

Works with saves of Europe 1.00 and 2.xx (the same tables). Checked here on copies of a 1.00 and a 2.11 save,
with made-up medals written by `save_edit.py` and a made-up trophy file. Not tried yet: a save far into the
game.

<a id="profile-pictures"></a>
## Profile pictures of your own

The game makes profile pictures only from its own driver shots, but any picture can take one's place (a way
Keroppi found). In the game, **GT Mode** > **Basic Information** > **Take Profile Picture**, and pick any of
the nine. Then launcher > **Mods** > **Save backups** > **Profile pictures...** lists your profile pictures:
choose one, **Use a picture of mine...**, and pick a picture file. Its middle square is scaled to the game's
size and saved over the game's two files (`photoNNNN.jpg` and the thumbnail `photoNNNN_t.jpg` in
`GT5\hdd0\game\<game ID>\USRDIR\photo`). Leave GT Mode and go back in to see it. The game's files are kept in
`GT5\photo-backup`, and **Put the game's back** puts them back. The game can stay open while you do this.

<a id="rpcs3-patches"></a>
## RPCS3 patches

Launcher > **Mods** > **Add patches from RPCS3...** > **Get RPCS3's GT5 patches**. Only then does it
download the patch list RPCS3 itself uses (from rpcs3.net, the address RPCS3's own patch manager asks),
and it shows the patches made for your exact copy of the game (release and update). The ones that can work in this port can be ticked; the rest are greyed with the reason (a
patch that adds code of its own can't be brought over to code that was converted ahead of time). Tick the
ones you want, pick their settings (Aspect Ratio's screen shape, for one) and press **Apply**.

A patch that changes data takes effect the next time you start the game. One that changes the game's
code is built into it: the launcher offers **Build the game again** (about 10 minutes). The patches are
their authors' work, named with each; they stay on your PC. [MODDING.md](../MODDING.md#3-game-code-mods-gt5mods)
has the details.

<a id="course-maker-tracks"></a>
## Course Maker tracks

Launcher > **Mods** > **Tracks...** lists the tracks you made in the game's Course Maker
(`GT5\hdd0\game\<title ID>\USRDIR\course`), with their pictures, length, corners and whether the game's own
track list has them. **Export...** saves one as a `.zip` to share. **Import (test)...** adds a track from such
a `.zip` as your next free track and puts it in the game's track list (`db\system.db`; a copy of it is kept
first as `system.db.backup-<date>-<time>`); anything else is refused, and your own tracks are never written
over. Close the game first. The window uses `GT5\scripts\course_tracks.py` (it can also be run by hand; its
first lines say how). Import is a test feature: it hasn't been tried in the game yet.

Real circuits from other Gran Turismo games (Silverstone, Mount Panorama, Red Bull Ring, Barcelona and
more) can be built on a track you made: **GT5 Course Maker > File > New from a real circuit...**, or
`course_tracks.py circuit <id> <slot>`. Their shapes come from OpenStreetMap (map data © OpenStreetMap
contributors, ODbL); [coursemaker/README.md](../coursemaker/README.md#real-circuits) has the list and how they
are made.

<a id="own-races"></a>
## Your own races

Launcher > **Mods** > **Race maker...** makes a race of your own: the track (from your game's own track list),
reverse, laps, the weather and time of day where the track has them, a grid or rolling start, the prize money,
the cars you race against (typed, or **Pick by power** from the cars' figures) and how many, where you start,
and the rules for your car (most power, most PP, softest tyres, drive). Up to six races make one event.

The game can't take new events yet, so your race takes the place of one A-Spec event you choose
(**Takes the place of** lists the events with the same number of races). **Put it in the game** saves it as a mod,
`GT5\mods\race-<name>`: from the next start the game loads your races instead of that event's. In the menus the
event keeps its old name and picture, its results stay with it, and any prize car the game gives for it is still
given. Untick the mod on the **Mods** page and the game's own event is back.

With the GT5 Master Mod, **Add to My Game** puts each race in the Master Mod's **My Game** list as a new event
instead (`USRDIR\mygame\NNN.xml`), and takes no career event's place.

**Copy race code** puts the race on the clipboard as a code that starts with `GT5R-` (a few hundred letters) to
paste to a friend; **Open a race code** opens one. **Save as a file...** and **Open a file...** do the same with a
`.gt5race` file. Without the launcher: `race_maker.py tracks`, `places`, `check my.gt5race`, `install my.gt5race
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

Gran Turismo 5's Seasonal Events were online-only and ended when its servers closed. Launcher > **Mods** >
**Seasonal Events...** brings back their rules and prize money as packs (`GT5\seasonal\*.txt`): each pack is a set
of races with the rules for your car, prize money and, for some, a prize car. One pack is this week's (marked
with *, the same week on every PC, a new one each Monday), and you can play any of them whenever you like.

- **Put it in the game** puts the pack's races in place of A-Spec events of your level that aren't championships
  (as the Race maker does, one mod per event), or with the GT5 Master Mod as new **My Game** events.
  **Take it out** brings the game's own events back.
- Your results stay on this PC (`.gt5\seasonal\results.json` in the install folder): a race counts as won when
  the save says you won the event it took the place of. If you had already won that event before, mark it with
  **Won / not won**. Your best lap on each race's track since you put the pack in is shown when **Note my laps
  for Discord** is ticked on the **Game** page (the game then writes `GT5\laps\laps.txt`). **Laps to Discord...**
  opens that window, which posts a lap to the Workshop Discord's weekly time trial when the lap is on that week's
  track and car; there is no separate Seasonal Events board.
- Win every race of a pack and **Get the prize car** gives its prize car once, as a Special Car Coupon in GT
  Mode's **Gifts** (the save is backed up first, as in [Garage and gifts](#garage-edit)).
- The first six packs are written from public lists of the original events' rules and prize money; the sources are
  in each pack's file, with a `choice:` line naming what the port had to choose itself (the opponents, for one).
  A pack is a plain text file that you can write too (the first lines of `GT5\scripts\seasonal.py` give the
  format), and `seasonal.py build my-pack.txt` checks one.
- Without the launcher: `seasonal.py list`, `week`, `show <pack>`, `install <pack> [--places 106,203]`,
  `remove <pack>`, `results`, `mark <pack> <race> won`, `claim <pack>`.
- Versions and checks as for [Your own races](#own-races): not tried in the game yet.
