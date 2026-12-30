# Modding

There are four ways into the port, from no code at all to changing the PC side itself. The launcher's
**Mods** page has the ones a player uses in one place ([player's guide](docs/MODS-AND-SAVES.md#sharing-mods)): what is
installed, what other players have shared, and the windows that make a mod. Whatever you make, share **your own work only**:
never the game's files, `gt5.exe` builds or the generated code.
When you've made something, tell us with the
[fork/mod form](https://github.com/MormonFTP-hub/gt5-recomp/issues/new?template=4-my-fork-or-mod.yml)
or in the [Workshop Discord](https://discord.gg/xvhGcuD7Kk) (#dev-chat).

## 1. Your own game files

The game reads its data from `GT5\vfs\PS3_GAME` exactly as the disc lays it out, so changing a file
there changes the game on your PC. Keep a backup of anything you replace. To share such a mod, share
your new content and instructions or a tool, never files that came off the disc.

## 2. Textures and HD texture packs

GT5's textures can be written out as files and swapped for your own, at any size, the way HD texture
packs are made for GT4 on PCSX2. This works with both renderers on Windows, DirectX 12 (the default) and
Vulkan, with the same files and names; the Linux build doesn't do it yet.

**Dumping.** Add `set "PS3_TEX_DUMP=1"` to `GT5\settings.bat` (or `play.bat`) and play: every texture
the game shows is written once to `GT5\textures\dump\`, on a background thread. Drive the tracks and
cars you want, then take the line out again. A texture is written once it has stayed the same for 20
frames, so movies, the menus' animated backgrounds and anything else the game keeps rewriting are left
out, as are render targets (pictures the game draws itself, like mirrors), cube maps and 3D textures.
Files already in the folder aren't written again.

Each file is named `<hash>_<width>x<height>_<format>.<dds|png>`, for example
`543D80602521D493_1024x1024_dxt5.dds`:

- The hash (the first 16 characters) is worked out from the texture's pixels, so a texture gets the
  same name every time, on every PC, wherever the game happens to keep it in video memory.
- DXT1, DXT3 and DXT5 textures (nearly everything on tracks and cars) are written as **DDS**: the
  compressed data exactly as the game has it, nothing lost. Paint.NET, GIMP, Photoshop (with Intel's
  Texture Works plugin) and Microsoft's `texconv` open them.
- Everything else (A8R8G8B8 and the 16-bit formats, mostly menus and the HUD) is written as **PNG**
  with alpha, in the colours the game reads.
- `_rect` at the end of a name: the game reads that texture by pixel position, so a replacement has to
  keep exactly its size.
- Some textures are stored upside down or mirrored; that's how the game uses them, so keep them that way.

**Replacing.** Put your file in `GT5\textures\replace\` (sub-folders are fine, say one per pack) with
the same 16-character hash at the start of its name; the rest of the name is up to you. At the next
start the game uses it instead of its own.

- **Any size.** 2x or 4x the original is usual; keep the proportions. `_rect` textures only at their
  own size (`play.err` says so when a file is skipped for that).
- **Formats:** PNG (RGBA or RGB), or DDS in BC1/DXT1, BC2/DXT3, BC3/DXT5, BC7 or uncompressed 32-bit
  RGBA/BGRA. Compressed DDS sizes must be multiples of 4. No cube maps or arrays.
- **Mipmaps:** a DDS's own are used; otherwise they're made when the file loads (except for a BC7 DDS,
  which then shimmers in the distance; save BC7 with mipmaps).
- **For a big pack, use DDS with mipmaps** (BC1 for opaque textures, BC3 or BC7 with alpha). A PNG,
  or a BC1/BC3 DDS without mipmaps, is unpacked to 32-bit colour: 4 to 8 times the video memory, and
  slower to load.
- Files load in the background the first time their texture shows up (the game's own is shown for
  that moment) and are kept for the rest of the session. Changes to the folder are read at the next start.
- For DXT textures the file holds the channels as the game stores them, and the game's channel
  mapping still applies on top (normal maps, for instance, keep working). For the other formats the
  PNG is the finished picture and is used as it is.
- The launcher's **Mods** > **Installed** lists the folders in `textures\replace` as packs, a switch each: switched off,
  one moves to `GT5\textures\off` (kept, not read). **Add file** unpacks a pack's zip into a folder of its own there.
  **Mods** > **HD textures** > **Collect while driving** is the same as `PS3_TEX_DUMP=1`.
- <a id="own-pictures"></a>**A picture of your own**, for a menu background, say: launcher > **Mods** > **Custom pictures**.
  It shows what the game saved, the last seen first: click what your picture shall replace, or drop the picture on it; it is
  cut to the texture's shape. Click one of yours to turn it upside down, take another picture or remove it. By hand: save it as `<hash>_mine.png` in a folder of its own in
  `textures\replace`, with the hash of the dumped texture and its shape, twice the size (a `_rect` texture: exactly
  its size). This works for menus whose background is a still texture; animated backgrounds are not dumped (see above). Which
  texture is the GT Mode menu's background has not been looked up here.
- `set "PS3_TEX_REPLACE=0"` turns replacement off without moving any files, and
  `set "PS3_TEX_DIR=<folder>"` uses another folder instead of `GT5\textures` (it holds `dump\` and
  `replace\`).
- `logs\play.err` shows how many files were found (`[texpack] replace: N texture file(s)`), each file
  where it's first used, any file it can't use and why, and what it did every 10 s.
- With Vulkan, two things differ: a DXT file that two of the game's textures with different channel
  mappings share is used for the first only (the second keeps the game's own; the log says so), and BC7
  files need a graphics chip with BC support (all desktop ones have it).

**Sharing.** Dumped textures come off the game disc: never share them, not even a few as examples or
"originals for comparison". Share only textures you made yourself, as your own download, and never on
this project's GitHub (no textures in issues, pull requests, releases or forks of it), the same rule
as for every other mod here.

### Making an HD pack on this PC

Launcher > **Mods** > **HD textures** makes an HD pack out of the textures your own game saved.
The pack is the game's own pictures made bigger, so it stays on your PC: never share it.

1. Turn on **Collect while driving** and play: drive the tracks and cars you want.
2. Back in the launcher the mod shows some of them before and after. **Open** has the choices: the **Textures** (all of them; tracks and cars, which leaves out the menus; cars only; or standard cars only), the
   **Size** (2x or 4x) and the **Method**. **Disk space** shows roughly what the pack takes.
3. **Make**. You can stop at any time; making it again carries on where it stopped. Changing a choice and making it again
   starts that pack over.
4. Start the game. **Remove** deletes only the packs made here.

What it does, so the pack looks right:

- It runs `GT5TexPack`, which the launcher builds on your PC from `launcher\GT5TexPack.cs` with the C#
  compiler Windows comes with. Nothing is downloaded. The pack is `GT5\textures\replace\HD pack x2` (or
  `x4`); only one of them is used at a time, so making one moves the other to `textures\off`.
- Each file keeps its texture's kind: DXT1 stays BC1 (with its on/off transparency), DXT3 and DXT5 become
  BC3, and the PNG ones stay PNG. Every DDS gets all its mipmap levels, and cut-out textures (fences,
  trees) keep the same share of see-through texels in every level, so they don't thin out in the distance.
- Textures that tile are made bigger as tiles, so no seam shows where they repeat. Normal maps stay
  normal maps (unit length, no added detail), and textures that hold data rather than a picture get no
  added detail. Textures read by texel position (`_rect`) and ones under 16x16 stay as they are. Nothing
  goes over 4096 texels wide.
- A texture another pack that is on already has a picture for (a pack you installed, a theme, a
  livery) is left to that pack: something made by hand beats something made bigger.
- `pack.txt` in the pack lists what was made with which settings; that is how carrying on works.

**Quick.** Lanczos resizing that follows edges along their direction (no stairs on letters and lines), held to the
range of the texels around each new one (so no bright or dark halos), a light clean-up of DXT's 4x4 blocks and
sharper brightness. Rough surfaces such as asphalt, grass and brick also get finer grain, taken from the same texture;
letters and plain paint get none. Same textures in, same files out, on any PC, with nothing to download.

**Real-ESRGAN.** Real-ESRGAN ncnn Vulkan (Xintao Wang and others; BSD 3-Clause and MIT licences) runs the
`realesrgan-x4plus` model on the graphics card and draws more detail into colour textures; normal maps and
data textures still go through the quick method, and transparency always does. The first time you choose it, **Install**
fetches it (`GT5\scripts\add_esrgan.ps1`, into `GT5\deps\esrgan`) after checking it's the authors' own file, and
**Choose folder** takes a copy you already have instead (the one with
`realesrgan-ncnn-vulkan.exe` and its `models` folder).

**Standard cars only.** While it saves textures, the game also notes in `GT5\textures\dump\owners.txt`
which car a texture belongs to, when it can tell: only one car's files were loaded in the 6 seconds before
(and no track's), so look at cars one at a time, in a dealer or your garage. A car is premium when the game
asked for its interior, which it only does for premium cars. These notes are made on Europe 1.00 and 2.11
and the American 2.11 (DirectX 12 and Vulkan on Windows); on other releases **Cars only** and **Standard cars
only** find nothing, and the other two choices work as usual.

**Video memory and stutter.** A pack is read from disk in the background and a file goes to the graphics
card the first time its texture shows up. Reading doesn't hold the picture; handing a file to the card
does. Measured with DirectX 12 on an RTX 4070 Ti SUPER: a 4096x4096 BC3 file with its levels (21 MB) takes
3.5 ms of the frame on average (up to 7 ms), a 1024x1024 one about 1 ms. Many new ones in the same frame (a
new part of a track with an x4 pack) can hold the picture for a moment. `PS3_TEX_UPLOAD_MB=16` sends at most 16 MB of new pack files a frame and the rest a frame or
more later (the game's own texture shows meanwhile). DirectX 12 only; Vulkan sends them as before. As a
guide, an x2 pack takes about 4 times the video memory of the textures it covers and x4 about 16 times; the
estimate on the page is the most it can take, when every texture in it is on screen in one session.

### Liveries

A livery is your own pictures over a car's textures, for stickers, numbers and colours (on a rally car,
say). It never needs the game's pictures to be shared: each PC paints the livery over the texture its own
game saved.

1. **Mods** > **Cars** > **Livery editor** > **New**: turn on **Collect while driving** there and show the car in the game (in a dealer,
   your garage or a race).
2. **New** again shows the textures of the cars you saw, the last one first. Pick the one with the car's sides on it: the editor opens.
3. Add shapes, stripes, numbers, text and your own pictures. Drag to move, pull the corners for the size and the red dot to turn;
   the wheel zooms. Arrows move by one point (Shift: ten), Ctrl + arrows turn and size, Ctrl + Z undoes, Ctrl + D duplicates,
   Page Up and Page Down change what lies on top. With a controller, Cross takes hold of a piece: move, size, turn, one press each.
4. **Save** makes the livery. The game shows it from its next start. If the game saved the same texture in smaller sizes, those
   get it too. **Edit** opens it again.

With a paint program instead:

1. **For a paint program** makes a folder in `GT5\liveries` with `template\`: the textures saved in the last 15
   minutes at twice their size, grouped by car when the game noted which car they belong to (`car <id>`).
   The README there says the rest.
2. In the program, paint on a new layer over the template, then export just your layer, with its
   transparency, as a PNG into the livery's folder (not into `template`), named with the same 16 characters
   at the start. It may be 1, 2, 4 or 8 times the texture's size, up to 8192 pixels a side (the most the
   game takes). Clear parts keep the game's own texture.
3. **Use** puts every livery into `GT5\textures\replace\(Liveries made here)`. The game uses it
   from its next start.

**⋯** > **Share** saves a zip of the livery's `livery.json` and your own PNGs, nothing else. **Add file** on the Mods page
puts one in `GT5\liveries` and makes it; it shows on a PC once that PC's game has saved
the textures it paints over (**HD textures** > **Collect while driving**, show the car once, then **Use**).

What a car allows: a texture is found by its pixels, not by the car, so a livery changes that texture
wherever the game uses it; a texture two cars share (a common badge or wheel) changes on both. Standard cars
have their paint drawn into their textures, so a livery can recolour the whole car. Premium road cars take
their body colour from the game's paint (the paint shop changes it) and their textures hold the details
(lights, badges, grilles), so a livery adds to those; premium racing cars carry their livery in textures
and can be painted over like standard cars. Liveries work with both renderers on Windows, on any game
release (the files are the same texture pack files). Few cars have been tried yet: say in the
[discussions](https://github.com/MormonFTP-hub/gt5-recomp/discussions) how it goes on yours.

### Theme packs

A theme pack is one zip with menu pictures, liveries and music, for a look of your own (a favourite
series' colours, say). **Add file** on the Mods page installs one; **⋯** > **Remove** takes all of it out again.

```
My Theme.zip
  theme.json             { "name": "My Theme", "author": "you", "description": "what it is" }
  textures\              pictures in texture-pack form: <16-character hash>_<anything>.png or .dds (folders inside are fine)
  liveries\<name>\       a livery, as above: livery.json and <hash>_<anything>.png pictures to paint over
  music\<situation>\     songs for one situation, the files directly in that folder
```

- `theme.json` is what makes a zip a theme; it may sit in a folder of its own inside the zip.
- `textures` becomes the pack `GT5\textures\replace\Theme - <name>`. Most menu pictures are PNGs (dump them
  with **Save the game's textures** to get their names); a `_rect` one must keep exactly its size.
- Each `liveries\<name>` becomes `GT5\liveries\<theme name> - <name>`, made as with **Make liveries**.
- The music situations are the folders of the own-music settings: `menu`, `race`, `slideshow`, `prerace`,
  `postrace`, `finish`, `dealer`, `usedcar`, `tuning`, `gtauto` and `reward`; MP3, OGG, FLAC, WAV, M4A, AAC, WMA
  and Opus files. They go to `GT5\themes\<name>\music\<situation>`. Saying yes to its music sets those
  folders (`GT5_MUSIC_<SITUATION>_DIR`) and turns on your own music; the game plays it where its
  **Options** > **Sound** use your own music, as in
  [Can the game play my own music?](docs/FAQ.md#own-music).
- Only put in pictures and music you made yourself or may share. GT5 Recomp ships no theme, and no one
  else's characters or art.

## 3. Game-code mods (`GT5\mods`)

A game-code mod changes instructions in the game's own code. It lives in a folder with a `mod.json`:

```json
{
  "name": "unlock-fps",
  "description": "What it does, in a sentence.",
  "default": false,
  "patches": {
    "1535B865EC7DD58E7704B378B8621532ECF844E1": [
      {"addr": "0x008CFFB4", "orig": "0x8089001C", "new": "0x38800000", "note": "why this works"}
    ]
  }
}
```

- Each patch replaces one 32-bit PowerPC instruction at `addr`. `orig` is the instruction there now
  (checked against your EBOOT, so a mod can't land in the wrong place), and `new` is its replacement.
- Patches are listed per release, under the SHA-1 of the decrypted `EBOOT.elf` that
  `scripts\version_addrs.py` prints. A mod has no effect on a release it has no list for.
- `relift.ps1` collects every mod (`scripts\mods.py`) and builds both versions of each patched
  instruction into the game, so a mod costs nothing while it's off. It is switched at start-up by the
  environment variable `GT5_MOD_<NAME>` (`set "GT5_MOD_UNLOCK_FPS=1"` in `play.bat`), or by
  `"default"` when that isn't set. `logs\play.err` lists each mod as on or off.
- After adding or changing a mod, run `scripts\relift.ps1` and `scripts\build.cmd gt5` again (the
  mod's **Build** button on the launcher's Mods page does both; it runs `update.ps1 -Mods`).

**Data.** A mod can also change data the game loads with its code (a constant, a table, a piece of
text). Those writes go in a `"data"` list, per release like `"patches"`, as hex bytes (here RPCS3's
Aspect Ratio patch for the European game at 2.11, set to 21:9: the screen shape 16:9 becomes 2.39:1):

```json
  "data": {
    "D0EBF42A4F805FE2AF550A6ED089CDFED705DDB4": [
      {"addr": "0x0148EEE0", "orig": "3FE38E39", "new": "4018E38E"},
      {"addr": "0x01494170", "orig": "3FE38E39", "new": "4018E38E"}
    ]
  }
```

They are written into the game's memory once the EBOOT is loaded, before the game starts
(`src\gt5_moddata.cpp`), and only when every `orig` matches what is there, so a list made for another
release is never written. A mod with only `"data"` needs no re-lift and no build: it takes effect at the
next start, switched by the same `GT5_MOD_<NAME>` (`logs\play.err`: `[mods] data: <name> on, ...`).

A patch can also name its place by the code around it, for every release at once: put it in a list
under `"*"` as `{"find": "8089001C 88A90019 7C8407B4", "new": "0x38800002"}`. The first word of that run of
instruction words is replaced (`"at"` picks another), and the run must turn up exactly once in the EBOOT,
or the mod is left out for that copy. Two mods may replace the same instruction; with both on, the one
whose name sorts first wins (for the game's code only; everything else follows the mods' order, **Order and
overlaps** below). `GT5\mods\half-rate` works this way: it makes the game draw 30 frames a
second at real speed (it steps its simulation twice a frame), for about half the frames' work.

**Sharing a mod.** A mod travels as a zip: its `mod.json`, at the top or in one folder, with text files
(`.txt`, `.md`) and a `preview.png` or `preview.jpg` beside it if you like. On the launcher's Mods page,
**⋯** > **Share** makes that zip and **Add file** takes one in; by hand it is
`scripts\mod_tool.py export <name> <out.zip>` and `scripts\mod_tool.py install <mod.zip>`.

- `"name"` is lowercase letters, digits and dashes (48 at most) and is the folder the mod lands in. Four
  names are the port's own: `half-rate`, `unlock-fps`, `real-prices` and `car-stats` (the Car stats window's
  mod; when you share that one, the zip's name becomes the mod's).
- `"author"` and `"version"` are shown under the mod's name on the Mods page; the search there also looks in
  `"description"`. Write it as one or two plain sentences.
- Nothing but the `mod.json`, the text files and the preview picture is copied out of a zip, and nothing in
  it is run: a mod is data the port reads.
- Before a mod goes in, its `"patches"` are checked against the player's EBOOT as a re-lift checks them. A
  mod whose `orig` doesn't match under that EBOOT's own SHA-1 is refused, because it would stop the next
  build of the game. A mod with no list for the player's copy is installed and marked as doing nothing there.
- `scripts\mod_tool.py status` says for every mod in `GT5\mods` whether it fits this copy of the game,
  whether the game was built with it, and what it changes that another mod changes too, and which of the two
  wins.

`GT5\mods\unlock-fps` is the example of the format, and of what a one-instruction change can and can't
do. It takes out the game's own wait for the next screen refresh (RPCS3's "Unlock FPS" patch is the same
change), and that alone does **not** make the game run faster than 60 frames a second here: the port
finishes a frame's flip no more than 60 times a second, and GT5 also follows the PS3's 60-a-second
vertical blank in other places. Measured on 17 Nov 2026 with the mod on: 60.0 frames a second, the same
race clock; with the port's own limit lifted as a test, still 60.0; with the vertical blank at 120 a
second the game fell to 8-18 frames a second and never reached the race. So the mod is kept as a
harmless example, off by default (its own description in the launcher's mod list still promises more;
that text changes with the next version that re-lifts, since a changed `mod.json` means a re-lift). For
more frames on a fast screen use the launcher's **Frame rate** (above 60 in races and replays) or its
**Frame generation**, which leaves the game at 60. RPCS3's own *Unlock FPS* patch (Europe and North America 2.11 and 2.17) does one
useful thing here: the screens where GT5 halves its own rate, B-Spec races and the menus before and after a
race, run at 60 instead of 30 (a race you drive stays at 60). With it on, the lists in a LAN room (the cars
to pick, the room's messages) stop scrolling (Europe 2.11, December 2026; they scroll with it off), so take
it out before LAN play.

Checked on v0.1.100 (17 Nov 2026): `half-rate` gives 29.97 game frames a second at the unmodded race
clock's speed with about 40% less CPU, and 60 frames on screen with frame generation; the in-game
menu (F1) keeps `GT5_MOD_...` lines and your own lines when it saves `settings.bat`.

**RPCS3 patches.** RPCS3's game patches can become mods: the launcher's **Mods** > **Downloads** > **RPCS3** fetches RPCS3's patch list
from rpcs3.net (the same list RPCS3's patch manager uses) into `downloads\rpcs3\patch.yml` and shows
the patches written for exactly your copy (release and update) that can work here. By hand, with any `patch.yml`:

```
venv\Scripts\python.exe GT5\scripts\rpcs3_mods.py "C:\path\to\patch.yml"
venv\Scripts\python.exe GT5\scripts\rpcs3_mods.py "C:\path\to\patch.yml" --add "Aspect Ratio" --set "Aspect Ratio=21:9 (3440x1440)"
```

`--add` writes `GT5\mods\rpcs3-<name>\mod.json` (on by default): instruction changes go in
`"patches"` (then re-lift and build), everything else in `"data"` (next start). RPCS3 writes its
patches while the game runs, but here the code was turned into PC code ahead of time, so a patch that
adds code of its own (most long ones), points a branch somewhere new, or changes code the port didn't
convert is left out whole. The patches are their authors' work: keep the generated mods on your PC.

**Car stats.** Launcher > **Mods** > **Car editor**: pick a car, give it a new
weight, power, torque, rev limit, drag, front weight or price, and **Save** (it writes the mod
`GT5\mods\car-stats`). By hand, a mod changes a car's numbers with a `"cars"` part, by the game's car
labels:

```json
{
  "name": "light-fiat",
  "description": "A lighter, stronger Fiat 500.",
  "default": false,
  "cars": {
    "_500_f_68": {"weight": 450, "power": "x1.5"}
  }
}
```

- `weight` in kg, `power` in PS (the metric horsepower the game keeps; 1 PS is 0.986 hp) and `torque`
  in kgfm. A number sets the value, `"x1.5"` multiplies it, `"+20"` or `"-20"` adds to it. Power and
  torque scale the engine's whole torque curve, so the car really is faster, and its spec sheet shows
  the new figures. Race cars that show no figure take them too: the number is then worked out from the
  curve. Power goes up to 65,535 PS: a mod that asks for more gets 65,535, and the log says so
  (`[carstats] ... the most an engine can have in the game`).
- `rev_limit` in rpm (it can't go above where the car's torque curve ends), `drag` as the Cd figure
  (`0.30`), `front_weight` as the share of the weight on the front wheels in percent (kept between 20
  and 80), and `price` in credits (the dealer's price).
- The gearbox: `final_drive` is the final gear ratio the car starts with (`3.5`; a smaller number
  gives longer gears and a higher top speed, never under 0.1). It goes to every gearbox of the car, the
  one it comes with and the close, super-close and customizable ones of the tuning shop, and the range
  the tuning screen allows grows to take the new figure in. `gear1` to `gear8` are the ratios of the
  gearbox the car comes with (`"gear5": 0.7`); a customizable gearbox, and most race cars' own, has no
  ratios of its own to change, because the game works them out from its **Max Speed** setting.
  `gear_max_speed` in km/h is the top of that setting (`900`, at most 2550). The log says what each
  change did (`[carstats] ... final_drive 5.125 -> 2`). These three were worked out from the game's
  gear table and checked by a test program on its rows, not yet in a race.
- All of the above are read from the database each time the game sets a car up, so they act on every
  copy of the car, yours and the computer's, and are gone when the mod is off.
- The car labels: after a start with a car-stats mod on, `GT5\mods\car_labels.txt` lists every car
  label of your game (`_500_f_68` is the Fiat 500 F '68).
- The label `"*"` is every car: `"*": {"price": "x0.5"}` halves every price at the dealers. A car's
  own entry wins for the fields it sets, and the rest of `"*"` still reaches it.
- `GT5\mods\real-prices` (it comes with the port, off) is a `"cars"` part of `price` only: about
  410 cars at their real-world price, one credit to the US dollar, with the reason for each in its
  `prices.txt` ([Real-world car prices](docs/MODS-AND-SAVES.md#real-prices)).
- Any other column, by table and byte offset in the row: `"CHASSIS+22:u16": 1400` (the tables of the
  game's car database, such as CHASSIS and ENGINE; types u8, s8, u16, s16, u32, s32, f32). With
  `set "GT5_CARSTATS_LOG=1"` the log lists every row the game reads, to work columns out. The key can
  also be a row's whole label instead of a car's, for the rows of upgrade parts (`ge_s2000_99_d` is
  that car's fully customizable gearbox).
- Columns found in the game's code that have no name of their own yet (values are whole numbers,
  big-endian; from the 1.00 game, and the 2.11 code reads the same places):

  | Column | What it is |
  |---|---|
  | `CHASSIS+36:u8` | Height of the centre of gravity. The unit isn't known: multiply it (`"x0.9"`). |
  | `BRAKE+3:u8`, `BRAKE+4:u8` | Front and rear brake strength. The unit isn't known: multiply. |
  | `GEAR+0:u16` to `GEAR+14:u16` | Gear ratios, 1st to 8th, times 1000 (`3827` is 3.827). Only cars where `GEAR+37:u8` is 0: the others (about 220 race cars) have no ratios, the game works them out from a top speed. Keep the number of gears and their falling order. |
  | `GEAR+22:u16` | Reverse gear, times 1000. |
  | `GEAR+28:u16` | Final drive, times 1000. Set `GEAR+24:u16` (the lowest the setup screen allows) and `GEAR+26:u16` (the highest) with it: the game pulls +28 back into that range, and in most cars all three are the same. |
  | `DRIVETRAIN+20:u8` | 4WD cars: the share of the torque that goes to the front, in percent, kept by the game between `+18` and `+19`. Not the Skyline GT-Rs, where the number means something else. |
  | `CHASSIS+47:u8`, `CHASSIS+50:u8` | Front and rear downforce (0 on most road cars), kept between `+45`/`+46` and `+48`/`+49`. |

  The GEAR, DRIVETRAIN and downforce columns are a car's **settings**: the game copies them into the
  car when the car is made (bought, or put on the track in Arcade) or the part is fitted, and the car
  keeps them in your save. So a car already in your garage doesn't change, and a car bought with the
  mod on keeps the numbers after the mod is off. Back the save up first (launcher > Mods). This comes
  from reading the game's code; it has not been tried in the game.
- Leave these alone: columns that hold the ID of another row (a wrong one gives the car garbage), the
  drivetrain type, the number of gears, the length of the torque curve, the wheelbase and track widths
  (the 3D model's wheels stay where they are), and the tables many cars share (tyre compounds,
  steering), where one change hits every car.
- The game's files don't change and nothing is built: the numbers change as the game reads them, from
  the next start, and with the mod off the car is as it always was (`logs\play.err`: `[carstats] ...`).
- In LAN play and online parties, a player with a car-stats mod on has `-mod` at the end of their name.
- It works on the Windows build, on the releases whose code it knows (Europe 1.00 and 2.11 so far).

**Engine swaps.** **Mods** > **Engine swaps** gives a car the engine of another car and
shows power, torque, rev limit, weight and PS per tonne before and after (it writes the mod
`GT5\mods\engine-swap`). By hand, two more fields of the `"cars"`
part take a car label instead of a number:

```json
"cars": {
  "_180sx_x_96": {"engine": "r34_gtr_v_99"},
  "miata_us_89": {"engine": "lfa_10", "engine_sound": "miata_us_89", "weight": 1000},
  "s2000_99": {"engine_sound": "lfa_10"}
}
```

- `engine`: the car's whole engine row (ENGINE in the car database) becomes the other car's: the torque
  curve and its rpm points, the rev limit, the figures and engine texts the spec sheet shows, and the
  engine sound. The gearbox, the drivetrain, the weight and the car's own tuning parts stay; changes to
  `power`, `torque` or `rev_limit` (in any mod) apply on top of the new engine.
- `gearbox`: that car's gearbox (its ratios, its final drive and the range of its Max Speed setting), for each of the
  car's gearboxes the other car has too. With `engine`: an engine that makes its power at 8,000 rpm is no faster in a car
  geared for 5,000. The launcher's **Engine swaps** writes it along.
- `engine_sound`: only the engine sound number (`ENGINE+0:u32`, the first word of the row) becomes the
  other car's. With `engine`, the car's own label keeps its own sound; alone, it gives a car another car's
  sound and nothing else. The game builds a car's engine sound from this word of the engine row the car
  has fitted (MCarParameter's getSoundID). Two files belong to a number: `carsound/engine/<number>`, and the exhaust in
  `carsound/normal0` to `normal3` or `carsound/turbo0` to `turbo3`, by the car's turbo and exhaust stage. Many race and
  tuned cars have only one of the eight, so the port takes the nearest there is (`logs\play.err`: `[swapsound] ...`).
- `"*"` can't take an engine (it is given car by car). A car label the game doesn't have is left out with
  a `[carstats]` line in `logs\play.err`, and the car keeps its own engine.
- With a mod that has a `"cars"` part on, the game also writes `GT5\mods\car_specs.txt` (every car's stock
  power, torque, rev limit, weight, engine sound number and drive), which the window reads.
- A swap in the save instead, for one car of your garage, is possible too but not built: a car's
  `carparameter` in `t_garage` keeps the row IDs of its fitted parts (see the save editor below), so
  writing another car's ENGINE row ID there swaps the engine of that one car, sound included, with no mod
  and in any copy of the game, and the car keeps it when shared with `car_share.py`.

**Files.** A mod can bring its own copy of a file of the game. Put it in a `files` folder beside the
`mod.json`, under the path the game knows the file by:

```
GT5\mods\my-cars\mod.json        {"name": "my-cars", "description": "What it does.", "default": false}
GT5\mods\my-cars\files\specdb\GT5_JP3009\GENERIC_CAR.dbt
```

- With the mod on, the game gets your file whenever it loads the file of that path; with the mod off it
  gets its own. The game's files on disk never change and nothing is built: a switch on the launcher's Mods
  page (or `GT5_MOD_<NAME>`), and it takes effect at the next start (`logs\play.err`: `[modfiles] ...`).
- It covers every file of the game's own data that the game opens by its path, in two ways:
  - The files the game loads whole: the car database's tables (`specdb\...`), the game's texts
    (`projects\...\rtext.rt2`), XML and text lists (`textdata\...`), fonts, the menus' sound banks, event
    and course data, the music list. The port hands the mod's file over in place of the game's.
  - The files the game streams or reads piece by piece: car and track models, textures, sounds, the game's
    scripts and the menus' packs. At the start the port sets the mods' files out in a `gt5mods` folder
    inside the game's data folder on the PC (`hdd0\game\<title>\USRDIR`; as links, which take no room, or
    as copies when the mods are on another drive), and when the game looks a path up that a mod has, it is
    sent to that file and opens, sizes and reads it itself. This part is still experimental and
    off until `set "GT5_MODS_STREAM=1"` is in `GT5\settings.bat`; without it a mod reaches the files loaded
    whole. Tried so far only at the start of the game, with two of its scripts and a menu
    pack: models, textures, sounds and music have not been tried, so some kinds may not work yet. Say what
    you find in the [discussions](https://github.com/MormonFTP-hub/gt5-recomp/discussions).

  A file inside one of the game's own pack files (a menu pack's pictures, say) is not a path of its own:
  replace the whole pack. A new file (a path the game's data doesn't have) is used only when something the
  game reads names it, and it doesn't show up when the game lists a folder.
- **Finding a file's path.** `set "GT5_MODS_DUMP=paths"` in `GT5\settings.bat` writes
  `GT5\mods_dump\paths.txt` while you play: every file of the game's data it opens, in the order it first
  did, and how (`whole`: loaded whole; `size`: its size was asked; `open`: opened by its path, so a file
  with `open` and not `whole` is streamed or read in pieces; `mod`: a mod's file was handed over). Play the
  part you want to change, then look the file up there.
- To get a file to start from, add `set "GT5_MODS_DUMP=1"` to `GT5\settings.bat`, start the game and go to
  the part you want to change. Every file the game loads whole is written, unpacked, to
  `GT5\mods_dump\` under its path (and `paths.txt` is written as above). Copy the one you want into your
  mod's `files` folder, keep its path, and change it. Take the line out again when you have your files.
  `set "GT5_MODS_LOG=1"` lists each mod file in `logs\play.err` as the game takes it
  (`[modfiles] served ...` for a file loaded whole, `[modfiles] sent ...` for one it reads itself), so you
  can see that yours was used.
- A file the game does not load whole never reaches the dump by itself. Name it and the game loads it once
  at the start, so the dump has it: `set "GT5_MODS_FETCH=scripts/gt5/bootstrap.adc;scripts/gt5/init_sound.adc"`
  beside the dump line (paths with `;` between them, as `paths.txt` writes them). `set "GT5_MODS_LOG=2"`
  also lists every path the game looks up in `logs\play.err` (`[modfiles] path: ...`).
- A mod file has to be unpacked (the dump writes them that way; a file the game keeps packed starts with
  the bytes `C5 EE F7 FF`, and such a mod file is left out), not empty and at most 256 MB. Some files are
  loaded into room the game set aside beforehand: a mod file larger than that room is not taken, and the
  game reads its own (the log says so). The same goes for the few files the game reads with a key.
  When two mods bring the same file, the one higher on the Mods page wins (**Order and overlaps** below).
- A file you wrote yourself is yours to share: zip the mod's folder and have people unpack it into
  `GT5\mods`. The launcher's **Share** and **Add file** leave a
  `files` folder out. A changed copy of a game file still holds the game's data: share your changes (a
  script, or a list others apply to their own dump), not the file.
- In LAN play and online parties, a player with such a mod on has `-mod` at the end of their name.
- The game's file code is found by its instructions, not by a fixed address, in all five releases this
  port knows: Europe 1.00, Asia 1.00 and 2.01, Europe / US 2.11 and Europe 2.17 (US 2.11 is expected to be
  Europe 2.11's code); on any other copy the game reads its own files. Checked on Europe 1.00 on Windows, at start-up only:
  the game took a test mod's car table, a text file and a font list, loaded other fonts as the changed list
  said, and read two scripts and a menu pack from a mod's folder. The other releases, the Linux build and a
  changed file in a race are untried.

**Events.** Launcher > **Mods** > **Event editor**: prize money, experience and laps
for every event of the career at once (`x2` doubles, a number sets, `+1` adds), the opponents' skill and the
game's catch-up, and the start of the A-Spec races (on the grid or rolling). It writes a mod like any
other, `GT5\mods\event-changes\mod.json`, and you can write the same part by hand for more. Its laps are not
in the mod: they are the setting `GT5_RACE_LAPS`, which All settings and the F1 menu show too. It reaches A-Spec
and B-Spec only, and comes after a mod's own `laps` for an event or a folder but before any mod's `"*"`:

```json
{
  "name": "my-events",
  "description": "Twice the prize money, longer races, and a rich Sunday Cup.",
  "default": false,
  "events": {
    "*": {"prize": "x2", "experience": "x1.5", "laps": "x2"},
    "aspec_race/r101": {"prize": 50000, "penalty_level": 0}
  }
}
```

- The game's events are XML files in its own data, `textdata\gt5\<folder>\<file>.xml`: `aspec_race`,
  `bspec_race` and `special_event` on the European 1.00 game, 220 files, each with one `<event>` per race.
  A key of `"events"` is such a file as `<folder>/<file>`, a whole folder as `"<folder>/*"` (for example
  `"aspec_race/*"`), or `"*"` for every event file. A file's own entry comes first, then its folder's, then
  `"*"`, field by field. `GT5_MODS_DUMP=1` (above) writes the files to read as you open
  events in the game; `textdata\gt5\aspec_race\gamelist.xml` says which file is which event.
- A field is the name of a tag in the file, and it reaches every `<tag value="number" />` of that name:
  `prize` (the prize table, first place first), `point` (the experience table), `race_limit_laps`,
  `ai_skill`, `penalty_level`, `entry_num` and so on. Three have a name of their own: `experience`
  (`point`), `laps` (`race_limit_laps`) and `opponents` (`ai_skill`, `ai_skill_breaking` and
  `ai_skill_cornering`; most events have these at 100 already, and what a higher number does is not known)
  and `catch_up` (the six `<param>` numbers of a race's `<boost_params>`, and only those: the game's rubber
  band, which its script hands to the race as `setBoostParams` (a boost for the cars in front and behind,
  with its most and its least). 139 of the 1.00 career's races have `6 6 20 50 30 100`, 54 have all six at 0,
  which is how `"catch_up": 0` leaves every race; what each of the six does in a race has not been worked out).
- A value is a number (set), `"x1.5"` (times), `"+2"` or `"-2"`. A number below 0 in the file means "not
  used here" and is left alone, laps stay at 1 or more where the race has laps, and a race by time keeps
  its 0 laps.
- `start` is a word: `"grid"` (a standing start on the grid) or `"rolling"` (the game's own rolling start,
  two by two, as its oval races have). `"aspec_race/*": {"start": "grid"}` is what the window's **Start of
  A-Spec races** writes. It changes only the career's races (`aspec_race` and `bspec_race`, in a file's own
  entry, its folder's or `"*"`), only a race that starts on the grid or rolling already, and never an
  endurance race (one by time, or of 40 laps or more): licences, special events, time trials, rally and
  drift events keep their own start whatever the mod says, and the log says when a `start` is left out.
  On the European 1.00 game the A-Spec events have 16 such starts to change to the grid, and the whole
  career 276 to change to rolling.
- `shuffle` is a seed (a whole number), in `"aspec_race/*"`, `"bspec_race/*"` or `"*"`: that folder's list
  of events (`gamelist.xml`, one line per place in the career) is shuffled. An event changes places only with
  events of the same number of races, the same kind (championship or not) and a required level in the same
  band of five (0-4, 5-9, ...). The game reads an event's file, title and picture by the event, and its
  results and prize by the place, so each event keeps its own rules (the cars it allows), prize money and
  name, a place keeps its results and its prize car, and every event is still there once: the career can
  still be finished. The same seed gives the same order on every PC. **Mods** > **Shuffled career** writes
  such a mod (`shuffled-career`) and can shuffle the prize cars still to be won in the save as well
  ([Career](docs/MODS-AND-SAVES.md#career)). On the 1.00 game, seed 1234 gives 25 of the 54 A-Spec places
  and 33 of the 54 B-Spec places another event.
- The game's files don't change and nothing is built: the numbers change as the game loads an event, from
  the next start, and with the mod off every event is as it always was. `set "GT5_EVENTS_LOG=1"` writes a
  line to `logs\play.err` for each event file changed (`[events] aspec_race/r101: 48 number(s) changed`).
- Such a mod is only its `mod.json`, so **Share** and **Add file** carry it whole.
- Leave alone what you don't know: the number of cars (`entry_num`, `racers_max`, `entry_max`) has to fit
  the track's grid, and the regulation numbers decide which cars may enter.
- Europe 1.00 and 2.11, as for **Files**. Checked here: the real code on its own against all 220 event
  files of the 1.00 game (every number as asked, nothing else touched, each file still valid XML of the
  same size), and a start of the game with such a mod on; `catch_up` changed 1635 numbers, all inside
  `<boost_params>`; `shuffle` kept every list's places, levels, counts and kinds, only moving the event
  numbers within their groups. Not tried: an event in the game, a race with `start`, `opponents` or `catch_up` changed, and a
  shuffled career in the game. 2.11's scripts load the same `textdata\gt5\<folder>\r<number>.xml` files (read in its
  scripts, not tried in the game).

**Races of your own and Seasonal Events packs.** `GT5\scripts\race_maker.py` (the launcher's **Mods** > **Race maker**)
writes whole event files with the **Files** part above, and `GT5\scripts\seasonal.py` (**Seasonal Events**)
puts packs of such races in the game ([player's guide](docs/MODS-AND-SAVES.md#own-races)).

- A race is a small JSON file, `.gt5race` (`"format": "gt5-race"`, version 1): a `name`, up to six `races`
  (`track` as the game's course table names it, `reverse`, `laps` or `minutes`, `time`, `clock`, `weather`
  `dry` / `changing` / `rain`, `start` `grid` / `rolling`, `prize` first place first, `experience`), a `field`
  (the opponents' `cars` by label, `count` with you included, `skill`, `grid` `back` / `middle` / `front`),
  `rules` for your car (`max_power`, `max_pp`, `tyres` the softest allowed, `drive`, `turbo`, `year_from`,
  `year_to`, `countries`, `cars`) and `options` (`penalty`, `pit`, `damage`, `tyre_wear`, `fuel`, `catch_up`).
  `race_maker.py`'s first lines have an example; anything it doesn't know is refused with the reason.
- The event file it writes has the layout of the game's own A-Spec files (`<GameParameter version="106">`, the
  same tags in the same order; opponents as a shuffled list of plain car labels, as some of the game's own
  events have). The prize table is filled to 16 places from the first along the game's usual curve when fewer
  are given.
- **In place of an A-Spec event:** a mod `GT5\mods\race-<name>` with `files\textdata\gt5\aspec_race\r<file>.xml`
  for the event at that place of `gamelist.xml`, and `"custom_race"` in its `mod.json` (what it was made from;
  other tools leave the key alone). Only a place with the same number of races and the same kind (championship or
  not) is offered, the new file is never bigger than the game's own (the room the game sets aside for it is not
  known), and a place another mod's files already replace is refused. The game reads the event's name, picture,
  results and prize car by its place, so those stay as they were. With `shuffled-career` on, the file follows
  its event to its new place: the tool says so. The places come from the European 1.00 lists, or from the game's
  own `gamelist.xml` once `GT5_MODS_DUMP=1` has written it to `GT5\mods_dump`.
- **My Game (2.11 with the GT5 Master Mod):** the Master Mod reads `/APP_DATA_RAW/mygame/000.xml` to `999.xml`
  (`GT5\hdd0\game\<title ID>\USRDIR\mygame` here), one race each (`SINGLE_RACE`, the allowed cars under
  `<constraint>`). The tool takes the lowest free numbers and keeps `mygame\gt5recomp_races.json`, so it only
  ever removes or moves its own files, and never one you changed since. The title is left empty (its format is
  not known).
- **Share code:** `GT5R-`, then base 32 (Crockford's letters: O and I/L read as 0 and 1, dashes and spaces
  ignored) of a version byte, the race's JSON without its default values, packed with deflate and a fixed
  dictionary, and a CRC-32 check. A mistyped code is refused, not misread.
- **A pack** (`GT5\seasonal\<pack>.txt`) is plain text: `pack`, `title`, `ran`, `source` lines, `rules`,
  `field`, `cars`, `prize-car`, a `choice` line naming every value the port chose itself, then a `race:` block per
  race (`laps`, `prize`, `reverse`, `weather` ...). `seasonal.py`'s first lines have the format; `seasonal.py
  build my-pack.txt` checks one. The week's pack: the packs in name order, one a week from Monday 5 January 2026,
  the same on every PC.
- **What is still missing for true extra events** (a new event next to the game's own, on 1.00 and on 2.11 without
  the Master Mod): a new line in `gamelist.xml` and a title for it (both could come from the **Files** part), result
  rows for the new place in each save's `t_aspec_race` (a save tool could write them), and an event screen that
  shows more places than the game's own: that last part is not found yet, so the tools replace a place instead.
- Europe 1.00 and 2.11, US 2.11, with or without the Master Mod (My Game needs it). Checked here: the tests in
  `GT5\scripts\tests\test_race_maker.py` and `test_seasonal.py`, every tag written against the 220 event files of
  the European 1.00 game. Not tried in the game: any race written this way, PP limits on 2.11, and whether a
  place's result 0 is a win (the packs read it so).

**Order and overlaps.** The mods have an order: the list on the launcher's Mods page, top first, kept in
`GT5\mods\order.txt` (one mod folder a line; lines starting with `#` are notes; folders it doesn't name come
after, in name order). **⋯** > **Move up** and **Move down** change it. When two mods that are on change the same thing,
the one that comes first wins and the other's change to that one thing is left out (the rest of it still
applies), and the log says so:

| Both change | What is left out of the later mod | `logs\play.err` |
|---|---|---|
| The same file (`files`) | its copy of that file | `[modfiles] <mod>: <path> left out (the mod X has it too, and comes first)` |
| The same car field (`cars`) | that field for that car; for `"*"`, that field for every car | `[carstats] <mod>: <car> <field> left out: the mod X changes it too, and comes first` |
| The same event field (`events`) | that field in that event file | `[events] <mod>: <file> <field> left out: ...` |
| Bytes of the game's data (`data`) | its whole `data` list for this copy | `[mods] data: <mod> left out: it changes bytes the mod X changes too, and that one comes first (...)` |
| The same instruction (`patches`) | as above: the name that sorts first wins, whatever the order | |

A `data` list made for use on top of another mod (its `orig` bytes are that mod's `new` ones) is not an
overlap: it is written after it (`..., on top of the mod X`). At the start the log names the order when there
are two or more mods (`[mods] order (mods\order.txt, the first wins where two change the same thing): a, b`).
`mod_tool.py status` lists every such pair (`"conflicts"`).

<a id="mod-list"></a>

**The shared list.** The launcher's **Mods** > **Downloads** shows `mods-index.json` from the published
repository: the mods players have shared, with who made each. **Install** downloads that one mod's zip, from its `zip` address
(https only). The launcher checks the zip's size and
SHA-256 against the entry before it installs it the way **Add file** does, and `mod_tool.py`
checks the SHA-256 once more. A mod of the list that is here shows *Installed*. When the list has another copy
of it (another SHA-256 than the zip it came from, or, for a mod that came another way, another version) it
shows *Update*, and **Update** puts the list's copy in its place, with the same checks; its switch and its place
in the order stay. Which zip each mod of the list
came from is kept in `GT5\mods\.from-list.json`. The file:

```json
{"format": 1, "mods": [
  {"name": "light-fiat", "title": "Light Fiat", "author": "you", "version": "1.0",
   "description": "A lighter, stronger Fiat 500.", "changes": ["cars"], "releases": ["Europe 1.00"],
   "eboots": [], "zip": "https://example.com/light-fiat.zip", "size": 812,
   "sha256": "<64 hex digits>", "page": "https://example.com/light-fiat"}
]}
```

- `name` is the mod's name (its folder), `changes` some of `code`, `data`, `cars` and `events`, `eboots` the
  EBOOT SHA-1s its `patches` and `data` lists are for (`["*"]` for a list that finds its place by the code
  around it, `[]` when it has neither: it fits every copy), `releases` words for people. `page` is optional.
- `mod_tool.py index-entry <mod.zip> --url <https link to the zip> [--page <link>] [--releases "Europe 1.00"]`
  prints the entry for a zip, from its `mod.json` and its bytes. `mod_tool.py index-check mods-index.json
  [<mod.zip>...]` says what is wrong with the file, and whether each zip is the one its entry names.
- A mod with a `files` folder can't be in the list: a mod zip doesn't carry one.
- `GT5_LAUNCHER_MODS_INDEX=<file or https address>` makes the window read another list (for testing one).

<a id="get-listed"></a>

**Getting your mod into the list.** The list is a file in the repository, so a mod gets in with a pull
request on GitHub:

1. Make the zip with **⋯** > **Share** on the Mods page (or `mod_tool.py export <name> <out.zip>`) and put it at
   an https address that keeps serving exactly that file, such as a release of a GitHub repository of your
   own. Give each new version a file of its own (`light-fiat-1.1.zip`): players who have the old one then
   see *Update*.
2. `python GT5\scripts\mod_tool.py index-entry light-fiat-1.1.zip --url <that address> --releases "Europe 1.00, Europe 2.11"`
   prints the entry (`--page` adds a link to a page about the mod, such as its #gt5-mods post).
3. Fork the repository, add the entry to `mods-index.json` (for a new version, replace your old entry), and
   run `python GT5\scripts\mod_tool.py index-check mods-index.json light-fiat-1.1.zip`: it should say
   "nothing wrong". Open a pull request that says what the mod does and that it is your own work.
4. The pull request's check (`.github/workflows/mods-list.yml`) downloads each mod's zip from the list and
   runs the same `index-check` on it. A maintainer reads the `mod.json` and merges it. Not listed: a mod
   that holds files from the game or the disc, someone else's work without their leave, or a copy of
   RPCS3's patch list (players get that one under **Downloads**, too).

<a id="race-code"></a>

**Mod sets and the race code.** **Mods** > **Installed** > **Mod sets** keeps sets of mods under names of
your own: **Save** takes the mods that are on now, and **Use** turns that set's mods on and every other mod off
(from the next start) and puts their order first. The frame-rate mods
stay as the **Frame rate** row has them. Sets are kept in `GT5\mods\profiles.json`.

**Online** > **Player** shows your **race code**: 8 characters
(`7F3K-QX2M`) made from what the mods that are on change in a race, so that players can check before a
LAN race that they have the same cars and the same rules. `0000-0000` means no such mod is on.

- What counts: car values (not the dealer's price), the game's code and data (the lists for this copy of the
  game), the files in a mod's `files` folder (by their contents), and, where two of these mods change the
  same thing, which of them wins. The same mod from the same zip gives the same code on every PC; a mod
  changed by hand gives another.
- What doesn't: event changes (prize money, experience and laps are the career's), the frame-rate mods, and a
  mod whose `mod.json` says `"race": false` when it changes only game data or files (a colour or text
  change, say). Car values and game code always count.
- **Copy my list** puts a line such as `GT5 mods for racing 7F3K-QX2M: light-fiat:1a2b3c` on the
  clipboard. Paste a friend's line under **A friend's code or list** and **Compare** says which mods only
  one of you has, which you both have in different copies, and whether the same mods win in another order.
  A code alone says only whether the two are the same.
- `python GT5\scripts\mod_profile.py code`, `compare "<code or list>"`, `list`, `save "<name>"`,
  `use "<name>"` and `delete "<name>"` do the same from a command prompt (on Linux too, with
  `GT5/settings.sh`).

To try a data change without making a mod, use `set "PS3_POKE32=<address>=<value>"` (hex, big-endian
32-bit words, comma separated; `logs\play.err` shows the old values). A change that has to work out
its values while the game loads does as `GT5\src\gt5_widescreen.cpp` does for ultrawide: a function
registered with `ps3_on_loaded` runs once the EBOOT is loaded and before the game starts, checks the
values it expects, and writes the new ones.

Finding what to change: the lifted code in `GT5\generated` is readable C++ with one function per game
function (`func_<address>`), and the scripts help you watch the running game:

| Script | Use |
|---|---|
| `gstack.py`, `hoststack.py` | Where each game thread is right now (game and PC call stacks). |
| `gwatch.py`, `gmem.py`, `gvar.py` | Watch or read the game's memory while it runs. |
| `showfn.py`, `opdrefs.py` | Show a game function, and who refers to it. |
| `profsym.py` (with `prof.ps1`) | Where the CPU time goes, per thread. |

## 4. The PC side (ps3recomp)

Everything that stands in for the PS3's hardware and system software is C/C++ in `ps3recomp`, patched
by `GT5\patches\ps3recomp.patch`:

| Area | Where |
|---|---|
| Graphics (the RSX drawn with Direct3D 12) | `libs/video/rsx_live_draw.c`, `rsx_dispatch.c`, `rsx_fp_decompiler.c` (shaders) |
| Texture dumps and packs | `libs/video/rsx_texpack.c` (files, hashes), `rsx_live_draw.c` (`ld_tp_*`, DirectX 12), `rsx_draw_engine.c` (`eng_tp_*`, Vulkan) |
| Controller | `libs/input/cellPad.c` |
| Sound | `libs/audio/cellAudio.c` |
| Movies | `libs/codec/` |
| SPU (the PS3's co-processors) | `runtime/spu/` |
| Files and saves | `runtime/ppu/ppu_fs.cpp`, `libs/system/cellSaveData.c` |

Change the files in `ps3recomp\`, then `GT5\scripts\build.cmd gt5`. Put anything that might not suit
everyone behind an environment-variable switch (`getenv`), as the existing changes are. To share it,
fork this repository and refresh the patch from your `ps3recomp` folder:

```
git -C ps3recomp diff --output=../GT5/patches/ps3recomp.patch
```

<a id="making-content"></a>

## Making content (for artists)

Players ask for three kinds of content: racing liveries (a Super GT season, say), new cars (a Daewoo Tico),
and tuner parts (an RE Amemiya body kit). This section says what each needs from an artist today and which
parts of the pipeline the port still lacks. Share only what you made yourself or may share: no files from
the game, no pictures taken from elsewhere, and no car makers' or sponsors' logos you have no leave to use.

| Content | Works now | What the artist needs | Still missing in the port |
|---|---|---|---|
| Racing liveries | Yes, as **Liveries** (section 2): your PNG over a car's texture, shared as a zip of your own pictures. Racing cars (Super GT among them) and standard cars carry their whole livery in textures. | A paint program with layers and PNG export; the template from **New livery**; the game, to look at the car. | A picture of where each part of a texture lands on the car (today: paint, **Make liveries**, look at it in the garage or Photo Mode). Which car a texture belongs to is noted on Europe 1.00 and 2.11 and the American 2.11 only. Liveries and theme packs are not in **Find mods** yet: share the zips in the Workshop Discord's #gt5-mods forum. |
| A season's pack (several cars' liveries, menu pictures, music) | Yes, as a **theme pack** (section 2). | As above, for each car. | The same. A theme replaces textures for everyone who installs it; it can't add a car's name or a new team to the game's texts without a `files` mod (section 3, **Files**). |
| New cars | No. | A 3D model, its textures, numbers for the car database, a sound. | The game's car model format (model containers that start with `MDL3`) is not worked out here: no reader, no writer, no exporter from a 3D program. A mod's `files` folder can stand in for a car's model files by their paths (the game keeps them under `car/hq`, `car/race` and `car/interior`, the wheels under `wheel/hq` and `wheel/race`), but streamed files like these are experimental (`GT5_MODS_STREAM=1`) and untried with models. A car of its own also needs a row in the car database and in the dealers' lists, which no one has tried to add: the car-stats part (section 3) changes the numbers of cars the game has, it doesn't add cars. So for now a "new car" could only take an existing car's place, once the format is known. |
| Tuner parts (body kits, wings, wheels) | Only their numbers: a car-stats mod can give a car a tuned car's power, weight, gears and downforce (section 3). | For looks: the same as a new car. | GT5 has no slot for a body kit: a kit is a different model of the car, so it waits for the model format, as above. Its wheel and parts shops have fixed lists in the game's tables; adding to them has not been tried. A tuner's livery over one of the game's own tuner cars works today as a livery. |

**The order that would help most.** 1) A picture of each texture's place on the car (a template with the
car's outline), so livery work needs fewer trips into the game. 2) Liveries and theme packs in the shared
list, with the same pinned downloads as mods. 3) The car model format: reading a model, then writing one,
then a model of the same car changed and put back through a `files` mod. Only after that new cars and body
kits. If you know the format, or a tool that reads it, say so in the
[discussions](https://github.com/MormonFTP-hub/gt5-recomp/discussions).

## Ideas people would like

Mods that players of this game and of other racing games ask for most, and that nobody has made for this
port yet. Each line says where such a mod would start. If you start on one, say so in the
[discussions](https://github.com/MormonFTP-hub/gt5-recomp/discussions) so work isn't doubled.

| Mod | Where it would start |
|---|---|
| More in the car data feed (`README.md`: Car data for other programs): the car's place on the track and which way it points, tyres, suspension, wheel speeds | `GT5\src\gt5_telemetry.cpp` reads what was found so far; these are not kept as plain numbers and still have to be traced in the game's code. |
| Career changes: new events, prize cars, bigger grids, harder computer drivers | Prize money, experience, laps, the opponents' skill, the game's catch-up and grid or rolling starts are done (section 3, **Events**), and the same `"events"` part reaches any other number of an event file. Prize cars are in the save, not the game's files (`t_event_present`, the car in `carcode`, the event by its place: `argument1` = the place's game id); the Career window can shuffle the ones still to be won. A new event (a new place) is harder than a new file: the save holds a results row for every race of the 54 A-Spec places (`t_aspec_race`, `event_id` = game id x 100 + race), made with the save, so a new place would also need rows added to each save; its title (`r<file>t`) and flyer (`piece/flyer/r<file>.img`) come by its file number from the game's own text and picture packs; and whether an event screen shows more than its places has not been seen. An existing place can be given another event through a mod's `files` folder (its `r<file>.xml`). |
| Engine sound packs | The game's car sound files (in its own data: section 1), one set per engine sound number (the first word of the car's ENGINE row): `carsound/engine/<number>.esgx`, and one of `carsound/normal0..3` or `turbo0..3/<number>.esgx` (the paths the game builds, Europe 1.00 0x004EC6C4 / 0x004EC890). They are streamed, which a mod's `files` folder reaches (section 3, **Files**; `paths.txt` names them), but that has not been tried with sounds yet. `GT5_SOUND_ORIGINAL` (docs\GAME-VERSIONS.md, **Original sound for some cars**) serves the game's own files of chosen numbers this way while the GT5 Sound mod is on. |
| More HUD pieces (a radar, tyre data, sector times) | The port's own overlay: `ui_build_car` in `GT5\src\menu\gt5_menu_ui.cpp` draws the pedal display and the lap time difference from the car data. |
| Replay to video file | The port side: write the frames it presents and the sound it plays while a replay runs. The game's own export asks the PS3's recorder (cellRec), which `libs/misc/cellRec_hle.c` in the runtime answers with a failure today. |
| Photo Mode pictures above 1080p | The screenshot key (`README.md`: Screenshots) already saves the window's picture at its full size. For the game's own photos: the Photo Mode render target's size, with the render-resolution setting as the example. |
| Random prize cars and randomized careers | Done in part: the launcher's **Shuffled career** makes one (section 3, **Events**, `shuffle`: the events change places within groups that keep it finishable) and can shuffle the prize cars still to be won in the save. Shuffled car rules or opponents per event are not done. |
| More car numbers in the Car stats window (gears and final drive with the save handled properly, tyre grip) | `"cars"` already takes any column by table and offset, and the table above lists the ones found so far (an engine from another car is the Engine swap window). Tyre grip is per tyre compound, not per car, so it needs a part of its own; the rest has to be worked out (`GT5_CARSTATS_LOG=1`). |
| More in the save editor (a car's colour, repainting, paint of a new colour, event results) | `GT5\scripts\save_edit.py` does the credits, the levels, adding a car as a gift coupon, removing a car and copying a paint item (`README.md`: Credits and levels, Garage and gifts); its first lines say how the save file is laid out. Still to be worked out: most of a car's `carparameter` blob in `t_garage`, what painting a car changes, and a paint item's third number. Known in the blob's 640 data bytes (1.00 saves; the stock parts of three cars in two saves): the fitted parts' row IDs, big-endian, at +0xA9 BRAKE, +0xAD BRAKECONTROLLER, +0xB1 CHASSIS, +0xB5 ENGINE, +0xB9 DRIVETRAIN, +0xBD GEAR, +0xC1 SUSPENSION, +0xC5 LSD, +0xC9 STEER, +0xD1 RACINGMODIFY, +0xE1 TURBINEKIT, +0xE9 CLUTCH, +0xF9 ASCC and +0xFD TCSC (an engine swap for one car: **Engine swaps** above). A save before and after each of those, in the game, would settle it. |
| Models, textures, sounds and liveries from a mod's `files` folder | `GT5\src\gt5_modfiles.cpp` serves the files the game loads whole, and its path lookup hook sends the streamed ones to the mod's file. That part has only been tried with scripts and a menu pack: each kind of file still has to be tried, and the formats worked out (`GT5_MODS_DUMP=paths` names the files). |
| New HD texture packs, and a pack maker that upscales a whole dump | Section 2. |

Also welcome: tuning the steering-wheel support (button and pedal defaults for more wheels, rev lights),
a frame-rate unlock that keeps the clock at real time, and anything that makes setup easier.
