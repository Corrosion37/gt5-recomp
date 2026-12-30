# LAN play, online parties, ghost laps, cars and pink slips

Part of the [GT5 Recomp README](../README.md#contents).

<a id="lan-play"></a>

## LAN play

Two or more PCs on the same network race each other in the game's **LAN Battle**. Every PC needs the game
at update 2.11 with the [Master Mod](GAME-VERSIONS.md#game-mods) (the same Master Mod version on each) and a car in the
garage: without one the game closes when you create a room.

1. Launcher > **Online** > **LAN**: turn it on, and pick **This PC**: the network the other PCs are on. Your name is under
   **Settings** > **Game**. Until the game is at 2.11 with the Master Mod, the page has its **Install** button instead. A Master Mod
   you copied in by hand isn't recognised: that button replaces your copy; your save is backed up first and stays.
2. **Play**. Windows may ask once whether the game may use the network: allow it.
3. **To host:** **Online Race** > **LAN Battle** > **Create New**, set up the race, **OK**. When everyone is
   in, each player picks **Go to Track**, and the host **Start Race**.
4. **To join:** **Online Race** > **LAN Battle**, pick the room (**Triangle** refreshes the list), **Yes**.
5. **To leave a race:** **Start** > **Exit**. You go back to the room.

Everyone in a room sees a flag beside your name: the country Windows is set to (on Linux: the locale's). To show another one:
**Settings** > **All settings** > **Country**.

The others see your name with the last number of this PC's address, for example `Jess-23`: letters A-Z,
digits, `-` and `_` (other characters are left out).

If a room doesn't show up (another network, a VPN, some Wi-Fi networks, a PC on Linux), type the host's
address in **Other PCs** on the joining PC: the address the host's launcher shows under **This PC**. Several
addresses go with commas between them.

**Password** (optional, same page): with one, what the game sends on the network is encrypted, and only
PCs with the same password see each other's rooms and can join. Every PC types the same one: letters,
digits, spaces, `-` and `_`. Without it the game talks as a PS3 does, in the clear. If rooms stopped showing
up, check that everyone has the same password, or none. The room connection is encrypted but not protected
against someone changing packets on the way; the race traffic is.

Not available: voice chat, text chat, rankings and the other online services, and play over the internet
without a VPN that puts the PCs on one network (ZeroTier has worked for two players racing between Asia and
the US: join the same ZeroTier network, then pick its address under **This PC**). The game sends nothing to
the internet during LAN play.

**Online parties (test version):** LAN play over the internet without a VPN.

1. Launcher > **Online** > **Parties**: join a party from the list or with its code, or open one (**New party**) and share its
   code (**Invite**).
2. Press **Play** in the launcher. A game that was already running isn't in the party: close it first.
3. In the game, **Online Race** > **LAN Battle**. One player makes the room (**Create New**), the others find it in the list.

Joining a party is not joining a race room: a room is there once somebody in the party has made it. The list of parties says
which have one open, and in a party each player shows where they are: not in the game, in LAN Battle, or in a race room. Parties
with your version of the game come first.

The page shows each player's ping and which player would make the best host. The party list only brings players together;
GT5Link.exe sends the game's traffic straight between the party's PCs, encrypted. Players have joined each other's parties from
different networks; it is still a test version, so say on Discord how it went.

The list of open parties updates by itself every 5 seconds while the page is open: name, players, the drivers in
it, region, note, and **Join** (or the game version it needs, when yours is another). A party with a password asks for it
when you join. When you open a party, pick **Everyone** or **Code only** (then it is in no list; others join
with its code). With **Name in the party list** off (under **Player**, for joining too) you show as "Hidden
driver" in public lists, while the party's own members still see your name. In a party, each player shows how
it is reached when there is no direct way: through another member, or through the lobby (which only passes the encrypted
traffic on), or that it can't be reached. **More** > **Leave** takes you out of the party.

<a id="cruise-parties"></a>

**Cruise parties:** pick **Cruise** as the **Type** when you open a party. The list shows it as a
cruise, so players know nobody will race. In the game, when you make the room, pick **Free Run** in its settings
(2.11's own room setting): everyone drives the track together, with no laps counted and no race started.

<a id="host-check"></a>

**Check host** (in a party of three or more, under **More**) checks everyone's upload. Each PC in turn sends a short burst
(about 3 seconds, like a host sending the race to everyone at once) straight to the others, who measure how
unevenly it arrived and how much was lost. It takes about 4 seconds per player; do it before the room is
opened. The host advice then counts a shaky upload next to the ping, so a player whose line is fine for joining
but poor for hosting (far away, or a busy upload) is no longer suggested as the host. Only players reached
directly are measured; a player on an older launcher, or reached only through a relay, counts by ping alone.

<a id="course-maker-rooms"></a>

**Course Maker tracks in a room** (2.11 with the Master Mod, from reading the game's own scripts; not yet tried
in a room with two PCs): the host can pick one of the tracks made in the game's own Course Maker, in the room's
track choice under the Course Maker category. The game doesn't send the track file: it sends the settings the
track was made from (its scenery, length, corners and so on) and every PC, the host's too, builds the road from
them, so the other players need nothing for it, in LAN play and in online parties alike. Things to know:

- The list shows only tracks the game marks for online races. An older track the game offers to convert first
  (in its Course Maker); after that it shows.
- A track reshaped in [GT5 Course Maker](../coursemaker/README.md) (a road drawn by hand, a real circuit) is
  raced in a room as the game builds it from its settings, without the drawn shape, on every PC. The shape
  works in Arcade, offline. Sending the shape to the others would take a change inside the game's track loading,
  which has not been made.

Without the launcher, in `settings.bat`: `set "GT5_LAN=1"`, `set "GT5_LAN_IP=<this PC's address>"`,
`set "GT5_LAN_ID=Jess-23"` (your name in the room; without it, `Player-` and the address's last number)
and, if needed, `set "GT5_LAN_PEERS=<other addresses>"` and `set "GT5_LAN_PASSWORD=<the password>"`. On
Linux the same as `export` lines in `GT5/settings.sh`; there, without `GT5_LAN_ID`, the name comes from
`PS3_USER_NAME`.

<a id="ghost-laps"></a>

## Ghost laps

Share a Time Trial ghost lap with a short code, and race other players' ghosts.

1. In the game, save a ghost: drive a lap in **Arcade** > **Time Trial**, then **Start** > **Exit** opens the
   Time Trial menu, where the ghost of your best lap can be saved.
2. Launcher > **Save** > **Profiles** > **Edit save** > **Ghosts** lists the ghosts in your save (track, car, lap time).
3. **⋯** > **Share** gives a 6-letter code and a line to paste. Nothing is sent before that.
4. To add someone's ghost: **Add** > **Code**. In the game, **Time Trial** on
   that track, **Start** > **Exit**, then **Load Ghost Replay**.

Things to know:

- A ghost only loads in the same game version it was driven on: 1.xx ghosts in 1.xx games, 2.xx in 2.xx.
  The car must be in your game too (DLC cars need the DLC).
- Close the game before adding a ghost: the game keeps its replay list in memory and would write over it.
  The launcher keeps a copy of the old list next to it (`system.db.backup-<date>`).
- What a code sends: the lap (the game's replay file) with the track, car and time, the driver name
  shown in the game, when the lap was saved, and the game's title ID and version. Codes work for 90 days
  after the last share. Nothing else about you is kept.
- **⋯** > **Save file** and **Add** > **Open file** do the same with a `.gt5ghost` file, no code needed.
- **⋯** > **Remove** takes a ghost out of the game, for example one you added (close the game first).
  Its lap is kept as `replay\replay<number>.dat.removed`.

Without the launcher, from the `GT5` folder: `..\venv\Scripts\python.exe scripts\ghosts.py list`, then
`export <slot> <file>`, `import <file>`, `upload <slot>` and `download <code>` (`--help` for the rest).
On Linux, `../venv/bin/python scripts/ghosts.py list` and the same commands after it.

<a id="lap-times"></a>

## Lap times on Discord

**Edit save** > **Laps** lists the laps you have driven and the time trial that runs in the Workshop Discord's #gt5-laps.
The game writes your laps down from the first time you open it (`GT5_LAP_POST`).
**Link Discord** joins the launcher to your name there, once: type `/link` in #gt5-laps and enter the code. Then pick a lap and
**Send** it. Laps driven by the autopilot, with a changed car or on another track aren't taken. What is sent is
the lap time, the track, the car and what you chose under **Driven with** and **Assists**; the list itself stays on your PC
(`GT5\laps\laps.txt`).

<a id="cars-for-friends"></a>

## Cars for friends

Send a car from your garage to a friend, with a short code or a small file.

1. Launcher > **Save** > **Profiles** > **Edit save** > **Cars** > **Garage** lists your cars.
2. **⋯** > **Share** gives a code and a line to paste. Your friend uses **Add** > **Code** on the same
   page: the car arrives in their garage with its colour, parts, settings and mileage. You both have the car.
3. **⋯** > **Give away** gives the car instead: it leaves your garage as soon as the code is made, and the code works once.

Things to know:

- Cars move only between saves of the same game version: 1.00 with 1.00, 2.xx with 2.xx (Europe and America
  alike). The game keeps cars differently in 1.00 and 2.xx, so a car from the other one is refused with a
  sentence. A car from a DLC pack your friend doesn't have has not been tried.
- Close the game first: it keeps the save in memory and would write over the change. Every change backs the
  whole save up first (**Save** > **Backups** > **Restore** puts it back).
- A given car is kept as a file in `GT5\cars\given`, so it is never lost if your friend doesn't take it: **Add** >
  **Open file** puts it back. The car you drive, the car you lend to friends online and your last car can't
  be given (pick another one in the game first).
- Giving runs on trust between friends: whoever has the file or the code can take the car, and a PC takes the
  same given car only once unless told otherwise (`--again`).
- What a code sends: the car as your garage keeps it (its model, colour, parts, settings, mileage, PP, and
  the names the game shows for it) and the game version. Nothing about you. A shared car's code works for
  90 days after the last share, a given car's for 7 days or until it arrives.
- **⋯** > **Save file** and **Add** > **Open file** do the same with a `.gt5car` file, no internet needed.
- The game draws the car's pictures in the garage itself the first time it shows it.

Without the launcher, from the `GT5` folder: `..\venv\Scripts\python.exe scripts\car_share.py list`, then
`export <number> <file> [--give]`, `import <file>`, `upload <number> [--give]` and `download <code>`
(`--help` for the rest).

<a id="party-games"></a>

## Party games

Tag, Hide and seek, and Cat and mouse in a room, on a free run. The room's owner chooses it (**Party game**, in
the launcher's party page or with F1), and everyone in the room plays along; **Off** leaves you out. A panel at the left shows who is what, the time and the score.

- **Tag**: one is it, and touching another car passes it on. 5 minutes; who was free for longest wins.
- **Hide and seek**: a minute to hide, 5 minutes to be found. Who comes within 10 metres of a hidden car has found it, and
  the found one seeks too. The radar and the course map are away meanwhile.
- **Cat and mouse**: two cars, 90 seconds. The one behind scores within 20 metres, the one in front from 30 metres. Getting
  past, or 250 metres away, is worth 50 points and ends the run. Then the two change places.

UDP port 20140 carries it, and the [player cards](#player-cards), between the PCs. In an online party nothing has to be opened.

<a id="player-cards"></a>

## Player cards

With **Player card** on, a player's page in the room shows the picture, country and line you chose, and your level and licence
from your save. The others see it when they have it on too. Nothing else of the save is sent.

<a id="pink-slips"></a>

## Pink slips

Race a friend in an online party for each other's car. Both players must be in the same [online party](#lan-play).

1. In the party, **More** > **Pink slip**. Choose who to race and one of your cars, then **Offer race**.
2. Your friend opens **More** > **Pink slip** too, chooses a car and presses **Put up**. Both press **Agree**.
3. Race in the game. Afterwards both say who won (**I won** or **<name> won**).
4. When both said the same, the one who lost presses **Give car**: the save is backed up, the car leaves that
   garage and a copy of it is kept in `GT5\cars\given`. The winner then presses **Take car**, and it arrives
   in their garage.

Things to know:

- Nothing moves until both players have said the same. Either can **Cancel** until the car is handed over. If you two
  say different winners, nothing moves.
- It runs on trust between friends: the launcher can't see the race, and a player can still refuse to give the
  car. Only race people you trust.
- Close the game before a car moves, as for [Cars for friends](#cars-for-friends). Both cars must come from
  saves of the same game version (in parties that is 2.11).
- The winner's launcher takes only the car that was put up: a code holding another car is refused.
- One pink slip race at a time per party. The party list keeps it only while the party is open: the cars' names
  and PP, who agreed and who won. The car's code is shown only to the winner.
