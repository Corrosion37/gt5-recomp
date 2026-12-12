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
  `downloads\mods`, and installs it as **Install a mod (.zip)...** does. To have your mod in the list, post
  it in the Workshop Discord's #gt5-mods forum.

Without the launcher: `venv\Scripts\python.exe GT5\scripts\mod_tool.py status` (also `check`, `install` and
`export`; its first lines say how).

<a id="save-backups"></a>
## Save backups

Launcher > **Mods** > **Save backups** > **Back up the save now** writes your whole save (progress, garage,
replays, ghosts and Course Maker tracks) as one zip in `GT5\save_backups`. It can be done while the game
runs. **Restore a backup...** puts one back, with the game closed: the save as it is at that moment is
backed up first, so a restore can be undone. A backup is also made by itself before a mod for the game's
files (the Master Mod) is installed or removed; the newest 10 of those are kept, and the ones you make
yourself are never deleted. Updating the port doesn't touch the folder. Without the launcher:
`venv\Scripts\python.exe GT5\scripts\save_backup.py backup` (also `list` and `restore <zip>`).

<a id="save-edit"></a>
## Credits and levels

Launcher > **Mods** > **Save backups** > **Credits and levels...** shows the credits and the A-Spec and
B-Spec levels in your save and lets you change them, with the game closed: credits up to 20,000,000 (the
most the game lets you hold), levels from 0 to 40. The whole save is backed up first and the window names
the zip, so **Restore a backup...** undoes it. With a higher level in the save, the game tells you level by
level what it opens the next time you go into GT Mode, with its own messages. The experience points are
left as they are. Licence results are in [Licences](#licence-edit), cars and paint in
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
  a car with it).
- **Remove from Gifts** takes car coupons and paint items out, one or many: **Select all** (or Ctrl+A) takes the
  whole list, Ctrl+click adds or leaves out one, and Shift+click takes everything between two.

The whole save is backed up first, every time, and the window names the zip, so **Restore a backup...**
undoes any change. Without the launcher: `save_edit.py garage`, `cars`, `add-car --label <label>`,
`remove-car --id <n>`, `add-paint --gift <n>` and `remove-gift --id <n>` (several: `--ids 3,7-900`).

Not tried in the game yet: whether the game opens a coupon written this way, and the game after a car was
taken out. A colour of your choice, repainting a car, and paint of a new colour are not worked out. If the
game does something odd after a change, put the backup back and please report it.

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
