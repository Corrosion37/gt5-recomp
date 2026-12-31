# 📜 Changelog

Everything done on the port, newest first. All dates are 2026. Frame rates are from the European
release on the tested rig in [STATUS.md](STATUS.md) unless a day says otherwise.

> Frame rates before **9 Nov** were read from the window's FPS counter, which at times counted empty
> or repeated frames (fixed on 4 Nov and 9 Nov), so treat them as rough before-and-after comparisons.
> From 9 Nov on, numbers are the game's own frames.

## 31 Dec 2026

🏷️ Released as **v1.6.4**

🔧 **Fixed**
- **Clear windscreens on Linux and Steam Deck**: with a game update (2.xx), the windows in the cockpit view showed the last picture instead of the road. The Vulkan renderer on Windows had it too (cause and repair by frey0r, [#262](https://github.com/MormonFTP-hub/gt5-recomp/issues/262)).
- **Detailed vibration with a game update (2.xx)**: only gear changes and hits could be felt. Kerbs, grass, slides and bumps are there now, on every controller. **Bump strength** reads the right numbers there too (JohnnyGusta).

🏷️ Released as **v1.6.3**

🔧 **Fixed**
- **Sharper main menu**: with the picture at your screen's own resolution, menus with a 3D scene behind them were softened a little (DirectX 12). Races were not (daijingwen477-byte, [#69](https://github.com/MormonFTP-hub/gt5-recomp/issues/69)).
- **Detailed vibration** on Xbox and other controllers: still on a normal road, also when you drive slowly, separate beats on kerbs, an uneven rumble on grass, and a slide only when the grip is really gone (gt5testerZA, [#242](https://github.com/MormonFTP-hub/gt5-recomp/issues/242); JohnnyGusta).
- **Hide the HUD (F7)**: the pause screen and the pages before and after a race stay. Pressed there, F7 hides those too, for a clean shot (JohnnyGusta).
- **HD textures**: 2x or 4x is remembered. Real-ESRGAN works in smaller steps at low priority, and a texture it returns black or in wrong colours is made by the built-in upscaler (JohnnyGusta).

🏷️ Released as **v1.6.2**

🔧 **Fixed**
- **HD textures**: guard rails and signs vanished a few metres ahead of the car, and parts of the road lay in a shade that isn't there. A pack you made before is repaired by itself, in the background (TacticalTurtleneck, [#256](https://github.com/MormonFTP-hub/gt5-recomp/issues/256)).
- **Engine swaps** say which cars they change: all of that model in the game, yours too ([#258](https://github.com/MormonFTP-hub/gt5-recomp/issues/258)).
- **Launcher**: the picture on the **Play** page stands still (JohnnyGusta).

🏷️ Released as **v1.6.1**

🔧 **Fixed**
- **Online and LAN races with three or more players**: the other cars flew around and stood where they had been seconds before. They are where they belong now, also after a stutter with two players (SneadFairway). Everyone in the room needs this version.
- **Steam Deck, Linux and Vulkan on Windows**: cars a few metres away had no sun shadow, or one cut off in a straight line. Every car has its whole shadow now (xuyi224, Sgt. Bilko).
- **HD textures**: cars like the McLaren MP4-12C or the Corvette ZR1 turned black, and the paint of older cars went matte. A pack you made before is repaired by itself (jessrt426, TacticalTurtleneck).
- **Livery editor**: a livery from someone else could name a font on another computer, and Windows would try to fetch it from there. Fonts come from this PC only now.

## 30 Dec 2026

🏷️ Released as **v1.6.0**

🎛️ **New**
- **The launcher has a new look**: paper, print and the posters of the mods on every page, a picture for the time of day on the first one, your car, level and credits on **Save**, and the mods most people look for in front.
- **The game's own photos in the launcher**: every car in its colours, every track with its map, and the events by their names. The launcher reads them from your disc copy once, in about half a minute, without starting the game.
- **A new Course Maker**: draw a line and it becomes a road. Or start from a real circuit, a picture of a map or a sketch, or a roll of the dice. The track stands beside the map in 3D with the scenery of its place, at any time of day, dry or wet, and you can ride along. Mouse, keyboard or controller.
- **All seven places** of the game's own Course Maker are there: Toscana, Eifel, Mount Aso, Alaska, Liège and both kart sceneries, with the trees, stands and hedges the game puts beside the road. The map and the 3D view show the real hills of each place, read from your copy of the game, and the road lies on them. The 3D view has each place's own fences, road lines, trees and spectators, and its light: the sun stands where it stands in the game.
- **Ultra for Car reflections**: the whole track shows in the paint, also what stands far away, and nothing jumps into the bonnet. Automatic uses it where there is time to spare (JohnnyGusta).
- **Show in game**: the track you are working on appears in the running game a few seconds later, with your car at the place you were looking at. A card with the new road's line covers the change. Practice and time trials on your own tracks, Windows.
- **Controller shortcuts**: hold Select and press a button for the next song, stronger headlights, the free camera, the HUD, the radar, a screenshot or a video. Hold it a moment longer and the list shows on the screen. **All settings > Controller**, off at first (KDBNR78).

**Mods, gone over one by one**
- *Career*
  - **Race maker**: twelve ready races, a surprise race, tracks and cars picked from pictures.
  - **Rivals**: twelve people with a helmet, a car they like and their own way to drive. Until now all of them drove alike. What they say before and after the race is on a card you can read.
  - **Seasonal Events**: one event stands out every week, and nine are new.
  - **Collections**: 33 goals as pictures, with what is missing and what it costs. Country goals count every car now.
  - **One-car run**: ten wins give a stronger car.
  - **Hard mode** pays 1.5 or 2 times the prize, **Hardcore career** 1.5 times. The opponents keep their differences; before, all of them became equal.
  - **Event editor**: each of the 54 A-Spec events by itself, with laps, prize money, start and opponents.
  - **Shuffled career**: the new order is shown before you begin.
- *Cars*
  - **Engine swaps** bring their gearbox along, so a strong engine is fast now. Ready swaps, and curves of power and torque before and after. The turbo comes with the engine too: a boost gauge if it has one, none if it doesn't.
  - **Livery editor**: twelve ready designs, drawn on a picture of the car.
  - **Car editor**: ready cars, and how fast a car becomes, by a car you know.
  - **PSP cars**: your PSP garage as photos.
- *Driving*
  - **Radar**: three looks. Cars look like cars, and a mark at the rim shows how close one is.
  - **Spotter**: lights at the edge of the picture instead of beeps. Soft notes or a voice are there too.
  - **Race engineer**: a small card on the screen, also with laps to go and whether a gap shrinks. The voice is a choice.
  - **Drift score**: your best on every track is kept.
  - **Detailed vibration** works on every controller: the front wheels are on the right motor, the rear wheels on the left one. A switch, off at first. Not tried on a real controller yet (gt5testerZA).
- *Look and sound*
  - **Colours**: fourteen looks with a character of their own, four of them new. The card shows them on your newest screenshot.
  - **Your music** plays from the first song on and everywhere, without setting anything in the game's options (Asian releases: as before).
  - **HD textures** in three steps, with a before and after of your own textures.
  - **Custom pictures**: click a texture you saw in the game, or drop a picture on it.
  - **Free camera**: **F** makes it go along with the car, and it glides.
- *Together*
  - **Party games**: whoever opens the room picks the game for all.
  - **Player card**: shown as the others see it.
  - **Online parties**: the list says what a party plays, and its room, once someone has opened one in the game.
- *Extras*
  - **Clips**: highlights, F9 recordings and tall videos in one window, as pictures.
  - **Installed**: everything that changes your game in one list.
  - **Backups** say what is in them and why they were made, and can be deleted.

🔧 **Fixes**
- **A race no longer stays black** when the PC is busy at the very moment it starts. The same for a replay that starts over.
- **Headlights at night with Vulkan**, so also on the Steam Deck and Linux: they light the whole road again. Until now the light ended at a straight edge or was gone, depending on where the car pointed (xuyi224).
- **Films on GT TV** play to their end and close by themselves. The two ending films lost every seventh piece of their sound: it ran too fast, crackled, and stopped before the picture did (JohnnyGusta).
- **Films no longer slow the game down**: on slow processor cores they held it at 45 frames a second, now it stays at 60. A film picture took 24 ms to prepare and takes 1 ms.
- **Searching in a film**, or leaving it afterwards, no longer hangs the game (TacticalTurtleneck, [#241](https://github.com/MormonFTP-hub/gt5-recomp/issues/241)).
- **Ghosts of your save** show in the launcher again, for sharing and in Race the ghosts. Since v1.5.0 both lists were always empty (gt5testerZA, [#251](https://github.com/MormonFTP-hub/gt5-recomp/issues/251)).
- **Vulkan: a crash inside the graphics driver** at the start of a race no longer comes back every time. The game remembers which effect it was and leaves it out from then on (JohnnyGusta). Not tried on a Radeon yet.
- **PS2 tracks on Radeon cards** (JohnnyGusta): parts of the far hills could vanish for single pictures. They are held at one depth now. Not tried on a Radeon yet.
- **Party games** could not be found in the launcher during an online party, and a guest who had not chosen the game was left out.
- **Two liveries on one car**: only one of them was seen, and not always the one you wanted.
- **Fat white lines** far down the road (Nürburgring and others) are thin again: the game's makers had drawn smaller versions of their textures for the distance, and the port replaced them. Both renderers (JohnnyGusta).
- **Menus and the picture behind them** are as sharp as the screen when the game shows its own finished picture again (daijingwen477-byte, [#69](https://github.com/MormonFTP-hub/gt5-recomp/issues/69)).
- **Engine swaps** with the engine of a race or tuned car are no longer silent from behind (kmcn84z28-dev, [#250](https://github.com/MormonFTP-hub/gt5-recomp/issues/250)).
- **Old processors without AVX2**: some of the slow maths is three times as fast (vksaver, [#237](https://github.com/MormonFTP-hub/gt5-recomp/issues/237)).
- **The launcher fits small screens**, also Full HD at 200 %.

## 29 Dec 2026

🏷️ Released as **v1.5.0**

🎛️ **New**
- **The Mods page is a gallery**: every mod and extra is a card with a picture, one line and its switch or button. Create and Browse are gone: what was there is on the cards and under **Downloads**.
- **Nonstop music** (smugg, [#238](https://github.com/MormonFTP-hub/gt5-recomp/pull/238)): your own music goes on through loading, races and shops without starting over, with a volume of its own (**Ctrl + Page Up / Page Down**). A **Song card** shows title and artist. **All settings > Sound**.
- **Your own events on GT Mode's Seasonal Events page** (smugg, [#245](https://github.com/MormonFTP-hub/gt5-recomp/pull/245)): **Mods > Career > Seasonal Events**, for game version 2.x with the Master Mod. A card with picture and text, prize money, trophies, stars and the prize car. An event is a text file you can write yourself ([how](docs/MODS-AND-SAVES.md)).
- **Car names in the running order** (slon-nik, [discussion 236](https://github.com/MormonFTP-hub/gt5-recomp/discussions/236)): **All settings > HUD > Names in the running order**, Drivers or Cars. Not with the Asian 2.01.
- **Headlight strength** (slon-nik): **All settings > Cars**, 100 to 1000 %. It makes the light on the road, walls and trees stronger. The game darkens the rest of the picture in return, so small steps are hardly seen.
- **What's new** in the launcher's **?** menu (LeshaSche, [#239](https://github.com/MormonFTP-hub/gt5-recomp/issues/239)): every version's notes.
- **Xbox symbols in the dealerships** (daijingwen477-byte, [#69](https://github.com/MormonFTP-hub/gt5-recomp/issues/69)): *Switch Scene* and *Demo* had PlayStation ones.
- **Trigger vibration for Xbox controllers** (Jaquarous Brown): **All settings > Controller**, Windows. The brake trigger beats when a tyre locks, the throttle trigger hums when the wheels spin. Not tried on a real controller yet.
**New mods**, all off until you switch them on:
- *Career*
  - **Rivals**: twelve drivers to beat, their cars to win.
  - **One-car run**: ten races, one car, one loss ends it.
  - **Collections**: 25 garage goals, each with a prize.
  - **Traffic**: a Nürburgring lap through slow cars.
  - **Hard mode**: opponents push harder in faster cars.
  - **Hardcore career**: ABS only, no restarts, no selling.
- *Cars*
  - **PSP cars** in GT Mode, as gifts, and more than 50 of them in Arcade Mode.
  - **Livery editor**: paint numbers, stripes and shapes on your cars.
- *Driving*
  - **Race the ghosts**: seven ghost laps drive along with you.
  - **Lap comparison**: see where you win or lose time.
  - **Rain anywhere**: drops and less grip on dry tracks. The sky stays dry.
  - **Race engineer**: a voice calls fuel, tyres and gaps.
  - **Stronger bumps** for steering wheels.
  - The **radar** can stay when the HUD is hidden, and fade when nobody is near.
- *Look*
  - **Finer raindrops** on the windscreen.
  - **Dirt and scratches**: choose how fast cars get dirty.
  - **Menu style**: bright, night or classic colours.
- *Together*
  - **Player card**: your picture, flag and levels in rooms.
  - **Party games**: tag, hide and seek, cat and mouse.
  - **Split screen opponents**: up to ten more cars for two players.
- *Extras*
  - **Save sync** between your PCs, through a folder they share.
  - **Phone dashboard**: revs, gear and laps on your phone.
  - **Add to Steam** in one click, pictures included.
  - **Highlights**: your best race moments as clips (Windows).
  - **Vertical video**: turns a clip into a phone video (Windows).
  - **Career card**: your career in one picture.
  - **Twitch chat**: your viewers vote on power, weight, camera and a mirror world.

🔧 **Fixes**
- **Lines and walls in the distance are sharp** on cards with room for it: the track's large textures are read ahead during the first laps, not when you get close (JohnnyGusta).
- **Japanese copy with update 2.11** (fktrlsub001-a11y, [#246](https://github.com/MormonFTP-hub/gt5-recomp/issues/246)): mods, menus above 60 fps and the larger race memory were left out of its build.
- **Downloads go on where they stopped** (suportejjstudios-pixel, [#247](https://github.com/MormonFTP-hub/gt5-recomp/issues/247)): also after the installer was closed.
- **Lap time difference** could stay away for a whole race on game version 1.00.
- **Bringing cars over from the PSP game** works with a real PSP (Awii).

## 28 Dec 2026

🏷️ Released as **v1.4.2**

🎛️ **New**
- **Skip the game's own songs** (TacticalTurtleneck): **F5**, or the button you gave *Next song* on a wheel or controller, goes on to the next song of the game's own list as well, in the race, in the pause and in the menus. Until now it only worked with music from your own folder. Going back a song still needs your own music. Not in the Asian 2.01 release.
- **Brightness, Sharpness and the other *Picture* settings work with frame generation** (mrprzyjemny-creator, [#231](https://github.com/MormonFTP-hub/gt5-recomp/issues/231)): with DirectX 12 they were left out while it was on. Drawn and made pictures get the same colours now, and so do screenshots and videos.
- **Frame generation says when it has nothing to do** (caiofreita2019-coder, [#232](https://github.com/MormonFTP-hub/gt5-recomp/issues/232)): on a 60 Hz screen the 60 frames the game draws already fill it, so nothing can be added. The row in the F1 menu shows *no room at 60 Hz* then. DirectX 12 only.
- **Keyboard sensitivity** (LeshaSche): **Direct keyboard steering** was too much on a straight, where two short presses put the car off the road. Above 60 km/h it turns the wheels less now, and more slowly; tight bends are as before. **All settings > Controller > Keyboard sensitivity**: 50, 75 (the default) or 100 %. It replaces *Keyboard steering speed*.
- **Keys for the radar and the spotter** (LeshaSche): **Settings > Controls > Keyboard keys > Shortcuts**. No key unless you choose one.
- **Less detail in cities** is back (LeshaSche, [#239](https://github.com/MormonFTP-hub/gt5-recomp/issues/239)): **All settings > Track**, Low to High. It draws less on Rome, London, Madrid, Tokyo and other heavy tracks, and leaves the rest alone.
- **Plainer messages**: about 170 messages and hints in the launcher, the F1 menu, the installer and GT5 Course Maker are reworded, in every language. They say what happened and what to do, in fewer words.

⚡ **Speed**
- **Drawing in crowded corners**: models the game keeps from one picture to the next no longer lose that when they show a shadow, a mirror or a reflection. In a race with 12 cars the thread that draws needs about 11 % less time for a picture (4.75 ms before, 4.24 ms now).

🔧 **Fixes**
- **Circuits from GT5 Course Maker stopped the game while loading** (Eva, RevStreak, [#240](https://github.com/MormonFTP-hub/gt5-recomp/issues/240), and most likely DomPro1593164, [#183](https://github.com/MormonFTP-hub/gt5-recomp/issues/183)), or put cars beside the road at the start, where the others drove into them. The game works out its starting grid from the first piece of road. It expects a straight with the start line on it, as on its own circuits, and many made with *New track* have a bend there or the line further on. The port works out the grid from the road itself for these now, so the circuits you already have work too. With an American or Japanese disc without a game update, save them once more in GT5 Course Maker; a first car beside the road is still possible there.
- **The ending movie stopped every 10 seconds** (TacticalTurtleneck, [#241](https://github.com/MormonFTP-hub/gt5-recomp/issues/241), and JohnnyGusta) until you skipped ahead. In parts of it the picture's data lies far ahead of the sound's: the port waited for room for more picture, and the game waited for the sound behind it. It reads on now.
- **A soft picture with game version 2.17 at the screen's own resolution** (daijingwen477-byte, [#69](https://github.com/MormonFTP-hub/gt5-recomp/issues/69)): 2.17 draws its picture a little larger than 1.00, and since the port draws at exactly the screen's size, every row of the 3D picture came out mixed with the next one. Each row has its own again. The same goes for 2.11 without the Master Mod. If you added `LD_RES_FILL=0` to `settings.bat` because of this, take it out.
- **No gas and no steering for up to 1.65 seconds after closing the F1 menu** (LeshaSche): the game got its keys back only when every key was up, so the gas pressed right away kept them away. Now it waits only for the key or button that closed the menu, and until the race runs again. The same goes for controllers.
- **Anisotropic filtering went back from 16x to 4x** (LeshaSche, [#239](https://github.com/MormonFTP-hub/gt5-recomp/issues/239)): choosing 16x was saved as *automatic*, and there the game lowers it by itself when the graphics card is at its limit. 16x stays 16x now. If you chose it before, please choose it once more.
- **One press of an arrow key moved two places in the menus** (LeshaSche): with **Direct keyboard steering** on, the arrows pressed the d-pad and the stick at once, and some menus took both. In GT Mode, one press to the right went from *GT Universe* past *A-Spec* to *B-Spec*. Outside a race the arrows press only the d-pad now.
- **Linux: the race slowed down while new shaders were made** (AlexWooz, [#44](https://github.com/MormonFTP-hub/gt5-recomp/pull/44)): the threads that make them ran at the raised priority of the game's own. They now run below it.
- **Bringing cars over from the PSP game** (Awii, moonphase): with a real PSP the transfer stopped before it began. The PSP's answer got lost on Windows, and two steps it waits for were missing. Both are in now, but only tested against a made-up PSP. If it still fails, try up to three times without closing GT5 (each try is a different one) and send a report.
- **SimHub, shakers and motion seats** (TacticalTurtleneck): with the data in Gran Turismo 7's format, SimHub took every wheel for locked or spinning and shook all the time. The speed of each wheel wasn't in it. It is now, with the springs' travel, and a car that stands still while nobody drives.
- **What made the picture black in [#231](https://github.com/MormonFTP-hub/gt5-recomp/issues/231)**: the player's report from v1.4.1 shows it. NVIDIA driver 596.49 draws the old, larger program for these colours black and the smaller one from v1.4.1 right. Nothing to do on your side.

## 26 Dec 2026

🏷️ Released as **v1.4.1**

🎛️ **New**
- **Direct keyboard steering** (LeshaSche): GT5 turns the wheel slowly for a keyboard, a second or more to full lock. With **All settings > Controller > Direct keyboard steering** on, your left and right keys turn it as a steering wheel would: a quarter of a second to the lock, back to the middle in half of that. The faster the car, the smaller the lock, close to what the front tyres can use. **Keyboard steering speed** has *Slow*, *Normal* and *Fast*. Off by default.

🔧 **Fixes**
- **A long stop as a race loads** (KDBNR78): a picture could wait 8 to 17 seconds for the graphics driver to prepare a shadow. In a test with the driver held up for eight seconds, the longest picture takes 0.13 seconds now instead of 8. A shadow that isn't ready is left out until it is. DirectX 12 only.
- **A black picture with *Brightness*, *Warmth* or another look** (mrprzyjemny-creator, [#231](https://github.com/MormonFTP-hub/gt5-recomp/issues/231)): what v1.4.0 changed wasn't the cause. It never happened on our PCs, so the game now looks at its own picture: if a look makes it black, it draws the look another way, and if that is black too, it leaves the look out and says so in the log. The game stays visible either way.

🏷️ Released as **v1.4.0**

🎛️ **New**
- **Menus fill a wide screen** (Corrosion37, [#227](https://github.com/MormonFTP-hub/gt5-recomp/pull/227)): on 21:9 and 32:9 the menus' bars and pictures reach the edges, and GT Life's columns, the credits and the clock, titles, the course and the grid before a race stand at the sides. The direction keys reach them there. **All settings > HUD > Menu width** on *16:9* keeps them in the middle.
- **Long vibration** (daijingwen477-byte, [#69](https://github.com/MormonFTP-hub/gt5-recomp/issues/69)): the game itself turns a long, strong vibration down to an eighth after five to seven seconds, on the PS3 as here. **All settings > Controller > Long vibration** on *Stays strong* keeps it at full strength. The log says what the game sends and what reaches the controller.
- **A picture of your own on the launcher's Play page** (Giovana 575): **All settings > PC > Play page picture**. The file is copied, so the original can go.
- **Scenery shadows belong to *Ultra*** (LeshaSche): on graphics cards that get *Ultra* by themselves they are on now. The row in the F1 menu turns them off.
- **`settings.bat` can be changed while the game runs** (JohnnyGusta): the game reads it again within about two seconds. Settings that need a restart count from the next start.

⚡ **Speed**
- **The first corners of a race with many cars**: with *Fast drawing* on, car parts that bend or blend from one level of detail to the next are kept too, instead of being worked out for every picture. With 16 cars on our test PC's slower cores, in 14 short races in turn with v1.3.0, the first half minute went from 102 to 110 fps and the slowest five seconds from about 80 to 85. The calm part of the race is as fast as before. Questions about textures that haven't changed are now asked for whole blocks at once; that came after these races and isn't in the numbers.

🔧 **Fixes**
- **Replays and the pages before and after a race with the HUD hidden (F7)**: the picture was dark and squeezed to the right, with an old one beside it. The game puts these pictures on the screen in several steps, and the HUD switch left out all but the first. Frame generation used the same half-finished picture there. Both use the finished one now.
- **The picture on the launcher's first page** (LeshaSche, [#229](https://github.com/MormonFTP-hub/gt5-recomp/issues/229), Keroppi): it could be two pictures side by side, for the same reason, only changed after a replay or Photo Mode, and showed the rear-view mirror when it came from a race. Now the pages before and after a race count as well, and a new one is taken every five minutes at most.
- **Cockpits of standard cars** (KDBNR78): the driver's hands are on the steering wheel now, and the view starts from the seat of the cabin that is shown. Both were up to 20 cm off. 42 cars, the Skyline GT-R R34s among them, have whole door mirrors: only the glass was there, floating beside the car.
- **The game's own frame generation** (used where neither DLSS nor FSR can make pictures in between, or when you choose it): a car crossing the picture is whole. It had its front twice and its wheels in pieces.
- **A black picture with *Brightness*, *Sharpness* or another look** (mrprzyjemny-creator, [#231](https://github.com/MormonFTP-hub/gt5-recomp/issues/231)): with DirectX 12 and frame generation off, this step worked from a copy of the finished picture, and on some PCs that copy seems to come out empty. The game now draws straight into a picture this step can read, without the copy.
- **Far wires and fences** (JohnnyGusta): power lines, lantern cables and fence wires broke into dashes and then vanished with distance, at 4K less than below. The game draws the sky after the track, and it painted over their soft edges. They stay whole now, and so do the edges of trees.
- **The F1 menu pauses the game only while you drive** (JohnnyGusta): on the page before a race it started the race by accident, and it ended intros and brought up the replay's own display.
- **Radar, pedals, sector times and cards wait for the start** (LeshaSche): they stood still on the screen while the cameras went round the track before a race.
- **F1 menu** (JohnnyGusta):
  - Right makes *Resolution* and *Frame rate* higher, in the launcher too.
  - The screen's own resolution stays when you choose it. With the automatic resolution at 960x540 it could fall back to that after a second.
  - *Upscaling* back to *Off* brings your own *Anti-aliasing* back instead of SMAA.
  - *Field of view* and *Chase camera distance* show while the race is paused.
  - *Record video* leaves out the time the menu is open.
  - *Opening movie*, *Units* and *Language* are at the end of the *Game* page.
- **The song keys** (TacticalTurtleneck) say that they are for music from a folder when the game's own music plays.

## 25 Dec 2026

🏷️ Released as **v1.3.0**

🎛️ **New**
- **Standard car cockpits** have a steering wheel now. It turns, with the driver's hands on it (KDBNR78). Looked at in five cars.
- **Radar**: a shorter range, from 10 m, and up to 300 % of its size (LeshaSche).
- **The first start**: the Play page asks for name, language, units, triggers and button symbols until you have played once (JohnnyGusta).
- **Saves**: import one from a zip, and give a backup a name. Importing from another copy of this port brings its pictures and replays along (JohnnyGusta).
- **The installer** has a *Details* button that shows what it is doing, and its bar keeps moving during the long steps (JohnnyGusta).
- Changing the game version, adding the Master Mod and building again show one progress bar, and a line when it is installed. *Player name* is under **Settings > Game**, and the Play button is at the bottom right on every page (JohnnyGusta).

⚡ **Speed**
- **Races with many cars**: with *Fast drawing* on, the memory for finished car parts was full after about a minute with 16 cars, and from then on many parts were worked out anew in every picture. It now grows as needed (up to 256 MB, 96 MB on a PC with little memory) and gives up only what hasn't been drawn for a while. With 16 cars on our test PC's slower cores, a picture takes 9 % less time in the first half minute, and the slowest spot went from 77 to 82 fps.

🔧 **Fixes**
- **Updating on a PC without Git**: the updater fetches Git by itself. Before, a game folder copied from another PC stayed at its old version and called itself "development build" (JohnnyGusta).
- Running the installer over an install that is up to date takes under a minute on the PC we tested instead of four: it no longer prepares the game's code again.

🏷️ Released as **v1.2.2**

🔧 **Fixes**
- **The game closed without a word** after a while, in menus or a race, most likely on processors with many cores (LeshaSche, [#224](https://github.com/MormonFTP-hub/gt5-recomp/issues/224), [#225](https://github.com/MormonFTP-hub/gt5-recomp/issues/225)). *Fast drawing* could write past its memory when two threads worked on the same car. It was found by reading and shown in a test of that part alone; if the game still closes by itself, the saved report now names the place.
- **Black standard cars** in the dealerships and the garage with *Standard car cockpits* on (KDBNR78).
- **The Discord link** on the project page works again (TacticalTurtleneck).
- Russian: the units choice now reads "км/ч, PS", as the game shows it (LeshaSche).

🏷️ Released as **v1.2.1**

🔧 **Fixes**
- **Updating an install that was moved** to another folder or drive stopped with "Cannot find source file", also after trying again (JohnnyGusta). The build now uses the files in the folder it runs in.

🏷️ Released as **v1.2.0**

🎛️ **New settings**
- **Intel XeSS**: a third kind of upscaling, for graphics cards without DLSS (LeshaSche): **Upscaling** > **XeSS Quality**, **Balanced** or **Performance**. The launcher fetches it from Intel when you pick it. DirectX 12.
- **Steady view** (All settings > Camera): in the cockpit, bumps, kerbs and hits move the car around your view instead of shaking it (Jaquarous-Brown, [#213](https://github.com/MormonFTP-hub/gt5-recomp/discussions/213)).
- **Chase camera movement**: *Loose* or *Looser* lets the car turn under the camera (prohaterv666-cyber, [#210](https://github.com/MormonFTP-hub/gt5-recomp/issues/210)). The RPCS3 patch for it converts now too.
- **Headlights** on any track, by day too: your car's or everyone's (KDBNR78).
- **Cockpits for 250 standard cars** (game version 2.01 or newer): the cabin of the premium car closest to yours. Body and cabin can be a little apart; a car with no close relative keeps the black outline.
- **Cars from a PSP** (moonphase): connect a PSP with Gran Turismo (PSP) by USB and open **Options > Miscellaneous > PSP™ System** in GT5. The cars you tick go into the Portable Garage. It passes with a made-up PSP; nobody has tried a real one yet, so please report how it goes. [How to](docs/MODS-AND-SAVES.md#psp-garage)
- **Edit save > Cars**: select several cars or gifts and remove them in one go, and sort them by newest, name or PP (dwhittz).
- **Country**: the flag beside your name in rooms, seen by everyone there. *Automatic* takes the one Windows is set to; until now everyone had the USA's (Keroppi).

⚡ **Speed and memory**
- **Fast drawing** (All settings > PC), on: what stays the same from one picture to the next (stands, buildings, the parts of the cars) is kept and drawn again without working it out anew. The thread that draws has about a fifth less to do in a race with 16 cars; how much that gives depends on your processor. Every kept draw was compared with the usual way in whole races and replays, on DirectX 12 and Vulkan, with no difference in 130 million. If something flickers or is missing, switch it off and tell us.
- **Crowded races** in game version 2.11: the same lists for the graphics card were written again thousands of times a second. They are written once now. DirectX 12.
- **Vertical sync** no longer drops from 60 to 30 fps as soon as the graphics card misses a refresh (KDBNR78). DirectX 12.
- The game takes about half a GB less of the PC's memory: 0.4 to 0.6 GB for the PS3's own memory instead of 1.1.
- **Frame limiters** outside the game (NVIDIA's, RTSS): the game looks for one and paces itself just below it, so the two shouldn't fight any more (dwhittz). We only had a made-up limiter to test with: please report how yours does.
- North America's 2.11 and 2.17: the menus run above 60 fps there too.

🔧 **Fixes**
- **Standard car cockpits** no longer make the wheels you bought for a standard car disappear (MidnightLocke, [#218](https://github.com/MormonFTP-hub/gt5-recomp/issues/218), and 6.2Destroyer).
- Without FFmpeg's files beside the game, 2.11 stopped at its first film. It goes on with a black picture now.
- **Linux and Steam Deck:** since v1.1.0 the game could stop without a word when a menu or a race was loading: a crash in the part that prepares shaders ahead of time. Probably the freeze of Caiosama120i ([#216](https://github.com/MormonFTP-hub/gt5-recomp/issues/216)).

## 24 Dec 2026

🏷️ Released as **v1.1.1**

🔧 **Fixes**
- Races at **Circuito de Madrid** no longer freeze (gaznik80-coder, [#208](https://github.com/MormonFTP-hub/gt5-recomp/issues/208); marcosmtr456, [#209](https://github.com/MormonFTP-hub/gt5-recomp/issues/209); Corrosion37, [#211](https://github.com/MormonFTP-hub/gt5-recomp/issues/211); cannedskag-design, [#214](https://github.com/MormonFTP-hub/gt5-recomp/issues/214)). Since v1.0.3 all textures of a track stay loaded. The game has room for 1,024 of them and Madrid has over 1,200; now there is room for 4,096.
- **Track textures** on game versions 2.11 and later: during a race they were thrown out and loaded again although there is room for all of them, 1,329 times in the log of one race. They stay now.
- With FSR the picture could turn into blue noise on a Radeon RX 6500 XT (mas yuusa). The cause isn't found yet. The game now notices it and starts FSR over.
- The pedals, radar, lap time difference and names of overtaken cars no longer show in the menus before and after a race, and the spotter is quiet there (Keroppi).
- The radar no longer stands still over a replay: it isn't shown there, and the spotter is quiet (LeshaSche). **Radar size** goes up to 200 %.
- **Units** in the launcher: with the game in Russian, *km/h, PS* left it at kW (LeshaSche). In Finnish, Swedish, Danish, Norwegian and Turkish, where GT5 runs in English, it left miles and hp. New: *km/h, hp*, with torque in ft-lb (Azmar0, [#215](https://github.com/MormonFTP-hub/gt5-recomp/discussions/215)).
- **Memory:** on NVIDIA cards the driver keeps its shader cache in the game's memory, up to 2 GB. The game now gives it back to Windows (1.8 GB on the test PC).
- **Mods > Create > Build the game again**: the old launcher's *Rebuild game* was missing in the new one (smugg).
- The game builds with Visual Studio 18's compiler again (sergeantsemenov, [#212](https://github.com/MormonFTP-hub/gt5-recomp/issues/212)).
- *Menus at 30 fps* and *B-Spec races at 30 fps* from an older launcher have no row any more, so they couldn't be switched off. The launcher switches them off once (KDBNR78).

🏷️ Released as **v1.1.0**

🖥️ **A new launcher**
- Five pages with few rows: Play, Settings, Mods, Save and Online. The rest is under **All settings**, with a search, and behind **?**. [What is where](docs/LAUNCHER.md)
- The mouse, the keyboard or a controller alone is enough. Updates run in the launcher itself, with a bar.
- Your settings stay. Those that have no row any more still work in `GT5\settings.bat`: [all of them](docs/SETTINGS.md).

🎛️ **A new F1 menu and one frame rate number**
- The same rows and names as in the launcher. Almost everything counts at once; a small clock marks what waits for the next start.
- **Quality** is Low, Medium, High or Ultra, in place of the detail presets. Until you choose, it goes by your graphics card.
- **FPS counter** shows one number: the pictures that reach your screen. It and all messages are at the screen's edge, off the game's own display.

⚡ **Frame rate and speed**
- One race at 1440p on a GeForce RTX 4070 Ti SUPER and a 165 Hz screen ran at 100 to 165 fps, its whole replay at 78 to 165. 3 of 99,836 pictures came late.
- The track and its scenery take the processor about a third of the time they did (24 recorded pieces of work of one race, on one core). The sound's echo takes a quarter (compared over twelve minutes of sound).
- The game has nearly twice the memory of a PS3. A track's textures and models should all stay loaded, and it should no longer freeze or crash because its memory is full.

⏳ **Shorter waits**
- The second race of an evening should load as fast as the first: loading is no longer held to the screen's frame rate. The fade to black before a race takes less than half a second instead of a whole one.
- One track's packed files take 0.22 seconds instead of 4.9 on one slow core. Races should load faster for it, most of all on weak processors.
- In a new car or on a new track, fewer parts should be missing at first: the road, your car and what is near you are drawn before the rest. The frame rate can dip for a moment instead. After this update the shaders are prepared once more.

💾 **Safer saves**
- A new save takes the old one's place only when it is complete. After a crash or a power cut you still have the old one. Trophies are saved the same way.
- When a virus scanner or a cloud drive holds the save, the game waits for it, and it never starts a new career over a save it couldn't read. If a save can't be written, a message says so.

🎨 **Picture**
- Frame generation should fill your screen's rate: with 2x on 240 Hz the game draws 120 pictures, no longer 60. 3x and 4x should now work with NVIDIA's too, on RTX 50 cards.
- Above 60 fps, cones and boards that were hit and the needles of the race display should move with every picture.
- Shadow edges should no longer crawl as you drive past (High and Ultra), smoke should have no blocky outline around cars, and leaves and fences should have soft edges.
- Anti-aliasing is SMAA unless you chose something else or have a weak graphics card. **Off** is in All settings > Picture > **Anti-aliasing**.
- If you never chose a **Resolution**, it is your screen's, or less when the graphics card is too slow for it. An earlier 1080p counts as never chosen: pick it once more to keep it.
- A graphics card with time to spare then draws races with up to twice the screen's lines and scales them down. Not with DLSS or FSR.
- Ultrawide: the race display, menus and text use all columns of the screen, instead of three quarters of them on 21:9 and half on 32:9.
- Vulkan has the colour looks and F8 screenshots now, on Windows the video recorder too.

🛞 **Wheels** (Windows)
- The steering force comes up over a second when it begins, so the wheel shouldn't jerk at the start. The wheel's settings count at once in the F1 menu.
- While the car stands, a force that turns the wheel the wrong way is noticed and turned round. `set "PS3_WHEEL_GUARD=0"` in `GT5\settings.bat` switches that off.

🐧 **Linux and Steam Deck**
- The F1 menu is there too: F1, or hold Select and Start (View and Menu). So are the radar, lap time difference and sector times, the free camera (F6) and screenshots (F8).
- Wheels work, with force feedback, and so does steering by tilting the controller. The first time, some twitch a little for up to four seconds: leave the wheel alone until then. [Setting one up](docs/LINUX.md#linux-wheels)
- The game opens full screen in your screen's shape; F11 changes to a window of any size. SMAA and the colour looks work. The Steam Deck settings stay as they were.

🧩 **Mods and backups**
- A mod or another game version goes in only after your save was backed up. Saves with files dated before 1980, as some from a PS3 are, no longer stop the backup.
- Every car has half as much memory again, for mods with more parts or finer models. Mods > Create > **Own pictures** puts a picture of yours in place of one of the game's.

💡 **Players' wishes**
- Save > **Import** brings your save over from RPCS3 and keeps the one you have as a profile (LeffetheProgrammer, [#47](https://github.com/MormonFTP-hub/gt5-recomp/discussions/47)). [How it works](docs/FAQ.md#saves)
- All settings > Race > **Laps in a race**: 1, 3, 5, half or double, in A-Spec and B-Spec. **Endurance length**: at most 30 minutes, 1, 2 or 4 hours (slon-nik, [#203](https://github.com/MormonFTP-hub/gt5-recomp/discussions/203)).
- All settings > HUD > **Names of overtaken cars** shows the car you have just passed for 4 seconds, but not in the Asian 2.01 game. **FPS counter** > **Details** has a graph of the frame times (Giovana 575).
- **?** > Folders > **Move the game** copies the whole install to another drive and compares every file (SlimN0ir, [#204](https://github.com/MormonFTP-hub/gt5-recomp/discussions/204)). [How it works](docs/FAQ.md#move)
- `set "GT5_LOGOS=1"` in `GT5\settings.bat` shows the logos at the start in full again (Keroppi).
- Cars with more than 12,000 HP from **Car stats** should drive again, with up to 65,535 PS (6.2Destroyer).
- The launcher, the F1 menu and the Course Maker are in Russian too (LeshaSche, [#1](https://github.com/MormonFTP-hub/gt5-recomp/discussions/1)). They follow Settings > Game > **Language**, else Windows.

🔧 **Small things**
- When an earlier GT5 still hangs in the background, PLAY asks whether to end it. Before, nothing happened.
- Messages of the PS3 itself, such as a full drive, are shown and you answer them. Before, the port pressed Yes for you.
- When a race was too much for your PC, the automatic picture settings come back within a few races instead of 30.
- An install folder you copy or move by hand works in its new place: saves can be exported and updates run there (JohnnyGusta).
- Tried so far on one Windows PC with an NVIDIA card. Not tried on real hardware yet: Linux and the Steam Deck, weak graphics cards, ultrawide screens, 3x and 4x on RTX 50 cards, and steering wheels.

🏷️ Released as **v1.0.3**

🏎️ **Your screen's frame rate from the first race on**
- **Frame rate** on **Automatic** now aims at what your screen shows, at once and everywhere: races, replays, menus. In test build 68 the first race ran at 60 to be measured, and the next ones often got only a half or a third of the screen's rate: a fast PC on a 240 Hz screen got 80. All of that measuring is gone.
- A PC that doesn't reach the screen's rate draws as many pictures as it can. Their movement follows a steadier clock than the pictures themselves, which come at uneven times then: in a test with made-up times the unevenness went down by 15 to 35 %, for about 1 ms more delay.
- Shadows, reflections and exact pixels on **Automatic** don't go down for more than 60 pictures a second, only when a race doesn't hold 60.
- It stays at 60 with frame generation, **Run cooler**, on a laptop's battery and in a LAN room or an online party. A frame rate you chose yourself stays as it is.
- The race's own clock goes first: its thread gets the processor before the drawing does, on Linux too where the system allows it. If a race still falls behind real time, it is drawn at 60 until its end. After three such races they begin at 60, and one in ten tries again.
- Tested in one race and its whole replay on a 165 Hz screen: 100 to 165 pictures a second in the race, 65 to 165 in the replay, with other work running beside it. The way back to 60 is tested only outside of the game.

🎬 **Replays play to their end** (only test build 68 had this)
- A replay stopped after some seconds and went back to the menu. A job could count as finished a moment before its result was there; the replay then lost a car's data and broke off. The cause was a change of 23 December. v1.0.0 to v1.0.2 never had it.

🔢 **One frame rate**
- The counter over the game shows one number: the pictures that reach your screen in a second. With frame generation the made ones are counted. The F1 menu shows the same number.

🎚️ **Automatic settings come back after a bad race**
- Shadows, reflections and detail distance on **Automatic** went down a step when a race had been too much, and stayed there until an update, another card or a changed setting. One evening with something else running was enough. Now what was too much is tried again after 30 good races, later after 60 and 100.
- Races on a laptop's battery don't count for the sizes any more.
- An install that was held down by an earlier race tries again after one good one.

## 23 Dec 2026

🔊 **Sound on Linux and the Steam Deck: slow music, broken menu sounds**
- Each block of sound waited one millisecond too long before its work began, of the 5.3 it has in all. That is gone. On a Steam Deck, where the work itself takes 5 to 6.5 ms, the music ran at about three quarters of its speed. Windows never had this wait.
- The game's busiest threads, sound first, get the higher priority they ask for on SteamOS. They never did before: the system allows it, but only to a program that asks for its limit first. The `[prio]` line in the log says whether it took.
- The log's `[audio]` line comes once a minute again, also while the sound is late.
- Found with **AlexWooz**'s logs and measurements on a Steam Deck. Not heard on a Deck yet.

🎮 **Steam Deck: the graphics clock goes back to Auto after the game**
- Steam put it on Manual 1600 a second after the game's end, and it stayed there. The port waits for that now, puts it on Auto and looks after it for a quarter of a minute more. Both from **AlexWooz**, who found and tested it.
- A clock you choose yourself while you play stays, when you chose it at least 20 seconds before the end.

🏁 **A rare stop of the game a moment after a replay's end or after leaving a race**
- Now and then the game begins its track anew at that point. On the console the disc took seconds for that, and the old track had left the memory by then. In the port the files are there at once: the new track found no memory, and the game wrote over its own programs. Now the new track is begun when the old one is gone, one or a few pictures later. The game's own later releases (2.01 on) do the same.
- Whatever still finds no memory for a track goes on without its finest models instead of writing where nothing is. The log says so in a `[course]` line.
- Tested by making it happen at a replay's end, in a replay and on Exit (Europe 1.00).

🎥 **Looking around with the right stick goes all the way round** (Jaquarous-Brown, [#205](https://github.com/MormonFTP-hub/gt5-recomp/issues/205))
- In the chase view with the stick free in both directions, the view stopped at the car's front and swung back the long way when the stick was moved on in a circle. Now it follows the stick round and round, always the short way, and lets go to the game's view the short way too. Half pushed is enough for the whole angle.

🎨 **A race's picture costs the graphics card less, most of all weak ones**
- The PS3's colour conversion of what is drawn is done by the graphics card itself instead of in every program (DirectX 12). It is the same picture. `LD_SRGB_CARD=0`: as before.
- With High shadows a copy of the whole shadow map was made for every picture, 32 MB written and read. It is read where it is now. `LD_SHADOW_DIRECT=0`: as before.
- In a window up to about 1,400 pixels wide (Steam Deck, 1366x768 laptops) surfaces are coloured once for each pixel the PS3 had instead of twice; their edges stay as fine. Only on cards that can do it. `LD_SHADE_RATE=0`: as before.
- Shaders are prepared once more after this update. Tested through both renderers on the processor: on a real card it isn't measured yet, the `[card]` line in the log says how long a picture takes.

⏱️ **New things appear sooner** (DirectX 12)
- A graphics program the game needs for the first time is made in two steps now: a quick one first, in about a third of the time (11 instead of 31 ms for half of them), and the optimised one a little later beside the game. In the test 332 of 363 programs drew exactly the same either way and the rest was within 1 of 255 steps. `LD_QUICK_SHADERS=0`: as before.

🧮 **The game's main thread does less that nobody needs** (Windows and Linux)
- For every model it draws, the game writes down a copy of its drawing state, 7 KB each time. In the port each word of it took a lock, because some job had once reserved that memory: 25 microseconds a copy. Without the leftover marks it is half a microsecond. `GT5_POOL_MARKS=0`: as before.
- The water on a car's windows was worked out anew for every picture, also while they are dry. Now it is ten times a second until it rains.

🌱 **Grass costs the processor a small part of what it did** (Windows and Linux)
- The grass beside the track was the longest single job of a picture, up to 9 ms on players' PCs, and the picture waited for it: the game works it out tuft by tuft. The port now does eight tufts at a time. On 24 recorded jobs, on one slow core, a job took 1.1 to 1.9 ms before and 0.1 to 0.2 ms now.
- It is the same grass: the same tufts, in the same places to less than half a millimetre. In the test about one tuft in 3,000 came out differently, nearly all of them already faded out in the distance.
- All game versions, DirectX 12 and Vulkan. Processors without AVX2 and Android keep the game's own way.
- Tested with recorded jobs outside of the game, not in a race yet. The `[grass]` line in the log says what it costs on your PC. `GT5_GRASS=0`: as before.

🌳 **The trees beside the track, the same way** (Windows and Linux)
- The trees are put together anew for every view of a picture, and the game worked out a tree's light again for each of its corners. The port does it once a tree and moves two corners at a time. On 1,500 made-up groups of trees for each of the game's three versions of this job, a group took 80 to 143 millionths of a second before and 6 to 11 now.
- They are the same trees: the same triangles in the same order, in the same places to a millimetre, in the same light. Three of about a million triangles, all at the very edge of the picture, came out differently.
- All game versions, DirectX 12 and Vulkan. Processors without AVX2 and Android keep the game's own way.
- Tested outside of the game; what a whole picture gains isn't measured yet. The log's `[tree-job]` lines say what the trees cost on your PC. `GT5_TREE_JOB=0`: as before.

🔍 **The picture at your screen's own pixels**
- GT5 draws inside a black border for TVs, and the port enlarges what is inside it to fill the window. So 1080p was really 972 lines and 1440p was 1296, enlarged by a ninth, with FSR, DLSS and SMAA too: a little soft at every resolution. With a resolution as high as your screen, the picture inside the border is now drawn at exactly the screen's size and shown without any enlarging. In a test pattern of single pixels every pixel now arrives as it was drawn, at 1080p, 1440p and on 16:10 screens; before, the pattern was a grey area.
- That is 23 % more pixels in the 3D picture. If races lose frames because the graphics card is too slow for it, the port switches it off by itself at the next track load and remembers that. Display > **More** > **Exact screen pixels** (also F1 > Display): Automatic, Always or Never. The Steam Deck settings leave it off, and a resolution below your screen's stays as it is.
- Ultrawide screens: with Display > **More** > **Game video mode** on *720p* the game draws the wide picture itself, and both ways are exact. On *1080p* it squeezes the wide view into a 16:9 picture: the rows are exact, the width is still stretched as before.
- With the border cut off, the outermost line of the window could be darker than the rest at some resolutions. It isn't any more.
- Tested with patterns through both renderers, not in the game yet. The `[full-size]` lines in the log say what your picture gets.

🏎️ **More than 60 pictures a second by itself**
- The game can draw races and menus at 120, 144 or whatever the screen shows, but only for those who found the setting. **Frame rate** is on **Automatic** now for everybody who never chose one: the screen's own rate (see 24 December). **60 fps** is a choice of its own.
- Menus have their own rate, 165 at most.
- On a screen of a fixed rate each picture now stays for the same number of refreshes at 72 on 144 Hz or 120 on 240 Hz. Before, a picture that came close to a refresh could land on one or the next. (DirectX 12)

⚡ **Fewer hitches in races and at their start** (Windows)
- The game's jobs asked Windows, for every piece of memory they used for the first time, whether it was there. Each of those questions locked the game's whole memory table, and the drawing thread stood still behind it: pictures of 40 to 600 ms, most of all at a race's start. The port keeps that list itself now and asks nobody. In a test with 200 MB of memory the waiting went from 1,513 ms to 1. In the logs of two players' PCs this lock was 77 and 86 % of the time lost in such stops. `PS3_VM_PAGES=0`: as before.
- One more stop a session is gone: 384 MB for car and track models were made in the middle of a picture (211 to 296 ms on an i5-9400F), now beside the game while it starts. `LD_VC_ARENA_AHEAD=0`: as before.
- Where a new graphics program can't be left out for a moment, the game stood still until it was made, up to a second. A general program draws it in the meantime now, as elsewhere. (DirectX 12; `LD_STANDIN_WAITS=0`: as before.)
- A few pages waited a fixed second or more and only then looked whether something was ready: the demo drive at the dealer's, the start screen's demo race, the next race of a championship. They go on as soon as it is ready. Not online.
- Tested outside of the game; in a race it isn't measured yet. The log's `[hitch]` lines name "the system's table of memory pages" if it still happens.

🐧 **Vulkan, Steam Deck and Linux: less waiting for the graphics card, and settings that did nothing**
- In a Steam Deck's log the drawing thread stood still for 5.5 to 7 ms of a 29 ms picture, waiting for the graphics card. Twice as many batches of drawing commands can be under way now, and a copy of the picture that the game makes again and again is read without a stop, a picture or two late. How much that gives on a Deck isn't measured yet: the log's `[wait]` lines say it. `VK_BATCHES=3` and `VK_RB_ASYNC_KB=64`: as before.
- On Linux **City tracks**, **30 fps in B-Spec**, **Menu frame rate** and **Background power saving** were in the settings program but did nothing. They work now, and so does **Automatic** detail. **Aspect ratio** on Auto takes the screen's own shape there too.

🏁 **1080p mode: races and replays at their full width**
- The PS3 draws a race in 1080p mode 1152 pixels wide, with two samples in each, and stretches it over the screen. The port has all those samples as pixels of their own, more of them at a higher resolution, but the game's last step still brought everything down to 1152 and stretched it. Only with FSR or DLSS on was that different. Now every column counts, with SMAA and without any anti-aliasing too: in races, replays and the menus with a 3D picture, at every resolution.
- In a test chart at the scale of 1440p, lines four pixels apart ran together before, a third of them left and none in the right place. All of them are there now. Steep edges have about half the steps they had, and with SMAA a tenth.
- **Sharp final picture** makes it sharper still: it now keeps to exactly one screen pixel instead of leaving out half of the samples, which made distant lamps and crowds flicker.
- Tested with charts through both renderers, not in the game yet. `LD_SCENE_COPY=0`: as before.

🎬 **The opening movie is back, once**
- Since 12 November the port left GT5's opening movie out, because it could stop on one picture on a very busy PC. A new install plays it one time now: not at the first start, but at the next one after a start that ran for three minutes. Any button skips it.
- Two faults that can stop the movie's work for good were found and fixed on 22 November, and players who watch it at every start have sent logs without a stop since. That's a good sign and no proof. Should it stop all the same, it happens once: the movie counts as shown before it begins.
- Launcher and F1 menu > Game > **Opening movie**: Once, Always or Never. An install you already have keeps what it's set to. Android leaves it out as before.

🎥 **Videos with sound, at 60 pictures a second, as long as you like**
- The recorder (`GT5_REC_KEY`, for example F10) stopped after 5 minutes, took 30 pictures a second and no sound. Now the game's sound is in the video, 60 pictures a second is what you get, and it records until you stop it or the drive has less than 1 GB left. `GT5_REC_FPS`, `GT5_REC_MAX_MIN` and `GT5_REC_SOUND=0` change that.
- The graphics card's own video encoder makes the video, so the processor stays with the game. Where it can't start, the processor does it as before (`GT5_REC_CODEC=cpu`: always).
- It works with frame generation too, and so does the screenshot key. The pictures are those the game drew, not the made ones. With Vulkan there is still neither.
- When the PC can't keep up with the recording, the video loses pictures and stays in time. Before, it could fall further and further behind. The colours are now marked the way video players expect, so red is the red of the game.
- Tested with the recorder on its own: the sound was within 16 thousandths of a second of its picture over 20 seconds, also with a sound card whose clock runs wrong, at 41 pictures a second and after a minimized window. The card's encoders, frame generation and a real race are not tried yet: `GT5\logs\play.err` has the `[rec]` lines.

✨ **A new install starts with SMAA** (DirectX 12)
- Smoothed edges were off until you found them. The launcher's first start now sets Display > **Anti-aliasing** to SMAA, except on the weakest graphics (Intel's built into the processor, for one). An install you already have keeps its setting.
- The Detail presets **Very light** and **1999** switch SMAA off when you pick them; DLSS and FSR stay. Vulkan, Linux and the Steam Deck have no SMAA yet.
- Not tried on a real new install yet.

🖥️ **A new install draws at your screen's resolution**
- Until now every install started at 1080p, also on a 1440p or 4K screen, until you found **Resolution** in the launcher. On its first start the launcher now looks at the screen and the graphics card, and picks 1440p or 4K where the card is strong enough for it. On an ultrawide it asks for a stronger card, because there is a third more to draw.
- An install you already have keeps its setting. Display > **Resolution** changes it at any time, and "Suggest settings" still goes by your last race.
- Linux: a new install did 720p on every PC. `setup.sh` now looks at the screen and the card too and writes 1080p, 1440p or 4K. A Steam Deck keeps its own settings.
- Linux: the settings program showed "1080p" when nothing was chosen, but the game drew 720p, and picking 1080p there changed nothing. Both are fixed.
- The rule goes by the card's name and by card times from players' logs. It isn't tried on a real new install yet.

🪞 **Reflections in the paint: sharper without being asked**
- The PS3 draws what the cars' paint reflects at 256 x 256 points a side, on every screen. **Reflection quality** has offered 2x and 4x since 17 December, but only to those who looked for it. It's on Automatic now: 2x from the first race on a graphics card with 6 GB of its own or more, the PS3's size on others.
- After every race it looks at how busy the card was, and may go one step up or back while the next track loads, never in a race. It remembers that for the next start. A lighter Detail preset stays at the PS3's size.
- 2x and 4x work with Vulkan too now, so on Linux as well.
- 2x is four times as many points in the reflections, 4x sixteen times; the graphics memory goes from 9 MB to 35 or 140. How much time that takes on real cards isn't measured yet.
- Tested with the reflection test of both renderers, on the processor. Not looked at in a race yet. Performance > More > Reflection quality > **Original**: as before.

🌄 **Detail distance on Automatic stays put in a race**
- Automatic used to move the distance while you drove, and scenery changed in plain view. Now it picks one distance while the track loads and keeps it for the whole race. It goes by the races before: a step farther when the card, the busiest thread and the memory for drawing commands had room, a step back when frames were lost.
- The default is still **Original**. In six races from players' logs three PCs lost frames soon after the distance went up, although they had looked half idle before. That's too little to choose it for everyone. If you try Automatic, the `[auto-quality]` lines in your log help to decide it.

🔊 **Sound: no clicks when the processor is busy**
- The game makes its sound in blocks of 5.3 ms. A block that came late was a hole in the sound with a click on both sides. Two protections against that have been here since 10 December, switched off. They are on for everyone now, and better than they were.
- A wait of up to about 15 ms isn't heard any more. A longer one is filled with the sound before it and fades out. After a gap the sound runs up to 48 ms further ahead, and it is back to normal within a minute. While nothing is late, nothing is delayed or changed.
- Tested with the port's own sound code on a simulated sound device and late blocks: 40 stops of 40 ms each were 1.5 seconds of holes before and leave none now, and no click. On a PC where the game's sound work is slower than real time all along, the holes are filled too, but that isn't the same as sound. What it's like in a race hasn't been heard yet.
- `AUDIO_LEAD_ADAPT=0` and `AUDIO_CONCEAL=0`: as before.

🚘 **Showrooms, GT Auto and photos: whole cars, a sharp 3D view, no black dots**
- When a menu showed a car for the first time, some of its parts could be missing for a second or two. The port prepares a graphics program for every new kind of surface, and what didn't fit into a picture's time was left out. In a menu it now waits for each new car, 2.5 seconds at most, and shows it whole. Races and replays don't wait.
- Some of these programs were prepared again although nothing about the picture was different, for example after a car's demo. On one PC's list of 3,880 programs that was almost one in five. (Direct3D 12)
- GT Auto lays its 3D view over a background, and in 1080p mode the port shrank that view to 1152 pixels across, with rough edges. It now keeps your render resolution, and with any anti-aliasing on its edges are smoothed. FSR and DLSS can't work on a picture with an empty part, so the port smooths this one itself.
- Small black dots and dashes along a car's gaps and rims: the game leaves out triangles that are too small for a pixel of the PS3's picture. With more pixels those are holes. In the 3D view they are drawn now, which was 8 % more triangles in one recorded race. (Not on Android, or on processors without AVX2.)
- Tested with drawing tests on the processor and with recorded jobs of the game, not in the game yet. As before: `LD_SHADERS_MENU_MS=0`, `LD_PSO_PLAIN=0`, `LD_CUTOUT_VIEW=0`, `GT5_CULL_SMALL=0`, one for each point.

🕐 **Menus go by the clock, not by the number of pictures**
- Races have had their own clock for a long time. In the menus a few things counted pictures instead, 60 to the second, so a PC that doesn't reach 60 there had them in slow motion: the car in the showroom, films, lists, held buttons, loading bars, the text cursor, garage cards and several fades. They go by time now, at any frame rate. At 60 nothing changes.
- So the menus can be drawn above 60 too, with the same setting as races: Display > **Frame rate**, off unless you chose it. The showroom's car, the garage's cards and what fades or slides then move with every picture. The scrolling of a page still moves 60 times a second, and films have the pictures they were made with. "No limit" means 240 in the menus.
- All five versions of the game we have here, Windows and Linux. In another version, or with a mod that changes one of these places in the menus, races still go above 60 and the menus stay at 60; the log says so. `GT5_MENU_CLOCK=0` is the old way.
- Tested with the game's own code outside of the game, in all five versions. How it looks in the running game hasn't been seen yet: tell us, with the log.

🧊 **A freeze in races with many cars on the screen is fixed**
- With v1.0.2 a race could stop for good while the sound went on (KDBNR78, 46 cars in the picture). Each picture has a fixed amount of memory for its drawing commands, 9 MB as on the PS3. **Detail distance** on Automatic drew more cars, and in more detail, than fit into it, and the part of the game that found no room never came back.
- That memory is 24 MB now (`GT5_CMD_POOL_MB`, 0: the game's own), the Automatic detail distance stops before it is full, and if there is no room after all, one object is missing in one picture and the race goes on.
- The `[cmd-pool]` lines in the log say how much a picture needs at most.

📡 **Radar: no ghosts, and it fades in and out**
- In a time trial the radar showed a car near the start line that wasn't there (moonphase). It was the ghost: the game puts it into the race's list of cars and lets it stand there unseen until there is a lap to show. In time trials and drift trials the radar and the spotter leave ghosts out now.
- With **Radar** on "near" it fades in and out instead of appearing at once, and so does every car at the edge of its range. Where it sits, its size and its range are under F1 > Game.

📄 **Menu page changes are really faster now**
- Test build 58 said that the fade between two menu pages takes half the time. No player's log ever showed it, and the reason was a mistake here: the port looked for the page change in the wrong place in the game's memory, so nothing got faster. It now looks in the right one, in all five versions of the game.
- The fade runs twice as fast, and the next page loads faster while the screen is empty. Not in a race and not online. `GT5_PAGE_SPEED=1` is the game's own fade.
- How much time it saves isn't measured yet. The `[load] page change` lines in the log say how long each one took, whether the loading in between ran faster, and if not, why.

🐧 **Linux and Steam Deck: the same loading and page changes as on Windows**
- Races have loaded with 4 times as many steps there since test build 58. A file that was left out of the Linux build kept the rest away: up to 8 times, the faster loading between two menu pages, and the `[race-clock]` line that says whether a race runs at real speed. It's built there now.

🌄 **Detail distance is the game's own again unless you change it**
- JohnnyGusta saw scenery pop up and found out why: since test build 58, **Original** and a new install left Performance > **Detail distance** on Automatic. That moved the distance during a race, and when frames were lost it went back within a third of a second, so many models changed at the same moment.
- Not set now means **Original**, and picking the Original detail preset really gives you the original distance. If you want Automatic, choose it: it's an entry of its own now, and it slides back over two seconds instead of jumping.
- The trees in the mirrors still go farther by themselves while your PC has time to spare (`PS3_MIRROR_TREES=100`: the game's own).

⏩ **Races load faster where the game keeps up**
- GT5 loads a race in small steps and takes one per beat of its clock, 60 a second on the PS3. Since test build 58 the clock runs 4 times as fast behind a loading screen. On JohnnyGusta's Ryzen 5 7600X3D a race then took 3.3 seconds to load, and no time went into reading files.
- Now it goes up to 8 times as soon as the game takes nearly every beat at 4, and back if it loses many. A load that waits for the disk stays at 4. How much this saves isn't measured yet; the `[load]` line in the log now also counts the beats the game took and the pictures it made while it loaded. `GT5_FAST_LOAD=4`: as before.

🔒 **Linux and Steam Deck: jobs that share memory with the game wait for each other less**
- Memory that the game and its jobs share is guarded by a lock. Windows has had 32 of them for a while, one for each group of lines; here there was a single one for everything. Now there are 32 here too. (Android on an ARM processor keeps one, but a cheaper one.)
- On a Steam Deck the single lock took 0.7 to 1.9 % of the jobs' time in a race and up to 5 % of the game's main thread, so expect a small gain. It is not measured in a race yet. `SPU_LOCKLINE_STRIPES=0`: one lock as before.

🩺 **The `[busy]` lines in the log no longer slow down what they measure**
- While the game writes down where its time goes (1.6 seconds at a time), it switched off a shortcut that its jobs use after every call. On recorded jobs that made one of them 32 % slower and another 64 %, so the log showed a cost that isn't there otherwise. With the fix the difference is below 1 %.
- Playing outside those moments is as fast as before.

🎮 **DualSense haptics: feel what each wheel is doing** (Windows, over Bluetooth, off unless you switch it on; by lytvynenko98a, [#201](https://github.com/MormonFTP-hub/gt5-recomp/pull/201))
- GT5 asks a controller for one vibration level, which a DualSense turns into a steady buzz. With Controls > **DualSense haptics (Bluetooth)** it plays what the car does: left wheels on the left, right ones on the right, front wheels as a high buzz, rear ones as a low rumble.
- You feel a tyre just before it lets go, locked and spinning wheels, kerbs and bumps, grass and sand, gear changes and hits. A car that rolls quietly is silent, and so are menus, pauses, replays and the autopilot. **Vibration strength** makes it weaker or stronger.
- Tried by its author on one DualSense. Over USB the controller vibrates as before. `PAD_DS_HAPTICS=1` in settings.bat does the same. More: [Controls](docs/CONTROLS.md#dualsense-haptics).
- The settings program for Linux no longer offers the DualSense's trigger resistance: only Windows can do it.

⚙️ **Three of the game's biggest jobs take less time** (every version of the game)
- Between two pieces of work such a job puts away numbers that nobody looks at again. The port now works out which ones those are and leaves them out: 18 % less time for the job that prepares the list of cars and objects, 13 % for the one that tidies up memory, 19 % for a third one.
- Measured on recorded jobs of version 1.00, with the same results on all recordings and on several thousand altered ones. The time is not measured on the other versions, and not in a race yet. `GT5_SPU_RETURN_STORES=OFF` when building: as before.

😴 **Races start faster on PCs whose processor cores are asleep** (Windows)
- To save power Windows puts processor cores to sleep, and on some PCs it is slow to wake them. Since test build 60 the game wakes them itself, but only once the few awake ones were completely full. On JohnnyGusta's Ryzen 5 7600X3D that took 12 seconds into a race: 27 to 47 fps on 4 of 10 cores, then 60.
- Now it also counts the cores that Windows says are asleep, and wakes them after 2 seconds below 50 fps when there is work for them. If that doesn't help, it lets go after 3 seconds.
- Tested with the numbers of those logs and with real threads, not in the game yet. `GT5_UNPARK=0`: Windows decides alone.

🧵 **Short stops when many different surfaces come into view** (Windows with Direct3D 12)
- How each texture is smoothed and repeated is kept in a table on the graphics card that has room for 128 combinations. When a scene needed new ones and it was full, the game stood still until the card had finished all its work: 53 times in 5 seconds in one of JohnnyGusta's logs, about 5 ms each. Now up to 8 such tables take turns and nobody waits.
- After 128 different settings in one session every further texture got a plain one: no sharpening at an angle, edges not repeated, and blurrier with DLSS or FSR. There is room for 1024 now.
- Tested with a drawing test on the processor, without the game: the same pictures as before, and no waits where there were 36 in 5 seconds. Not seen in the game yet. `LD_SMP_HEAPS=0`: as before.

🔎 **The log says where the picture hangs** (Windows)
- When the drawing gets nowhere for more than 25 ms, and for about twice as long as a picture usually takes on your PC, a new `[stuck]` line names the place in the program it stands in. The `[hitch]` lines only knew the waits somebody had thought of; stops of 70 and 100 ms in two of JohnnyGusta's races had no explanation. `PS3_STUCK=0`: off.
- The names in a freeze report were read with a wrong call that could fail. Fixed.

🛣️ **Distant road and scenery without black or noisy patches** (Vulkan: Linux, Steam Deck, Android, and Windows with Vulkan)
- Many of the game's textures come with smaller versions for the distance that were never filled in: they are black, or hold what an earlier scene left in that memory. One session of JohnnyGusta's had more than 1280 of them. DirectX 12 has made new ones from the largest good version since long ago; Vulkan showed them as they were. Now both do it, with the same code.
- That check runs for every texture that comes into view, some hundreds when a race starts. It now takes a third of the time, and making the new versions a quarter to a third (DirectX 12 too), with the same result to the last bit.
- Tested without the game; to be confirmed by players. `LD_MIP_REBUILD=0`: Vulkan as before.

🌫️ **Smoke and dust no longer cover the dashboard and the cars in front of them** (Vulkan: Linux, Steam Deck, Android, and Windows with Vulkan)
- The game draws the scene's depth into a small picture and then uses the same memory as a depth buffer, so that smoke behind a car stays behind it. With DirectX 12 that has worked since v0.1.62. With Vulkan the depth never arrived, and smoke was drawn over everything. Now it does there too.
- Tested with a scene without the game on a software Vulkan driver: no smoke on the car in front, where there was before, and pictures without smoke are the same as before. Not seen in the game yet. `LD_ZETA_IMPORT=0`: as before.

💨 **Tyre smoke and dust without coarse blocks** (DirectX 12 and Vulkan, every version of the game)
- More than a little smoke is drawn into a small picture that is stretched over the screen, for a big cloud only 256x144. Resolution did not reach these small pictures, so at 3440x1440 the blocks around a car in front of the smoke were up to 13 pixels wide ([#199](https://github.com/MormonFTP-hub/gt5-recomp/issues/199)). Now they are drawn larger too, whatever the amount of smoke: twice in each direction at 720 lines, three times at 1080, four times at 1440 and above.
- In a test scene without the game, at 2560x1440, the blocks of the smallest picture go from 10 to 2.5 pixels, with DirectX 12 and with Vulkan. A scene without smoke stays the same to the last bit.
- Graphics that share the computer's memory (built into the processor, handhelds, phones) get three quarters of that, twice at most.
- While your PC has time to spare, up to two and a half times as much smoke as in the game goes straight into the picture. It was ten times; with the larger pictures that is no longer needed.
- Not seen in the game yet, so this is to be confirmed by players. The log's `[smoke]` lines say which sizes are used. `GT5_SMOKE_FULL=0`: as on a PS3.

🏷️ Released as **v1.0.2**

🏁 **The screen before a race no longer falls back to 30 fps** (every version of the game)
- The race itself also asks for 30 fps in every picture before the start and in some other scenes at the track, from another place than the one test build 62 took care of. A PC fast enough for 60 therefore still waited there for every second refresh of the screen: in a log of JohnnyGusta's the first 5 to 6 seconds after every restart ran at 30. The number is now put back to 60 there as well, before the game reads it.
- Checked on five versions of the game's program without running it. `GT5_GAME_30FPS=1` keeps the game's own 30.

🌳 **Jerks of 30 to 50 ms on tracks with many trees** (Windows and Linux, most of all with 6 to 12 processor threads; versions 2.01, 2.11 and 2.17; 1.00 does not do this)
- One of the game's jobs prepares the trees of a picture and reads the same number from main memory again for every tree. After 256 times the port took that for idle waiting and made the job pause at every further tree. If the processor was busy at that moment, a job of half a millisecond took tens of milliseconds, and the picture waited for it.
- Now it runs through. In a test program with the game's own job (376 trees, 6 processor threads, 16 other busy threads) 132 of 400 runs took longer than a whole picture before, the longest 181 ms. Now none does, the longest 3.5 ms. What the job makes is the same.
- Not seen in the game yet. `SPU_DMA_REPEAT_LIMIT=256`: as before.
- The log's `[hitch]` lines now also say what the game's jobs were doing while the picture waited, and which one it waited for. Stretches where the game itself runs at 30 fps no longer count as slow pictures there.

🏁 **The screen before a race runs at 60 fps** (every version of the game)
- v1.0.1 took away the game's own 30 fps on many screens, but this one stayed at 30: the game asks for 30 again in every picture there, and the port only looked once per screen refresh, mostly too late. Now the number is changed the moment the game sets it (seen by moonphase, and in JohnnyGusta's logs).
- Checked on five versions of the game's program without running it. `GT5_GAME_30FPS=1` keeps the game's own 30.

📦 **A test build's download installs the test build**
- `GT5-Installer.bat` from GitHub's "Source code (zip)" of a test build installed the release instead (reported by TacticalTurtleneck). Now it installs the newest test build, or the release when that is newer.

⚙️ **Two of the game's jobs take less time** (every version of the game)
- The job that prepares the list of cars and objects for the next picture copied its lists by way of 16-byte blocks and looked for an interrupt after every few steps. Now it copies the numbers directly and looks once a pass: 5 % less time.
- The job that tidies up memory in every picture sent about a thousand numbers to main memory one at a time and divided bit by bit. Both are now done in one go: 31 % less time.
- Measured on recorded jobs of version 1.00, with the same results on all recordings and on several thousand altered ones. The other versions get the same change; the time is not measured there. Not measured in a race yet.

🚦 **Shorter jerks when a race appears** (every version of the game)
- **Shaders of your last session** (Windows, DirectX 12): the port makes the parts of a scene it has met before while the game starts. Those of the last session were often left out, so the same race built them again while you drove. In half of the players' logs 265 to 2,238 of up to 4,096 were missing. Now they are made at the start too. `LD_PSO_AHEAD_LATE=0`: as before.
- **The first picture of a new scene** (DirectX 12 and Vulkan): for each of its 200 to 500 shader combinations the port wrote out the whole shader text, only to find that it had it already. It now looks that up, and writes one that is really new faster. In a DirectX 12 test program without the game, the first picture of a scene with 300 of them takes 28 ms instead of 44. Some are still written and compared; if one differs, the lookup stops for that session and the log says so. `LD_KNOWN_TEXTS=0` (DirectX 12) and `PS3RECOMP_VK_KNOWN=0` (Vulkan): as before.
- **Track and car textures** (DirectX 12): checking their smaller sizes takes less than half the time.
- The first race on a new PC, or after an update that changes shaders, still has to build them. Not seen in the game yet. The log now says what new shader combinations cost (`[stutter]` lines, on Vulkan `new pipelines in`).

🧊 **Two problems from a player's logs** (thanks, JohnnyGusta)
- **Freeze after a few minutes** (`FIFO resync (unmapped-JUMP)` in the log): the drawing thread waits at a word in the list of drawing commands until one of the game's jobs has written what comes behind it. A PS3 writes both at once. Here the thread could see the word change a few nanoseconds before the commands behind it, read old ones and lose the rest of the picture, and the game waited for that for good. The word is now written last. In a test with the real code the old way read old commands about 500 times in 200,000, the new way never. If the drawing thread still meets a word that makes no sense, it looks again before it gives up on the list.
- **8 to 25 fps while most of the processor is idle** (Windows; seen in replays and in the first half minute of a race): to save power, Windows ran the whole game on two or four processors and let the others sleep. When that happens, the game now moves its busiest job threads to idle processors after two seconds, which wakes them: for 30 seconds, then for 5 minutes, the third time until you close the game. The log says so (`[parked]`). Off: `GT5_UNPARK=0`.
- Both are tested without the game; players' logs have to confirm them.

🌲 **Trees farther away in the mirrors, shadow and reflection size on Automatic** (every version of the game)
- The game draws trees up to 1,000 m away in front of you, but only 100 m in the mirrors and 250 m in a road that reflects its surroundings. While your PC shows every frame and has time to spare, the mirrors now go to 200, 300 and 400 m and the road to 375, 500 and 625 m. Tracks that leave trees out of the mirrors keep them out. `PS3_MIRROR_TREES=100` is the game's own distance. Not seen on a track yet, so a picture of a mirror with trees in it helps.
- Shadow quality and Car reflections have a new choice, **Automatic**: the size is picked while a track loads, from how much time your graphics card had left in the races before, and never changes in a race. On Vulkan only for the shadows.
- With a frame rate above 60, extra detail (distance, trees, smoke) now only comes when all of the chosen rate is reached. Before, 60 counted as enough, so it could cost you frames.

🖥️ **Frame rate above 60** (Windows, Linux and Android, every version of the game; off unless you choose it)
- Display > **Frame rate** also has 120, 144, 165 and 240 fps, **Match the screen** and **No limit**. Races and replays are then drawn more often: cars, wheels and cameras are drawn in between the race's 60 steps a second. These are pictures the game draws itself, not frame generation.
- The race runs as before at every rate: speed, controls, sound, replays and ghosts.
- Menus, showrooms, films, pit work and slow motion stay at 60. With frame generation on, everything does. With V-sync on, a 60 Hz screen stays at 60.
- Every picture more costs processor and graphics time: a PC that just holds 60 gains nothing.
- The reflections in the cars' paint are redrawn on every second picture then (every third at 240), so they cost no more than at 60. `GT5_HIGH_REFLECT=1` redraws them every time.
- Tested without the game only, so not on by default. Tell us what you see, with the log.

⚡ **Single slow pictures in races** (Windows, most of all with 6 or 8 processor threads)
- When a list of the game's work could go on and no worker was looking at it, it was found 34 to 50 ms late. Now it takes about 2 ms (test program, 6 of 7 workers busy). The race pictures that took 50 ms longer on a processor with 6 threads were something else (the trees, above). `SPURS_OPEN_LOOK=0`: as before.
- Not seen in the game yet. The log now says what the slowest pictures waited for (`[hitch]` lines), so please send it if a race still jerks. `PS3_SLOW_FRAMES=0`: no such lines.

🏁 **Races: the work the next picture waits for goes first** (Windows and Linux, 6 processor threads or more)
- While one picture is drawn, the game prepares the next. It gives the list of cars and objects for that the lowest priority of all, because on the PS3 one of its five processors was always free for it. Here that list waited behind the car parts of the current picture, 4 to 15 ms in players' recordings. Two or three workers now take it first.
- Worked out with a model built from those recordings: 3 to 6 % less time per picture. Not measured in a race yet. `GT5_MODEL_FIRST=0` is the game's own order.
- The biggest of the jobs in that list wrote its fill words one at a time, reading the whole block back for each. Now all at once: 4.5 % less time for the job, the same results on 24 recorded jobs and 1,177 altered ones.
- The log has a `[race-clock]` line after the first minute of racing: whether the race ran at real speed.

🎯 **The controller is read later, so the car answers sooner** (every version of the game)
- GT5 reads the controller and the wheel at a fixed time, about 4.7 ms before the race uses it. That was for the PS3. Now they are read as late as your PC manages without missing the moment, about 1.5 ms before on a PC that keeps time well (worked out on simulated PCs, not measured in a game).
- `GT5_PAD_LATE=0` brings the game's own time back. The log says `[pad-time]` how old the input was.

💨 **Smoke, dust and distant cars get more detail while your PC has time to spare**
- GT5 draws more than a little smoke in a small picture and stretches it. That gives blocky edges around a car in front of it (TacticalTurtleneck, [#199](https://github.com/MormonFTP-hub/gt5-recomp/issues/199)). In races and replays more of it is now drawn straight into the picture (how much, and what became of the blocks: the entry at the top).
- Cars and scenery keep their detailed models up to twice as far away.
- Both only while every frame is shown and the graphics card and processor have room, smoke with a busier card than the distance. When frames are lost, both go back at once. Performance > **Detail distance**: Automatic (new), Original, 150, 200, 300 %. `GT5_SMOKE_FULL=0` keeps the game's smoke.
- Not seen in a running game yet. The log's `[extra-detail]` lines say when it changed and why.

⏳ **Shorter waits: start, race loading, page changes** (Windows and Linux, every version of the game)
- Loading a race: the game takes one small loading step per picture and looks only ten times a second whether the next part may begin, so a fast PC waited as long as a slow one. While the loading screen is up these steps now come four times as often. Races themselves run at the same speed as before. LAN rooms and online parties load at the game's own pace. `GT5_FAST_LOAD=0` brings the old pace back everywhere.
- Start: the logos fade out as soon as the game has read its files, instead of running on for about 8 seconds. `GT5_LOGOS=1` shows all of them.
- Menus: the fade between two pages takes half the time, and the next page loads faster while the screen is empty. `GT5_PAGE_SPEED=1` is the game's own fade.
- The log has one `[load]` line per race load (how long each part took, how much was read), one for the start and one per page change.
- Checked in five versions of the game's program without running it, so the new loading times are not measured yet; the `[load]` lines in your log will tell. Tell us if a race starts oddly after loading or a page looks wrong.

🎞️ **DLSS and FSR frame generation: even in races too** (Windows, DirectX 12)
- v1.0.0 kept the graphics card free when a picture was due. In races that cost about two frames a second, so the rule switched itself off again and again, and the pictures came unevenly (dwhittz: 20 to 99 % of them within 1 ms).
- Making the extra picture takes DLSS about 5 ms on an RTX 4060. It now goes to the card right after a finished picture, on its own queue, and the game no longer waits for it. On a simulated card, races went from 66 to 93 % within 1 ms and kept their 60 frames.
- Not tried on a real card yet. `LD_FG_EVEN=3` is the old way.

🏷️ Released as **v1.0.1**

🎮 **Menus and the screen before a race run at 60 fps** (Windows, Linux and Android, every version of the game)
- GT5 holds many of its own screens at 30 frames a second: the main menu while its tips show, car dealers, licence introductions, the screen before a race, the B-Spec views and Photo Mode. The PS3 needed that; a PC doesn't, so they now run at 60. Races and the game's speed are unchanged.
- The choices for 30 fps (Frame rate, Menu frame rate, Power saving) work as before. `GT5_GAME_30FPS=1` brings the game's own 30 fps screens back.
- Checked in five versions of the game's program (Europe and Asia 1.00, 2.01, 2.11, 2.17) without running it; to be confirmed by players. The log says `[frame-rate] ... stays at 60` each time a screen asks for 30. Tell us if anything on one of these screens moves too fast.

💾 **"Quit the game?" says when the game last saved** (Windows)
- GT5 writes its save at its own moments, some seconds after a race's results for example. Money won since then is gone when you quit before that (LeshaSche, [#198](https://github.com/MormonFTP-hub/gt5-recomp/issues/198)).

🐧 **Steam Deck: the graphics clock goes back to Auto after the game** ([#44](https://github.com/MormonFTP-hub/gt5-recomp/pull/44))
- Steam ends the box the game runs in before anything inside it can put the clock back (AlexWooz, test build 57). The small helper that sets the clock now runs on the Deck itself and outlives the box. Checked against stand-ins for SteamOS' commands; to be confirmed on a Deck.

## 22 Dec 2026

🏷️ Released as **v1.0.0**

📦 **A big update: your PC builds the whole game again, once**
- The part that turns your PS3 game into a PC game has changed. The launcher says so first, shows about how long it takes on your PC, and you can pick **Later**. The Linux and console updates say it too.
- Saves and settings stay. The **Updates** page has a button back to the version you had. Updates after this one are short again.

⚡ **Races run faster** (Windows and Linux, every version of the game)
- Measured by players with the test builds: Ryzen 5 7600X3D, IC-10 at Rome, 35.4 to 50.1 frames a second (JohnnyGusta, from v0.1.263); i5-9400F, 27.2 to 38.3 (JohnnyGusta, from v0.1.224); Steam Deck, full starting grid with the game's own settings, 17.6 to 33.5 (AlexWooz).
- The game's main code is translated better: values stay in the PC's processor instead of going through memory at every step. All 77,940 functions were run in the old and the new form and compared.
- The game's helper programs for car triangles, moving car parts, the cockpit view and part of the sound are native code now.
- Car vertices are prepared on a thread of their own, the small car jobs run one after another on up to six workers, and each draw costs less. Threads that wait for each other sleep instead of keeping the processor busy.

🐧 **Steam Deck: about 60 with its own settings, on from the start**
- 59.5 frames a second on a full starting grid and about 59 while driving (AlexWooz, #44). `setup.sh` turns the settings on after its build. `bash setup.sh --deck off` turns them off.
- The Deck's graphics clock stays at 1100 MHz while the game runs, then goes back to automatic.

🐛 **Races no longer stay at 30 frames a second** (Windows, DirectX 12)
- With vertical sync off, or on a screen of 90 Hz or more, a race that had dropped to 30 at a slow place stayed there. So it had been since v0.1.166.

🔧 **Linux and Vulkan: nothing is left out while shaders are being made**
- Parts of the track or a car were missing until the graphics driver had their shader. A general shader draws them now. Not on Intel graphics.
- A picture is on the screen one picture sooner, so the car reacts sooner.
- Colours could go missing after a copy. This may be the grey tail lights (#99) and the missing road and cars (#82).

🩹 **Crashes and stops**
- A crash after long play (#196, LeshaSche). A mod switch that stopped half-way and left a game that wouldn't start (#193, LeshaSche).
- Intel graphics cards: the general shaders are off, because all three reports of a stop (#143) came while they drew.

🎞️ **Even frame generation with DLSS** (Windows, G-Sync and FreeSync screens)
- The rate jumped between 90 and 180 (dwhittz). The picture that is due goes first now.

🧹 **One order in all menus**
- The launcher, the F1 menu and the Linux settings have the same pages: Display, Performance, Camera, Controls, Game. Shorter names and texts, in all six languages. Your settings stay as they are.

- **Also:** Fewer cars in a race and No car interiors on 2.17, and some parts the US copies of 2.11 and 2.17 missed. Vibration below 10 % on a DualSense, and finer steps to try with `PAD_DS_POWER=1` (#159). Frame rate says "Unlocked (mod)" with the Unlock FPS mod (#195).
- **To be confirmed by players:** the crash and mod fixes, DLSS on a G-Sync screen, #82, #99, #143 and #159. Races on Windows with the newest parts (test builds 49 to 57) have not been played yet.
- **Known:** a few freezes have no known cause yet ([known problems](https://github.com/MormonFTP-hub/gt5-recomp/blob/main/STATUS.md#known-problems)). If the game freezes or closes, **Help** > **Save a report** and send it.
- **Every step** is in the [changelog](https://github.com/MormonFTP-hub/gt5-recomp/blob/main/CHANGELOG.md), under test builds 39 to 57. Nearly every new part has a switch there to turn it off.

## 22 Dec 2026: test builds 42 to 57, step by step

🔧 **The general shaders keep to the time the graphics card has left** (all systems)
- While a shader is being made, a general one draws the part. That costs more graphics time, and the limit on it was only there to keep Windows from resetting the card. On a Steam Deck a new place could have been slow for some seconds. Found by reading the code, not seen by a player.
- The game now measures how long the graphics card takes for a picture. The general shaders get what is left up to 20 ms. What doesn't fit is left out until its shader is ready, as it was before the general shaders.
- Tested with a simulated graphics card: 133 ms a picture before, 20 ms now. Cards that are fast enough leave nothing out.
- The log has a new line with the card's time: `[card] a picture takes the graphics card 12.3 ms`. `VK_CARD_TIME=0` or `LD_CARD_TIME=0` turns the measuring off.

🔧 **DLSS frame generation: even pictures in races and 3D menus** (Windows, DirectX 12)
- On a G-Sync or FreeSync screen the rate jumped between 90 and 180 with DLSS, not with the built-in generator (dwhittz). DLSS keeps the graphics card busy for some milliseconds in one go. Where that fell on the moment a picture was due, the picture came out up to 4 ms late, in up to 4 of 10 frames.
- A step this long now waits until that picture is on the screen. FSR frame generation and the upscalers get the same. It works while the game holds its full rate, like the rest of `LD_FG_ROOM`.
- Tested with the port's own frame timing code on a simulated graphics card: 99 % of the pictures within 1 ms of their time, before 12 to 83 %. Not yet seen on a G-Sync screen.

🔧 **Vulkan: parts of the scene are drawn while their shader is still being made** (Linux, Steam Deck, Vulkan on Windows)
- At a new place a part of the track or a car was left out until the graphics driver had its shader ready. In one race on a Steam Deck that was 9,000 draws in five seconds. DirectX 12 draws such a part with a general shader that can stand in for any of the game's; Vulkan does it now too.
- Small overlays use it as well. The drawing thread used to stop and make their shader on the spot.
- Checked with the 861 vertex and 1,214 pixel programs one PC has drawn so far: the general shaders give the same picture. A few programs can't be drawn this way and wait as before.
- It needs a graphics driver with three newer Vulkan extensions (the log says so). Not on Intel graphics and Android. `VK_STANDIN=0` turns it off.

⚡ **Vulkan: every picture is on the screen one picture sooner** (Linux, Steam Deck, Android, Vulkan on Windows)
- A finished picture was handed to the window only when the next one was ready. It never had to wait. Now it goes out as soon as it is drawn, so the car reacts 17 ms sooner at 60 frames a second and 33 ms sooner at 30. Not with frame generation, which paces its pictures itself.
- On Linux and the Steam Deck the thread that calls the driver does this now, not the drawing thread. In a test program that takes the drawing thread 0.05 ms a picture, before 0.27. On a Steam Deck it was 0.6 ms (AlexWooz's log).
- `VK_PRESENT_NOW=0` brings the old way back.

⚡ **Linux: the picture's brightness is read without waiting for the graphics card** (Linux; on Windows and the Steam Deck settings it was already so)
- The game sets its brightness from a small sample of the picture, and the drawing thread waited for the graphics card each time. On a Steam Deck not waiting gave about 14 % more frames a second with the same brightness (AlexWooz, #44). It was part of the Steam Deck settings only; now every Linux PC has it. In AlexWooz's log at default settings the drawing thread still waited 6 to 7 ms a frame.
- Settings > Linux and Steam Deck > Fast brightness readings > Off, or `VK_RB_ASYNC=0`: as before.

🔧 **The drawing thread's own processor core: a decision near 60 frames a second too** (Linux, Windows)
- The game compares both ways while it runs below 57 frames a second. With 56.7 one way and 58.8 the other it dropped every comparison and kept switching (found by AlexWooz, #44). It now decides after about 12 rounds of 5 seconds there.

🔧 **Steam Deck: the graphics clock goes back to automatic when the game ends** (Linux)
- The helper that puts it back could be ended together with the game's container, and the clock stayed on manual (AlexWooz, #44). The game now puts it back itself when its window closes.
- After a run that still ended without it, the next start finds the note the helper left, also when Steam has set the clock to 1600 MHz meanwhile.

🔧 **Event flags are not removed while a thread waits on them** (all systems)
- The PS3 answers "busy" there. The port removed the lock the waiting thread was using. No case of it is known in GT5; found while reading the code.

📋 **The log says where the drawing thread sleeps, on Linux too** (Linux, Windows)
- A `[busy] rsx walker asleep in:` line names the function it waited in and the ones that called it. On Linux the log could only say "waiting". The SPU jobs' lines have it on Linux now as well.
- The step-by-step lines (`[tl] card:`) say which place in the Vulkan code waited for the graphics card; `scripts/timeline_report.py` adds them up by place.

⚡ **The drawing thread wakes its helper threads half as often** (all renderers; the driver's own thread is on Linux and with `VK_REC=1`)
- One helper prepares the cars' vertices, another calls the Vulkan driver. Both are faster than the drawing thread, so they often slept, and each wake cost the drawing thread time: about 9 % of its work on a Steam Deck (AlexWooz's recording).
- Most of these wakes were for a signal that nobody was waiting for yet. The helper is now woken at once only when an SPU job sleeps for that signal. Otherwise it starts when enough work has come together, or when the drawing thread has nothing else to do.
- In a test program that uses the processor like a race, the vertex thread was woken 14 times a frame, before 25, and the driver's thread 3 times, before 9. The drawing thread was 5 % faster. Not measured in the game yet.
- `RSX_FEW_WAKES=0` turns it off.

⚡ **One question to Windows or Linux answers for many kept parts and textures** (all renderers, every version of the game)
- Parts of a track and most textures are prepared once and kept. Once a frame the port asks the system for each of them whether the game has changed it. That was about a thousand questions a frame, and a tenth of the drawing thread's time on a Steam Deck. Now one question about 2 MB of the game's memory answers for all that lies there.
- Without the game, a race-like frame of 1,500 parts of which 400 are kept: 4.5 ms with Vulkan, before 5.4; 4.2 ms with DirectX 12, before 5.3. A race has not been measured yet.
- Only what has been unchanged for eight frames takes part, and a share of the answers is checked with a question of its own. If the game changes such a part in the middle of a frame, the change shows one frame later. A picture the game draws once and keeps, such as a car body in the garage, always asks for itself. A new `[pages]` line in the log counts these. `RSX_PAGE_GROUP=0` turns it off.

⚡ **The next part's record is fetched ahead** (all renderers)
- A picture is drawn in the same order as the one before, so while one kept part is drawn, the memory for the next one is already on its way. About 3 % less work for the drawing thread, without the game.

⚡ **Less work for the drawing thread, second part** (Windows and Linux, all renderers, every version of the game)
- A race-like frame of 1,500 parts, without the game, against test build 52: 5.3 ms with Vulkan, before 6.3; 4.3 ms with DirectX 12, before 4.7. The pictures are the same to the byte. A race has not been measured yet.
- What the game says about a texture is worked out when it changes, not for every part drawn. A part's pixel program is asked for as soon as the game names it. The keys that find a part's vertices and shaders are shorter.
- Vulkan: whether a texture is one of the pictures drawn this frame is told at once. Before, every one of them was compared, for every texture of every part.
- Picture copies that change size or layout: 3 to 15 times faster. On a Steam Deck they were 2 % of the drawing thread's time. `NV3089_ROWS=0` brings the old way back.

🐛 **A setting was read from the system for every SPU job** (Windows and Linux; since v0.1.248)
- Reading a setting takes one to two millionths of a second, more when several threads ask at once, and this one was read while the other SPU threads had to wait. Now it is read once. AlexWooz saw the sign of it in a Steam Deck log.

🔎 **Steam Deck: the clock helper and the log** (Linux)
- The helper that raises the graphics clock keeps running when the terminal it was started from is closed, and it leaves a note, so the next start puts the clock back if the last one couldn't.
- The log names two more system functions that showed as numbers.

⚡ **The cars' vertices are prepared on a thread of their own** (Windows and Linux, all renderers, every version of the game)
- In a race the game draws over a thousand car parts a frame, each with vertices it has just made. Reading and converting them took about half of the drawing thread's time, and the drawing thread is what limits the frame rate on most PCs. Now another thread does it while the drawing goes on with the next part. The game still learns that a part was drawn only when its vertices have been read.
- Without the game, a race-like frame of 1,500 parts with other work on the neighbouring cores: 6.2 ms with DirectX 12, before 10.1; 7.7 ms with Vulkan, before 11.5. The pictures are the same to the byte. A race has not been measured yet.
- On with 6 processor threads or more. `RSX_VQ=0` turns it off, `RSX_VQ=1` turns it on with fewer.
- A `[vq]` line every 20 seconds says how much that thread did and whether the drawing waited for it.

🐧 **Steam Deck: its own settings are on from the start, at 60** (Linux)
- `setup.sh` turns the Steam Deck settings on after its build, once, on a Deck that hasn't chosen yet. Before, they needed `--deck` or the word `deck` in the launch options, and without them a full starting grid ran at 25 instead of 51 frames a second (AlexWooz, #44).
- They no longer hold the game at 30. Performance > Frame rate > 30 does that, for a longer battery life.
- `bash setup.sh --deck off` turns them off, and an update leaves them off. Lines of your own in `GT5/settings.sh` win, as before.

🔎 **The log's slow-frame recording says what the drawing waits for** (Windows and Linux)
- New row `[tl] card:`: the graphics card, the thread that calls the driver, the screen, or the frame's place in time.
- A piece of drawing that runs when the recording begins or ends is in it now. It was missing, and that time looked like waiting.
- Recordings are also made between 50 and 57 frames a second. A Steam Deck is there at its own settings.

🐛 **The car jobs run one after another, not one per start** (Windows and Linux, every version of the game)
- The game prepares each car part in a small job for the SPUs, some 700 a frame in a full race. Between two jobs the game's job manager asks the system whether it may go on. The port's answer said "leave" to every job list but one, so each car job was started from scratch: program loaded, list opened, one job, everything closed again. Now the answer is the console's: go on, unless something more urgent needs that worker.
- Without the game, with the car jobs of a real race on four cores: 5.5 µs a job, before 6.6. What the jobs write is the same to the byte. With every worker busy, an urgent request still starts within about 40 µs.
- A job list that makes room for a more urgent one is asked for again when it stops. Without that, a car list could wait behind less urgent ones (test builds 51 to 53).
- `SPURS_POLL=0` brings the old answer back.

⚙️ **Up to six workers for the car jobs, not four** (Windows and Linux, every version of the game)
- The game takes one worker less than the console has SPUs for these jobs. In players' recordings the other workers slept while the drawing waited for car parts: on a Steam Deck for 38 % of that part of a picture, about 10 ms.
- Six workers on 8 processor threads or more, five on 6 or 7, else the game's four. The memory for the results stays the same size.
- Without the game, on four cores: 4.6 µs a job with six workers, 5.5 with four. A race has not been measured yet.
- `GT5_CAR_WORKERS=4` brings the game's number back.

🔎 **The log says how busy the graphics chip is** (Linux with AMD graphics; also on a Steam Deck)
- A `[chip]` line every 5 seconds: load and clock of the graphics chip, the processor's clocks, watts and temperature. Near 100 % the graphics chip is what holds the frame rate back, so a lower resolution helps and a faster processor part doesn't.

🐛 **A job that waits for the drawing to catch up is woken by it** (Windows and Linux, every version of the game)
- Since test build 48 the car job sleeps when its output ring is full, and the drawing thread was to wake it. The wake was tied to a kind of command this game never uses, so the job woke only at its next look, up to 1 ms late (in AlexWooz's log: 0 of 464 waits ended by the drawing thread). Now every label the drawing thread writes wakes it.

⚙️ **Linux: the drawing thread and the SPU jobs get a processor sooner** (kernel 6.12 and newer)
- With every processor busy, a thread that had just been woken waited until the running one had used up its turn. These threads now ask the kernel for short turns, and it lets them in sooner. No rights are needed for it.
- Without the game, 8 busy threads on 4 processors: a woken thread started 82 µs late on average, now 8; one in ten was 298 µs late, now 4. Older kernels ignore it, SteamOS 3.7's (6.11) among them. A race has not been measured yet.
- `PS3_SLICE_US=0` turns it off.

🐛 **The game doesn't end when two of its threads meet at a dying object** (Windows and Linux, every version of the game; #196, LeshaSche)
- After an hour and a half of racing the game's sound driver called a sound effect that another thread was just removing. The game's C++ library ends the game in that case. Now the call is left out, noted in the log as `[pure-call]`, and the game goes on.
- `GT5_PURE_CALL=0` brings the game's own way back. A crash report also says when the game had already ended by itself before the crash.

🧪 **Finer steps for weak DualSense vibration, to try** (Windows, off unless `PAD_DS_POWER=1`; #159, lytvynenko98a)
- A DualSense takes the vibration in 255 steps, and at a strength of 12 % only the lowest three are left: the weak effects vanish instead of getting weaker. With this switch the controller turns its own motors down, by up to seven eighths, and the steps stay: 29 at 12 %.
- Checked by calculation and in the tests only, not with a controller. If a DualSense ignored it, a low strength would feel far too strong. At 100 % and above nothing changes.

🔎 **More in the log on Linux** (#44, AlexWooz)
- `[threads]` says how long the threads were ready but waited for a processor (`queued`). `[busy]` names the C library's copying functions and tells them apart from time inside the kernel.

⚙️ **Linux: a thread of its own hands the drawing to the graphics driver** (Vulkan; also on a Steam Deck)
- The thread that turns the game's drawing commands into the graphics card's also made every call into the Vulkan driver itself. Those calls now go into a queue, and a second thread makes them in the same order.
- Without the game, 1,500 draws take that thread 10.9 instead of 13.1 ms on a slow core and 9.0 instead of 10.7 on a fast one. The pixels are the same in every comparison. A race and a Deck have not been measured yet.
- `VK_REC=0` turns it off. On Windows the Vulkan renderer has it with `VK_REC=1`.

🧪 **Vertices in the game's own formats, to try** (Vulkan, off unless `LD_VX_PACK=1`)
- Every vertex is unpacked into full-size numbers before the card gets it. With this switch the card reads the game's small formats itself, so there is half as much to write and to read.
- Without the game the same 1,500 draws take 10.0 instead of 10.9 ms on a slow core, on top of the above. It stays off until a Deck has shown a gain.

⚙️ **Packed normals are unpacked faster** (every renderer, Windows and Linux)
- The three numbers of a packed normal are now unpacked at once instead of one by one. All 7.8 million compared values are the same.

🔎 **The Linux check draws with Vulkan too**
- Every change on GitHub is now tried with Mesa's software driver: random scenes, with and without the new parts, must give the same pixels, and Vulkan's own validation must find nothing new.

⚙️ **An SPU job starts without waiting for a second thread** (Windows and Linux, every version of the game)
- A request for a job woke the SPU scheduler's own thread, and that thread woke the worker. Now the thread that asks picks the worker itself. With every core of the PC in use, the scheduler's thread often had to wait milliseconds for one of them, and the job with it.
- Without the game, 8 threads of a processor with 6 of them kept busy: 1 to 7 of 100 jobs started 0.9 to 7 ms late, now none; the longest wait was 0.6 ms. A race has not been measured yet.
- `SPURS_DIRECT=0` turns it off.

⚙️ **Linux: lighter locks** (also on a Steam Deck)
- The locks the game's threads share use the kernel's futex directly instead of going through pthread. A wake with nobody asleep is no system call any more. Without the game a lock and unlock take 17 instead of 27 ns, and handing over to a sleeping thread costs the same as before.

⚙️ **Steam Deck: the graphics clock stays set** (#44, AlexWooz)
- The Steam Deck settings looked at the clock once, at the start. Now they look every ten seconds: when Steam puts it back on Auto during the game they set it again, and when a clock of your own goes back to Auto they take over. After the sixth time they leave it on Auto.

🔎 **More in the log about the SPU jobs** (Windows and Linux)
- `[busy] spu jobs, a second:` counts how many runs were started, how often workers slept and were woken, and what they waited for. `[threads]` says how much of a thread's time is the system's.
- Test runs that switch something on and off (`PS3_AB_WHAT`) no longer cost the drawing thread time of their own.

⚙️ **The game's own memory copy takes fewer steps** (Windows and Linux, every version of the game)
- Memory an SPU has ever reserved needs a lock for each store. The game copies its 7 KB of graphics state into such memory for each part of its drawing commands, 8 bytes at a time: 896 locks for one copy. Now it is one lock for each 128 bytes: 56. In JohnnyGusta's logs from two PCs this was about a quarter of the work of the game's main thread, and the SPUs wait for that thread at the start of each frame.
- Without the game: 2 to 3 instead of 25 to 28 µs for one copy. Compared with the game's own converted code over 60,000 random copies, all the same. A race has not been measured yet.
- `GT5_GUEST_COPY=0` turns it off.

🐛 **Intel graphics cards: no stop from the quick replacement shaders** (Windows, Direct3D 12; #143, RealLaugh)
- A shader that is still being built is drawn by a slow stand-in meanwhile. All three reports from an Arc A380 stopped while it drew, and the last one names the draw. On an Intel card it is off now, so a new car or track part can show up a moment later instead. `LD_STANDIN=1` turns it on.

🐛 **Vibration strength below 10 % works in steps again** (Windows, DualSense; #159, lytvynenko98a)
- From 4 to 10 % nearly every vibration came out as the same smallest step. Now each is rounded once, and what is weaker than half a step is still. Below 5 % a DualSense doesn't vibrate at all.

🐛 **Frame rate says so when the mod "Unlock FPS" is on** (Windows; #195, mark13-byte)
- With that mod the game isn't held at 60, but the launcher and the F1 menu still said "60 fps". Now they say "Unlocked (mod)". Turn the mod off on the Mods page for 60.

⚙️ **The SPU job that prepares the cars' triangles is faster again** (Windows and Linux, processors with AVX2, every version of the game)
- The loop that reads its command lists, the unpacking of vertices with any number of bits, and the packing of triangles no plane cuts are native code now. A loop that clears 1,280 bytes a word at a time does it at once.
- On 128 recorded jobs of a race: 14.9 instead of 17.7 µs a job on a slow core, 6.3 instead of 8.2 on a fast one. Before build 47 it was 24.4 and 11.8. What comes out is the same in every recording, and in some 3 million made-up calls. A race has not been measured yet.
- `GT5_CMDS=0`, `GT5_VTX=0` and `GT5_CULLX=0` bring the parts before back.

⚙️ **SPU jobs sleep while they wait for the drawing** (Windows and Linux, every version of the game)
- The game's car program writes what it makes into a ring that the drawing thread empties. When the ring is full, the program reads its timer 2,400 times before it looks again. On a PS3 that is a short pause; on a PC it keeps a core busy for 60 µs or more each time, and the room is noticed late. In JohnnyGusta's log from an i5-9400F the timer reads alone were a ninth of all SPU work.
- Now the job sleeps and the drawing thread wakes it when there is room. The processor time goes to the other jobs.
- Measured without the game, with five made-up SPUs and one slow drawing thread for 3 seconds: 0.4 to 0.6 instead of 14.6 to 14.7 s of processor time, no wake lost in 49,000 waits. It helps where the drawing is behind; a race has not been measured yet.
- `GT5_RING_WAIT=0` turns it off. `[ring-wait]` in the log says how often it happened.

🔎 **`[state]` in the log: how much changes from one draw to the next** (Windows and Linux)
- Every 30 seconds, later every 5 minutes, one frame's draws are compared with the draw before. It shows what the drawing thread could keep instead of working it out again. `RSX_STATE_LOG=0` turns it off.

🔎 **`[busy]` names the functions of system libraries too** (Windows and Linux)
- And what the system does for a thread, such as waking another one, is no longer counted as waiting.
- For the four SPU jobs that run the most it says how much of the time is their own code, how much the port's, and how much waiting, and what for.

⚙️ **A processor core of its own for the drawing thread** (Windows and Linux, every version of the game)
- One thread turns the game's drawing commands into the graphics card's, and on a fast PC a full race waits for it. The two halves of a processor core share its caches, so an SPU job on the other half slows that thread down. The game's other busy threads now keep off one core, and the drawing thread runs there.
- Measured without the game, with a made-up race frame of 1,500 draws and SPU-like work beside it: 7.3 to 5.6 ms on five cores, 8.7 to 6.0 ms on four. The SPU-like work kept its speed until every core was full, then lost about 5 %. No race has been measured yet.
- Below 57 fps the game compares by itself: 5 seconds with it, 5 without, and so on. The faster way stays for the rest of the run, and the log (`play.err`) says what came out in an `[own-core]` line.
- It starts on with six or more cores with two halves each, off with four or five (the Steam Deck has four). Processors with fewer, or with one half per core, are left as they were.
- `GT5_OWN_CORE=1` in `settings.bat`: always on. `GT5_OWN_CORE=0`: never.

🐧 **Linux: the drawing thread asks for a higher priority**
- As on Windows. It only has an effect where the system lets a game raise its priority (see `setup.sh`'s note for the Steam Deck).

⚙️ **Car models: less work for each draw** (Windows and Linux, every version of the game)
- Each frame the game's SPU programs write new vertices for every car part, so the drawing thread has to convert them again for every draw. It now takes them in the order they lie in memory, straight from the draw's index list, instead of looking each one up in the order it is first named.
- For the car draws recorded in a race that takes about 40 % less time (3.3 to 1.9 µs for 965 indices and 278 vertices, copy to the graphics card's memory included). What is drawn is the same: checked with 180,000 random draws, and with 8,000 through the whole Vulkan draw engine. No race has been measured yet.
- Only the vertex attributes a draw reads are looked up, not all 16.
- Around the vertices too: a vertex program that hasn't changed isn't compared again, a pixel program isn't read again for its number, and 24 clock readings a draw are gone (`GCM_DRAIN_STAT=1`, a test setting, brings them back). With all of this the made-up race frame above takes 7.6 instead of 8.7 ms while other work shares the core; five test pictures are the same to the byte.
- `LD_VX_ORDER=0` turns it off. It is another setting than `LD_VX_DIRECT`, which now only gets the draws this one leaves.

🐧 **Vulkan: less work for each draw** (Linux, Steam Deck, Android, and Vulkan on Windows)
- For every draw the renderer read all 16 texture units about six times over, and copied all 512 of the vertex program's constants (8 KB) when one had changed. Now it reads the units once, and copies only the constants the vertex program uses.
- The made-up race frame of 1,500 draws takes the drawing thread 6.5 instead of 7.9 ms, with other work on the same core and without the Vulkan driver's own part. Checked with 1,200 random draws. No race has been measured yet.

⚙️ **Bent car parts in native code** (Windows and Linux, every version of the game)
- A damaged car's parts, and the ones that move, have their vertices moved by matrices in an SPU program before each draw. That part now runs as native code, four vertices at a time, with the same result to the last bit: checked with 304,000 made-up batches and 128 jobs recorded in a race.
- Those jobs take 24.4 to 17.7 µs each on an efficiency core, 11.8 to 7.8 µs on a performance core. Jobs without bent parts take as long as before. No race has been measured yet.
- `GT5_SKIN=0` turns it off.

🩹 **Test build 46 had left out native code for three SPU programs**
- The build only uses it with converter versions it was checked with, and the newest one was missing from that list. One of the three programs takes 1.16 ms a job with it and 1.86 ms without, a second one 1 % less. The third is faster without it by now, so it stays off there.

⚙️ **SPU programs: fewer, longer pieces** (Windows and Linux, every version of the game; from an idea of AlexWooz's, #44)
- Around each copy between the main memory and the SPUs, the converter cut the game's SPU programs into pieces of one instruction. It no longer does, so 1.00 has 21,700 pieces instead of 33,100 and 2.11 and 2.17 have 23,600 instead of 39,800. There is about a fifth less code to compile.
- In recorded race jobs on 1.00 the car model program takes 2 to 4 % less time, a second one 2 %, a third the same. On 2.11 and 2.17 that is an estimate. No race has been measured yet.
- Checked with the recorded jobs, 24 of each, with altered ones and with made-up ones for every changed program of every version: the same results as before.
- The update converts and compiles the SPU programs again, not the whole game.

⚙️ **Waiting for the SPU programs costs no processor time** (Windows, every version of the game)
- In each picture the game's main thread waits until the SPUs are through with their list of work. It asked again every 0.1 ms, and as Windows can't sleep that short, the thread kept a processor busy the whole time: in JohnnyGusta's log about 0.6 of one. Now it sleeps until the last SPU is done.
- In a test program the thread uses 0 instead of 30 to 60 % of a processor while it waits, and goes on about 10 µs after the last SPU instead of 50. This should help most on processors with four to six cores. No race has been measured yet. To be confirmed by players.
- The log says how those waits ended (`[list-wait]`). `GT5_LIST_WAIT=0` turns it off.
- Linux already slept there, so nothing changes on the Steam Deck.

🔎 **The log says how much time each SPU program takes** (Windows and Linux)
- In a slow stretch `play.err` now has a line `[busy] spu jobs by program`. SPU work is about two thirds of all processor work in a race, and until now the log named only half of it.
- For the drawing thread a second line, `[busy] rsx walker, places`, has its busiest places inside each function, what it waits for and which of its functions call system libraries. JohnnyGusta's log of test build 44 shows that thread working 88 % of the time at 45 fps.
- `scripts/timeline_report.py` lost part of the time between SPU jobs, so its picture of a frame was wrong. The logs themselves are fine: run it on them again.

🐧 **Vulkan: a copy no longer changes how things are drawn** (Linux, Steam Deck, Android, and Vulkan on Windows)
- The game moves textures and writes shader values with commands for the PS3's copy hardware. The Vulkan renderer also took those for drawing settings. After such a copy, red could be switched off, and blending and the alpha test could be wrong, until the game set them again. Direct3D 12 never did this.
- It may be the cause of the grey tail lights (#99) and of the missing road and car (#82). To be confirmed by players.
- `GCM_2D_TO_3D=1` brings the old way back for a comparison.
- The list of shaders built at the start (`vk_pipelines.lst`) keeps what earlier sessions used, so it was full of the wrong ones. After test build 45 it leaves those out, and the log says how many.

⚙️ **Less work for the drawing thread** (Windows and Linux, Direct3D 12 and Vulkan)
- The game writes new colours and factors into many of its pixel programs before it draws with them. Each time, the port read the whole program again in up to six passes. Now it reads it once and recognises it: 0.19 instead of 1.73 µs in a test program. In JohnnyGusta's log from test build 43 those passes were about a tenth of the drawing thread's work. No race has been measured yet.
- Checked with 10,391 made-up programs, each with changing constants: the same answers as before. `LD_FP_SHAPE=0` turns it off, `LD_FP_SHAPE=2` does both and says in the log if they ever differ.
- The game's drawing commands are read faster: made-up commands for one picture (158,000 words) take 0.54 instead of 1.26 ms. In the same log, reading them was about a sixth of the drawing thread's work. The test checks that every register and all memory end up the same. `GCM_RUN_FAST=0` turns it off.

🔎 **The log can show a slow frame step by step** (Windows and Linux)
- A race can be slow without any busy thread: the game waits for the SPU programs, those wait for the drawing, and the drawing waits for them. JohnnyGusta's log from test build 43 shows this. The game's own thread waits there for about 15 of 24 ms in each frame.
- During a slow stretch the log now gets up to four recordings of 80 ms (`[tl]` lines): when each SPU job ran, when the drawing worked or stood still, and where the game's own thread waited. `python scripts/timeline_report.py play.err` draws them. `PS3_BUSY=0` turns them off together with `[busy]`.

⚙️ **The cockpit program takes far less time** (Windows and Linux, every version of the game)
- The SPU program behind the cockpit view worked out its colours four points at a time in converted code. That part and the darker edge of its picture are native code now: 87 to 89 % less time in recorded jobs on 1.00. It needs a processor with AVX2.
- The busiest SPU programs are now compiled with counts of which way each of their branches usually goes. The car model program takes 8 to 10 % less time in recorded jobs on 1.00, a small one 12 to 13 % less, the one that sorts out the visible car triangles 4 % less.
- 2.01, 2.11 and 2.17 have the same cockpit program, so it is native there too. Their car model program is another build of the same code and takes most of the counts. Nothing has been measured on those versions.
- Checked with recorded jobs, altered ones and made-up calls: the same results as before. No race has been measured yet. To be confirmed by players.
- If the cockpit looks wrong since this version, try `GT5_GRID=0` and tell us if it helped.

⚙️ **SPU programs: less writing back** (Windows and Linux, every version of the game)
- The build leaves out register writes that are overwritten before anything reads them. In recorded race jobs, a small program takes 9 to 13 % less time, the car model program 2 to 4 %, the others about the same.
- Two more parts of the program that sorts out the visible car triangles are native code: 9 to 10 % less time together with the change above.
- Fixed: an SPU interrupt in the middle of that program's vertex step could put car triangles in the wrong place for one picture. Seen in our test program, never reported from a game.
- Your PC compiles the SPU programs again for this one, not the whole game.

🔎 **The log says what every busy part was doing** (Windows and Linux)
- `[busy]` now also looks at the threads that run the SPU jobs and at the one that draws, one kind at a time, and names the port's own functions. It does so when the picture is slow and the processor is busy, for 1.6 seconds, at most 18 times a run. One `play.err` with a slow race in it now shows where the time goes on that PC or Steam Deck.
- The build writes `gt5.map` beside `gt5.exe` for the names. `PS3_BUSY=0` turns the looks off.

🐧 **Steam Deck: the graphics clock no longer sits at 200 MHz** (with the Steam Deck settings)
- On Auto the Deck can leave its graphics chip at 200 MHz during a race. AlexWooz read 14.0 frames a second that way and 17.6 at a fixed 1100 MHz (#44). Until now you had to set that by hand in Quick Access.
- The Steam Deck settings now ask SteamOS for 1100 MHz when the game starts and for Auto when it has ended, also after a crash. If you have set a clock of your own, it stays. `GT5_DECK_GPU_CLOCK=0` turns this off, another number is another clock.
- Checked with a stand-in for SteamOS' command, not on a Deck. `[deck-gpu]` in `play.err` says what it did.

🎞️ **Races no longer stay at 30 frames a second** (Windows, Direct3D 12)
- With vertical sync off, or on a screen of 90 Hz or more, a frame that is ready early waits a moment so that frames are evenly spaced. When a slow place had brought a race down to 30 frames a second, that wait grew to about 12 ms a frame. The next frame then started that much later, so the race stayed at 30 after the slow place was over. This has been so since v0.1.166.
- Now a long wait ends after three frames. Found in a log of JohnnyGusta's (Rome, 30.3 frames a second with 12 ms of waiting in each). A model of the two threads gives the same 30.4 and 11.9 ms with the old rule, and 47.6 frames a second with the new one when a frame takes 21 ms to draw. No race has been measured yet. To be confirmed by players.
- The spacing at a steady 30 or 60 is as before. It is not used with frame generation or Vulkan, so those were not affected.

⚙️ **The two busiest SPU programs take less time** (Windows and Linux)
- The program that sorts out which car triangles are visible takes 36 to 40 % less time in recorded race jobs. Its vertex loops were still converted code that put every register away and fetched it again on each pass. They are native code now, for processors with AVX2.
- Copies between the main memory and the SPUs take a shorter way when nothing special is asked of them. The car model program makes about 1,600 a job and takes 8 to 11 % less time, another one 16 to 22 % less. This works on every processor and every version of the game.
- Together that is an estimated 17 to 19 % off the time inside SPU jobs in a race on 1.00. Waiting between jobs is not in that number, and on 2.11 and 2.17 it has not been measured. No race has been measured yet. To be confirmed by players.
- Checked with 192 recorded jobs, 5,052 altered ones, 3.4 million made-up calls and 84 million copies made next to each other from eight threads: the same results as before.
- If car models look wrong since this version, try `GT5_VTX=0`, `GT5_XFORM=0` and `SPU_DMA_SHORT=0` one at a time and tell us which one helped.

⚙️ **Game memory on large pages** (Linux and the Steam Deck)
- The game's own memory and the SPUs' work memory now ask for 2 MB pages, as the game's code already did. A race goes through some hundred MB, and the processor's list of 4 KB pages covers 6 to 12 MB of that. Not measured in a race. `[huge-mem]` in `play.err` says after one and after five minutes how much of the memory is on such pages. `PS3_HUGE_MEM=0` turns it off.

🔎 **The log says what holds the frame rate back** (Windows and Linux)
- `[threads]` names the busiest game thread. When one is at its limit, `[busy]` lists the functions it was in and where they were called from. That is what is needed to make a slow stretch faster, so a `play.err` with a slow race in it now helps more than before. `PS3_BUSY=0` turns it off.

🧹 **Clearer order in the menus** (JohnnyGusta)
- The launcher, the F1 menu and the Linux settings have the same pages in the same order: Display, Performance, Camera, Controls, Game. **Performance** is the launcher's old Detail page.
- **Camera** is new: cockpit and chase view, free look, free camera, colours, sun glare and photos. They were on Display and Game.
- Performance and Display have small headings: shadows, reflections, cars, scenery, processor; picture, smoothing, textures. The texture rows moved from Performance to Display.
- Shorter names, such as **Detail preset**, **Reflection quality** (was Car reflections), **Window mode**, **Aspect ratio** (was Screen shape), **Free look** (was Right stick looks around) and **Shadow draw rate**.
- Your settings stay as they are. All six languages have the new texts.

## 21 Dec 2026

⚙️ **Versions 2.11 and 2.17 catch up** (Windows and Linux)
- **Fewer cars in a race** and **No car interiors** work on 2.17. On the US copies of 2.11 and 2.17 the interiors option, your own music per situation and, on 2.17, the script array and one-make race fixes were missing too: the log said "not on this version of the game". Found in AlexWooz's Steam Deck log. The first two help slow PCs and the Deck most. To be confirmed by players.
- Three more of the game's SPU programs run as native code on 2.11 and 2.17: one takes 70 % less time in recorded race jobs, one 21 to 25 % less, and the sound mixer's loops are 2 to 3 times faster. The equalizer takes about 25 % less, also on 2.01. Together a few percent of a Steam Deck's load. Version 1.00 had these already.
- 95,040 recorded and altered jobs were run in the old and the new form. Every recorded job gave the same result.

🧩 **A mod switch that stops half-way no longer breaks the game** (LeshaSche #193)
- Stopping the change of an add-on left the game's list of files naming files that were already deleted. The game then closed itself after about 13 seconds and hung while doing it. The list now goes in last and comes out first, so a stop at any moment leaves a game that starts.
- **Play** finds a change that was cut short, also one from an older version, and puts it right first: a half-done add-on is turned off, a half-installed mod is taken out.
- Turning the Sound mod or another big add-on off, or removing a mod, is about five times faster (4,900 files: 12 seconds before, 2 now).
- The game can close itself again: a thread waiting for an event is released when the game deletes what it waits on, as on the PS3.
- The log and the freeze report say when a mod's file table is missing, and when the game was closing itself.

⚙️ **The main code, second round, and the SPU programs** (Windows and Linux, every version of the game). Your PC builds the whole game again once.
- The rewritten code of test build 39 did work nobody needed: it handed leftover register values on at almost every return, tested every load for a rare case and kept a processor flag the game never uses. All that is gone. In the two files with the most race code, the routines a race keeps busy are 36 % smaller.
- Those routines (about 2,000 to 2,400 of them) now sit next to each other in `gt5.exe`, so the processor's caches hold more of them. The list covers 1.00, 2.11, 2.17 and the Asian 2.01. `gt5.exe` shrinks from 213 to 183 MB.
- In a test outside the game: a matrix routine 18.1 to 8.8 ns, comparing text 31 to 20 ns, others 0 to 35 % less.
- Seven of the game's SPU programs take 9 to 15 % less time in recorded race jobs, with the same results in all 24 recordings.
- All 77,940 functions were run again in the old and the new form from six random starts each. No function of the game gave another result.
- The first build removes over 1 GB of build files that versions before this one left behind.
- Linux: `play.err` has the `[threads]` line that Windows has, which says every 5 seconds what used the processor. Threads have their names in `top -H` and `perf`.
- Test build 39 on a Steam Deck OLED, measured by AlexWooz: 19.1 game frames a second instead of 17.6 with a full grid, paused (+8.6 %). This round has not been measured in a race yet. To be confirmed by players.

⚙️ **The game's main code runs faster** (Windows and Linux, every version of the game). This is a big update: your PC builds the whole game again once.
- The converted code of the PS3's main processor is rewritten before it is compiled. The game's registers stay in the PC's own registers, calls go straight to their function, and memory accesses need no range check. In a test outside the game, one of its text routines ran 2.5 times as fast and copying memory 1.4 times. Short routines that already had a hand-written version stay about the same.
- In 16 race logs players sent us, the thread that runs this code was the busiest one 91 % of the time, and nearly a full core on 6-core PCs. So races should gain, but none has been measured yet. To be confirmed by players.
- Every one of the game's 77,940 functions was run in the old and the new form from the same six random starts, and the results compared. No function of the game gave another result.
- `gt5.exe` is a quarter smaller. Building takes about as long as before.
- On Linux and the Steam Deck the game's code moves to 2 MB memory pages at start, so the processor looks up fewer addresses. In a test on a Linux build machine, a call into code spread over 16 MB took 11 to 20 ns instead of 26 to 31. It needs about 200 MB more memory. `GT5_HUGE_CODE=0` turns it off. Not measured in a race.
- If the game behaves oddly since this version, tell us and go back with **Back to v0.1.272** on the Updates page.

🎞️ **Frame generation stays even in menus with a car** (dwhittz)
- The graphics card is kept free when a picture is due, as with `LD_FG_ROOM=1` before, but by itself: while the game holds its full rate, not when the card needs all its time. `LD_FG_ROOM=0` turns it off. DLSS still comes out uneven on that player's G-Sync screen.

🏷️ Released as **v0.1.272**

🐧 **Linux and Steam Deck** (#44, #99). Checked on a Linux build machine and with the renderer's own tests, not yet in a race. To be confirmed by players.
- Five of the ready-made parts of the game's sound and picture work never ran on Linux, because a file had other line endings there. They run now.
- The Detail settings, mirrors, reflections, the chase camera and mods that replace game files are in every Linux build. Before, you had to ask for them with `GT5_LINUX_FULL=1`. `GT5_LINUX_FULL=0 bash setup.sh` leaves them out. Your first update takes as long as the first build because of this.
- Waiting threads sleep as briefly as they do on Windows, and wake straight away when another thread is done (`PS3_FUTEX_WAIT=0`: as before).
- A Steam Deck keeps more textures while there is memory for them, so fewer are loaded again.

🖼️ **Vulkan draws faster** (Linux, and Windows with Renderer on Vulkan)
- A draw only sets and copies what the draw before it didn't. Meshes that don't change stay on the graphics card. Small textures share memory. In the renderer's own test a small draw went from 5.5 to about 4.5 µs of processor time, a larger one from 13 to 6-8 µs. No race has been measured yet.
- If something on screen looks wrong since this version, try `VK_VCACHE=0`, then `VK_TEX_TRACK=0`, and tell us which one helped.

🧹 **Short menus**
- The launcher, the F1 menu, the installer and the Linux settings say less: less than half the words of before in the launcher, a third in the F1 menu. Every page shows its main settings; the rest is under one **More**, and the pages remember if you opened it.
- The main settings are on the **Play** page now, and the Basics page is gone. **?** opens the help page for a setting.
- All six languages were redone with it. If a translation reads wrong, tell us.

📣 **Big updates ask first**
- When an update has to convert and build the whole game again, the launcher says so before it starts: why, about how long on your PC, and that saves and settings stay. You can pick **Later**. The next such update is being worked on.

🏷️ Released as **v0.1.271**

🧾 **When the game closes by itself** (#143, #183)
- Some runs ended without a crash message, and the launcher took them for a normal quit. It now offers the report line for those too.
- The log's last line now says what ended the game. When something in the game keeps filling memory until nothing is left, the log names the part that did it.
- **Open the report page** now puts the log's own crash lines in the form, with no file paths and no names. Many reports came without the ZIP, and those lines are enough to find the place.
- On Intel Arc cards the game always keeps the details of a graphics stop (#143). `LD_DRED=0` turns that off.

🐧 **Vulkan: less loading of the same textures again** (#82, #99)
- The Vulkan renderer kept 1,024 textures, and a race goes through many more, so the same ones were made again every few seconds. On a graphics card with its own memory it now keeps more while at least 1 GB is free, up to 8,192 or as many as the driver allows. A Steam Deck and other PCs without a card of their own stay at 1,024.
- Checked with the renderer's own test program, not yet in a race. To be confirmed by players.

🔧 **Smaller fixes**
- The quick replacement shader that draws while the real one is still being made left out a limit on some values, so something on the screen could have the wrong colour for a moment. 64 of the game's 446 shaders with such a limit gave other colours than the real one; now none do.
- The lower frame rate for **Watching B-Spec** no longer applies in a LAN or online race, which has to stay at 60.
- A colour table (`.cube` file) with a very long name is left out of the list; it could damage the list before.

💾 **Saves, updates and folders**, from a read-through of the launcher and the update scripts
- Putting back the oldest automatic save backup deleted it first, so nothing was put back. It is kept now.
- Changing to an older game version (also before the Master Mod goes on) deleted DLC vouchers in `USRDIR\vou` and **My Game** races in `USRDIR\mygame`. Both stay now, and the save is backed up before every change of the game's version.
- On a German or Polish Windows, save backups, the save editor, ghosts and tracks stopped with an error while the game was closed.
- An update that was cut off halfway (no internet, window closed) said "Already on" the next time and never built the new version. It now finishes. Starting the update again also helps an install that is stuck like that.
- The **Race maker** put a new race over an older one without asking, and every name in Japanese or Cyrillic letters counted as the same race. It asks now, and those names are kept apart.
- Music and photo folders with accents or Japanese letters are found.
- The launcher writes its settings to a new file and swaps it in, so a power cut or a full drive leaves the old settings, not an empty file.
- A Master Mod download that was already complete on the disk is used, and a mod removal that was stopped halfway can be finished.
- The launcher's problem report leaves internet addresses out of the settings it includes.
- Checked with test runs of the scripts on made-up folders, including a cut-off update with the real updater.

🏷️ Released as **v0.1.270**

🔎 **Coloured noise on cars in the garage pictures** (#157, gaznik80)
- Still not found for certain. The noise runs along the car's side the same way on different cars, so it is in the car's own body picture, not in the reflections as I first wrote. The game draws that picture once, when the car is loaded, and reads it for as long as the car is there.
- One way that could go wrong is closed: when a new shader wasn't ready, a draw into such a picture could be left out or drawn by a quick replacement, and the fault then stayed. These draws now wait for the real shader, for at most a quarter of a second in a frame. DirectX 12 and Vulkan.
- When a garage picture is made, the log now lists every texture on the car, where it came from and how noisy it is, and the launcher's report keeps those lines.
- Checked with a small test program for the rule, not in the game. To be confirmed by players.

⚙️ **Car stats window** (launcher > **Mods**)
- The headers of the car list are no longer cut off, also in the other languages.

🏷️ Released as **v0.1.269**

⚙️ **Gear ratios in the car stats mod** (6.2Destroyer)
- The **Car stats** window (launcher > **Mods**) has two more boxes. **Final gear** is the final gear ratio the car starts with: a smaller number gives longer gears and a higher top speed. It goes to every gearbox of the car, and the range the tuning screen allows grows to take it in. **Max Speed up to (km/h)** raises the top of the **Max Speed** setting of a customizable gearbox, up to 2550 km/h.
- In a mod's `mod.json` they are `final_drive` and `gear_max_speed`, and `gear1` to `gear8` set the ratios of the gearbox a car comes with ([MODDING.md](MODDING.md)). Like every car stat, `x0.5` multiplies and the car `*` is every car.
- Worked out from the game's gear table (the Fiat 500 F reads 3.700 / 2.067 / 1.300 / 0.875 with a 5.125 final gear) and checked with a test program on the game's own rows, not yet in a race. To be confirmed by players.

## 20 Dec 2026

🏷️ Released as **v0.1.268**

📳 **Gentler vibration on a DualSense** (#159, lytvynenko98a)
- **Vibration strength** now goes in steps of 1 %, so 1-9 % can be picked too.
- A DualSense vibrates hard even when asked for very little, so 10 % still felt strong and everything above it felt much the same. Below 100 % it now gets the strength squared: 50 % gives a quarter of the game's vibration, 10 % a hundredth. 100 % and above are as before. Other controllers keep the plain percentage.
- Checked here with the test program for PlayStation controllers, not with a real DualSense. To be confirmed by players.

🖱️ **The mouse pointer goes away while you play** (#185, lytvynenko98a)
- Over the game's picture, the pointer now hides after 3 seconds without moving, and comes back as soon as you move the mouse. The in-game menu (F1) always shows it.
- **Controls** page > **Mouse pointer hides after** sets the seconds; 0 keeps it shown. Windows only.

🔎 **Coloured noise on cars in the garage pictures** (#157, gaznik80)
- Still not fixed. The garage made the picture 5 frames before copying it back, one frame more than the new log line looked back, so it saw nothing. It now looks 64 frames back.

🏷️ Released as **v0.1.267**

🎡 **Assigning wheel buttons no longer works the menu at the same time** (#177, WhisperST13)
- While the F1 menu's wheel page waited for a button, the wheel's own buttons and dials still moved through the menu: Circle cancelled the wait and a dial changed the row. They now only do the assigning. The keyboard's Esc cancels, and the wait ends by itself after 10 seconds.
- The button that started the wait can be assigned too.
- The launcher's **Controls** page does the same for wheels that Windows also shows as an Xbox controller, and its wait ends after 15 seconds.
- Checked here with a small test program (14 of 14), not with a wheel.

🎡 **Set up wheel and pedals: controllers that were never listed** (#177, WhisperST13)
- The launcher's separate program that reads the controllers still stopped on that PC every time, though the game itself reads the same wheel. It now talks to DirectInput the way the game does. If it still stops, `launcher.log` names the step and the controller.
- Checked here with a mouse, as there is no wheel on this PC. To be confirmed by players.

🔎 **Coloured noise on cars in the garage pictures** (#157, gaznik80)
- Not fixed yet. The noise sits where the car reflects its surroundings, and no log said where the game got that picture from. The log now says it each time a car picture or a photo is made (`[cube-src]`), so a report made right after **Create Thumbnail** will help.

🐧 **Ubuntu 26.04** works for the Linux setup (Sgt. Bilko). Added to the setup guide.

## 19 Dec 2026

🏷️ Released as **v0.1.266**

🆕 **Start a new game from the launcher** (#181, slon-nik)
- **Game** page > **Start a new game...**: the game starts from the beginning the next time you press Play. No folders to delete by hand.
- Your save isn't deleted. It stays under **Save profiles...**, where **Switch to this one** brings it back. [How it works](docs/MODS-AND-SAVES.md#save-profiles)
- In all the launcher's languages. On Linux: `python3 GT5/scripts/save_profiles.py fresh "New game"`.

🏷️ Released as **v0.1.265**

🌿 **Grey corners on the hedges at Madrid** (#157, gaznik80)
- The hedges are flat pictures with a see-through part, and that part was drawn too: the photo's sky showed in the top corners. The game marks these with an alpha test that is on but lets everything pass, and the port took it at its word instead of cutting the picture out. It happened with FSR and DLSS, and at 1080p without extra resolution.
- Anything else the game draws in the same way is cut out now too. Both renderers.
- To be confirmed by players.

☀️ **The sun at Laguna Seca on AMD cards** (JohnnyGusta)
- JohnnyGusta confirmed that v0.1.264 fixed the sun at Suzuka and the far scenery at Monza. Laguna Seca's sky is drawn by another shader, which that fix didn't know.
- It's known now, and the port finds the sky of every other track by itself from the sun's glow. `LD_SKY_TIE=0` turns all of it off.
- Checked here with a small test program, not on an AMD card, to be confirmed by players.

🔎 **The F2 trace (`LD_PICK=1`) looks at the right spot**
- With the game's black border cut off (**Fill the screen**), it looked beside the mouse, by about a twentieth of the picture's width. It also writes down two more of the game's settings for each draw.

🏷️ Released as **v0.1.264**

🧱 **Fewer short stutters while the game loads textures** (#157, gaznik80; JohnnyGusta, LeshaSche)
- On DirectX 12 every texture got its own piece of graphics card memory from the driver, which takes about half a millisecond each in the logs players sent. At Madrid 1,118 of them in five seconds cost 511 ms. Textures now come out of larger blocks that are made once and used again.
- Vulkan already works this way.
- `LD_TEX_POOL=0` brings the old way back.
- Checked here with a test program on an RTX 4070 Ti SUPER: 9,093 textures made, 4,900 read back, none wrong, 0.02 ms each instead of 0.25 ms. Not tried in a game.

🖥️ **Graphics stops on slower cards at high resolution** (#176, LeshaSche)
- While a new shader is being made, the port can draw with a general stand-in shader, which is slow on older cards. On a GTX 1070 at 5120x2880 one frame took so long that Windows reset the card. The stand-in is now only used as far as the card can draw it in time: fast cards keep it as it was, and slower ones at high resolution leave the object out for a moment instead.
- If a card still stops in one of those draws, the next 20 starts go without the stand-in and the log says so.
- `LD_STANDIN_BUDGET=0` takes the limit away.
- The estimate comes from the report's numbers. Not tried on a slow card.

☀️ **The flickering glow around the sun on AMD cards** (Suzuka, Laguna Seca; JohnnyGusta)
- The sky and the glow lie at exactly the same distance, and AMD cards round that differently, so single pieces of the glow were missing in every frame. That sky is now drawn a tiny bit further back, on DirectX 12 and Vulkan.
- `LD_SKY_TIE=0` puts it back.
- Not tried on an AMD card, to be confirmed by players.

🌳 **Shadows on the track no longer switch between two looks** (JohnnyGusta)
- The sharp tree and fence shadows he caught between the flickers are not what the game draws on the road. The game leaves them off the track on purpose, as the track has soft shadows of its own, and only puts them on the cars.
- With **Sun shadows redrawn** or **Far shadows redrawn** set to anything but every frame, the port sometimes let them through and sometimes not, which looked like flicker. With those settings they are now on the track in every frame.
- New, off by default: **Scenery shadows on the track** (launcher **Display**, F1 menu Display) gives that look at any rate, with no extra drawing. `PS3_TRACK_SHADOWS=1` in `settings.bat`.
- The shadows of moving cars still jump a little at low redraw rates.
- Checked here with a test program on the code of five game versions (25 of 25 each). Not tried in a game, to be confirmed by players.

🎡 **Set up wheel and pedals no longer takes the launcher down** (#177, WhisperST13)
- The launcher now reads controllers in a small helper. If a controller's driver crashes, only the helper stops: that controller is left out and named in the launcher's log, and the window stays open.
- Any other error in the launcher now shows one plain message, and the launcher stays open.
- Checked here with a stand-in that crashes while opening, reading, looking for controllers and pushing the wheel: the window stayed open each time. Not tried with the controller from the report.

📳 **Suspension for haptic pads and shakers** (Sgt. Bilko)
- **Send car data to other programs** in the DiRT Rally format now fills the suspension too. It's an estimate from how the car's body moves over bumps and kerbs, the same for all four wheels.
- Not tried with a pad.

## 18 Dec 2026

🏷️ Released as **v0.1.263**

🌑 **Black walls and trackside boards are lit again** (#157, gaznik80, JohnnyGusta)
- Walls, billboards and distance boards that face away from the sun were drawn black at Madrid, on every graphics card and renderer. JohnnyGusta saw the same at Spa, Fuji, Le Mans, Twin Ring, the Nürburgring, Indy and Tokyo R246. The game limits the sunlight on a surface to between 0 and 1. The port didn't read that limit, so a surface turned away from the sun got negative light, which cancelled the rest. The shader traces gaznik80 and JohnnyGusta sent showed it.
- About a third of the game's known pixel shaders use the same limit, also for highlights and for reflections at the edge of a shape, so other things can look a little different: shaded sides brighter, no highlights on the side away from the light.
- The shaders are made again once after this update.
- Checked here: all 1214 known shaders translate and compile, 456 of them changed, and the translator's own tests pass (120 of 120). Not tried in a game; to be confirmed by players.

🏷️ Released as **v0.1.262**

🔎 **A helper for black or wrong parts of the picture** (JohnnyGusta, #157)
- Add `set LD_PICK=1` to `settings.bat`, point the mouse at the spot that looks wrong and press **F2**. The problem report then says what drew that spot and with which texture. DirectX 12 only, off unless you set it.
- Problem reports now keep the texture lines from the middle of a long log, which were cut before.
- A texture that can't be made while the texture memory is full is no longer tried again every frame.
- Checked here: the changed renderer file compiles with the game's own build settings. Not tried in a game.

🏷️ Released as **v0.1.261**

⏩ **RPCS3's Unlock FPS patch can be added again** (Keroppi)
- v0.1.255 greyed it in **Mods** > **Add patches from RPCS3**, saying it gained nothing. That was wrong: a race you drive stays at 60 fps, but B-Spec races and the menus before and after a race go from 30 to 60 fps with it.
- The window now says so under the patch, and that with it on the lists in a LAN room stop scrolling, so take it out before LAN play.
- Checked here with a test program (10 of 10). Not tried in a game.

🏷️ Released as **v0.1.260**

🧩 **No game update over the GT5 Master Mod** (#170, OneCheekyDevil)
- The Master Mod and the GT5 Sound mod only work on update 2.11. The launcher's **Install game updates** could still put 2.12-2.17 on top of the mod, and the Sound mod could be turned on over that. The game then closed about 20 seconds after every start. The launcher now refuses both and says why.
- If your game already has both, the launcher says so after the game stops, with the way back: remove the mod (**Help** > **GT5 Master Mod** > **Remove it**), set the version back to 2.11 (**Help** > **Game version and DLC**), then install the mod again.
- Problem reports now include the mod's install logs, and a script error in the log says what went wrong. North America 2.17 now catches such errors the way the other versions do.
- Checked here: test programs for the update and mod checks (32 of 32) and the launcher's message (15 of 15). Not tried on a North America 2.17 game.

🏷️ Released as **v0.1.259**

🖱️ **F1 menu: clicks land the first time, and pages open where you left them** (JohnnyGusta)
- With the mouse, about half the clicks on a switch or a list needed a second one. A row's help appeared under the row you clicked, and the help of the row before disappeared, so everything moved while the button was down. With the mouse the help is now a tooltip that shows after half a second and moves nothing; with the keyboard or a controller it stays under the row.
- Each page of the F1 menu opens again where you scrolled it to, also after closing and opening the menu.

🎨 **Colour looks say that they don't work with frame generation** (Desturno)
- A colour look, film grain, darker corners, sharpening and your own colour table are drawn where frame generation's frames don't pass, so with frame generation always on they never showed and nothing said so. F1 now greys those rows with the reason, and the launcher leaves them out. With frame generation in replays only, races keep the look.
- Checked here: both compile. Not tried in the game; to be confirmed by players.

🏷️ Released as **v0.1.258**

🧩 **The game starts on a PC without Microsoft's Visual C++ Redistributable**
- The game needs three of Microsoft's Visual C++ runtime files. Until now nothing put them beside it, so on a PC that never had the Redistributable installed (most likely one that built the game with the installer's own tools, without Visual Studio) the game didn't start: Windows said a file such as `MSVCP140.dll` was not found. Each build now puts those files beside `gt5.exe`, from the compiler's own copy, when that copy is new enough.
- A PC with an old Redistributable could crash at the first lock; the game is now built so that it can't.
- The next update compiles the game's own files once more (not the long translated part).
- Checked here: the copy step with made-up folders and with this PC's Visual Studio. Not tried: a PC with no Redistributable. If the installer's own tools turn out not to bring the files, the launcher still names the missing file next to Play.

🏷️ Released as **v0.1.257**

🧭 **The launcher says why a start went wrong, and the last loose ends of v0.1.254**
- If the game closes or stays black without a picture, the line next to Play now says the likely reason when the log or the PC is sure of it: the graphics driver, DirectX 12, a missing Visual C++ file (it names the file and what to install), an overlay such as RivaTuner or OBS, Windows Security. It offers **Save a report**.
- When an update can't reach GitHub, the update window says whether an antivirus or the network is in the way.
- Run cooler 3 with the half-rate mod: a LAN room keeps the mod's 30 fps, and pauses in a lobby no longer switch the frame rate between 30 and 60.
- Car data in the Gran Turismo 7 format: only programs on your own networks are answered; `GT5_TELEMETRY_ANY=1` answers any address.
- The game's list of cars (Car collection, A car's colour) is written again only when it is missing or the game changed, for a quicker start.
- Wheel and pedals: Save as profile no longer takes rotation and force feedback away from the Controls page unless you picked them in the window, and it says what the profile holds. A profile's own value (75 %, 1440°) shows as itself.
- Race maker and Seasonal Events: My Game is offered only with the GT5 Master Mod itself.
- Lighter in the background: the help text says what it does: menus, the pause screen and replays, never a race.
- Linux: after a start with `play.sh deck`, the settings program shows the Steam Deck settings that start used.
- Checked with test programs; not run in a game here.

🏷️ Released as **v0.1.256**

🎨 **A car's colour, and a second round of fixes for v0.1.254's windows**
- Launcher, Garage and gifts > **Colour...** (test feature): give a garage car another of the colours the game has for it, by name. The save is backed up first. It doesn't work while the game runs or on the car you drive. The colour list comes from the game: tick "Let the game write its list of cars" in the Car collection window and start the game once. Checked on a copy of a 1.00 test save; what the game shows afterwards was not seen yet, and 2.xx saves were not checked.
- Wheel and pedals: pedals or a shifter on their own USB are set up right even when Windows gives them no name or one with accents. "Save as profile" keeps the buttons and curves of a profile you made for every wheel. The Play page's one-time wheel line now shows, and the window no longer stands still on PCs where finding controllers is slow.
- Race maker and Seasonal Events: a race or pack you put in again is really on. Packs go in again at low levels and never only half. My Game gets no second copies. "Won" can't undo a prize claim. A bad race code gets a plain refusal.
- Linux settings program: it no longer closes when you type with a controller connected (every Steam Deck). It starts without your language installed or over ssh, `~/Music` works, and PlayStation controllers work in it.
- `pgo_linux.sh` can no longer break `settings.sh` or bring an old build back.
- Car collection and Progress: an unexpected save gives a plain message.
- Found by a second reader of the code and with test programs; not run in a game, on a wheel or on Linux here.

🏷️ Released as **v0.1.255**

🔧 **Fixes for v0.1.254's new things, and reports that say more**
- **Lighter in the background** (and Run cooler) no longer drops a race you're driving to 30 fps when the game's window is behind another one: wheel and mouse steering weren't counted as someone playing. Menus, the pause screen and replays still get lighter.
- Automatic detail with Run cooler 3 aims at the right frame rate after a LAN room or an online party.
- A rare overrun in the wheel's pedals log line with very long controller names is fixed.
- Freeze and crash reports now say what held the game up: the graphics driver, the drawing thread, a save being written, or a program such as RivaTuner or OBS hooked into the game. The launcher's "Send to GitHub" keeps more of that line.
- Game version and DLC: if Sony's server cuts a download short, the window says so, waits, and goes on from where it stopped.
- Add patches from RPCS3: "Unlock FPS" is greyed out. It gains nothing here and stops the LAN room's lists from scrolling.
- Car data to other programs: a packet Windows turns down is said once in the log, with the error, in place of "the first packet went out".
- New test switch `LD_NAN_SHOW=1` for the black-walls report (#157). Off unless you set it.
- More detail in the log for vibration, exposure, wheel stalls, frame generation, the upscaler, window-mode changes and the autopilot.
- Found by reading and with test programs; not run in a game here.

## 17 Dec 2026

🏷️ Released as **v0.1.254**

All of this is new and off unless you choose it. It was checked with test programs and by reading; none of it
was run in a game here, so each part is to be confirmed by players.

🛞 **Wheel and pedals: one place to set up a wheel**
- The launcher's Controls page has **Wheel and pedals...**: every game controller Windows sees, each axis and button moving live. Press **Set** on a row and move that part: steering, throttle, brake, clutch, the shifter's gears, the handbrake button. The wheel, pedals and shifter may each be on their own USB. **Test force feedback** gives a gentle push each way, **Save as profile** keeps it in `GT5\controls`, and **Back to how it was** undoes everything since the window opened.
- The first time a wheel is connected and nothing was set up, the Play page says so once.
- Pedals on their own USB: a clutch that was never set no longer reads the throttle's axis (full throttle dropped into neutral on a Simagic set).
- Force feedback: the wheel's own centring spring is now switched off after the game resets the wheel, not before. `play.err` says whether it took.
- [The controls page](docs/CONTROLS.md#wheel-models) lists the wheels players have used and the settings that helped.
- Not tried on a real wheel: there is none here.

🌡️ **Run cooler**
- For PCs that run hot or loud: launcher Detail > **Run cooler** (also F1 > Performance).
  - 1: threads that wait rest instead of spinning; menus and the pause screen run at 30 fps; the game gets lighter while its window is behind others and nobody plays.
  - 2: the game's own short waits rest too, and frames are timed less tightly.
  - 3: the whole game at 30 fps at real speed, except in a LAN room or an online party.
- **Menu frame rate** and **Lighter in the background** are also rows of their own.
- With Run cooler on, the log and F1 show how busy the processor is and its clock speed. Windows gives programs no processor temperature, so the game can't show one.
- No heat or frame rate was measured yet. Please send your log (the `[cool]`, `[idle]`, `[background]` and `[cpu]` lines) and your temperatures from your own tool, with it off and on.

🚗 **Car collection, progress and trophies** (launcher Mods > Save backups)
- **Car collection...**: every car of the game against your garage, and where to get each one: the dealer and the level it needs, the used car lot and the first of the next 30 days it is there, which event or licence gives it, gift lists. Tick "Let the game write its list of cars" and start the game once so prizes and the used lot match up.
- **Progress and trophies...**: medals in every licence and special event, places in every A-Spec and B-Spec series, and for each trophy what your save says is left. Trophies about things the save doesn't keep say "Can't tell".
- Both read only the save. Checked on copies of 1.00 and 2.11 test saves.

🏁 **Your own races, and GT5's Seasonal Events offline**
- Launcher > Mods > **Race maker...**: pick a track, laps, weather and time of day where the track has them, the start, prize money, the cars you race against and the rules for your car. Your race takes the place of an A-Spec event you choose (untick its mod and the game's event is back), or goes in My Game with the GT5 Master Mod. Share it as a GT5R- code or a .gt5race file.
- Launcher > Mods > **Seasonal Events...**: six packs with the original online seasonal events' rules and prize money, one a week or any whenever you like. Results stay on your PC; win every race of a pack for its prize car.
- The event files were compared with the game's own on Europe 1.00. No race made this way was run yet.

📡 **Car data in the Gran Turismo 7 format** (launcher Game > In a race > Send car data)
- Programs made for GT7 can read GT5: pick the format, and in the program give this PC's address as the PlayStation's. It sends revs, speed, gear, pedals, boost, fuel, shift light, laps and lap times; GT7's other fields are zero. Not tried with a real program.

🐧 **Linux and Steam Deck**
- Settings without Windows: `bash GT5/play.sh settings` shows the launcher's setting pages in the terminal, in your language, and saves to `GT5/settings.sh`. Settings Linux doesn't use are greyed with the reason. Not yet tried on Linux or a Deck.
- The Steam Deck settings (`GT5_PRESET=deck`) now also read the picture's brightness without waiting: about 14 % more frames a second on a Deck's starting grid (thanks AlexWooz, #44; zarif98 ran it on a Deck).
- Optional faster build of your own: `bash GT5/scripts/pgo_linux.sh` (thanks AlexWooz and zarif98). Each build takes an hour or more on a Deck.

🏷️ Released as **v0.1.253**

🧩 **Mods and packs named in any language, and safer shared files**
- A mod folder named in Japanese, Russian or any other language outside the PC's own could stop the game at start. It no longer does, and the mod order follows such names. The same goes for HUD layout files, texture packs and menu themes.
- Removing a menu theme no longer deletes liveries you made yourself whose names started the same way.
- Shared camera paths with extreme values no longer freeze the game.
- Mod zips no longer carry links along, and theme and livery names can't point at another folder.
- New livery, Make and the size estimate of the HD pack maker work while the game is running and saving textures.
- Liveries for textures the game reads dot by dot are only taken at their own size.
- The update window no longer fails if the PC clock goes back.
- Found by reading; not run in a game here.
🏷️ Released as **v0.1.252**

🔧 **Fixes for the new things in v0.1.248**
Found by reading all of that code again, piece by piece. Still not run in a game here.

- **Save profiles (if you made a second profile, read this).** Switching to a new profile also put aside three of the game's own files with the save: a game update's EBOOT.BIN, the DLC vouchers and the add-on list. After the switch the game could start without its update or its DLC. Profiles and backups now leave those files alone, and the launcher puts back any that were put aside the next time it starts or before Play. Nothing was deleted: they were inside the other profile.
- Save profiles: a switch is no longer refused for good once a replay folder grew past the backup limit, and a profile or mod profile name that starts with a dash works.
- **New Game+** and **Shuffle the prize cars too** now keep their save backup until you delete it. Before, ten later changes could push it out.
- **Pink slips:** a player who joins into the seat of the winner who left can't see or take the car's code; a second "Give my car" after a failed post can't give away another car; the driver who lost sees the car code while it waits to be taken; changing the car means both say again who won. Give my car also works when the car is still the one you raced with: the launcher asks you to pick another car in the game first.
- **Cars by code:** a made-up file can no longer take over the code of a car other players share.
- **Laps to Discord** no longer posts a lap driven with a car mod that changes how cars drive (engine swap, power, weight), with your own tyre grip settings, or by the autopilot. Those laps are still listed, greyed, with the reason.
- **Mod, livery and theme zips, and texture packs** from other people are read more carefully: only plain file names inside the mod's own folder, a limit on unpacked size, pictures checked before they are read, liveries no bigger than the game takes (8192 a side), nothing half installed when a zip is bad.
- **HD pack maker:** stops cleanly with a plain sentence when the drive fills up, and a failed Real-ESRGAN run goes the built-in way as the window says.
- **Wide HUD** works again on game versions where some of the race display's parts aren't found.
- Sector times and fuel per lap start fresh when you restart or start another race. The pedals display is exactly where it used to be when you haven't moved it.
- Saved picture looks are read safely, and the log no longer fills while you drag HUD pieces. A colour look chosen with Vulkan now says in the log that it needs DirectX 12; the framed-copy rows are greyed with Vulkan.
- Watching a B-Spec race with the light mode no longer turns the 30 fps mod's frame rate into 60 afterwards.
- **Find my best settings:** Undo goes back to before the first Apply and keeps what you changed later.
- Career window: if the paint setting can't be saved, its tick goes back. Engine swap window: a weight written into the mod by hand (like "x0.9") is kept.
- Texts of the new windows that didn't fit in some languages now fit.
- Online parties: a member can't make the others' helpers check in over and over.

📖 **New pages for the first questions**
- The README starts with what this is and what it isn't (where RPCS3 is used and where not), what you need, how long it takes and three install steps. That start is also in Spanish, Portuguese (Brazil), French, Italian, German and Chinese.
- [Will it run on my PC?](docs/WILL-IT-RUN.md) lists what players got on their hardware, and `check-my-pc.ps1` reads your PC and says what to expect. It installs nothing and doesn't use the internet.
- [Is it safe?](docs/SAFETY.md) lists every download and where it comes from, and says that a download with the game inside is not from this project.
- [Compatibility](docs/COMPATIBILITY.md): game copies, mods, wheels and pads, with "not tried" where nobody has said.
- [Where it is going](docs/ROADMAP.md): the aims in the order players ask for them, what 1.0 would mean and what is not planned.
- STATUS.md is current again, the FAQ starts with short answers to the questions asked first, and the issue forms ask for your game version and settings.
- The numbers and device states on these pages come from players' reports and the changelog, not from runs here.

🏷️ Released as **v0.1.251**

🏆 **Levels you set in the save stay set** (Giovana 575)
- A B-Spec or A-Spec level set in Launcher > **Mods** > **Save backups** > **Credits and levels...** went back down after a few races. The game works the level out from the experience points whenever a race adds some, and the points were left as they were. A level now also gets the points it needs (500 for level 1, then 1.28 times the step before: 34,634,713 for level 40).
- If your level dropped back, open **Credits and levels...**, set it again and save: that repairs the save.
- Checked here: on a copy of a save, levels 0, 5, 12 and 40, and a save already broken this way; a real save's level and points follow the same rule. Not tried: a race after it. To be confirmed by players.

🏷️ Released as **v0.1.250**

🖼️ **HD texture packs: the Real-ESRGAN button works**
- Mods > Make an HD pack on this PC > **Add Real-ESRGAN** now fetches it from its authors' page on GitHub (45 MB) and checks that it is the right file. Until now the button only said it wasn't switched on yet. It is made to give sharper colour textures than the built-in upscaler, and it is optional.
- A download that crawls is dropped and goes on over a new connection.
- Checked here: the download, its check and the unpacking. Not tried: making a whole pack with it.

🏷️ Released as **v0.1.249**

🐧 **Linux and Steam Deck: v0.1.248 didn't build, this one does**
- The new keyboard keys for a wheel's buttons are Windows only, but their code was also asked for on Linux, so the build stopped at the last step. If you are on v0.1.248 or tried to update to it, just update again.

🛣️ **Lighter detail on heavy tracks** switched on from F1 in the middle of a race now works at once, not only from the next start.

📸 Worth knowing about v0.1.248: in the **free camera** (F6), Z, C and the d-pad's left and right now tilt the picture, P opens Photo Mode, and K, L and Backspace are for camera paths.

🏷️ Released as **v0.1.248**

⚙️ **A little faster on slow processors** (JohnnyGusta)
- Three changes to how the PS3's helper processors get their work have been in the port since November, off until someone raced them: a job list with nothing to do is looked at from outside instead of starting its manager, checks for new work on an idle list are spaced up to 2 ms apart, and a paused transfer raises one interrupt instead of two.
- JohnnyGusta raced them on a slow PC: two pairs of 10-minute runs at Rome, 34.2 to 35.9 and 34.4 to 35.6 fps, with the slowest 1 % about a frame higher. They are now on for everyone.
- `SPURS_NATIVE_WORK=0`, `SPURS_PROBE_PACE=0` and `SPU_SN_ONCE=0` turn them off again. To be confirmed on other PCs.

The rest of this version is things you asked for in the Discord and on GitHub. All of it is **off until you switch it on**, and none of it has been tried in a running game yet, so each entry says what was checked. Please tell us what works and what doesn't.

🧭 **Find my best settings, and a lighter B-Spec (both only when you use them)** (Giovana 575, brocolison)
- Launcher > **Detail** > **Find my best settings**: suggestions from your PC's parts and from how your last drive ran (it reads the game's log; nothing is sent anywhere). Untick any row, then **Apply**, **Keep mine** or **Undo**. Controls, sound, mods and the number of cars are never touched.
- **Watching B-Spec** (Detail page, F1 > Performance, `GT5_BSPEC_LIGHT=1`): while a race nobody drives is on the screen (B-Spec, or the lap after your finish), the game runs at 30 fps with simpler cars, track and shadows and lets other programs go first. Your settings come back as soon as you drive, pause, watch a replay or leave the race. Windows, DirectX 12 and Vulkan.
- Checked here: the suggestions for 14 stand-in PCs, reading a real log, Apply and Undo, the window in three languages. Not tried: either one in a real game. Watching B-Spec was never seen in a race.

🏁 **Save profiles, real-world prices, more speed options, lighter heavy tracks** (JohnnyGusta, naki, Giovana 575)
- **Save profiles**: keep several saves side by side ("Main", "Testing"...) and switch between them in the launcher (Mods page, or the line on the Play page). A deleted one goes to the save backups first.
- **Real-world car prices**: tick it on the Mods page. About 410 cars cost what they did new, or what a good one sells for today, 1 credit to the dollar. Most collector prices are estimates. Your save is not changed.
- **Detail > More speed options** (closed until you open it): Draw distance, Texture sharpness at an angle, and **Lighter detail on heavy tracks**: less is drawn only while you drive Rome, London, Madrid, Tokyo R246, Côte d'Azur and Special Stage Route 5. *Original* puts them all back.
- Checked here: unit tests (a save switch cut off at every step is repaired), settings checks, launcher pictures. Not tried: a race with the new options, the dealer with the new prices.

🧩 **Race display your way, sector times, fuel per lap, a spotter** (Desturno, Giovana 575)
- F1 > Game > **Race display: your own places** > Change...: move (right stick, Move and the arrows, or drag with the mouse), size, fade or hide any piece of the race display, GT5's own (position, times, drivers, lap time, map, round dials, digital row and its parts) or the port's (radar, pedals, lap time difference). Put one piece or all back. The mirror can't be moved: it is part of the 3D picture.
- **Race display theme**: GT5, Clean, Corner meter, Photo, Wide centre (for ultrawide), or your own. *Save as a theme* writes a small text file in `GT5\hud` that you can share. Also in the launcher > Game > In a race.
- **Show sector times** (the lap in thirds) and **Show fuel per lap**.
- **Spotter**: "car left / car right / three wide / clear", spoken by Windows' own voice or as beeps on the car's side, with its own volume.
All off until you switch them on. Checked here: GT5's race display found in five versions of the game by a test program, the theme files, the sector and fuel sums. Not tried: any of it in a running game, or the voice and beeps.

🚗 **Cars for friends, pink slips, cruise parties, "Who should host?"** (6.2Destroyer, Desturno)
- Mods > **Cars for friends**: send a garage car with a 6-letter code or a `.gt5car` file. Share it, or give it away (your save is backed up first). Between saves of the same kind only: 1.00 with 1.00, 2.xx with 2.xx.
- Online parties > **Pink slips...**: race a friend for each other's car. Both put up a car and agree, both say who won, the loser gives and the winner takes. Nothing moves until both click. It runs on trust between friends.
- Open a party as a **Cruise**: drive together, no race. Pick Free Run when making the room.
- **Who should host?** checks everyone's upload in turn (about 4 seconds each) and suggests a host whose connection holds up, not only the lowest ping.
- Course Maker tracks: rooms on update 2.11 already send the track to everyone. A track with a drawn shape (GT5 Course Maker) is raced online without it.
- Checked here: local servers, test programs, copies of saves, launcher pictures. Not tried: real races, or two real PCs.

🖼️ **Make an HD texture pack with one button, paint your own liveries, theme packs** (KDBNR78, Tenzor, brocolison)
- Launcher > **Mods** > Texture packs: tick *Save the game's textures*, play, then **Make an HD pack x2** or **x4** (all textures, tracks and cars, cars only, or standard cars only). It is made on your PC with nothing downloaded, can be cancelled and goes on where it stopped, and the page shows how much space it takes. The pack is the game's own pictures, so never share it.
- **Liveries**: paint over a car's textures and share only your own pictures as a zip. **Theme packs**: menu pictures, liveries and music in one zip ([MODDING.md](MODDING.md)).
- **Load big pack textures a little at a time** (DirectX 12), and big packs load faster at the start.
- Checked here: made-up textures through the game's own pack loader, the launcher pages, timings on a DirectX 12 card. Not tried: in a race or a dealer, or which car a texture belongs to on real cars.

🏁 **Post your laps to Discord** (Xenia617, Desturno, Tenzor)
- Tick **Note my laps for Discord** on the launcher's Game page and drive in Arcade > Time Trial. Then open **Laps to Discord...**, type `/link` in #gt5-laps once, put the code in, pick a lap and press **Post it**. No screenshot needed. Only the lap time, the challenge's track and car and your input and assists are sent; laps from the game are marked as such. Off by default. Not on Asia 2.01.
- Checked here: builds, the launcher window, the bot's side against a stand-in. Not tried: a real race.

🧩 **Find mods updates, mod profiles and the race code; Steam Deck in one command** (KDBNR78, 6.2Destroyer)
- **Find mods** shows each mod's size and whether it is here: *Installed*, or *Update* when the list has a newer copy. **Update** and **Remove** work from the list, with the same checked download as Install.
- **Mod profiles...** (Mods page) keeps sets of mods under your own names. It also shows your **race code**, which LAN players compare before a race: the same code means the same cars and rules. **Copy my list** and **Compare** say which mods differ.
- Modders: get listed with a pull request, and a new page for artists ([MODDING.md](MODDING.md)).
- Linux: `bash setup.sh --deck` turns the Steam Deck settings on for every start. LINUX.md has refresh-rate and Steam Input tips.
- Checked here: script tests, the launcher's pages, shell checks. Not tried: a real download from the list, or a Steam Deck.

🎮 **Profiles you can share, wheel keys for the car's settings, tyre grip** (naki, Tenzor)
- Controls > profiles: force feedback strength, direction and rotation per wheel, vibration per controller. **Export...** and **Import...** a profile for the same model.
- Keyboard keys for a wheel's +, -, dial and Enter, for the game's in-race traction control, ABS and brake balance (needs *Wheel the game sees*: Driving Force GT; Windows).
- Game > **Tyre grip** for Comfort, Sports and Racing tyres (off by default). Offline races only, never in trials, LAN, parties or ghost sharing. Europe 1.00/2.11, Asia 1.00. This one is a first try: if it does nothing for you, post your logs.
- Car data (DiRT format) now sends the wheels' speeds, for wheel-slip effects in SimHub.
- Checked here: builds, the profile tests, the launcher pages. Not tried: in a race, with a wheel, or with SimHub.

🏁 **Career: grid starts, used car lot, New Game+, shuffled career, horns** (Keroppi, 6.2Destroyer, dwhittz, Tenzor)
- Mods > **Events...**: choose grid or rolling starts for A-Spec races; licences, special events and endurance races keep theirs. Also new: the opponents' skill and the game's catch-up (rubber band) for every event.
- Mods > Save backups > **Career...**: which cars the used car lot has today and on the next days (with a search), move the day on, paint items that are not used up, any of the game's 278 horns as a gift, New Game+ (keeps garage, gifts and credits), and a shuffled career from a number (still finishable). Every change backs the save up first.
- Checked here: on the 1.00 event files and on copies of a 1.00 and a 2.11 save. Not tried: in the game. The paint item option changes the save file the most: if the game doesn't like it, put the backup back and tell us.

📸 **Photo Mode in any race, framed copies and camera paths** (Tenzor, Desturno, brocolison)
- In the free camera (F6), **P** (Triangle) opens Photo Mode, in any race or replay, Arcade too. Pause first, then 1/2 move the focus, 3/4 open or close the lens for a blurred background, Z/C tilt, and Enter or F8 saves a 16-bit PNG. DirectX 12 with frame generation off.
- Launcher > Game > **Photos: crop / border / caption**: photos and F8 screenshots also get a framed copy (4:5, 1:1, 21:9 ...). The original stays as it is.
- Camera paths: in the free camera, K marks points and L flies through them; Shift+L records the flight as a video. The path is a small file you can share.
- Launcher: **Save / Load music layout** (which folder plays where, shared without songs), Mods > **Use my own picture for a texture** (a menu background, say), Updates > **Show what's new while updating**.
- Checked here: unit tests of the lens arithmetic, paths and files; the launcher pages. Not tried: in the game; to be confirmed by players. If the blur shows double edges, raise `GT5_PHOTO_HOLD` to 3 or 4 and tell us.

🎨 **Picture extras, softer sun, longer shadows, fading car shadows, a drift display** (KDBNR78, Tenzor, JohnnyGusta)
- **Display** colour rows: Film, Dramatic, Faded, Vintage and Bleach bypass looks; **Film grain**, **Darker corners**, **Sharpen**; your own **Colour table (.cube)** from `GT5\looks`; **Save look** / **Saved look** to share a look as a small file. DirectX 12, not with frame generation.
- **Sun glare** (`PS3_SUN_GLARE`): softer, much softer, faint or none, when the sun washes out the scenery.
- **Sun shadow reach** (`PS3_SHADOW_REACH`): longer (1.5x / 2x) or sharper close up. For finer shadows everywhere: **Shadows: Ultra** (DirectX 12).
- **Car shadows come and go** (`PS3_CAR_SHADOW_FADE`): with Car shadows or Car shadow distance set, a shadow shrinks away or, on DirectX 12, fades lighter over half a second instead of popping.
- **Show drift angle and points** (`GT5_HUD_DRIFT`, Game page): the angle, the points of the drift going on and your best.
- Rain drops on the windscreen and the edges of smoke are how the game draws them. The port's part of the rain was fixed in v0.1.232.
- Checked here: unit tests of each part, the look on a software graphics device, the glare's place in five game versions. Not tried: any of it in a race; to be confirmed by players.

🔧 **Engine swaps, cockpits for standard cars, original engine sounds** (6.2Destroyer, Keroppi, Tenzor)
- **Engine swap** (Mods > Engine swap...): give a car another car's engine and see power, torque, rev limit and weight before and after. It is a mod you can share. Europe 1.00 and 2.11, and the American 2.11.
- **Cockpit for standard cars (experimental)** (Game page): standard cars borrow a premium car's cockpit, their own where the game has one, else one from the same maker and of similar size. It may not show yet: your log (launcher > Help > Save logs for a report) tells us why. If anything looks wrong, turn it off.
- **Original sounds** (Mods > Original sounds..., with the GT5 Sound mod): tick cars that keep the game's own engine sound. Then start once with the Sound mod off, so the game can keep a copy.
- Checked here: unit tests on the game's own car database, the launcher windows. Not tried: any of it in a race.

🔧 **Updates build one part of the geometry code they used to miss**
- A hand-written part added on 11 Dec was only in fresh installs: an update kept the older piece. The next update builds it for everyone.

🏷️ Released as **v0.1.247**

🪞 **Car reflections at 2x or 4x** ([#164](https://github.com/MormonFTP-hub/gt5-recomp/issues/164), slon-nik)
- On a 4K screen the reflections in the cars' paint stay at the PS3's 256 x 256 a side and look blocky. Display > **Car reflections** draws them at 2x or 4x that size each way. Also in the F1 menu, where it changes at once. Off by default.
- DirectX 12 only for now; with Vulkan the row is greyed out.
- 2x takes about 35 MB more graphics memory, 4x about 140 MB. If the larger pictures can't be made, the game keeps its own size and the log's `[refl]` lines say why. The Detail steps for slow PCs leave it at the game's size.
- Checked in a test that draws a reflection the way GT5 does; not seen in a race yet: to be confirmed by players.

## 16 Dec 2026

🏷️ Released as **v0.1.246**

🧰 **Installer: a broken download from Microsoft is tried again** ([#162](https://github.com/MormonFTP-hub/gt5-recomp/issues/162), djchikot-arch)
- In step 3 the build tools come from Microsoft's servers. When the connection broke off in the middle of a file (`SSL: DECRYPTION_FAILED_OR_BAD_RECORD_MAC`), setup stopped and you had to press Try again.
- It now tries again by itself, up to three times, 10 seconds apart. Files that came down whole are kept and checked, so each try only fetches the rest.

🏷️ Released as **v0.1.245**

🤖 **Autopilot: the game's AI drives your car** (Giovana 575)
- **F1** > **Game** > **Autopilot**, or a key you choose in the same place or in the launcher (Controls > *Other keys*; none by default). You can take over and hand back at any moment of a race, for long races for example.
- It is the game's own switch, the one it uses after the finish line: the AI that follows your car in every race gets the pedals and the wheel. Found in all five releases. It is off at every start, and not there in LAN play.
- Read from the game's code and not tried in a race yet: how fast it is, and whether it goes to the pits by itself, is to be confirmed by players.

🎞️ **Frame generation: more even distances in a race** (dwhittz)
- A log from a race with DLSS showed the right distance on average, but the drawn picture about 4.6 ms late in up to half of the pairs: the graphics card was in the middle of a long stretch of the frame and couldn't be interrupted. The frame is handed over in pieces for that reason, but they were cut by the number of draws, and some took more than 5 ms.
- The card now times every piece, and the next frames are cut where 0.7 ms have passed. In a test with made-up frames the longest piece went from 5.7 to 0.8 ms with about as many pieces. `LD_FG_PIECES=12` is the old way.
- The correction for late pictures now goes by what most pairs need, not by the mean of on-time and late ones, which put both off.
- `LD_FG_SPACING=1` also logs how long the longest piece was. To be confirmed on a player's screen.

🐧 **Linux and Steam Deck: game updates and the GT5 Master Mod with one command** (Sgt. Bilko)
- `bash setup.sh --master-mod` brings the game to update 2.11 if needed, installs the newest Master Mod and builds. `--game-version 2.11` does only the update, `--remove-mod` takes the mod out. Until now this was only in the Windows launcher, and on Linux it meant unpacking every package by hand.
- The updates come from Sony's own server and are checked against Sony's list. If one doesn't install, the game goes back to the version it was at.
- Update data copied into `GT5/hdd0` by hand now gets its own executable too.
- The installing was tested against the Windows scripts, file by file, but not yet on a Linux PC: to be confirmed by players.

🏷️ Released as **v0.1.244**

🌐 **LAN play: no crash when the save has no current car** (ElGFAS, Desturno)
- Making or joining a room ended the game at once when there was no current car in GT Mode (a new save, or the car was sold): the room takes a copy of that car as it opens, and there was none. The room now opens with a rental car, and any other can be picked in the lobby. `GT5_LOBBY_CAR=0` turns this off.
- On the North American 2.11 the port's catch for script errors was left out when the game was built, so there such an error always ended the game. It is in now, as on the European version.
- The log now names a script error (`[script-error]`) and lists what is built in for each game version.
- Found in two players' logs and tested apart from the game, not in a room: to be confirmed by players.

🧱 **More room for textures** ([#157](https://github.com/MormonFTP-hub/gt5-recomp/issues/157), gaznik80-coder)
- The port kept 4096 textures at most. A long track goes through more in a lap, and the ones thrown out had to be made again when they came round, which can stutter at the same places every lap. With DirectX 12 there is now room for up to 8192 while the graphics card has at least 1 GB to spare. `LD_TEX_CAP=4096` is the old limit.
- The log says every 5 seconds how many textures were thrown out and how many of those came back (`[texture-cache]`), which shows whether this was the stutter. The black buildings from the same report are not solved yet.

⌨️ **The port's own keys in the launcher** (Keroppi)
- Controls > *Other keys* sets the keys for the settings in the game, the free camera, hiding the HUD, screenshots and the next and previous song. A key taken from another row moves, and × takes a key away.

🩹 **Reports with the right game ID**
- A problem report said `BLES00000` for every game version. It now has the real ID.

🏷️ Released as **v0.1.243**

🎵 **Your own music: no second fade, and a key for the previous song** (Keroppi)
- Going into a place with its own music, such as the used car dealership, could fade the song out twice: once, then again from full volume. When the game changes the music while a fade is running, the fade now simply goes on to the new song. A test that plays the same order of events gave the second fade before and one fade now.
- **F5** skips to the next song, as before. **Shift+F5** goes back to the previous one. `GT5_MUSIC_PREV_KEY` gives that its own key.

🎮 **Vibration strength** ([#159](https://github.com/MormonFTP-hub/gt5-recomp/issues/159), lytvynenko98a)
- A new setting on the launcher's Controls page and in F1: 0 to 200 %, where 100 % is what the game asks for. It works with every controller and changes at once. `PAD_RUMBLE_STRENGTH=60`.
- Not tried with a real controller here: to be confirmed by players.

🎬 **Frame generation: even distances in races** (dwhittz)
- The last fix made the menus even (every picture within 1 ms of its time in their log), but not the races. There the port corrected itself only by how late the first picture of each pair came out, and drifted too far the other way: about 14 and 2.5 ms apart where it should have been 8 and 8. It now goes by when both pictures really came out. In a simulation with the times from the log that brings them to about 9.5 and 8.6 ms.
- For a number that still jumps there is a new switch to try, off by default: `LD_FG_ROOM=1`. The port then sends the card no work just before a picture is due, so it can be shown on time. It may cost a little speed.
- Not tried on a G-Sync screen here: to be confirmed by players.

🧱 **Black textures on buildings** ([#157](https://github.com/MormonFTP-hub/gt5-recomp/issues/157), gaznik80-coder): not solved yet, but the log will now say why
- Some buildings at Madrid and Fuji are solid black on one PC. The cause isn't known. Two ways a texture could stay old or empty were found while looking, and are fixed: a change to a small part of a large texture could be missed, and a texture that couldn't be made when memory was short stayed black or white for good.
- The log now says which textures are still empty a second after they were first drawn (`[tex-empty]`), and whether a file of the game is damaged or too short (`[fs-hole]`).
- A draw of more than 256 packets lost the rest of it. Seen in the start menu in their log, not in races. Now all of it is drawn.

📯 **The horn that stays on** (Desturno)
- With tilt steering, one player's horn stayed on until they pressed L3 again. Nothing in the game or the port was found that could hold it, so a new log line, `[horn]`, says at each change whether the horn is on and whether L3 is down. That tells which side holds it.

## 15 Dec 2026

🏷️ Released as **v0.1.242**

🎮 **Steadier tilt steering** (Desturno)
- The steering jittered, even with *Tilt for full lock* at 80 degrees: the shaking of the controller's motors and of the hands reached it. A new filter keeps it steady. In a simulation of both, the wobble went from 1.4 to 0.2 degrees on average, and a quick turn is 4 ms later than before.
- The steering is gentler around the middle, and *Tilt for full lock* goes up to 120 degrees.
- Not tried with a real controller here: to be confirmed by players.

🏷️ Released as **v0.1.241**

🎮 **Vibrate on both sides** ([#154](https://github.com/MormonFTP-hub/gt5-recomp/issues/154), StefMel)
- On an Xbox 360 Speed Wheel only the left side vibrated. GT5 itself only uses a controller's left motor: the right one stayed off in every log, the author's and players'. A new setting, *Vibrate on both sides* (launcher > Controls and F1, off by default), makes the right motor follow the left one. `PAD_RUMBLE_BOTH=1`.
- Checked with a test of what is sent to the controller. Not tried on a Speed Wheel: to be confirmed by players.

🏷️ Released as **v0.1.240**

🎮 **DualSense: steer by tilting, and trigger resistance** (Desturno)
- **Steer by tilting the controller** (launcher > Controls and F1, off by default): in races a DualSense or DualShock 4 steers like a wheel you hold in your hands. The car follows at once, as with stick steering, and the left stick still works. **Tilt for full lock** sets how far to tilt, 40 degrees unless you change it. `PS3_TILT_STEER=1`, `PS3_TILT_STEER_ANGLE=40`.
- **DualSense trigger resistance** (same page, off by default, *Light* or *Strong*): while you drive with the triggers, the brake gets harder the further you press and the throttle has a little weight. The brake pulses when a tyre locks or ABS works, and the throttle when the driven wheels spin. The port reads that from the game's own tyres. `PAD_DS_TRIGGERS=light`.
- Both are Windows only, over USB and Bluetooth.
- Tried with a simulated DualSense. On 1.00 the car steered by tilt alone, and the effects came on at full brakes on tarmac and at wheelspin, not at half brakes or normal throttle. On 2.11 the tyres are read the same way and the throttle pulsed at wheelspin. No real controller was used, so how it feels is to be confirmed by players.

🏷️ Released as **v0.1.239**

🎮 **Vibration is back with "Steer with the stick, without delay"** ([#154](https://github.com/MormonFTP-hub/gt5-recomp/issues/154), StefMel)
- With that setting on, the controller never vibrated in a race: not on grass or gravel, not against a wall or another car. The setting gives the game an emulated wheel, and with a wheel the game leaves the controller's vibration out.
- The controller now gets the vibration the game works out for it anyway, just as without the setting. In races on 1.00 and 2.11, through gravel and into walls, it went from nothing at all to the game's usual strength. No real controller was used for that, so how it feels is to be confirmed by players.

🎬 **DLSS frame generation: pictures at even distances in races too** (dwhittz)
- v0.1.235 made the distances between pictures more even, but in races the number on a G-Sync screen could still jump between about 90 and 180. The card finishes the game's own picture later than the made one, by several milliseconds in a heavy scene, and the correction went only a quarter of the way.
- The port now measures when each picture really comes out and starts it earlier or later by that much. On the RTX 4070 Ti SUPER here the distances in a race are 8.4 and 8.2 ms for a wanted 8.3. This card never had the long waits seen in the player's log, and no G-Sync screen was used, so whether the jumping is gone is to be confirmed by players. `LD_FG_EVEN=0` is still the way it was before v0.1.235.

🎵 **Your own music in the shops, also with a music mod** (Keroppi)
- With the GT5 Sound mod, the folders for the used car dealership, GT Auto and the tuning shop worked only now and then. The mod gives these shops one to four songs each, and the port only knew the original game's. It now reads the shops' songs from the game's own list, so it works with whatever songs a mod puts there.
- Checked on 2.11 with the Sound mod 2.0: all its songs for the four shops are known. The shops weren't visited one by one, so that is to be confirmed by players.

## 14 Dec 2026

🏷️ Released as **v0.1.238**

🎮 **Two-player split screen with two PlayStation controllers** (Mark Wazowski)
- On Windows only one DualShock 4 or DualSense was read, and always as player 1. A second one did nothing, so it couldn't be player 2 in Arcade's 2P Split Screen, and one next to an Xbox controller was ignored completely. A second Xbox controller already worked.
- Now up to four PlayStation controllers are read at once, each as its own player. With one controller nothing changes. A further one becomes the next free player at its first button press (not Share / Create, not a trigger alone), keeps it while connected, and gets it back when plugged in again. Rumble goes to each controller's own motors.
- A copy of the same controller that Steam Input or DS4Windows makes doesn't become a second player: its presses come together with the copy's.
- Tried with two simulated DualSense controllers on 1.00: player 2 chose its own car and drove the bottom half alone while player 1 stood still, and the other way round. Not tried with two real controllers, so that is to be confirmed by players. Linux and Android already read up to four controllers of any kind.

🏷️ Released as **v0.1.237**

🎬 **Frame generation only in replays** (JohnnyGusta)
- **Frame generation** on the Display page (launcher and F1) has a third choice, **Only in replays**: it starts by itself when a replay begins and stops when you are back in the menus or driving. Races keep the game's own pictures.
- The port takes it from the game itself when a replay is on. Checked with a race and its replay on 1.00 and 2.11 (DirectX 12): the replay went from 30 to 60 or 120 pictures a second, depending on the generator, and the races stayed as they are. On Vulkan it wasn't tried. The setting is `LD_FRAMEGEN=replay`.
- With **Generator** on Auto, the port now uses NVIDIA DLSS where it runs and the built-in generator everywhere else. AMD's is still there to choose, but in a player's test on an RX 9060 XT it showed the mirror, the front of the car and other cars' wheels twice, and the built-in one didn't.

🪞 **DLSS: no more faint copies of your car on the road behind it**
- In the chase view a second number plate and exhaust lay on the road under the car, and faint wing mirrors beside it, with or without frame generation. DLSS builds its picture from the last few frames, and where the car had just moved on it kept the car's old colours. It is now told to take those places from the current frame alone.
- Checked with the game's own frames, run through DLSS with and without the fix, and in a race at High Speed Ring. It costs 0.03 ms at 1440p with DLSS Quality on an RTX 4070 Ti SUPER. FSR 3.1 doesn't have this fault. Other DLSS models and FSR 4 weren't tried. DirectX 12 only; `LD_AA_UNCOVER=0` is the old way.

☁️ **Frame generation: the sky and the mirror of the bumper view** (JohnnyGusta)
- Game version 2.11 keeps its sky at a depth of its own. The port read that as a place behind the camera, so the sky was said to move faster the faster you drove, and made frames could tear or double it. That movement is right now. Version 1.00 was never affected.
- The mirror at the top of the bumper view: its thin frame was torn in made frames, and its sky had no movement. Both are fixed, except for a short light dash at the bottom edge now and then.
- The wrong movement was measured and is gone, at High Speed Ring and Deep Forest. Eiger, Daytona and La Sarthe weren't driven, so the clouds there are to be confirmed by players. Vulkan has the same change, not tried there.

🏷️ Released as **v0.1.236**

🚗 **Built-in frame generation: no second tail light beside your car** (dwhittz)
- In the chase view the made frames showed a dim copy of the tail light, the exhaust, the wheels and the shadow on the road beside and behind the car. The road there had just been covered by the car one frame earlier, and the generator took that bit of car for road, because both are about equally near. It now also compares how the two move.
- In the same frames, fence and lamp posts no longer appear twice, and the streaks at the bottom edge are gone.
- Compared with the real frame in between on 10 chase view frames, two frames apart: 2.1 % of the picture around the car is clearly off, before 5.0 %. A made frame costs 0.02 to 0.05 ms more on an RTX 4070 Ti SUPER at 1440p.
- Checked in a time trial by day with a Golf, a Lotus Elise and a Maserati, at 2x, 3x and 4x. Not in rain, at night or close behind other cars. DirectX 12 only.
- DLSS leaves copies of its own under some cars, with or without frame generation. That isn't fixed yet.

## 13 Dec 2026

🏷️ Released as **v0.1.235**

🖥️ **Frame generation: more even on G-Sync and FreeSync screens** (dwhittz)
- The port asked for its pictures at even distances, but the graphics card handed them to the screen unevenly: a made picture had to wait until the next frame was drawn. A fixed-refresh screen hides that, a G-Sync or FreeSync screen follows it, so its refresh rate jumped around and the motion looked rough.
- Each picture is now ready ahead of its time and goes out when it is due, with the built-in generator, DLSS and FSR. Measured in a time trial at 120 pictures a second, RTX 4070 Ti SUPER: the two distances were 4.6 and 12.1 ms with DLSS, now 8.7 and 8.0. The controls don't react later than before.
- Not seen on a G-Sync or FreeSync screen here: to be confirmed by players. `LD_FG_EVEN=0` is the old way. DirectX 12 only.

🪟 **Cockpit view with DLSS, DLAA or FSR: a sharper view through the windscreen** (Giovana 575)
- These modes put several frames together and need to know how everything moves. In some cars the windscreen counted as a solid part of the car, so all you see through it was said to stand still, and it smeared more the faster you drove. The side windows were right, and so was the chase view. The road, the sky and the other cars behind the glass now have their own movement, which shows most in fine detail: grandstands, banners, fences.
- The mirrors in the cockpit mostly had no movement either, in all three cars tried. They have it now.
- Checked here with DLSS in a Daihatsu Copen (it had the fault), a Fiat 500 and a Maserati GranTurismo. Vulkan got the same change, not tried there. `LD_MV_GLASS=0` is the old way.
- GT5's own motion blur is only used in replays, intros and Photo Mode, never while you drive, so there is no switch for it.

🔊 **The GT5 Sound mod goes on top of the Master Mod** (mark13-byte, [148](https://github.com/MormonFTP-hub/gt5-recomp/discussions/148))
- Lunard's [GT5 Sound mod](https://www.gtplanet.net/forum/downloads/gran-turismo-5-sound-mod.7146/) has new engine sounds for most cars and other music in some shops and menus. Until now the launcher took the Master Mod out before it installed another mod, so the two couldn't be used together.
- With the Master Mod installed, **Mods** has **Install the Sound mod's zip...**: choose the zip as you downloaded it. The launcher takes the part for your release of the game, checks that it goes with your Master Mod, and adds a tick to turn it off and on. See [Game mods](docs/GAME-VERSIONS.md#sound-mod).

📐 **Power in CV or kW, torque in kgf-m or Nm** (Giovana 575)
- GT5 picks these units by its language: HP and ft-lb in American English, whatever the player is used to. New: **Unit for power** (HP, PS, CV, CH or kW) and **Unit for torque** (ft-lb, kgf-m or Nm), in the launcher under **Game** and on the Game page of the F1 menu.
- The numbers are converted by the game itself. *As in the game* is the default. Kilometres or miles stay in the game's own Options > Units.

🏷️ Released as **v0.1.234**

🔺 **FSR 4 also runs on a Radeon RX 6000 or 7000** (mas yuusa)
- The launcher and the F1 menu said FSR 4 needs an RX 9000. That was out of date: AMD added the RX 7000 in June and the RX 6000 in October. The AMD files this port uses have both, so with v0.1.232 or v0.1.233 it already works; only the name and the help text were wrong. The choice is now called **FSR 4 (Radeon RX 6000 or newer)**.
- It needs AMD's driver 26.10.1 or newer, and costs more speed than FSR 3.1. Any other card stays on 3.1.
- Not tried here on any of these cards: to be confirmed by players.

🏷️ Released as **v0.1.233**

🖤 **Vulkan with DLSS: the picture no longer goes black while you drive**
- With DLSS on Vulkan the 3D scene is drawn smaller, and the depth buffer that goes with it came out narrower than the picture. Most of the track was then left out, and the game's exposure, measured from that dark picture, took the rest to black within seconds. Both have one size now, as on DirectX 12.
- Checked here on Vulkan with DLSS Quality, DLSS Performance and DLAA, in a time trial at Grand Valley, and DLSS Quality in a replay. Other tracks and night races are to be confirmed by players.

🧵 **Vulkan: textures stay smooth with DLSS on**
- The list of ways to read a texture had room for 64, and DLSS needs about twice as many as a race without it. Textures loaded after it was full were read unfiltered. It holds 1024 now.
- On long sessions a single part of the picture could also go missing for good when the list of shaders was full. Fixed as well.

🔺 **FSR 4 is easier to find** (JohnnyGusta)
- The choice was called "Newest for this card", and only the launcher had it. It's now named **FSR 4 (Radeon RX 9000)**, in the launcher's Display page and in the F1 menu, right under Anti-aliasing while an FSR choice is on. It counts from the next start.
- The line under Anti-aliasing in the F1 menu says which FSR version runs. Any other card stays on FSR 3.1.
- FSR 4 itself still can't be tried here: to be confirmed by players with such a card.

🌐 **Translations in the F1 menu**
- The HDR rows and **Wheel the game sees** showed in English in every other language. They are translated again.

🏷️ Released as **v0.1.232**

🧱 **A game version that can't be built goes back by itself** (fabiojimmy1981, [#144](https://github.com/MormonFTP-hub/gt5-recomp/issues/144))
- The game is built on your PC for one version of GT5. When an update was installed and the build for it stopped, the old version was gone too, and only a new install helped. Now the version before is kept until the new one is built, and comes back when the build fails, when you press Cancel, or when the PC goes off half way. The launcher says in one line what happened.
- This also covers **Help** > **Game version and DLC** and the Master Mod's button. It takes about 1.6 GB more while the change runs; saves are never touched.
- Going to an older version used to delete the photos, tracks and replays saved inside the game's data. They stay now.
- Installing a version nobody has tried with this port says so in one line. 1.00, 2.01, 2.11 and 2.17 are known to work.
- Checked here with a stand-in for the build, for each way it can stop; not with a full build.

🔊 **Building for a version in between** (fabiojimmy1981, [#144](https://github.com/MormonFTP-hub/gt5-recomp/issues/144))
- The step that stopped there looked for the size of a sound program in a place some versions don't have. It now reads it from the game's own table of sizes. Checked on five versions; the one in the report (2.05) couldn't be tried here.

🎛️ **The round speedometer in every view** (Giovana 575)
- The game shows its two round dials only in the bumper view, and a digital row in the others. New under **Game** > **In a race**: **Speedometer in a race** (`GT5_HUD_METER`) picks *Round dials* or *Digital* for every view. It's the game's own display, so nothing is drawn over the picture. Also on the Game page of the F1 menu, and it changes while you drive.

↔️ **The race display at the edges of a wide screen** (Giovana 575)
- **Race display on a wide screen** (`GT5_HUD_WIDE`), in the same two places: with a picture wider than 16:9, the position, lap, map, tyres, fuel and speed move out to the left edge, the times, the list of drivers, the gear and the rev counter to the right edge. *Halfway to the edges* is meant for 32:9. The dials, the mirror and the messages stay in the middle.
- Both are off until you pick something. Checked here in races on Europe 1.00 (16:9, 21:9, 32:9) and on Europe 2.11 with the Master Mod (21:9). On Asia 1.00 and 2.01, North America 2.11 and Europe 2.17 the game's parts were found, but no race was driven.

🚗 **Made frames no longer mix the car with the road** (Day_dreamer1217)
- Frame generation and the anti-aliasing of DLSS and FSR are told how each thing in the picture moves. The car's paint wasn't part of that: it was treated as if it moved with the road under it. In a view with the bonnet in it, such as a replay's, the paint was half road in every made frame.
- The paint and the road now have movement of their own, so other cars should also stay cleaner with DLSS, DLAA and FSR. Checked here in the bonnet view of a replay, with DLSS frame generation; the other generators take the same movement. To be confirmed by players.
- With DLSS, FSR or frame generation on, those shaders are made once more before the first start after this update.
- The same for DLSS on Vulkan. Known there, and older than this version: with DLSS on Vulkan the picture could go black while you drive. DirectX 12 was fine; so was Vulkan without DLSS. Fixed in the next version.

🖼️ **Distant lamp posts and other fine lines no longer break into dots** (JohnnyGusta)
- The game's last copy of the 3D picture to the screen is now read smoothed, as on the PS3. It was a test setting since v0.1.216; now it's the default. Display > **Sharp final picture** (`LD_CONV_FILTER=point`) brings the old look back. With DLSS, FSR or SMAA nothing changes.

🔺 **AMD FSR version** (mas yuusa)
- New under Display while an AMD FSR anti-aliasing choice is on: **FSR 3.1**, as before, or **Newest for this card**, which means FSR 4 on a Radeon RX 9000. A card without it stays on 3.1, and so does one on which it can't start. Not tried on such a card yet: to be confirmed by players. Frame generation isn't changed by this.

📝 **The launcher's log says when the game ended without being asked to**
- Until now a run that went away on its own with exit code 0 read as "fine" there, like one the player quit.

## 12 Dec 2026

🏷️ Released as **v0.1.231**

🖥️ **Ultrawide: missing text in lists that scroll** (Giovana 575)
- Wider than 16:9, the names on the right of a scrolling list, and the values in its boxes, were cut or gone: the Master Mod's debug menu showed rows of buttons with no names. Text in such a list is cut by a second box, which the game places for a 16:9 picture. v0.1.135 only moved the first one. It is now in its place, and as wide as the list.
- Checked here at 21:9: that menu on Europe 2.11, and the game's own manual on Europe 1.00. The picture at 16:9 is as before.

👥 **Name your B-Spec drivers** (Giovana 575)
- New window: **Mods** > **Save backups** > **B-Spec drivers...** shows the drivers in your team and lets you give them a name of your own, up to 24 letters. The whole save is backed up first, so Restore a backup... undoes it. A driver has to be in your team already.
- Without the launcher: `save_edit.py drivers` and `save_edit.py name-drivers --name "1=M. Silva"`.
- Checked here on Europe 1.00: the new name, with accents and quotes, shows under My Drivers in B-Spec. On a 2.11 save the window was tried on a copy, but not in the game: to be confirmed by players.

🎵 **Wheel buttons for the next and previous song of your own music** (partygiz)
- F1 > **Controls** > **Wheel** has two new rows at the end, **Your music: next song** and **Your music: previous song**: pick a button of your wheel for each. The launcher's controls profiles have them too, and `PS3_WHEEL_BUTTONS` knows them as `songnext` and `songprev`. Nothing is set until you do.
- Checked here with the test wheel and four songs, on the track. Not tried with a real wheel: to be confirmed by players.

🔎 **DirectX 12: a better report when the graphics stop** (RealLaugh, #143)
- The stop on an Intel Arc card has not been found yet: nothing in our drawing was wrong in the tests here, on an NVIDIA card. To find it, the report made after a stop now names the draw the card was at, with its shaders and textures.
- The extra tracking this needs comes on by itself after a stop, as before, but for the next ten starts and not just one, so a stop that takes a while to come back is caught too.

🏷️ Released as **v0.1.230**

🔧 **DirectX 12: the graphics stopping on AMD cards at 1440p and up, or with FSR** (YouSunkMyBattleship, #140; Miichi5, #129)
- While a new shader is being made, a stand-in shader draws in its place. It always names the game's vertex textures, and their table was only set for the few draws that have one. On NVIDIA cards that never showed. An AMD card reads the table first, found a number left over from the pass before it (a scaled copy at 1440p and up, the motion pass with FSR) and read memory at that address: a page fault, and Windows resets the card. At 1080p without FSR there is no such pass, so it ran.
- The addresses in YouSunkMyBattleship's reports are those numbers: 1/213 at 1440p and 1/320 at double size, the heights of the copy just before. The table is now always set, with empty textures when there are none.
- Two more faults found on the way, not the cause: a 1x1 reflection texture read as a flat picture while a render resolution is on, and an empty colour target bound in sharper car shadows.
- The report after the graphics stop now also lists where the renderer's buffers are and how many stand-in draws there were.
- Checked here on an NVIDIA card with Direct3D's own checks on: menus and the demo race, 1080p and 1440p, with and without FSR, no errors left and no difference seen in the picture. There is no AMD card here, so the fix is to be confirmed by players.

🏷️ Released as **v0.1.229**

🎁 **Garage and gifts: remove many gifts at once** (dwhittz)
- The list of gifts takes more than one now: **Select all** (or Ctrl+A), Ctrl+click to add or leave out one, Shift+click for everything between two. **Remove from Gifts** (or the Delete key) then takes them all out in one go, after one question that says how many there are and how many of them are car coupons. The whole save is backed up first, as before.
- Without the launcher: `save_edit.py remove-gift --ids 3,7-900`.
- Checked here on a copy of a save with 3,016 gifts: all but four selected and removed in one go, and the four left were the right ones. Not tried in the game: to be confirmed by players.

## 11 Dec 2026

🏷️ Released as **v0.1.228**

🪪 **Change your licence results from the launcher** (Giovana 575)
- New window: **Mods** > **Save backups** > **Licences...** shows the medal you have in each of the 60 licence tests (B, A, IC, IB, IA, S). Click a test to change it, or set a whole licence or everything at once: not done, bronze, silver or gold. Nothing is written until you press Save, and the whole save is backed up first, so Restore a backup... undoes it.
- The game does the rest the next time you go into GT Mode: it gives the prize cars of the licences that are now complete, and its licence menu opens the next licence. Each licence still needs its A-Spec level.
- Without the launcher: `save_edit.py licences` and `save_edit.py set-licences --set B=gold --set A-3=silver`.
- Checked here: copies of three saves (Europe 1.00, and a player's US 2.11 one) changed and read back, with only the licence results different; and the game on Europe 1.00 with five licences set to gold: GT Mode gave their 15 prize cars and the licence menu showed the gold cups. Not tried in the game: a 2.xx save after a change, and driving a test again afterwards. To be confirmed by players.

🧩 **Launcher: installing the Master Mod over a copy you put in by hand** (brocolison)
- The launcher only recognises a Master Mod it installed itself, so a game with a hand-copied one says Not installed and the LAN play page stays greyed. Installing it from the launcher replaces the copy and keeps the saves. The Master Mod window and the LAN guide now say so.

📚 **FAQ: Hide the HUD on a paused race** (Keroppi)
- The game's own pause screen takes away the dials, tyres and fuel, and keeps the position, times, map and standings if they were on screen when you paused. Pause before the start, while the game still shows the cars from outside, and only the pause bar is there. This comes from the game's own scripts, not from the port. For a clean picture at any time, pause and then press F7; F7 again brings the pause screen back. The FAQ now says so (it used to say to bring the HUD back before pausing), and that the bumper view's mirror stays with F7.

🏷️ Released as **v0.1.227**

🔧 **v0.1.226 was missing a file**
- v0.1.226 went out without the new source file for the save check, so updating to it stopped when the game was compiled. This version has it. The ship script now checks that every source file the game's build lists name is in the published code before anything goes out.

🏷️ Released as **v0.1.226**

💾 **A save from a later version of the game is named on 1.00** (Day_dreamer1217)
- A save copied from RPCS3 is usually from 2.11 or 2.17, while the port runs the disc's 1.00 until you change the version. 1.00 loads such a save and shows your progress, but GT Mode does not respond to the controller or the keyboard. A player's US 2.11 save did this here on Europe 1.00 too.
- On 1.00 the game now looks at the save when it starts. When the save is from a later version, it says so on screen for 30 seconds and in one `[save]` line in the log, with where to change the version: launcher > **Help** > **Game version and DLC**. The save is only read.
- The FAQ's part on moving a save from RPCS3 says the same, and to copy the save over again once the port is on the save's version: 1.00 can change it when it saves.
- Checked here: the check on five saves (two Europe 1.00 saves are left alone; Asia 2.01, Europe 2.11 and the player's US 2.11 are named), and a start of the game with the player's save. Not tried on a player's PC: to be confirmed by players.

🏷️ Released as **v0.1.225**

🎮 **G29 and G923: +, -, the red dial, Enter and PS can reach the game** (naki)
- GT5 reads these buttons only from a Logitech Driving Force GT. The port shows every wheel to the game as a G27, so they did nothing. New setting: **F1** > **Controls** > **Wheel the game sees** > **Driving Force GT** (or `set "PS3_WHEEL_MODEL=dfgt"` in `GT5\settings.bat`), then restart the game. Each click of the dial is one step.
- With Driving Force GT chosen, the clutch and the H-shifter do nothing, as on a real Driving Force GT. The default stays G27.
- The F1 menu's wheel page has rows for Enter and PS, so they can be given other jobs. With the G27 default, the first press of +, -, the dial, Enter or PS writes one `[wheel]` line in `logs\play.err` naming the new setting.
- Checked here: a stand-alone test of the wheel's reports for both wheels (the G27 one is the same as before, byte for byte), the runtime's wheel self-test, and a start of the game with a test wheel shown as a Driving Force GT. Not tried on a real wheel or on the button screen: to be confirmed by players.

📚 **FAQ: moving a save from RPCS3** (Day_dreamer1217)
- The pictures of your garage's cars are not in the save folder: they are in RPCS3's `dev_hdd0\game\<title ID>\USRDIR\car`. Without that folder the cars show only their maker's badge in car lists. The FAQ now says to copy it too, to set the port to the game version RPCS3 used first, and to keep a copy of the save.

🏷️ Released as **v0.1.224**

🎚️ **Detail: Original puts every detail setting back** (JohnnyGusta)
- Picking **Original** on the launcher's Detail page or in the F1 menu now also puts these back to the game's: **Detail distance**, **Far shadows redrawn**, **No car interiors**, **Car shadows**, **Car shadow distance** and **Simplest cars in shadows**. They came after the Detail steps and were left out of them. The lighter steps leave these six as you set them.
- With one of the six set, the Detail row now shows **Custom** instead of **Original**, until you pick a step.
- Checked here: the launcher and the F1 menu's file compile, and the launcher's and the menu's tables are made from the same list. Not tried in the launcher's window or the game: to be confirmed by players.

📚 **Docs**: the controls page has a player's settings for the Xbox 360 Wireless Speed Wheel with stick steering (StefMel, #86).

🏷️ Released as **v0.1.223**

📝 **A busy drive no longer freezes the game through its log**
- A test race here stood still for 27 seconds, and the freeze report it wrote named the cause: the game's threads were all waiting to write a line to the log file (`logs\play.err`), and the drive, busy with other work and the antivirus, was not taking the write. Every line the game prints was written on the spot by the thread that printed it. On a hard disk, a full drive or with an antivirus scanning each write, that is a hitch or a "freeze" that has nothing to do with the game.
- The log is now written by a thread of its own (Windows): the game hands a line over and goes on. Lines are in the same order as before. A crash report, a freeze report and a normal quit wait until the log is on the drive. If the drive takes nothing for so long that 16 MB of lines pile up, lines are dropped and the log says how many. `PS3_LOG_ASYNC=0` writes as before.
- A freeze report whose cause is the drive now says so: "the log file's drive has not taken a write for N s; the game does not wait for it".

🎮 **The driving signal no longer flickers after a hitch**
- The game uses one signal ("a race view is drawn") to tell driving from the menus: the trigger layout on 2.xx, the pad steering options and `GT5_BENCH` go by it. After a hitch the game's clock catches up with many input updates at once, and the signal dropped for a fraction of a second each time (132 switches in one test race here). It now holds until the game has gone a number of updates and pictures without a race view. The same race has 2 switches now: into the race and out of it.
- `GT5_BENCH=1`: the line says "paused for N s of it" only when the race was paused for a second or more (it said "paused at times" in nearly every line), and no line is printed for a stretch without a picture.

🙈 **Hide the HUD (F7): the log says what it did**
- A player wrote that F7 hid less than before on a paused race. Checked here on Europe 1.00 and on 2.11 with the Master Mod: F7 on a paused race hides everything, the pause menu too, as the FAQ says, and no version since v0.1.218 changed that code. To find out what differs on their setup, the log now has a `[hudoff]` line each time what F7 leaves out of a frame changes (race running or paused, whether the 3D picture was found, how many draws were left out and kept).
- If the key for it is taken (F7 is one of your keyboard driving keys, or the same as the menu's or the free camera's key), the log now says so in one `[menu]` line. Until now the key just did nothing. `GT5_HUD_KEY` picks another; the menu's Game page still hides the HUD.

🧪 **For testers: draw-less, second half (off by default)**
- `GT5_DRAWLESS=3` lets the car geometry job skip converting a vertex block it has made before; `GT5_DRAWLESS=4` converts anyway and compares. A whole lap in compare mode found no difference in 517,803 blocks. It does not make a race faster yet: the reuse works on the car selection page, and in a race it is still missed (the race's cars run another form of the job, and the blocks of parts that do not move were not recognised a frame later; both are being worked on). Nothing changes unless you set it.

**Checked here:** the log thread in a test race on Europe 1.00 (the start line, a clean quit as the last line, no stray bytes) and in its own test program (8 threads printing while the drive stands still for 5 s: no print waits more than a millisecond, every line arrives in order); the driving signal in six test races; F7 with a pause in a test race on Europe 1.00 and on 2.11 with the Master Mod, pictures looked at; the compare-mode lap; a short race on the Vulkan renderer and one with 7.1 sound set.
**Not tried:** the log thread on a real slow drive, on Linux (nothing changes there) or with the video recorder; F7 on a race that was paused first and then given the free camera (with the free camera on first, Start does not pause); anything here in a race on a player's PC.

## 10 Dec 2026

🏷️ Released as **v0.1.222**

🧮 **The PC check now catches processors that calculate wrongly under load**
- Some desktop processors (Intel's 13th and 14th generation most of all) give wrong results on one or two cores. On such a PC a download "comes out damaged", the compiler crashes or a tool stops with an error that makes no sense. The check the installer runs was passing such a PC: its work was too light. It now runs the three kinds of work an install really does (git packing files, the compiler compiling a file, the code conversion), on every processor while the others are busy, and compares the answers. On the PC this is developed on it finds a faulty core in about 20 seconds that the old check passed.
- Processors that fail are left out, each with the other half of its core: the install, updates, the build and now also the game and the launcher keep off them. The log has one `[cpu]` line saying so; the launcher's Play page has one line with **Check again** and **What to do** (a BIOS update, the maker's default settings, the warranty). `GT5_USE_ALL_CPUS=1` lets the game use them anyway. Nothing changes on a PC whose check is clean.
- The check runs again every 30 days, once on the first update after this one (under a minute), and at once when git or the compiler fails the way a wrong calculation makes them fail. An update whose download comes out damaged checks the processors, keeps off the failing ones and tries again; if it is damaged twice it says so plainly instead of "couldn't reach GitHub".

🚗 **Car shadows "yours and the nearest": the cars you can see come first**
- A player on a slow PC found the setting jarring: a car coming up from behind took a shadow away from a car in front. The places now go first to the cars the camera sees, nearest first; a car behind the camera gets one only when places are left over. A car keeps its shadow until another is clearly nearer, so shadows no longer swap back and forth between two cars at about the same distance. Looking back, or a replay camera, ranks what that camera shows.
- For performance tests, `GT5_BENCH=1` (a line in `settings.bat`): every stretch of driving, from the race view first being drawn until it goes away, ends with one log line: `[benchmark] frames rendered: N in S seconds (F fps); slowest 1 %: X fps; longest frame M ms`.

🧊 **Freeze reports: no false report during a slow start**
- v0.1.221 could write a "picture stopped" report while the game was only loading: on a slow or busy PC the start reads files for a minute or two without drawing. A game that asks for no picture while it reads files or builds shaders is now treated as loading. So is one whose file read has not come back yet (a busy or slow disk). A real stop is still reported (checked with a made-up one).
- When the game is stuck because writing the log itself is stuck, the report's `where:` line says so.

📄 **Smaller logs**
- A player's log was about two thirds repeats of the same thread list; the two fixed samples no longer carry every thread's stack (a freeze report has them anyway; `WATCHDOG_STACKS=1` brings them back). Test logs keep the first few job and wait lines instead of thousands (`SPURS_JOBLOG=1`, `PS3_WAITLOG=1` for all of them).
- An update's log no longer carries about 58,000 lines of compiler warnings: they stay in `GT5\build\last_build.log`, the update window and `update.log` get one line with their count (`GT5_BUILD_WARNINGS=1` shows them). No compile setting changed, so nothing is rebuilt for this.

🚀 **Launcher**
- **Detail** page: the single parts sit in one box, "Each part on its own", under the **Detail** steps and **Automatic detail**.
- **Updates** page: for three days after an update, one line: **Updated to vX**, with **What changed** and, when the notes name things nobody has tried yet, **What needs a tester**.

📚 **Documentation**
- The README is a short front page now (install, play, update, help) and the long parts are pages of their own under `docs/`: the launcher, updating, controls and wheels, LAN, the FAQ, Linux, game versions, mods and saves, setup, and the table of every switch. Old links into the README still land on a heading there, with a link to the page.
- [STATUS.md](STATUS.md) is rewritten from today's state: what plays, what each game version has, what is opt-in and untried, known problems with their issue numbers.
- New: [What needs a tester](docs/TESTING.md), a list of the opt-in features nobody has tried in a race yet, each with what to turn on and what to send.

🗂️ **More built-in fixes found on other game versions**
- 32 more of the port's hooks are switched on for Europe 2.17, Asia 1.00 and Asia 2.01 (car stats mods, the mirror settings, the reflection settings, the chase camera, the race probes; on 2.17 also the music hooks and the script-error catch). Each was matched against that version's own code; none of these versions was run with them here.

🧪 **For testers**
- The draw-reuse speed-up (`GT5_DRAWLESS=1`, off by default) passed its check mode in a race start on Europe 1.00: 218,702 reused draws compared, none different.
- A report of the whole picture turning too bright in a second race, until the game is restarted (#69): the cause is not found yet. The log now has an `[exposure]` line (DirectX 12) that says what the game's automatic exposure read, and one when that read could not be made; a log from a session where it happens will show which it is.

Checked here: the new PC check on a test PC whose processor has this fault (two processors flagged in three runs, none in a later one: the fault comes and goes; 19 to 41 s); the game started with a saved result that names them (it kept off them and said so in the log); a test install updated from v0.1.221 to this version with the new updater (its log: 135 lines instead of about 58,000), then listed versions and went back in seconds; a hidden start with a made-up freeze (report written); the launcher's pages as pictures (Detail box, Updates line in English, German and Chinese); the test rig drove a whole lap of an Arcade race on Europe 1.00 by itself with car shadows "yours and the 3 nearest" (about 60 fps; the log's probe lines agree with the new rule: last on the grid, every other car counted as in view) and, in a shorter race, wrote the `[benchmark]` line when the game was closed.
Not tried: a fresh install with the new check; the Play page line in the launcher's window; the 2.17 / Asia hooks in a game; the new shadow rule with cars passing from behind, looking back, or a replay.

🏷️ Released as **v0.1.221**

🧊 **A report file when the game freezes or crashes**
- Seven open reports say "the game froze" or "it just stopped" with nothing in the log to say where. When the game makes no progress for 12 seconds (no new picture asked for, no file read, no shader built; a load that still reads or builds gets 36), crashes, or loses the graphics card, it now writes one file, `GT5\logs\freeze_<date>-<time>.txt` (`crash_...` for a crash): what each of the game's threads was doing and what it was waiting for (and who holds it), where each PC thread was, the graphics state and the last draws, your settings, and the last 200 log lines, with your Windows user name removed.
- The launcher shows one line after such a run with a **Make a report** button: it makes a `.zip` with the report, the logs and your settings (no saves) and opens the report page. Nothing is sent by itself. A report whose last part is `== after` was a long stall the game recovered from; it is kept but not shown as a freeze.
- `PS3_FREEZE_REPORT=0` turns it off, `PS3_FREEZE_S=<seconds>` changes the wait.

🚗 **Two more shadow settings for slow processors (both off unless you turn them on)**
- **Simplest cars in shadows** (F1 menu Performance page, launcher Detail page; `PS3_CAR_SHADOW_ROUGH=1`): the cars' shadows are drawn from the cars' simplest models. Shadows draw every car again for each shadow layer, and the simplest model has a fraction of the parts. The cars you see are unchanged; a shadow's outline can be a little coarser.
- **Far shadows redrawn** (`PS3_SHADOW_FAR_RATE=2`, `3`, `4`): the nearest shadow layer is redrawn every time as before; each farther layer takes turns and is kept in between. Far shadows of moving cars can trail slightly.
- Automatic detail (v0.1.220) uses both as further steps when it is on.
- Found in Europe 1.00, Asia 1.00 and 2.01, Europe / US 2.11 and Europe 2.17; **Far shadows redrawn** needs the game code rebuilt once (the update does it).

🎨 **Shaders ready before the first race**
- The step before the game starts that prepares the shaders your game has used before now also prepares the ones that were made under other settings (a different resolution, anti-aliasing or shadow setting), so changing a setting no longer brings the first-visit stutter back. It reads the game's own shader programs when the saved list does not have them, keeps its memory use bounded, and cleans up after an interrupted run.
- Launcher > Display > **Prepare shaders before playing** > **Off** skips the step. The log has one `[race-shaders]` line per race: how many shaders had to be made while you drove.

🎞️ **Frame rate 30 beside Frame generation**
- Launcher > Display: **Frame rate** (60 / 30) now sits just above **Frame generation**, with a plain explanation: for PCs that can't hold 60, the game draws 30 pictures a second and still runs at real speed, with less work for the processor. With 30 chosen and frame generation off, one line points at the next row, which can show 60 again. Nothing switches by itself.
- Vulkan: frame generation now fills a 30 fps game back up to 60 as DirectX 12 already did (before, it made no pictures at 30). `LD_FRAMEGEN_FILL=0` gives the old behaviour.
- At 30 the `[stutter]` line in the log says that every frame is about 33 ms, so its "over 25 ms" count is all of them.

⏪ **Update channels and going back**
- Launcher > Updates has a new row **Updates**: **Newest** (every release as it comes out, as until now), **Weekly** (a release players have tried for a few days) and **Stable** (the release tried longest). Until a release has been moved to Weekly or Stable those two give the newest one too, so nothing changes for anyone today.
- **Back to vX**: each update now keeps the build it replaces (the game, the launcher and the small plug-ins). The button on the Updates page, or `update.ps1 -Back`, puts it back in seconds, with nothing to build, as long as your game files, game-code mods and processor setting are the ones it was built for; otherwise it builds as usual. Saves and settings are not touched. **Update now** brings the newer version back.
- A release that turned out bad can be taken back: installs on it are offered the one before.

⏱️ **Updates and the installer say how long they will take**
- Before an update the window says **About N minutes on this PC**, worked out from what the update changes and this PC's own earlier build times; the progress bar follows that, and the line under it names what is being built in plain words. The installer says how long the first install takes before you press Install.
- An update that was closed half-way picks up cleanly more often: left-over lock files are removed and a half-applied patch is undone first.
- The copies of the game's code that carry the built-in fixes are no longer rewritten when nothing in them changed, so they are not compiled again for nothing.

🖥️ **Picture: HDR, detail distance (all off unless you turn them on)**
- **HDR** (F1 menu > Display, DirectX 12, Windows HDR on): the finished picture is widened for an HDR screen: sun, glare, lights and chrome get brighter, menus and the race display stay at the white level you choose (**HDR white level**, **HDR peak brightness**). It is made from the game's finished 8-bit picture, so expect some banding in skies. Screenshots and recordings stay as they were; frame generation is not used while HDR is on.
- **Detail distance** (launcher Detail page, F1 Performance page: 150 / 200 / 300 %, for fast PCs): cars and track objects keep their detailed models farther away. It multiplies **Car detail** and **Track detail**.
- For testers: `LD_AA_VIEW=1|2|3` shows what DLSS / FSR are given (motion, depth, where each motion value comes from); `LD_HUD_SCALE=50..150` and `LD_HUD_SIDES=edges` resize the race display and move its left and right groups to the screen edges on ultrawide (no menu rows yet).

🔊 **Sound: 5.1 / 7.1 and late sound (off unless you turn them on)**
- Launcher > Game > Sound > **Speakers**: Stereo (as until now), 5.1, 7.1. The game is told the output has that many channels and its own surround mix goes to your speakers; on a stereo device it is folded down. `AUDIO_SWAP_SIDE_BACK=1` if side and back speakers are the wrong way round.
- For crackling sound on slow processors, three switches to try: `AUDIO_LEAD_ADAPT=1` (the device plays on through a late sound block instead of a gap), `AUDIO_CONCEAL=1` (the edges of a gap are faded), `AUDIO_CHAIN_PRIO=2` (the game's sound jobs get a higher priority). The log's sound line each minute now says how much silence was really heard.

🎮 **Profiles for a wheel or controller**
- Launcher > Controls, last part: pick a device (or "every wheel" / "every controller"), set what each button does by clicking the row and pressing the button, choose which axis steers and which are the pedals, and give each axis its own response curve (dead zone, linearity, end points), with a small drawing. Saved as a text file in `GT5\controls`; a profile for one model wins over the general one, and the `PS3_WHEEL_*` switches still have the last word. Without a profile nothing changes.
- For a wheel that stops answering mid-race (#34): the profile's reconnect box makes the game reopen the wheel when its readings have not moved at all for 20 seconds in a race.

🌐 **Online parties: a relay takes over sooner**
- When two PCs cannot reach each other directly, or lose each other mid-race, the relay now takes over after about 1.5 seconds (it was 8 to 10), and each game is told the other's ports at once (before, the room list could stay empty for several seconds). Anyone can run a relay of their own: `GT5Link.exe --relay-server 20460` on a PC with that UDP port open, then `GT5_LINK_RELAY=<address>:20460` for the host.

🗂️ **What your game version has**
- Launcher > Help > Game version and DLC > **What this version has...** lists every feature that depends on the game's code and whether it was found in your release; rows a release lacks are greyed with the reason. The game writes the same list at each start (`[features]` in the log).

🐧 **Linux and Steam Deck**
- `./play.sh deck` (or `GT5_PRESET=deck`) is a preset for the Deck's screen and processor; `PS3_WINDOW_SIZE` now sizes the window on Linux too. A check that the Linux build still compiles runs on GitHub with every change (it needs no game data).

🛋️ **The launcher from the sofa: controller, big screen, Basics, search**
- The launcher can be used with a controller or the keyboard alone: D-pad / stick or the arrow keys move a blue outline, **A** / Enter changes a setting, **B** / Esc goes back, **LB** / **RB** change page, **Start** plays, **Y** searches. The controller is read only while the launcher is the window in front and the game isn't running. The mouse works as before.
- **Big-screen layout** (Basics page, **F11**, or the controller's View button): the launcher fills the screen with larger text, for a TV or a handheld. It is offered once on a small screen or at the first controller press and never turns on by itself.
- A **Basics** page comes first, with the handful of settings most players change (detail preset, resolution, languages, triggers, button symbols). A new install shows Basics and **Advanced**; an install that already has settings keeps every page, with Basics added on top.
- A **search box** in the header finds any setting on any page by its name, its help text or its switch name, in the launcher's language.
- If the new keys get in your way: `set "GT5_LAUNCHER_NAV=0"` in `GT5\settings.bat` turns the controller and the arrow-key moving off.

🧯 **An installer that says what is wrong before it starts**
- The first page now checks the folder and the PC before anything is downloaded and says in one sentence what to change: not enough free space (worked out from your game's real size), a folder in OneDrive or on a network drive, letters the build tools cannot read, a path that is too long, a folder Windows protects, an encrypted or incomplete game dump, a Windows version that is too old.
- When a step stops, the window says which step, the line from the log that matters, and what to do about it (14 known causes: disk full, antivirus took a file, no internet, damaged certificates, the Windows SDK, and so on), instead of "see Details". The installer's log is kept as `GT5\logs\install.log` and goes into **Make a report**.
- Pressing Install again carries on after the last finished step and says so.
- Folders with Japanese, Chinese or Cyrillic letters in the PC's user name no longer break the helper scripts (their text is read and written as UTF-8, and temporary files move into the install folder when the PC's own temp folder cannot be used).

🧩 **Mods: order, a garage editor, texture packs on Vulkan**
- **Mods page**: mods have an order (the top one wins), with a note where two mods change the same thing.
- **Find mods...** opens the shared list of mods (downloaded only when you ask; the list starts empty and fills from the #gt5-mods forum).
- **Garage and gifts** (beside Credits and levels): add a car as a coupon, remove a car, add paint items. It works on a copy and keeps the save it replaces.
- Texture packs (`textures\replace`) now work on Vulkan too.
- For mod makers: `GT5_MODS_DUMP=paths` lists every file the game asks for; a mod's `files` folder can also replace the files the game streams (music, videos, car and track parts) with `set "GT5_MODS_STREAM=1"`: still experimental and off without it.

🧰 **Under the hood**
- One list of settings (`GT5\config\settings.toml`) now generates the launcher's Detail page and its F1 menu rows, so a setting can no longer exist in one place and be missing in the other; a check fails when the code has a switch the list does not know (1,577 switches today).
- A test rig (`GT5\scripts\rig`): starts the game hidden and muted, drives the menus into an Arcade race from the game's own state (screen, menu cursor, race phase, lap, position), takes pictures and writes a result sheet per release, renderer and preset. Off unless `GT5_RIG=1`. Here it went from a cold start to the green light of a 12-car Arcade race on its own.
- The project's own code and its changes to the PS3 runtime are now kept in version history on the development PC, one entry per release, so any earlier release can be rebuilt and compared.
- The start-up hook list holds 64 entries (16 were all but used up).

Checked here: a real update of an older install (v0.1.160, game version 2.11 with the Master Mod) to this version: it built, kept the old build, went back in 15 seconds and came forward again in 25, and the updated game ran its menus at 60 fps for five minutes. The test rig drove Europe 1.00 from a cold start to the green light of a 12-car Arcade race on its own. The built-in checks pass: controller profiles (40), the party lobby and link (216, with a v0.1.162 link mixed in), the installer's checks (133), update channels and going back, the mod tool. The installer's window ran all seven steps on an existing install. The launcher compiles in all six languages and its pages were looked at as pictures; with 7.1 chosen the game opens an eight-channel sound port; a made-up freeze writes its report. Not tried: almost none of this in a race. In particular the two shadow settings, HDR (it needs a Windows HDR screen), Detail distance, 5.1 / 7.1 by ear, the late-sound switches, a profile with a real wheel, the launcher with a real controller and its big-screen layout, the installer on a Japanese or Chinese Windows, the relay between two real PCs, the garage editor on a real save, texture packs on Vulkan and the Deck preset. The picture, sound, shadow and profile settings are all off until you turn them on. Logs and reports from any of them are welcome.

🏷️ Released as **v0.1.220**

🚗 **Car shadows only for your car and the nearest ones** (JohnnyGusta's logs)
- On a slow processor the cars' shadows are the most expensive single thing in a race: every car is drawn again for each shadow layer, and each of those draws goes through the game's model code, its geometry jobs and the vertex conversion. On an i5-9400F with a GTX 1650 the first 85 seconds of a 12-car race ran at 20-21 fps, and at 30 with **Cars cast no shadows**, but then every car floats.
- New on the F1 menu's Performance page and the launcher's Detail page, under that switch: **Car shadows** (every car, yours and the 5 / 3 / 1 nearest, only yours) and **Car shadow distance** (any, 80, 50, 30, 15 m). "Yours" is the car nearest the camera, so in every driving view your own car keeps its shadow. A car's shadow switches at most every 0.3 seconds, so it does not blink when two cars swap places. In `settings.bat`: `PS3_CAR_SHADOW_NEAR=<n>`, `PS3_CAR_SHADOW_DIST=<metres>`.
- Found in all five releases (Europe 1.00, Asia 1.00 and 2.01, Europe / US 2.11, Europe 2.17). `GT5_CARSHADOW_PROBE=1` logs once a second how many shadow calls were left out and the nearest car's distance.

🎚️ **Automatic detail (off unless you turn it on)**
- **Automatic detail** on the F1 menu's Performance page and the launcher's Detail page (`GT5_AUTO_DETAIL=1`): while you drive, the game watches whether it keeps up with its 60 (or 30) pictures a second and, when it does not, lowers the least noticeable detail one step at a time (car detail, the shadows' distance and layers, car shadows for fewer cars, how often the sun shadows are redrawn). When there is room again it gives the detail back, slowly, so nothing pumps. It is meant for the start of a race, when the whole field is on screen.
- It never changes your settings and never touches the frame rate mode: it only caps what is drawn, and a setting you already have lower is left alone. When you are not driving (menus, a paused game), full detail is back after 3 seconds.
- The log says `[gov]` at each step and once per race. `GT5_AUTO_DETAIL_FLOOR`, `_CEIL` and `_START` limit the steps (1-12).

🐢 **Small CPUs: shader compiles step back during a race** (JohnnyGusta's logs)
- On a 4- or 6-thread CPU the start of a race could drop to 9-12 fps for a few seconds while new shaders were compiled: the compile threads ran at the same priority as the game, on a CPU with nothing to spare. While a 3D scene is on screen and no frame is waiting for a shader, they now run below normal priority, and on 8 logical processors or fewer only one or two compile at a time. Loading screens and 2D menus are unchanged, and the moment a frame waits for a shader every compile thread is back at full speed.
- `LD_CPOOL_QUIET=0` in `settings.bat` gives the old behaviour; `LD_CPOOL_QUIET_MAX=<n>` sets how many compile at once in a race.
- The drawing thread's helper threads for large vertex runs now follow the CPU (one up to 4 logical processors, two up to 6, three up to 8, six as before above that) instead of always six. `LD_VERTEX_THREADS=6` gives the old count.

Checked here: the game starts with each of these on; the log shows the shadow hook found (Europe 1.00), the camera distance to the car on the menu car screen (11 m), the compile threads running lowered on 4 processors, and automatic detail attached with no step taken in the menus. Not tried: a race with any of them, the 2.xx releases, and how much each gives on a small CPU. A log from a race start with **Car shadows** set to "Yours and the nearest", and one with **Automatic detail** on, would tell us.

🏷️ Released as **v0.1.219**

🔦 **Car lamps no longer show an old photo** (paradana, #128)
- Photo Travel and Photo Mode: after taking a photo, car headlights and taillights could show part of an old picture or look dark, in the photo itself, in the view afterwards and in the garage. The lamp glass reads the picture it is drawn into, and after a photo the port kept an older picture at the same place in memory and could hand the glass that one. When the picture being drawn into is the newest at that place, it is now always the one used. Fixed on DX12; Vulkan keeps one picture per place and did not have it. `LD_OWN_FIRST=0` turns the change off for comparison.
- Seen right in a Photo Travel shot here, before, in and after the photo. To be confirmed by players.

🪖 **Helmet and suit colours on the 3D driver** (Keroppi)
- With game updates 2.00 and later, racing helmets and suits on the 3D driver (My Home, races, replays) showed their colours in the wrong places: on Masquerade-22 the magenta dome came out teal and the teal band round the visor white. The game sharpens the edges of each colour area with two screen-space derivative instructions (DDX and DDY) that the port's shader translator did not handle, which turned the colour areas inside out. They are now translated.
- About 40 of the game's shaders use them, among them some shadow shaders, so other small picture changes may come with this. Say so if something looks different.
- Seen right here on EU 2.11 (Masquerade-22 from eight angles, and the Double Stripe-06 suit). Not raced: to be confirmed by players.

🩺 **Graphics card stopped responding: the next start records more** (Miichi5, #129)
- DX12: after a start where the graphics card stopped responding, the next start turns on Direct3D's crash breadcrumbs (DRED) once, and its problem report then says which operation the card was on and which of the port's pictures and buffers were involved. `LD_DRED=1` keeps them on for every start, `LD_DRED=0` never.
- Without the breadcrumbs, the report now says in one line that they were off instead of printing empty values.
- No cause found yet for #129 (RX 6600 XT): both times the card stopped a moment after the game first scaled a picture to the Resolution setting.

## 9 Dec 2026

🏷️ Released as **v0.1.218**

🎵 **Smoother music in the GT Mode shops** (Keroppi)
- With GT Auto or the car reward screen set to keep your menu music (`GT5_MUSIC_GTAUTO_KEEP`, `GT5_MUSIC_REWARD_KEEP`), your music now plays on while the game loads that screen instead of fading out and coming back. The game fades its music before these screens load and asks for their music only afterwards: about 2 seconds later at GT Auto, about a second on the reward screen. The port now sees the screen's files being loaded and holds the fade until then, for up to 8 seconds. The log says so in a `[music] GT Auto is loading` line.
- With a folder of your own for a shop, your menu music now fades out without waiting first, the shop's music fades in, and leaving the shop fades back to your menu music instead of cutting to it. The change is still heard about 2.5 seconds after the screen changes: the game keeps that much music queued, and dropping it would be a cut.
- With shop folders but nothing set to keep, the game's fade of your menu music no longer waits a second first.
- A slight dip when leaving the car reward screen, also reported, has no cause found yet. Not tried in the shops here: to be confirmed by players.

🌗 **Sun shadows redrawn: the help now says what fewer redraws do in a race** (JohnnyGusta)
- His log from a full lap shows both earlier fixes (v0.1.215, v0.1.217) working, yet the shadows still flicker with **Sun shadows redrawn** below every frame. What is left comes from drawing them less often: the cars are drawn into the shadow picture, so between redraws each car's shadow stays where the car was at the last redraw and jumps forward at each one. There is no cheap way around that.
- The setting's help, in the launcher and the F1 menu, now says so, and the lightest Detail step no longer lowers it. If you picked the lightest step before, pick it again to put the shadows back to every frame. For racing, leave it at Every frame.
- `GT5_ENVSHADOW_PROBE=1` (a test switch) now also writes the sun's and the camera's views to the log every few seconds in a race, to tell whether the track's own shadows move with the camera.

🏷️ Released as **v0.1.217**

🌗 **Sun shadows redrawn less often: the second half of the flicker fix** (JohnnyGusta)
- With **Sun shadows redrawn** set to less than every frame (`PS3_SHADOW_RATE`, also part of the lightest Detail step), the shadows still flickered in v0.1.215. The game clears its shadow settings for the view on every frame, such as which shadow object and how many shadow layers the track and cars use, and only the shadow redraw sets them again. v0.1.215 put the shadow map back on the frames in between, but not these settings. Now the frames in between get them back from the last redraw too. With every frame (the default) nothing changes.
- Seen on the Arcade car screen: on each frame without the redraw the game had cleared them, and they are now put back. Not raced here: to be confirmed by players.
- At low redraw rates and racing speed, shadows near the camera can still jump a little at each redraw, and the shadows of moving cars lag behind them: the shadow picture belongs to the moment of the last redraw.
- `GT5_ENVSHADOW_PROBE=1` (a test switch) now reads the game's render context (before, it always showed -1) and also says what a frame without the redraw found and put back.

🏷️ Released as **v0.1.216**

🌧️ **Smooth the final picture: a test for blocky rain drops on the windscreen** (steiner_77)
- When the game copies its finished 3D picture to the screen, it asks the graphics chip to smooth it (the RSX's kernel filter). The port read that filter as no smoothing, so in the 1080p mode only one of each pair of the picture's samples was kept, and small bright details such as rain drops on the windscreen came out as hard squares. RPCS3 reads it smoothed.
- Display > **Smooth the final picture (test)** (`LD_CONV_FILTER=linear`) reads it smoothed, with DirectX 12 and Vulkan. Off by default while players try it: the whole 3D picture may look a little softer. The log says which way it is read in a `[conv]` line.
- Not raced here: to be confirmed by players.

🏷️ Released as **v0.1.215**

🪞 **No rear-view mirror now covers the bumper view; sun shadows drawn less often no longer flicker; Shadow layers can be Off** (JohnnyGusta)
- **No rear-view mirror** (`PS3_NO_MIRROR=1`) now also leaves out the bumper view's mirror, the second look at the track that made the bumper view slower than the roof view. It skips no drawing: it sets the race camera's own "no mirror" switch, the one the game's scripts use, before the game plans the frame, so the bumper view is built the way the roof view is. The v0.1.202 try left out a drawing after the frame had been planned with it, and the game waited for a signal that never came. The log says `[mirror] the bumper view's mirror is left out` once it acts. Europe and Asia 1.00, Asia 2.01, Europe 2.11 and 2.17.
- **Sun shadows redrawn** set to anything but *Every frame* made the track's shadows flicker. On the frames in between, the game's own code had already unhooked the shadow picture, and only the shadow drawing hooked it up again. Those frames now hook the last shadow picture back up.
- **Shadow layers: Off** (`PS3_SHADOW_CASCADES=0`) turns the track's sun shadows off and leaves the whole shadow drawing out, as the game does for a scene without sun shadows. Before, 0 picked the game's single-layer path, which draws as much as 1 layer does. Also in the F1 menu.
- The port followed at most 32 settings while the game runs, and its own parts ask for about 40, so some later ones may not have applied live from the F1 menu. The limit is now 128, and the log says so if it is ever reached.
- Not raced here: to be confirmed by players.

🛒 **Your own music in the GT Mode shops and on the car reward screen** (Keroppi)
- The new car dealerships, the used car dealership (with the Master Mod also the Online Collector's Dealership, which has the same music), GT Auto, the tuning shop and the car reward screen (after buying a car or opening a car ticket) can each have a folder of your own music: `GT5_MUSIC_DEALER_DIR`, `GT5_MUSIC_USEDCAR_DIR`, `GT5_MUSIC_GTAUTO_DIR`, `GT5_MUSIC_TUNING_DIR`, `GT5_MUSIC_REWARD_DIR`, also on the launcher's Game page under the music rows. Unset, the game's own music plays there as before; a folder with no music in it plays the menu folder.
- Or the music that is playing just goes on there: `GT5_MUSIC_DEALER_KEEP=1` (and `_USEDCAR_KEEP`, `_GTAUTO_KEEP`, `_TUNING_KEEP`, `_REWARD_KEEP`), a tick box per screen in the launcher. The same song goes on when you leave, and the switch wins over the folder. At GT Auto, and on the car reward screen reached from the GT Mode menu, your music fades while the game loads or shows the car, then comes back where the game's music would start.
- Both need `GT5_MUSIC=1` and your own music for menus in the game's options; the game's own menu music can't be kept this way. With any of them set, the game's fade of your menu music waits up to a second to see what comes next, so leaving the menus for a race fades your music about a second later. Nothing changes with none of them set. Europe 1.00 and 2.11.
- Tried in a test program that runs the music code with the calls the game's scripts make, and the game started to its menus with all of them set; not tried in the shops here: to be confirmed by players.

## 8 Dec 2026

🏷️ Released as **v0.1.214**

🎵 **Your own music: the after-race folder after a finished race, the finish folder in B-Spec, and a key for the next song** (Keroppi, KDBNR78)
- After a finished race, A-Spec or B-Spec, the screen before the next race played the before-a-race folder; only a race quit midway gave the after-race one. The game's own finish tune and results music, which come once the car's data has stopped, counted as menu music. They no longer undo the race just run, so the after-race folder plays there.
- In B-Spec races the finish folder never played: nobody drives the car there, so the port never read the race as finished, and the game faded the race music out and played its own finish tune. The game's own finish cue is now the sign: it cuts the race music with no fade and starts its tune at once. The tune is left out and the finish folder plays instead. A race quit midway fades over a second and plays nothing, so it never starts the finish folder. In B-Spec, `GT5_MUSIC_FINISH_AT=line` can't start it before that cue (the log says so). A-Spec races are unchanged. Europe 1.00 and 2.11.
- **F5** skips to the next song of the folder of your own music that is playing, in races and menus, in the shuffled order when shuffled; the game's queued music is dropped, so the next song starts at once. It works with `GT5_MUSIC=1` while your own music plays, with the game window in front and the F1 menu closed. `set "GT5_MUSIC_NEXT_KEY=F9"` in `settings.bat` picks another key, `none` no key; a key you drive with is never taken. Each skip is one `[music] next song (key)` line in the log.
- Not raced here (tried in a test program that runs the music code with test tones): to be confirmed by players.

🖥️ **The game's 720p mode can be picked again, for ultrawide screens** ([#64](https://github.com/MormonFTP-hub/gt5-recomp/issues/64), TacticalTurtleneck)
- In the game's 1080p mode the race is drawn 1280 pixels across and widened to the screen, so at 21:9 it is softer across than up and down. The game's 720p mode draws races at the screen's own shape instead. A `PS3_VIDEO_MODE=720` line in `settings.bat` was turned back into 1080 every time the launcher started, so it never reached the game.
- Display > **Game's video mode**: *1080p* (the default, unchanged) or *720p, drawn wide on wide screens*, and the launcher keeps it. TacticalTurtleneck's 21:9 screenshots at the same spot measure much sharper across in the 720p mode: the finest detail across went from about 6 % of that up and down to about half.
- In that mode not every screen is drawn wide (the 3D scene before a race can start at 16:9 and widen), and the screens before a race take more graphics card time at a high **Resolution**.

🏷️ Released as **v0.1.213**

🏁 **Arcade Time Trial and Drift Trial start with One Make Race ticked** (JohnnyGusta, 6.2Destroyer)
- The *One Make Race* box in an Arcade Single Race's Driving Options is saved, and the game's own scripts set it on every Arcade event, Time Trial and Drift Trial too. Those two never set how many cars race, so the One Make list asked for -1 cars and the event could not start: at first the game closed, and in recent versions it went back to the Arcade menu after a black screen.
- When One Make Race is set on an event with no number of cars, the port now leaves it off for that event, so Time Trial and Drift Trial start exactly as with the box unticked. A Single Race keeps its One Make Race. The log says `[one-make]` the first time; `GT5_ONEMAKE_FIX=0` turns it off.
- Europe 1.00 and 2.11, and North America 2.11 where its code at that place is the same as Europe's (pinned by the game's code; no North American copy here to check). Not raced here: to be confirmed by players.

🚗 **Car stats on the North American 2.11** (6.2Destroyer)
- On North America 2.11 a car-stats mod changed nothing and the Car stats window's list stayed empty. The two places the port reads the car database from were never built in: they were pinned to Europe 2.11's translated text, and the North American copy, with the same code at the same addresses, is translated to slightly different text.
- A hook can now also be pinned to the game's own code (`elf:` lines in `GT5/src/native/ppu_natives.txt`), and the car database's two are, so they are built for North America 2.11 too. With a car-stats mod on, the log says whether the hooks are in the build.
- After **Update now**, open a car list in the game once so `mods\car_labels.txt` is written. Not tried on a North American copy here: to be confirmed by players.

🏷️ Released as **v0.1.212**

🎮 **Paddles on their own USB cable** ([#120](https://github.com/MormonFTP-hub/gt5-recomp/issues/120), rustyrussell84)
- Paddles that plug in on their own, picked under **Shifter from**, were read as an H-shifter: their two buttons gave 1st and 2nd gear, and nothing else. A device picked there with 3 buttons or fewer is now read as paddles: its button 1 shifts up (R1) and its button 2 down (L1). The gears are not read from it.
- In **F1** > **Controls** > **Wheel buttons and pedals**, the rows *R1 (right paddle: shift up)* and *L1 (left paddle: shift down)* now also take a press on a controller of its own, as the gear rows do, so paddles the wrong way round can be swapped there. In `settings.bat` that is `PS3_WHEEL_BUTTONS=r1=s1,l1=s2` (`s` = a button of the **Shifter from** device). `PS3_WHEEL_SHIFTER_PADDLES=1` or `0` reads that device as paddles or as an H-shifter whatever its buttons.
- Not tried with real paddles here: to be confirmed by players.

## 7 Dec 2026

🏷️ Released as **v0.1.211**

🎵 **Finish music: "at the line" is a choice again; Europe 2.17 too** (Keroppi, ElGFAS)
- v0.1.209 dropped the game's queued race music at the finish whether `GT5_MUSIC_FINISH_AT=line` was set or not, so Keroppi, turning it off to compare, heard no difference. The queue is now dropped only with `line`. Without it, the finish music comes as it did before v0.1.209: the queued race music (about 2.5 seconds) plays out, then the finish folder fades in as the results come up.
- The finish change now works on Europe 2.17 as well, which has 2.11's music code a little further on. The American 2.11 has the same code in the same places as the European one (its players' logs show the port's 2.11 hooks taking), so it was covered already, and so are its folders per situation. Asia 2.01's music thread works differently and stays as before. On any other release, a line in the log now names the place its music thread reads from.

🏷️ Released as **v0.1.210**

🚗 **Car select: no more rainbow paint after a long session** (6.2Destroyer)
- 6.2Destroyer's car on the Arcade car list was covered in rainbow-coloured noise after a few races. The log shows the port's table of the game's pictures (192 places) full, and the new pictures dropped from then on. The car list draws a new picture for the paint of each car it shows; a dropped one is read from memory the graphics card never wrote, which is the noise.
- Since v0.1.128 a full table gives a new picture the place of one unused for 30 seconds or more. On the car list none qualified, for two reasons. An old picture counted as used whenever the game read a texture from memory it had once covered, even when that texture was not taken from it, so long-dead pictures kept looking busy. That no longer counts. And when every picture has been used in the last 30 seconds, the one unused the longest now gives up its place if it has been unused for 2 seconds, instead of the new picture being dropped.
- For tests: `LD_SURF_MIN_IDLE=<frames>` (120 by default; 0 = drop the new picture, as before), and `[surf-lru]` lines in the log. Checked here by browsing the car list with the table made small (`LD_SURF_MAX=32`), with and without the 30-second rule: no picture was dropped and the paint looked as it should. To be confirmed by players.

🏷️ Released as **v0.1.209**

🎵 **Finish music as FINISH shows, not when the results come up** (Keroppi)
- Keroppi's v0.1.207 log showed the port switching to the finish folder within a second of the line, together with the game's own finish cue, yet he heard it only as the results came up. The reason is in the game: its music thread keeps about 2.5 seconds of decoded music queued ahead of what plays (a 0x74000-byte stream it keeps full), so a change inside the stream is heard that much later. On a PS3 the game never changes the music inside the stream at the finish; it fades its own volume and starts a separate fanfare.
- At the finish, the port now has the game's music thread drop that queue, through the same step the game uses for "next track", and the finish folder starts at once, without the fade. The race music ends where the car crosses the line.
- This works on the European 1.00 and 2.11 executables, where the music thread's code is known; elsewhere the finish music keeps the 0.75-second fade and comes the 2.5 seconds later, as before. A line in the log says which applies. Not raced here: to be confirmed by players.

🏷️ Released as **v0.1.208**

🖼️ **Vulkan: a full pipeline table no longer drops new drawings** ([#99](https://github.com/MormonFTP-hub/gt5-recomp/issues/99), Caiosama120i)
- The Vulkan renderer keeps up to 8,192 pipelines (one per combination of shaders and drawing state). Once the table was full, every drawing that needed a new one was skipped, with nothing in the log, until the game was restarted. The DirectX 12 renderer has released unused ones since v0.1.96. Vulkan now does the same: when the table is full, the pipelines no drawing has used lately are released and built again if they're needed later.
- Caiosama120i's Linux log (render resolution x1.333) went black when a gift car was presented, late in a long session, with the game still running. A full table is the leading explanation but not a proven one: new `[ptab]` lines in the log now say when the table fills, and when a drawing is skipped for lack of a pipeline. To be confirmed by players.
- For tests: `RSX_ENG_PIPE_CAP=<n>` makes the table smaller.

🏷️ Released as **v0.1.207**

🎮 **DualSense over Bluetooth: vibration** ([#114](https://github.com/MormonFTP-hub/gt5-recomp/discussions/114), lytvynenko98a)
- A DualSense that the port reads itself (no Steam or DS4Windows in between) vibrated only over USB. Over Bluetooth it was left still, because the two published layouts of its Bluetooth report differ by a byte. The port now sends the layout that Sony's Linux driver and RPCS3 use. The game's vibration requests reached the port all along (the log's `[rumble]` lines).
- The `[rumble]` lines now also say how many reports went to a DualSense or DualShock 4 read directly, and how many it refused. There is no Sony controller here: to be confirmed by players.

🎵 **Finish music at the line: the lap clock stopping counts too** (Keroppi)
- Keroppi's v0.1.205 log: on the final lap, none of the lap record's fields that the port read changed at the line, and the car's data kept coming. The finish folder started with the game's own finish music, 0 to 5 seconds after the line.
- On the final lap, the finish folder now also starts when the lap clock stops while the car still moves. For the next report, the log on the final lap lists every word of the player's lap record that changes (words that change all the time are left out), and the clock and speed every half second from 8 seconds before the line. Not raced here.

🏷️ Released as **v0.1.206**

🎥 **Look around with the right stick: the bumper, cockpit and roof views too** (6.2Destroyer)
- With the right-stick camera on (`GT5_ORBIT_CAM`, renamed *Look around with the right stick* in the launcher and the F1 menu), the stick left or right now also turns the bumper, cockpit and roof views to that side, in place, as a head turns; let go and it turns back. The chase view swings around the car as before. Where the game doesn't use up and down (replays, or controls on the triggers), pulling the stick back looks behind. Tested on its own against a stand-in for the game's camera, not in a race here: to be confirmed by players.

🐧 **Linux: the build links again after a re-lift** ([#112](https://github.com/MormonFTP-hub/gt5-recomp/issues/112), Caiosama120i)
- Since v0.1.193 a Linux setup that lifts the game again (a new install, or switching to an update) stopped at the link with `undefined reference to cellPad_pad_steer_active`. The table of the runtime's functions lists every `cell...` function in the runtime's source files, including two pad-steering helpers that only the Windows build has. They now have empty versions on other systems. Windows is unchanged.

🏷️ Released as **v0.1.205**

🎮 **Time Trial with One Make Race checked: the second error goes to the game's own top-level catch** (JohnnyGusta)
- JohnnyGusta's report on v0.1.204 shows the script catch working: the first error was handed to the script run that catches it (`[ehcatch] delivered:`). The game then raised a second error from outside every script run, nothing took it, and the game ended.
- On the PS3 that second error reaches the catch around the game's task step, which marks the task to stop. The port now hands it there too and does what that catch does (Europe 1.00 and 2.11; 2.17 not yet).
- Two mistakes in the catch since v0.1.202 are fixed: it read the wrong byte of the script's answer to "was it caught?", and a script run that already ended its own interpreter call gets its registers back the way the script's own cleanup leaves them.
- Not tried in a Time Trial here: to be confirmed by players. The log's `[ehcatch]` lines say which catch took each error.

🎵 **Finish music at the line: no more start as the final lap begins** (Keroppi)
- In Keroppi's 3-lap race on v0.1.204 the finish folder started as the final lap began: the game moves the lap counter a moment before the lap clock starts again, so the clock's restart looked like the end of the lap. A lap's clock now counts only once it has been seen under 5 seconds in that lap.
- In the 2-lap race nothing the port read changed at the line. More of the game's lap record is read now (its own lap word and total time), each one a sign of the finish too; on the final lap every change of them is logged, and so is the moment the car's data stops coming. Not raced here.

🎥 **Chase view orbit camera: all the way across shows the car's side** (6.2Destroyer)
- Since v0.1.195 the right stick all the way left or right swung the camera round to the car's front. It now stops at the side. Where the game doesn't use up and down (replays, or controls on the triggers), the stick points the camera instead: pull it back to see the car's front. The help texts in all languages say so.

🏷️ Released as **v0.1.204**

🎮 **Time Trial with One Make Race checked: the script catch now finds its frame** (JohnnyGusta)
- JohnnyGusta's three reports on v0.1.202 show the catch armed but never used: "was not at its caught interpreter call (saved lr 0x00000000)", then the game ended as before. The game stores a return address as 8 bytes, and the catch read the first 4, which are always 0, so it never recognised the script run it was meant to catch for. It reads the right half now, and so does the landing pad's last step (the registers it puts back).
- Not tried in a Time Trial here: the log's `[ehcatch] delivered:` line is what shows it working.

🪞 **No rear-view mirror: the bumper view no longer freezes the game** (JohnnyGusta)
- With the switch on, v0.1.202 froze the game every time a race switched to the bumper view (after the rolling-start TV camera, or after 3-2-1), right after leaving out the car's second mirror drawing. That drawing is drawn as in the game again. The switch still leaves out the cockpit view's mirrors; the bumper view's mirror stays, and the help text says so.

🎵 **Finish music at the line: two more signs of the finish** (Keroppi)
- In Keroppi's 2-lap Arcade race the lap counter never went past the race's laps, so the finish folder still started at the results screen. On the final lap, the lap clock starting again or a new lap time being written now count as going over the line as well.
- The log has one line per lap (`[music] lap counter ...`) with what the game's counter and the race's laps were, so a report shows which sign the game gives. Not raced here.

🏷️ Released as **v0.1.203**

🎥 **Replay to video: the video is written while you record, and runs in real time**
- v0.1.202 saved one PNG picture per frame the recorder could take and left out the frames it could not. Windows' PNG writer takes 0.2 to 0.5 s for a 1080p picture (measured here), so at 1080p most frames were left out and a minute of play came out as a few seconds of fast-forward.
- Now the game pipes the pictures straight into the install's own FFmpeg while you record, and the .mp4 is there when you stop (H.264, about 12 Mbit/s at 1080p and 30 pictures a second, roughly 90 MB a minute). Every 1/30 s gets a picture: when the game draws fewer, the last one is shown again, so the video keeps real time. The file is a fragmented MP4, so a recording the game crashed in still plays up to that point.
- `GT5_REC_CODEC=nvenc`, `amf` or `qsv` has the graphics card encode (if it does not start, the processor does). `GT5_REC_CODEC=png`, or no FFmpeg found, keeps the pictures-then-script way; `encode_replays.ps1 -List` shows both kinds of recording.
- F10, the key the README suggests, did nothing on a real keyboard: Windows sends F10 as a system key, and the port's keys only took plain key presses. F10 works now for the record key and for the free camera, HUD and screenshot keys.
- The recorder's corner notices are now in German, French, Spanish, Italian and Portuguese too.
- Tested on its own (1080p, 4K, 5K scaled down, a slow game, NVIDIA's encoder, an encoder that does not start, no FFmpeg at all) and in a start of the game here: F10, sent the way a keyboard sends it, started and stopped a recording, and 8.8 s and 20 s of the opening screens came out as 8.8 s and 20 s of video with the right picture. Not yet tried in a race or a replay: to be confirmed by players.

🎮 **Time Trial script catch: the floating-point and vector registers are put back too**
- v0.1.202's catch restored the general registers a function keeps across a call, but not the floating-point (f14 to f31) and vector (v20 to v31) ones. A function holding such a value across the call that raised the error would have read a wrong value after the catch. They are saved and restored now as well. In a start of the game here the catch armed (`[ehcatch] on:`) and the game ran on normally through the opening screens; still waiting on a player's Time Trial with One Make Race checked.

🌐 **v0.1.202's launcher rows in the other languages, and plainer help texts**
- The German, French, Spanish, Italian and Portuguese texts for the mirror, glass, finish music and Car stats rows were redone (missing accents and umlauts, word-for-word grammar), and the Chinese texts match the English again.
- The mirror and glass help texts say in plain words what the switch removes and what stays; the finish music help no longer repeats the row's title.

🏷️ Released as **v0.1.202**

🎮 **Arcade Time Trial with One Make Race checked: the game's own script catch lands now** (JohnnyGusta)
- The box is a Single Race option, but Time Trial reads it too, and the setup then asks for a list of -1 cars (guarded since v0.1.193) and trips a script error while the race initialises ("nil object cannot be used as HObject"). The recompiled build could not land the game's own catch for it, so the game exited after the load. A guest-side exception catch now hands such errors to the VM's own inject and finalize and resumes the script thread as on a PS3.
- On by default like the array guard; `GT5_EH_CATCH=0` turns it off. The log's `[ehcatch] on:` and `[ehcatch] delivered:` lines say when it acts; a player report after a Time Trial with the box checked is what confirms it. Not tried in a race here.

🪞 **No rear-view mirror: the car's second mirror drawing as well** (JohnnyGusta)
- The car's pre-render has two mirror drawings: the one the switch already wrapped, and a second one it takes when the car's own mirror object is unset. The second is wrapped too, and **No rear-view mirror** leaves it out as well (Europe 1.00 and 2.11).
- A player's logs showed that in a bumper-only run neither drawing ran at all: the mirror seen there is then most likely the car model's own mirror parts, which no drawing switch can leave out. (Leaving out this second drawing froze the game in the bumper view; v0.1.204 draws it again.) The new one-time lines (`[mirror] the car's second mirror drawing ...`) say which of the two a run reached, so the next report settles it.
- Not tried in a race here; the row's help text now says what the switch does and does not remove.

🚙 **No rain and dirt on the glass keeps the glass drawn** (JohnnyGusta)
- On a rain track the switch turned every window solid white: it left out the whole windows call, and on a rain track that call is also what binds the window textures to the glass. The call now runs with the effect's gate byte cleared: the drops and dirt jobs are not kicked, but the binding that fills the glass still runs.
- Where the gate isn't found in the executable the switch is ignored and the log says so once. Not tried in a race here: a player's eyes on the glass are the test.

👥 **Spectators: the log now says whether the wrapped render is reached** (JohnnyGusta)
- On 2.11 the crowd switch arms (the log said so) yet the crowd and the roadside NPCs were still drawn. The 2.11 image holds exactly one crowd pass-flag test, inside the wrapped render, so what survives is drawn by another path. The new one-time line (`[carlod] the spectators: the render is called in this build ...`) shows in the next player log whether this class is involved at all; if not, the crowd is drawn by another path that the switch does not reach yet.

🎵 **Your finish music can start at the line, not at the results screen** (Keroppi)
- The game writes the "finished" flag of the lap record, and swaps its own music, at the race's end — the results screen — so v0.1.200's finish folder started there. `GT5_MUSIC_FINISH_AT=line` (or the launcher's Sound page tick) starts it one step earlier: as soon as the game's lap counter passes the race's laps, which is when the car is over the line. Unset, nothing changes.
- Whether the counter passes its total at the line in every race type is to be confirmed by players; if it never does, `line` quietly behaves as before. The log's `[music] the lap counter passed the race's laps (...)` line says when the early path acted.

🎥 **Replay to video** (the ask in #general, 7 Dec)
- `GT5_REC_KEY` (off by default) starts and stops a recording of the window's picture while a replay or a race plays; the pictures (PNG, `GT5\screenshots\replays`) are made into an .mp4 by `GT5\scripts\encode_replays.ps1` with the install's own FFmpeg (H.264, MPEG-4 fallback). DirectX 12 only, not with frame generation; no sound; a recording stops by itself after `GT5_REC_MAX_MIN` minutes and never writes with less than 1 GB free. The game's own "export replay as a video" still has no PS3 recorder behind it; this is the port's way.

🚗 **Car stats: the car-list note says what to do**
- The car list is built the first time the game reads a car in a session. The window's note now says that (save, start the game and reach a car screen once, then quit and open it again) instead of "save and start the game once", which a boot to the title screen never satisfies.

## 6 Dec 2026

🏷️ Released as **v0.1.201**

🖼️ **Profile pictures of your own** (Keroppi)
- Launcher > **Mods** > **Save backups** > **Profile pictures...** lists the profile pictures you took in the game (**GT Mode** > **Basic Information** > **Take Profile Picture**). Choose one and **Use a picture of mine...**: the picture's middle square is scaled to the game's size and saved over the game's two files, as Keroppi did by hand in an image editor. Leave GT Mode and go back in to see it.
- The game's files are kept in `GT5\photo-backup`, and **Put the game's back** undoes it. Only the launcher changed; the game is as it was.
- The file side was tested here on its own (sizes, the middle square, the kept files and putting them back); not yet tried with the game's own pictures.

🏷️ Released as **v0.1.200**

🎵 **Your own music at the race finish and after a race** (Keroppi)
- *Music when a race is finished* never played. At the finish line the game fades your race music out itself and plays a short finish tune of its own, and that stopped the music before the port could switch to the finish folder. When the finish folder has music in it, the game's fade and its finish tune are now left out, the race music fades into the finish folder, and it plays until the game starts its music again (the next race, a restart, the menus).
- *Music after a race* never played either. Back on the event screen after a race, the game asks for the same music as before a race; the port took that as "before a race". After a race it is now the after-race folder.
- Europe 1.00 and 2.11. Not tried in a race here: the log's `[music] race finished` and `[music] back on the screen before a race after one` lines say when each acts.

🏷️ Released as **v0.1.199**

🎮 **An H-shifter on its own USB cable** (Rudeus)
- The gears can now come from a shifter that plugs in on its own, not through the wheel. Open **F1** > **Controls** > **Wheel buttons and pedals**, pick a gear's row (*Shifter: 1st gear* and so on) and put the shifter in that gear: the game keeps that device for the gears and that button for the gear. All seven gears come from the same device. A new row, **Shifter from**, shows which one; Delete or Triangle there goes back to the wheel's own.
- Or in `settings.bat`: `PS3_WHEEL_SHIFTER_DEVICE`, part of the device's name or its `VID:PID`. Unless `PS3_WHEEL_BUTTONS` says otherwise, gears 1 to 6 are the shifter's buttons 1 to 6 and reverse its button 7. `wheel` there is the wheel's own shifter, for when the other buttons come from a button box (**Buttons from**).
- A change applies after the game restarts. Not tried here with a stand-alone shifter; `play.err` has a `[wheel] shifter from ...` line when the game finds it.

🏷️ Released as **v0.1.198**

🛡️ **Update now no longer trips Microsoft Defender** ([#103](https://github.com/MormonFTP-hub/gt5-recomp/issues/103))
- The update window was a copy of the launcher that it put in your Temp folder (`GT5Updater.exe`) and started from there. A program that copies itself into Temp and starts the copy is what Defender's automatic checks look for in a trojan, so a player had it quarantined. The copy now goes in the install's own `.gt5\updater` folder, and the launcher deletes old copies it finds in Temp.
- It takes one update to get this launcher. If Defender stops **Update now**, run `Update.bat` in the install folder once instead.

🎮 **Steering bar starts again with each race** ([#86](https://github.com/MormonFTP-hub/gt5-recomp/issues/86))
- The steering bar of *Show pedals and steering* is drawn against the most the steering wheel has turned. That used to be kept for the car until you changed cars, so one bigger turn earlier (another race with the same car, a slide) left later full turns short of the end. It now starts again with each race and each restart.

🏷️ Released as **v0.1.197**

📡 **Radar on banked turns, and Crosshair without its dark disc** (Desturno)
- At 330 km/h on Daytona's banking the radar went away in the middle of each turn and came back on the straight. The port read the car's sideways acceleration there as past its sanity limit and dropped the whole reading, which also hides the pedal display and the lap time difference. Values the port only passes on (sideways acceleration, boost, oil pressure) no longer drop the reading; out of range they read 0, and the log says so once.
- *Crosshair* has no dark disc behind it any more: only the faint rings, and the lines crossing at your car, strongest there and fading outward. The cars have a thin dark edge so they still show against the sky.
- Not raced here: the log's `[telemetry] sideways acceleration read ...` line shows the value the first time it passes 20.

🏷️ Released as **v0.1.196**

📡 **Radar: your own place, top middle and two new styles** (Desturno)
- Launcher > Game > In a race, and the F1 menu's Game page: *Radar style* adds *Crosshair* (lines crossing at your car, faint rings, light grey cars, and an orange cone toward any car close beside, behind or ahead of you, stronger the closer it is) and *Minimal* (no background, only the cars and a red cone). *Standard* is the radar as it was.
- *Radar position* adds *Top middle*, under the game's lap time and above the cars, and *Own place*: two rows set where, in percent of the picture from the left and from the top, and the whole radar stays on the picture. `GT5_HUD_RADAR_STYLE`, `GT5_HUD_RADAR_POS=top` or `custom`, `GT5_HUD_RADAR_X`, `GT5_HUD_RADAR_Y`.
- The F1 menu leaves out the radar's other rows while it is off, as the launcher does.
- Drawn here in still pictures from the same code, not raced: say how it reads in a race.

🏷️ Released as **v0.1.195**

🎥 **Chase view: look around with the right stick** (6.2Destroyer)
- Launcher > Game > Camera, or the F1 menu's Game page: *Chase view: look around with the right stick* (`GT5_ORBIT_CAM`, off by default). In the chase view, push the controller's right stick left or right and the camera swings around your car, up to its front, as in Forza; let go and it swings back. The car stays as far away as the chase view puts it, chase distance and height included.
- GT5's own controls accelerate and brake with the right stick's up and down, so in a race only left and right turn the camera; up and down raise or lower it in replays, or when GT5's controller settings don't use them. The game still gets the stick as before, and the other views are not touched.
- Windows, every release. Not tried in the game here: the log says `[orbit] the chase view turned for the first time` once it acts.

🏷️ Released as **v0.1.194**

📡 **Radar, lap time difference and race position on 2.11** (Desturno)
- On 2.11 the radar stayed hidden: the log said `[radar] no radar after 300 updates of driving: the race update hasn't been seen`. The port learned where the race's data is from one of the game's race functions that 2.11 never calls through the place the port listens. It now also takes it from the race's per-frame update, which every release runs.
- The same data feeds the lap time difference display, the race position on Discord and the race-finish music, so those should come back on 2.11 too. Not raced here: the log's `[radar] N cars found in the race` line says it read them.

🏷️ Released as **v0.1.193**

🎵 **Your own music: a folder for menus, races, slideshows and the race finish** (Keroppi)
- Launcher > Game > Sound, below *Music folder*: *Menu music folder*, *Race music folder*, *Slideshow music folder*, *Music before a race*, *Music after a race* and *Music when a race is finished* (`GT5_MUSIC_MENU_DIR`, `_RACE_DIR`, `_SLIDESHOW_DIR`, `_PRERACE_DIR`, `_POSTRACE_DIR`, `_FINISH_DIR`). An empty row uses the music folder as before.
- The game keeps one music choice for menus and the screens around a race, one for races and one for slideshows; the port now hears which of them starts, so each gets its folder. The race finish is the port's own: once your car has crossed the line, the race music fades out and the finish folder plays; a restart goes back to the race music.
- Europe 1.00 and 2.11. Not tried in the game here: the log's `[music]` lines say which folder each part of the game took. If the screens before and after a race keep the menu music, the game doesn't start its music again there; say so and it will be looked at.

⏱️ **Arcade Time Trial no longer closes the game on 2.11 with the Master Mod** (JohnnyGusta and another player)
- After OK in the Driving Options, the game closed. A game script asked for a list of -1 entries: most likely the *One Make Race* box, which only Single Race shows but which stays ticked for Time Trial, where the number of opponents is never set. The PS3 catches the error this raises and carries on; the PC version can't catch it yet, so it stopped.
- Such an impossible list size is now kept at what the list already has (`GT5_ARRAY_GUARD=0` turns that off), so the Time Trial starts with no other cars, as a Time Trial has. Europe 1.00 and 2.11.
- Not tried in the game here: the log's `[array-guard]` lines say when it acts and which script asked. Until it is confirmed, unticking *One Make Race* in an Arcade Single Race's Driving Options should avoid it.

🪞 **No rear-view mirror and No car interiors work in a race now, on 1.00 and 2.11** (JohnnyGusta)
- Neither did anything in a race. The mirror switch left out the wrong drawing step: a reflection pass, which is drawn as in the game again. The rear-view mirrors are drawn by the car itself, once per mirror (back, left, right), and that is what *No rear-view mirror* now leaves out, in the cockpit and bumper views.
- Both switches also checked the game's memory against an address limit that its objects are above, so they gave up without a word. They now read it where it really is.
- `PS3_MIRROR_RATE` is gone: a mirror is drawn or not.
- Not raced here: the log says `[mirror] the car's rear-view mirrors are left out` and `[race-cars] car interiors: left out as the cars enter the race` once they act, and players will say how it looks.

🎥 **Chase view distance and height** ([#65](https://github.com/MormonFTP-hub/gt5-recomp/issues/65))
- Launcher > Game > Camera, and the F1 menu's Game page: *Chase view distance* and *Chase view height*, in percent of each car's own chase camera (`PS3_CHASE_DIST`, `PS3_CHASE_HEIGHT`, 25-300). `68` and `72` give the closer chase view MidnightLocke made by editing car files. The F1 menu changes it during a race.
- Europe 1.00, and 2.11 (Europe and US). Not raced here yet: the log's `[chasecam] chase view of a car` lines show the game's numbers and the new ones.

📡 **Radar** (Desturno)
- Launcher > Game > In a race, and the F1 menu's Game page: a small view from above with your car in red and the cars around it in blue, amber while one is beside you. Range 20 to 80 m, left, right or bottom middle, three sizes; *Only with a car close by* shows it only then. Off by default (`GT5_HUD_RADAR`).
- It reads where the race's cars are from the game, on every release but the Asian 2.01 one. Not seen in a race here yet: the log's `[radar] ... cars found in the race` line says it read them.

🎮 **Stick steering without delay: `PS3_PAD_STEER`** ([#86](https://github.com/MormonFTP-hub/gt5-recomp/issues/86))
- GT5 eases a controller's steering in: from straight to full lock takes it a second or more, however fast the stick moves, while a steering wheel it follows at once. With *Steer with the stick, without delay* (launcher > Controls, F1 > Controls, or `PS3_PAD_STEER=1`) the first controller's left stick turns an emulated wheel in races, so the car steers as fast as the stick moves. The player with the Xbox 360 Wireless Speed Wheel asked for it: a quick turn of the rim reached full lock a second or two late.
- The stick's `PAD_STICK_DEADZONE` and `PAD_STICK_RANGE` still apply, across only. Throttle, brake and every button stay as they were. At the menus and on the pause screen the stick works as before.
- *Stick steering lock* (`PS3_PAD_STEER_LOCK`, 10-100 %, default 100): how far the wheel turns with the stick all the way over. Lower is gentler.
- Mouse steering wins when both are on. Not driven here yet: players will say how it feels.

🖥️ **Fill the screen, as a setting** (JohnnyGusta)
- Since v0.1.108 the port scales GT5's picture up over the black border the game keeps for TVs. Some prefer the game's own picture, pixel for pixel, with the border: it is a little sharper. **Fill the screen** on the launcher's Display page and in the F1 menu (`LD_FILL`) now turns it off and on, and the F1 menu switches it at once.

⏳ **The F1 menu marks every setting that waits for a restart** (JohnnyGusta)
- Texture detail and texture filtering, the menu's own rows, now say "applies after a restart" as the other such rows do, and the menu's own rows that apply at once no longer say so in their help.

🎛️ **Pedal dead zone for wheels** (amizz)
- `PS3_WHEEL_PEDAL_DEADZONE` (F1 > Controls > Pedal dead zone, launcher > Controls; 0-30 %, default 2): the first part of each pedal's travel reads as released. For pedals that read a little pressed with the foot off.

🌍 **Translations** for the new rows, and for "Xbox button (PS button)" from v0.1.192, in Spanish, Portuguese, French, Italian and German.

🏷️ Released as **v0.1.192**

🖼️ **Vulkan: red tail lights and tinted lamp glass, and Photo Mode's shots** ([#99](https://github.com/MormonFTP-hub/gt5-recomp/issues/99))
- With the Vulkan renderer (Linux, and Windows with **Renderer** set to Vulkan) a car's tail lights showed dark grey with white highlights instead of red. GT5 draws a lamp's glass by blending it over the scene with a "constant colour", the lens tint (red on a tail light, amber on an indicator). The Vulkan renderer had no such blend, so the tint was lost. It now has it, as the DirectX 12 renderer has since v0.1.40 (#14).
- Photo Mode builds a shot by averaging many renders with the same kind of blend, so Photo Mode shots on Vulkan should come out right too.
- `LD_BLEND_COLOR=0` in `settings.bat` turns it off, as before.
- Not tried here: the reporter's BMW M3 Coupé on Linux will say. The DirectX 12 renderer is unchanged.

🐧 **Linux: the build no longer stalls on one file with the newest Clang** ([#97](https://github.com/MormonFTP-hub/gt5-recomp/issues/97))
- `wgen_w018CAD00.c`, the per-car geometry job as generated code, is one very large function. Clang 19 (the Windows build) compiles it; Clang 23 was still on it after 80 minutes. With Clang 20 or newer it is now compiled with lighter optimisation (`-O1`), and the build log says so (`Native SPU: wgen_w018CAD00.c at -O1`).
- `-DGT5_WGEN_CAD00_OPT=-O0` (or `-O2`) on the CMake line sets the level by hand.
- Not built here with a new Clang: the reporter will say how long it takes now.

## 5 Dec 2026

🏷️ Released as **v0.1.191**

🎮 **Full steering with less stick travel: `PAD_STICK_RANGE`** ([#86](https://github.com/MormonFTP-hub/gt5-recomp/issues/86))
- `set "PAD_STICK_RANGE=50"` in `GT5\settings.bat` (30 to 100): a stick reaches full at that share of its travel, so at `50` half the travel steers to full lock and the rest stays at full. The player with the Xbox 360 Wireless Speed Wheel asked for it, to reach full lock with a small turn. It works together with a negative `PAD_STICK_DEADZONE`.
- Every stick of every controller, except an Xbox pad with `PAD_STICK_DEADZONE=old`. The game's log says `[pad] stick range: full at 50% of a stick's travel`.
- Not tried on a wheel here: the player who asked will say how it feels.

🐧 **Linux: the build works again with GCC 16's C++ library and the newest sources** ([#97](https://github.com/MormonFTP-hub/gt5-recomp/issues/97))
- `gt5_modjson.h` (the mods' JSON reader) didn't compile with GCC 16's libstdc++: an object's key and value are now a plain struct instead of a `std::pair` (the reporter's fix).
- The Linux source list lacked five files added on 4 Dec (mod files, mod event changes, Cars in a race, the mirror and Discord), so the link failed. They're in now, and the release script stops if a new source goes into the Windows list only. Car detail and a few other slow-PC rows are still not built on Linux.
- Thanks to Caiosama120i, who found both and sent the fixes. Not built on Linux here; the reporter's build with the same changes runs.

🛠️ **Install: no stop at the launcher when the Windows user name has a space**
- The install could build the whole game and then stop with "the launcher couldn't be built". With a space in the Windows user name, Windows gives the temp folder a short name (like `NAME~1`), and the step that moves the new launcher, GT5Link and Course Maker from there into the install folder couldn't use that name. They're now built right in the install folder, so the temp folder doesn't matter. Pressing **Install** again goes through (the game is already built, so it's quick).
- The same thing kept the launcher from updating on such PCs: each update said the new one couldn't be put in place.

🏷️ Released as **v0.1.190**

🐢 **Slow-PC rows: three fixes from a player's report on Europe 2.11**
- **Cars in a race** no longer keeps licence tests, missions and other events that name their own cars from loading. With the row set below such an event's number of cars, the loading screen never ended: the race was capped below the event's own list, and the game waited for cars it would not load. Those events now keep their cars. The row changes only races where the game makes up the opponents: career events on every version, and Arcade where the game's own script asks for the course's limit (Europe 1.00 and 2.11).
- **No rear-view mirror** left the mirror on, on Europe 2.11. The switch was set on the view and the mirror was drawn all the same. The mirror's own drawing step is now left out directly, on Europe 1.00 and 2.11, and `PS3_MIRROR_RATE` (the mirror redrawn every Nth frame) goes the same way.
- **No car interiors** now also works on Europe 2.11. It was made for Europe 1.00 only, and on other versions the log said the row was ignored.
- The game's log now says when each of these is really at work, so a report shows it: `[mirror] the mirror pass is left out`, `[race-cars] car interiors: left out as the cars enter the race`, `[envshadow] the reflection pass is wrapped in this build`.
- Checked here: the game starts on Europe 1.00 with the rows set, the new hooks are in the build, and the 2.11 lines fit the 2.11 code. Not tried: a race, on either version, so the player who reported it will say how it goes.

🎮 **A negative stick dead zone, for wheels seen as a pad** ([#86](https://github.com/MormonFTP-hub/gt5-recomp/issues/86))
- `set "PAD_STICK_DEADZONE=-15"` in `GT5\settings.bat` (down to `-30`): no dead zone, and a stick that leaves the centre starts at that much, the rest of its travel spread over what is left. It is meant for the Xbox 360 Wireless Speed Wheel, which Windows sees as a pad with the wheel as its left stick; a player found the car only started turning after about a fifth of the wheel's travel. It works like Durazno's negative dead zone. A stick within 1 % of the centre still reads as centred.
- `0` to `30` work as before (the default is still an 8 % round dead zone). The **Show pedals and steering** display (F1 menu, Game) shows the result.
- Not tried on the wheel here: the player who asked will say which value suits it.

🐧 **Linux: no crash when a controller drops and comes back** ([#82](https://github.com/MormonFTP-hub/gt5-recomp/issues/82))
- An Xbox controller that lost its wireless link and reconnected could end the game a few seconds later with "double free or corruption". The window's thread reads SDL's events while the game's controller code opens and closes controllers on another thread, and with sdl2-compat (SDL2 running on SDL3, as Arch and others ship it) both update one list of controllers the library keeps. The two now take turns.
- Windows uses XInput for controllers and isn't affected.

## 4 Dec 2026

🏷️ Released as **v0.1.189**

🖥️ **Choose the monitor the game opens on** ([#89](https://github.com/MormonFTP-hub/gt5-recomp/discussions/89))
- A new **Monitor** row on the launcher's **Display** page lists this PC's monitors by number and size, the main one marked. The game opens on the one picked, borderless or as a window (a window is centred on it; a window last closed on another monitor is moved over). **Where the mouse is**, the default, keeps the old behaviour: the monitor the mouse is on when Play is pressed, and a window opens where it was last. The row only shows when the PC has two or more monitors.
- In `settings.bat` it is `set "PS3_MONITOR=2"`, the monitor Windows calls `DISPLAY2`. A monitor that isn't connected is skipped and the game opens as before; `logs\play.err` says which in a `[mon]` line. **Screen shape: Auto** takes its shape from the chosen monitor too.
- Both renderers (DirectX 12 and Vulkan) use it.
- Checked here, on a PC with a 16:9 main monitor and a 21:9 second one: with `PS3_MONITOR=2` the game finds the second monitor (the log says so, and **Auto** screen shape comes out 21:9); the launcher lists both. A player confirmed on 5 Dec that it opens on their second monitor ([#89](https://github.com/MormonFTP-hub/gt5-recomp/discussions/89)).

🏷️ Released as **v0.1.188**

🐢 **For slow PCs, part 7: a shorter draw distance, as a line in settings.bat**
- `set "PS3_DRAW_DIST=50"` in `GT5\settings.bat` (10 to 100): on a track that sets its own far distance, the game draws only that percentage of it, for the view and for the reflections in the cars' paint. What lies beyond is cut off, so it can look harsh. It follows a change in the settings at once.
- It is not a row in the launcher or the F1 menu, and no **Detail** step sets it: only tracks whose data switch their own near and far distances on have a number to shorten, and which tracks do is not known yet. The game's log says which case it met: `[carlod] draw distance: the track's far distance ... is drawn as ...` or `this track sets no far distance of its own`.
- With this, the list for slow PCs is as far as the game's code lets it go. Not built, because no switch for them was found: smoke, dust and sparks, the blur, glare and exposure effects, shadows off altogether, and trackside objects on their own (**Track detail** reaches those).
- Checked here: the game starts with the line set; at a Photo Travel location the place has no far distance of its own (the log says so) and the picture is unchanged. Not tried: a race, so this has not been seen shortening anything.

🏷️ Released as **v0.1.187**

🐢 **For slow PCs, part 6: shadows and reflections redrawn less often, no car interiors**
- Three new rows on the launcher's **Detail** page and in the F1 menu > Performance. All are off until you pick them.
  - **Sun shadows redrawn** (`PS3_SHADOW_RATE`, 2, 4 or 8 = at most 30, 15 or 8 times a second): the game draws the scenery once more for the sun's shadows in every frame. Less often, the shadows keep their last picture in between, so the shadows of moving things lag a little. Works at once, on every release of the game.
  - **Reflections redrawn** (`PS3_ENVMAP_RATE`, same steps): the surroundings mirrored in the cars' paint are a small extra picture of the scene the game draws in every frame. Less often, the cars keep the last one. Works at once; on Europe 1.00 and 2.11 for now.
  - **No car interiors** (`PS3_NO_INTERIOR=1`): the cars of a race are loaded without their cockpit interior. This is a switch the game has itself (its own lighter scene setting), set here for every car that enters a race. From the next race; Europe 1.00 only for now. Experimental: nobody has looked at the cockpit view of such a car yet.
- **Cars in a race** outside career events (Arcade and the like) now also has its hooks for Europe 2.11, the version the Master Mod uses. They are the same four functions as on 1.00, found by their shape and not yet run.
- The **Detail** steps use the two rates: Very light redraws reflections at most 15 times a second; 1999 redraws them 8 times and the sun shadows 15 times a second. The **Detail** row's help text now names everything the steps set.
- Checked here (Europe 1.00): on the menu's car screen both passes run 60 times a second; with a rate of 8 they run 8 or 9 times and the picture stays whole, with the car turning; with the shadow pass never run the picture stays whole too. The game starts with each switch. Not tried: a race. That screen has no sun shadow on the floor, so whether shadows drift between redraws on a track is not known: if they do, set **Sun shadows redrawn** back to "Every frame" and say so in a report. Nothing is measured.

🏷️ Released as **v0.1.186**

🐢 **For slow PCs, part 5: fewer cars in a race, no mirror, no spectators, no rain and dirt on the glass**
- Four new rows on the launcher's **Detail** page and in the F1 menu > Performance. All are off until you pick them.
  - **Cars in a race** (`PS3_RACE_CARS`, 12, 8, 6 or 4; any number from 2 to 16 in `settings.bat`): the most cars a race starts with, from the next race. Every car is simulated and drawn, so this is the biggest saving a slow processor can get. In career events the event's own numbers are lowered as the game loads them (cars, grid size, and your start place scaled to the smaller grid), on every release of the game. Outside career events (Arcade and the like) the count is capped inside the game's race set-up, and that part exists for Europe 1.00 only so far. It stays off in LAN play and online parties, where every PC has to agree on the grid.
  - **No rear-view mirror** (`PS3_NO_MIRROR=1`): the mirror of the cockpit and bumper views is not drawn, so the game stops drawing the track a second time looking back. It uses the game's own no-mirror path. `PS3_MIRROR_RATE=2` (to 8) in `settings.bat` instead redraws the mirror only every 2nd (to 8th) frame.
  - **No spectators** (`PS3_NO_CROWD=1`): the crowd at the trackside is not drawn.
  - **No rain and dirt on the glass** (`PS3_NO_WINDOW_FX=1`): the cockpit view's rain drops and dirt on the car windows are not run.
- The **Detail** steps use three of them: Light and below leave out the spectators, Very light and 1999 the glass effect, 1999 the mirror. **Cars in a race** is in no step: it changes the race itself, so it is yours to pick.
- Checked here: the game starts and reaches its menus with each switch alone and with all of them; on Europe 1.00 every call the switches use is found at start-up and all six race set-up hooks are in the build; the rows show in the launcher and the F1 menu in every language. Not tried: a race. None of the four has been seen acting in a race, and nothing is measured. If a race with fewer cars fails to start or the grid looks wrong, set **Cars in a race** back to "As in the game" and say so in a report: the game's own log names what it changed (`[race-cars]` lines).

🏷️ Released as **v0.1.185**

🐢 **For slow PCs, part 4: Track detail fixed, and the track's shadows and simplest models as settings**
- **Track detail did nothing in v0.1.183 and v0.1.184.** It was put on a call the game does not make while it draws: the track sends its numbers through another entry of the same object, once for every view of every frame. It now sits on that entry (and on the old one too). If you set Track detail before, this is the first version where it can act.
- New rows on the launcher's **Detail** page and in the F1 menu > Performance, all for race tracks, all working at once:
  - **Shadow distance** (`PS3_SHADOW_DIST`, 10 to 100): how far from the camera the sun's shadows reach.
  - **Shadow layers** (`PS3_SHADOW_CASCADES`, 2 or 1; 0 in `settings.bat` = the game's single-map way): the sun's shadow is drawn once per layer, so fewer layers are fewer passes over the scenery.
  - **Shadows from lamps** (`PS3_LIGHT_SHADOWS`, 1 or 0): how many of a track's own lamps cast shadows.
  - **Simplest models** (`PS3_WORLD_ROUGHEST=1`): the game's own switch that draws every model, the cars too, as its simplest form at any distance.
- The **Detail** steps use them: Light sets Shadow distance 75 %; Very light 50 %, two shadow layers, one lamp; 1999 sets 25 %, one layer, no lamp shadows and Simplest models.
- How it works: the game reads the track's settings (level of detail, shadow distance and layers, lamps) afresh for every view. The new code changes those numbers just before the game reads them and puts them back afterwards, so the game does the rest itself. Found by the shape of the code on Europe 1.00, Asia 1.00 and 2.01, Europe 2.11 and 2.17.
- Checked here: on the menu's car screen and at a Photo Travel location the game makes this call for every frame (logged 600 at a time), never the one v0.1.183 used, and the level-of-detail number it leaves is the game's times the setting (0.5 at 50 %, 0.1 at 10 %); with every new switch on, both scenes draw as before. Not tried: a race. Those two scenes have no models with simpler forms and no sun shadow, so none of these rows has been seen changing a picture, and nothing is measured.

🏷️ Released as **v0.1.184**

🐢 **For slow PCs, part 3: one Detail setting, from Original down to 1999**
- **Detail** (launcher > Detail, F1 menu > Performance, `GT5_DETAIL`) is one list that sets the other rows for you: **Original**, **Lighter**, **Light**, **Very light**, **1999**. Each step gives up more of the picture for speed. Change any of its rows by hand and the list says **Custom**; pick **Original** and they all go back.

  | Step | Car detail | Track detail | Shadows | Cars in reflections | Car shadows | Speed | Resolution | Textures | Old-console picture |
  |---|---|---|---|---|---|---|---|---|---|
  | Lighter (`lighter`) | 50 % | | Standard | | | | | | |
  | Light (`light`) | 50 % | 50 % | Standard | off | | | | | |
  | Very light (`vlight`) | 35 % | 35 % | Standard | off | off | 30 fps game | 720p | half size | |
  | 1999 (`1999`) | 10 % | 10 % | Standard | off | off | 30 fps game | 240p | quarter size, sharp pixels | 240 lines |

- An empty box means the step leaves that row as you had it: a 4K Resolution or your own anti-aliasing stays through Lighter and Light. The parts that need a new start (Resolution, textures, the 30 fps game) say so in the F1 menu.
- The list only writes the same settings you can set one by one; in `settings.bat` a step is the rows above plus `GT5_DETAIL` naming it.
- Checked here: every step, a change by hand and the way back to Original in the launcher's own window off screen (the settings each step left were read back and match the table); a hidden start with the Light step's settings, where the game reported car detail, track detail and the reflection pass as set. Not tried: a race at any step, so how each step looks on a track and how much it saves are not measured; the F1 menu's Detail row was built but not operated.

🏷️ Released as **v0.1.183**

🐢 **For slow PCs, part 2: a Detail page in the launcher, track detail, resolutions down to 240p, smaller and unfiltered textures**
- The launcher has a new page, **Detail**, with everything a slow PC can leave out in one place: Car detail, Track detail, Cars cast no shadows, No cars in reflections, Texture detail and Texture filtering. Each is also in the F1 menu and in `GT5\settings.bat`; nothing changes until you pick something.
- **Track detail** (`PS3_WORLD_DETAIL`, 10 to 400, F1 menu > Performance): the same percentage as Car detail, for the track's own objects: at 50 % they switch to their simpler models at half the distance. Works at once, with either renderer. The cars keep their own percentage. It is found by the shape of the game's code, on Europe 1.00, Asia 1.00 and 2.01, Europe 2.11 and 2.17; menu and photo scenes are left alone.
- **Resolution** now goes down: 540p, 480p, 360p and 240p (launcher > Display, F1 menu > Display, `LD_RES_TARGET`). The 3D picture is drawn that small and stretched to the window; the least is a quarter of the game's mode (270 lines in the 1080p mode). For slow graphics chips, and with **Old-console picture** for the look.
- **Texture detail** (`LD_TEX_DETAIL=half`, `quarter` or `eighth`) reads the textures of cars and tracks one, two or three sizes down, and **Texture filtering: Sharp pixels** (`LD_TEX_FILTER=sharp`) reads them unsmoothed, as a 1990s console did. Both renderers; from the next start. Textures without smaller sizes (most of the HUD and the menus) stay as they are.
- Checked here: the track's call is found in all five game files by a script that does the same search, and at start-up of the 1.00 game ("slot 9 of the track's environment interface"); hidden starts with a 360-line and a 270-line picture and with quarter-size unfiltered textures; the launcher page in English and German, off screen. Not tried: a race, so Track detail has never been seen working on a track, nor how much any of this saves.

🏷️ Released as **v0.1.182**

🐢 **For slow PCs: cars out of the shadow and reflection passes, car detail down to 10 %, and an old-console picture**
- Two new switches on the F1 menu's Performance page, under Car detail: **Cars cast no shadows** (`PS3_CAR_NO_SHADOW=1`) and **No cars in reflections** (`PS3_CAR_NO_REFLECT=1`). Each leaves the cars out of one of the game's passes, so the processor has less to set up and cull per car. The track's own shadows and the track in a car's paint stay. Both work at once, during a race too.
- **Car detail** now goes down to 20 % and 10 % (`PS3_CAR_DETAIL`, was 25 at the lowest): cars take their simplest models almost at once.
- **Old-console picture** (Display page of the F1 menu, launcher > Display > Colours, `GT5_LOOK_PIXELS` = `480`, `360`, `240` or `144`): the finished picture in big square pixels with fewer colours and a dither pattern, like a late-1990s console. It is only a look, drawn by the colour pass: the game does not run faster with it. DirectX 12, not with frame generation.
- These are the first pieces of a larger "how light do you want it" setting; the rest follows.
- Checked here: the old-console arithmetic against a reference on the graphics card and on Windows' software renderer, and one hidden start of the 1.00 game with everything on: the log names both passes as left out and car detail at 10 %, and the logo screen shows in 240-line blocks. Not tried: a race, so how much the two switches save and how the cars look without their shadows is for players to tell.

🏷️ Released as **v0.1.181**

🎮 **The game on your Discord profile (Rich Presence)**
- With the Application ID of a Discord application of your own in launcher > **Game** > **Discord application ID** (`GT5_DISCORD_APP` in `GT5\settings.bat`), your Discord profile shows the game and the time played, and while you drive "On track" with the lap and your position. Making the application takes a minute and costs nothing: [README](README.md#discord). The port has no application of its own yet, which is why the box starts empty.
- Off unless the box is filled: nothing of it runs then. On, the port talks only to the Discord program on the same PC, over Discord's own local pipe, and Discord's Activity Privacy setting still decides who sees it. Windows only for now.
- It switches the reading of the car's data on, as the pedal display does. The activity is sent when it changes, at most every 15 seconds; with Discord closed the port looks for it again every 15 seconds.
- Checked here: the whole exchange against a stand-in for Discord on a pipe of its own (greeting, activity, ping, quick changes held back to one message, Discord restarting, an ID Discord turns down), and one hidden start of the 1.00 game against that stand-in: it greeted, sent the activity and closed the pipe when the game ended. Not tried: the real Discord, a race.

🏷️ Released as **v0.1.180**

💰 **Credits and levels: a small save editor**
- Launcher > **Mods** > **Save backups** > **Credits and levels...** shows the credits and the A-Spec and B-Spec levels in your save and changes them, with the game closed: credits up to 20,000,000, levels 0 to 40. In all six languages. [README](README.md#save-edit).
- The whole save is backed up first, so **Restore a backup...** undoes it. With a higher level the game tells you, level by level, what it opens the next time you go into GT Mode, with its own messages.
- Without the launcher: `GT5\scripts\save_edit.py` (`show`, `set --credits N --aspec-level N --bspec-level N`, also `--aspec-exp` and `--bspec-exp`). Its first lines say how the save file is laid out, for anyone who wants to take it further: cars, paint and event results can't be changed yet.
- Only the numbers themselves are written, in place, so the file keeps its size; a save the tool can't follow to its last byte is left alone.
- Checked here: the script and the window on copies of a Europe 1.00 save and of a 2.11 save (which has a second copy; both are written). On 1.00 the new credits and levels showed in GT Mode and the game ran its own level messages (menus only). Not tried: a race or earning experience after a level change, a 2.11 save in the game after an edit, a real install's window.

🏷️ Released as **v0.1.179**

📸 **A screenshot key: F8**
- **F8** saves the picture as a PNG in the folder named `screenshots` beside the game, named by date and time; nothing is overwritten, and a few words in the corner say that it was saved. The file is the finished picture at the size of the window's picture (a 4K window gives a 4K file), with the colour look if one is on, and without the port's own menu and notices. With **F7** (HUD off) and the free camera (**F6**) it gives clean shots at the window's full size.
- `set "GT5_SHOT_KEY=F9"` in `GT5\settings.bat` picks another key (`none`: no key), `GT5_SHOT_DIR` another folder. A key you drive with is never taken. [README](README.md#screenshots).
- The frame only pays for one copy of the picture: reading it back and writing the file happen on a thread of their own.
- DirectX 12 only for now, and not while frame generation is on (its presenter never hands the window's picture over): there a notice says that no screenshot was taken.
- Checked here: the copy and the writer on their own (a graphics card and the software renderer): pictures from 64x64 to 3840x2160 in both colour orders came back pixel for pixel from the PNG, three shots in one second got three names, a folder that can't be made was reported, and Direct3D's debug layer had nothing to say. In two hidden starts of the game, pictures of the top menu were taken and looked at: by a test switch, by an F8 key message sent to the hidden window, and with the black-and-white look on. Not tried: a real keyboard with the game in front, a race, a window above 720p in the game, the notice in the corner.

🏷️ Released as **v0.1.178**

📦 **Mods' files: a switch for the files the game streams (experimental)**
- A mod's `files` folder (v0.1.176) only reached the files the game loads whole. With `set "GT5_MODS_STREAM=1"` in `GT5\settings.bat` it also reaches the ones the game opens and reads piece by piece: its scripts, the menus' packs, and in the same way car and track models, textures, sounds, music and movies. At the start the port sets the mods' files out in a `gt5mods` folder inside the game's data folder on the PC (links, which take no room; copies when the mods are on another drive), and the game is sent there when it looks up a path a mod has. Off unless you add the line; the game's own files never change.
- For mod makers: `GT5_MODS_FETCH=<path>;<path>` beside `GT5_MODS_DUMP=1` has the game load the named files once at the start, so the dump has originals of files it never loads whole. `GT5_MODS_LOG=2` lists every path the game looks up, which is how to find a file's path. [MODDING.md](MODDING.md#3-game-code-mods-gt5mods) (section 3, **Files**) has the details.
- Fixed: `GT5_MODS_DUMP=1` no longer writes files during the port's own shader preparation pass.
- Europe 1.00 and 2.11, as with the rest of the `files` folder.
- Checked here: hidden starts of the 1.00 game. The path list showed 176 paths at the start, 80 of them never loaded whole. The fetch wrote two scripts and a menu pack to the dump and reported a made-up path as missing. A test mod with those three files, a car table, a font list and a picture: the game was sent to the mod's copy of each of the three and started as before, and with whole-file loading switched off for the test the table and the picture came back through the game's own reader byte for byte the mod's files. Not tried: a model, texture, sound, music or movie file, a changed script, anything past the start of the game, 2.11, Linux.

🏷️ Released as **v0.1.177**

🏆 **Event changes: prize money, experience and race length**
- Launcher > **Mods** > **Events...**: three boxes for every event of the career at once (A-Spec, B-Spec and the special events): **Prize money**, **Experience** and **Laps**. `x2` doubles, a number sets, `+1` adds, an empty box keeps the game's own. It is saved as a mod (**Event changes** on the Mods page), so a tick turns it off and every event is as it always was.
- By hand, a mod's new `"events"` part does the same and more: `"*": {"prize": "x2"}` for every event, or one event file such as `"aspec_race/r101": {"prize": 50000}`, and any other number an event file holds (opponent skill, penalty level and so on). Such a mod is only a `mod.json`, so **Share...** and **Install a mod (.zip)...** carry it whole. [MODDING.md](MODDING.md#3-game-code-mods-gt5mods) (section 3, **Events**) has the rules.
- The game's files don't change and nothing is built: the numbers are changed as the game loads an event's file, from the next start. `GT5_EVENTS_LOG=1` writes a line for each event file changed.
- Europe 1.00 and 2.11 for now, as with the `files` folder it builds on.
- Checked here: the real code on its own against all 220 event files of the 1.00 game with several sets of changes: 11,678 numbers came out as asked, nothing else in a file changed, and each file was still valid XML of the same size. The launcher window was drawn and saved off screen, and the game started with the mod on. Not tried: an event in the game (the event files are loaded when you open one, which was not done here), and 2.11.

🏷️ Released as **v0.1.176**

📁 **Mods can bring their own copy of a file of the game**
- A mod in `GT5\mods` can now have a `files` folder. A file in it, under the path the game knows it by (for example `files\specdb\GT5_JP3009\GENERIC_CAR.dbt`), is handed to the game whenever the game loads the file of that path. With the mod off the game reads its own file again; the game's files on disk never change and nothing is built. This is what career, car-database, text and font mods need.
- It covers the files the game loads whole: the car database, the game's texts, XML and text lists, fonts, the menus' sound banks, scripts, event and course data. Not yet: car and track models, textures, car sounds, music and movies, which the game streams.
- For mod makers: `set "GT5_MODS_DUMP=1"` in `GT5\settings.bat` writes every file the game loads this way, unpacked, to `GT5\mods_dump` as you play, so you have the originals to start from. `GT5_MODS_LOG=1` lists each mod file as the game takes it. [MODDING.md](MODDING.md#3-game-code-mods-gt5mods) (section 3, **Files**) has the rules.
- The launcher's **Mods** page shows such a mod with its tick like any other. **Share...** and **Install a mod (.zip)...** leave a `files` folder out: its folder is copied into `GT5\mods` by hand. In LAN play and online parties a player with such a mod on has `-mod` at the end of their name, as with car stats.
- Europe 1.00 and 2.11 for now; on another release the game reads its own files.
- Checked here: hidden starts of the 1.00 game. The dump wrote 96 files, and the 55 car database tables among them are byte for byte the ones read another way. A test mod's car table, a text file two bytes longer and a changed font list were taken by the game, which started as before and loaded other fonts as the changed list said; a packed file, an empty one and one outside the game's volume were left out with a line in the log. Not tried: 2.11 (its two functions are matched by their code only), a changed file in a race or an event, a file the game loads into room it set aside beforehand, Linux.

🏷️ Released as **v0.1.175**

🏎️ **Car stats: one line for every car**
- In the **Car stats** window (launcher > **Mods**) the car `*` stands for every car, and in a mod's `"cars"` part it is the label `"*"`. So `"*": {"price": "x0.5"}` halves every price at the dealers, and `"*": {"weight": "x0.9"}` makes every car a tenth lighter. A car with a line of its own keeps its own number for the fields it sets and still gets the rest.
- Checked here: the real code on its own against the 1.00 game's car database: the line reached 1085 of the game's cars, the three cars with their own number kept it, 24 rows compared byte for byte. Not tried: in the game.

🏷️ Released as **v0.1.174**

🏎️ **Car stats: rev limit, drag, weight split and price, and power on every car**
- The **Car stats** window (launcher > **Mods**) has four more boxes: **Rev limit (rpm)**, **Drag (Cd)**, **Front weight (%)** (the share of the weight on the front wheels) and **Price (Cr.)**. In a mod's `"cars"` part they are `rev_limit`, `drag`, `front_weight` and `price`. Like weight, power and torque they act on every copy of the car, yours and the computer's, and are gone when the mod is off.
- Fixed: `power` and `torque` did nothing on 119 cars: the ones whose engine has a longer torque curve than the code allowed for (458 Italia, 430 Scuderia, 599, 787B, the later NSXs, 370Z and more) and seven old cars (2CV, Kübelwagen, Schwimmwagen, Samba Bus and others), and on the race cars that show no power or torque figure (the F2007, several LM and touring cars). Every car takes them now; where the game shows no figure, the number is worked out from the torque curve.
- The rev limit can't go above where the car's torque curve ends, the front weight stays between 20 and 80, and the log says what each change became (`logs\play.err`, `[carstats] ...`).
- The window now keeps what else a car has in the mod.json (columns written by hand) when it saves. Before, saving dropped them.
- MODDING.md lists more columns found in the game's code (gear ratios, final drive, 4WD split, downforce, brakes, centre of gravity), with a warning for the ones the game copies into your save.
- Checked here: the real code on its own, outside the game, against the 1.00 game's car database: 21 rows of 7 cars, every byte compared with the same arithmetic done separately, also when the game hands the same row out again; the window drawn and saved off screen. Not tried: a changed car in the game. Whether the limiter, the drag and the weight split drive as the numbers say, and whether the dealer shows the new price, is for players to say. The four new fields were read from the 1.00 game's code, and the 2.11 code reads the same places; a game whose database has another row layout is left as it is.

🏷️ Released as **v0.1.173**

🎵 **Your own music, and Photo Mode's export**
- **Your own music.** On a PS3, GT5 could play songs from the console's music library in races and menus. The port now gives it a folder of your files: launcher, **Game**, **Sound**, **Play my own music in the game**, put files in the `music` folder beside the game (**Open the music folder**) or name another in **Music folder**, then choose your own music in the game's options where it offers it. Name order or **Shuffle the music**; MP3, M4A/AAC, FLAC, OGG, Opus, WAV, WMA and most other kinds; surround files are mixed down to stereo. Off unless switched on: the game is then told there is no music, as before.
- **Photo Mode's export** saves the picture as a file in the `photos` folder beside the game (or **Photos folder**), named by date and time, never over an existing file. Before, the PS3 function it starts with was not answered, so every export was refused.
- **The game's own "export replay as a video"** used the PS3's recorder, which the port does not have: the request was answered "yes" and then never finished. It is now told at once that it failed. To record a replay, record the window (OBS, Xbox Game Bar).
- avformat-63.dll (from the FFmpeg package setup already downloads) now sits next to gt5.exe: it reads the music files.
- Checked here: the music and photo code on its own, outside the game, 20 test runs: about thirty kinds of file decoded and compared with what they should contain (pitch within 1 part in a million, level exact on lossless files, no seams between chunks), order, shuffle, skip and repeat, damaged and unreadable files, 3000 files, long and non-English folder names, two threads at once; photos by name, type and never-overwrite. The game builds and starts. Not tried: any of the three in the game itself. Which menu of the game offers your own music was read from its code, not seen; a OneDrive folder that isn't downloaded, a network share and a slow USB drive can stall the music; Linux needs libavformat's development files (setup.sh adds them on Debian and Ubuntu).

🏷️ Released as **v0.1.172**

🎨 **Colour looks**
- New on the launcher's **Display** page under **Colours**, and at the end of the Display page of the F1 menu: **Colour look** (Vivid, Warm, Cool, Soft, Black and white) and four numbers that work on top of it or on their own: **Colour strength**, **Contrast**, **Brightness** and **Warmth**. Off until you pick something; in the F1 menu a change shows at once.
- It is one pass over the finished picture: the game's HUD and menus change with it, the F1 menu does not, and Photo Mode's saved pictures keep the game's own colours. DirectX 12 only (the launcher greys the rows with Vulkan), and not together with frame generation.
- Checked here: the pass on its own, on this PC's graphics card and on Windows' software renderer, against the same arithmetic done by hand: with nothing chosen the picture comes back unchanged to the last bit, every look and the ends of the four numbers match within 1/255, also after the window changes size, with no complaint from Direct3D's checking layer. The game builds, and one short start with a look set ran with it on. Not tried: a race or any other look at the real picture with it on, so tell us if a look is too strong or too weak.

🏷️ Released as **v0.1.171**

📡 **Car data for other programs, a pedal display and a lap time difference**
- GT5 never had a telemetry feed (GT6 and later do). The port now reads the player's car from the game while you drive: revs, speed, gear, pedals, steering, sideways acceleration, the shift light, fuel, and in a race the lap, lap times and position. Three options use it, all off by default; with all three off nothing is read. Launcher, **Game**, **In a race**, or the Game page of the F1 menu.
- **Send car data to other programs**: over UDP for dashboards, rev lights and bass shakers, in the DiRT Rally format (port 20777; in SimHub pick DiRT Rally 2.0) or Live for Speed's OutGauge format (port 4444). To this PC unless **Send it to** names another address on your network. The game keeps no plain numbers for the car's place on the track, tyres, suspension or wheel speeds, so those are zero. `GT5_TELEMETRY=dirt` / `outgauge` and `GT5_TELEMETRY_ADDR` in settings.bat.
- **Show pedals and steering**: bottom right, the steering above, the brake to the left and the accelerator to the right.
- **Show lap time difference**: top centre, this lap against your best whole lap of this drive at the same place on the track, from the lap after your first whole lap. Green ahead, amber behind.
- Both displays are drawn by the port (Windows, DirectX 12 and Vulkan), go away with the HUD (F7), and show only while you drive yourself: not in replays or B-Spec. Lap times and position are not read on the Asian 2.01 game, so the difference isn't there.
- Checked here: where every number is kept was read from the game's code for Europe and Asia 1.00, 2.11, Europe 2.17 and Asia 2.01, and the port checks the same at each start before it uses any of it; the lap time difference, the steering direction and both UDP packets were run in a small stand-alone program (the packets over this PC's own network); the game builds. Not tried: in a race, with SimHub or any device. The units of boost, oil pressure and fuel are the game's own and unconfirmed. Please report what your dashboard shows, and whether the steering bar goes the right way with a wheel.

🏷️ Released as **v0.1.170**

🎥 **Camera presets**
- Launcher, **Game**, **Camera**: a **Camera preset** list applies a set of the camera settings at once. Four starting points come with it (a narrow steady view for a steering wheel, a wide view, a steady view, look into turns for a controller), each only a combination of the settings below it, so change anything afterwards.
- Type a name and press **Save** to keep your settings as a preset of your own; **Remove** deletes one of yours. They are kept in `GT5\camera_presets.txt`, which can be passed on.
- Launcher only: the game is not rebuilt. Checked here: the page's layout off screen, and picking, saving and removing presets driven by a script in the real window (a preset file with a broken line and junk in a value included). The four starting points are judgement calls, not measured: say if another set would serve better.

🏷️ Released as **v0.1.169**

🎬 **Hide the HUD (F7)**
- **F7** switches off everything the game draws over its 3D picture, and F7 again brings it back: for videos and screenshots, and with the free camera (F6) for clean replay shots. Also a row on the F1 menu's Game page. DirectX 12 and Vulkan.
- The game's own menus over a race or replay go too while it is hidden, so bring the HUD back before you pause. Screens without a 3D picture (menus, movies) are drawn as always. Never saved: the HUD is back at the next start.
- `GT5_HUD_KEY` in settings.bat names another key (`none`: no key). A key you drive with (the Keyboard page) is never taken.
- Checked here: the game builds; the rule is the same line between 3D picture and HUD that frame generation and DLSS already use. Not tried: in a race or replay, on either renderer. If something that belongs to the 3D picture disappears with the HUD, or part of the HUD stays, please report it with the view you were in.

🏷️ Released as **v0.1.168**

🏆 **Trophies**
- The game was already recording its trophies as you play; now you can see them. The launcher's **Play** page says how many you have ("Trophies: 6 of 59") and **Trophies...** lists all of them with their pictures, grades and the day you earned each. Hidden ones stay hidden until earned. Names and pictures come from your own disc, in the launcher's language where the disc has it.
- Earning one in the game shows **Trophy earned** and its name in the top right corner for a few seconds, in the game's language (`GT5_NOTICES=0` switches the corner notices off).
- The platinum is now given with the last of the other trophies, as on the console. Before, it was never given.
- They stay on this PC (`GT5\gamedata\trophies`); nothing is sent to PlayStation Network.
- The wheel's corner notices ("Wheel not found" and its kind) now follow the menu's language too.
- Checked here: the launcher's list against a real trophy file, looked at off screen; the notice text and the platinum with the runtime's trophy code run by itself against the disc's file (English, French, German, Japanese falling back to English); the game builds. Not tried: earning a trophy in a running game, so the corner notice has not been seen on the picture yet.

🏷️ Released as **v0.1.167**

🎧 **Head tracking in the cockpit view**
- Your own head now turns and moves the driver's: OpenTrack (a webcam, TrackIR, a phone app through it) or anything else that sends OpenTrack's "UDP over network" data. Launcher, **Game**, **Camera**, **Head tracking**, or the Game page of the F1 menu; `PS3_HEADTRACK=1` in settings.bat. Off by default, and then nothing listens.
- Set OpenTrack's output to UDP over network, address 127.0.0.1, port 4242. **On: from the network too** (`PS3_HEADTRACK=2`) also takes a phone app that sends straight to this PC; Windows asks once whether the game may use the network. `PS3_HEADTRACK_PORT` picks another port.
- The view turns left and right, up and down, tilts, and moves with your head (up to 50 cm each way), after the game's own head movement and the other Camera settings. When the tracker stops or loses you, the view eases back to straight ahead in under a second. Directions and how far the view turns are set in OpenTrack (Invert and Mapping). [README: Head tracking](README.md#head-tracking).
- Checked here: the listener on its own with a made-up tracker (data arrives, eases in, holds, eases out; broken data is ignored), and the game builds with it. Not tried: a real tracker, or the view in a race. Players test this one: say how it does with your tracker.

🏷️ Released as **v0.1.166**

🎞️ **Even frame spacing with vertical sync off (JohnnyGusta)**
- The game drew 60 frames a second, but each frame went to the screen the moment it was done, and frames finish a slightly different time after each beat: they reached the screen 14 to 19 ms apart, which feels choppy even with the counter at 60. A frame cap of 59 in the graphics driver hid it by holding every frame. Now a frame that is ready early waits for its place on an even 60 (or 30) a second grid, about 1 ms on average; a late frame is shown at once and the grid follows it.
- On with vertical sync off, and with vertical sync on a screen of 90 Hz or more (a variable-refresh screen shows each frame when it arrives there too). Not with frame generation, which spaces its own frames. Direct3D 12 only for now.
- Not tried in a race here: players test this one. `LD_PRESENT_PACE=0` in settings.bat turns it off; `2` also uses it with vertical sync on a slower screen. A `[pace]` line in the log every 5 seconds says how many frames waited and how evenly they went out.

🐧 **Linux: the native SPU code (pull request #79 by zarif98)**
- Linux builds now get the native SPU code and the direct-branch copies of the SPU jobs that Windows builds already had. Before, Linux built every SPU job from the plain converted code. On a Steam Deck (North America 1.00, Arcade car select) zarif98 measured the frame time going from 64 ms to 17 ms, with the geometry job w018CAD00 going from 37 % to 10 % of the processor profile.
- The natives tied to one exact converted file (sound mixer, reverb, EQ and two geometry jobs) still run as converted code on Linux for now: their checks compare Windows line endings. Added `-fdeclspec` for the native files on Linux. The Windows build is unchanged (same compiled code).
- Not built here: Linux players test this one.

🏷️ Released as **v0.1.165**

🧩 **Mods: install one from a zip, share yours, and save backups**
- **Install a mod (.zip)...** on the launcher's **Mods** page takes a mod someone shared (a zip with a `mod.json`: a game-code, data or car-stats mod) and puts it in `GT5\mods`. It is checked against your copy of the game first. Only the `mod.json`, text files and a preview picture are taken out of the zip, and nothing in it is run. A mod with a mistake that would stop the game being built is refused, with the reason.
- **Share...** beside each mod saves it as such a zip. The **Car stats** window's mod can be shared this way too: your car changes as one file for a friend.
- Under a mod's name the page now says when it can't work as it is: made for another version of the game, not built into the game yet, or changing the same place as another mod. A mod's own description, author and version show there too.
- **Save backups**: **Back up the save now** writes the whole save (progress, garage, replays, ghosts, Course Maker tracks) as one zip in `GT5\save_backups`, also while the game runs. **Restore a backup...** puts one back with the game closed, after backing up the save as it is, so a restore can be undone. A backup is made by itself before the Master Mod or another mod for the game's files is installed or removed.
- Without the launcher: `GT5\scripts\mod_tool.py` (`status`, `check`, `install`, `export`) and `GT5\scripts\save_backup.py` (`backup`, `list`, `restore`). [MODDING.md](MODDING.md) says what a mod zip holds, and has a new list of mods players ask for that nobody has made yet.
- In every launcher language.
- Checked here: the tools on made-up mods (a good data, code and car mod, a mod for another version, one with a wrong instruction, a zip with a program in it, a zip that isn't a mod) and on a copy of a real save (backup, change, restore: every file back as it was, the game's own data untouched); the launcher's page on screen in English, German and French, and its install, replace and backup steps run with a test program. Not tried: a shared mod in a running game (the mod formats themselves are unchanged), the Share and Restore buttons' file windows, a restore followed by a start of the game, Linux.

🏷️ Released as **v0.1.164**

🌐 **Online parties: a new party key after a kick**
- When the host kicks a player, the party gets a new key, so the removed player's game can't keep sending to the others. It only happens when everyone left in the party has this version; a party with an older version keeps its key as before. Nobody notices the change: the switch takes well under a second.

🏷️ Released as **v0.1.163**

🏁 **Real circuits: what a full lap showed**
- A test driver that steers drove two full laps of Silverstone built in GT5 Course Maker: both laps counted, the race ended normally, and the guardrails and boards along the circuit sit on the new road's edges.
- **Yas Marina is taken out for now**: the game doesn't finish loading it. If you added it, delete that track in the game's My Tracks.
- The computer cars don't get round the real circuits yet (on Silverstone they stopped partway round), so race them on your own or in Time Trial.
- On a point-to-point track the finish line counts as a lap, so the race doesn't end there yet.

🏷️ Released as **v0.1.162**

🌐 **Online parties: Kick, and plain reasons**
- The host can remove a player with the **Kick** button on their row (or a right-click), after a plain question. A removed player can't rejoin that party for 30 minutes.
- A removed player reads "The host removed you from the party", and when a party ends the others read "This party was closed" instead of a bare "gone".
- When the lobby relay says no, the page says why and when it works again. Refusals when opening or joining a party are shown in plain words in every launcher language.
- The lobby now has limits against misuse (how many parties and seats one address can take, password tries, relay traffic, with a daily share per party), and the ghost-code service checks every upload. Those are on the servers and needed no update.

🗺️ **GT5 Course Maker: easier to use**
- A start card shows the ways to begin (open a track from the game, a real circuit, or the preview) and your recent tracks; **Help > Get started** shows it again. Track files dropped on the window open.
- **Help** (F1) lists the keys and mouse actions. Open from game works with the arrow keys and Enter.
- Plain words: weather is Unspecified, Sunny, Wet or Snow, the length setting is "Length range", and the status bar shows the road's length.
- Sharp on screens with 125 % or 150 % Windows scaling, and long German and Portuguese texts are no longer cut off. Small windows fit better.
- A track saved into the game no longer asks to be saved again when you close.

🏷️ Released as **v0.1.161**

🏁 **Real circuits in GT5 Course Maker**
- **File > New from a real circuit...** builds a real-world circuit from other Gran Turismo games onto a track you made in the game's own Course Maker: Autopolis, Barcelona-Catalunya, Circuit Gilles Villeneuve, Mount Panorama, Red Bull Ring, Road Atlanta, Silverstone, Willow Springs (Big Willow) and Yas Marina. Save it to the game as a new track and race it from Arcade > My Tracks.
- The shapes come from OpenStreetMap (map data © OpenStreetMap contributors, ODbL) and the heights from public elevation data; nothing comes from any Gran Turismo game. Lengths are within about 1 % of the real ones.
- The new track keeps your track's scenery and its start and pit area exactly as the game made them, because the game places the grid, gantry and pits there in one piece. The circuit's straightest stretch runs through that area, so on some circuits the start line is on a different straight from the real one. Circuit Gilles Villeneuve and Yas Marina are flat.
- Circuits without a straight long enough for that area (Laguna Seca, Brands Hatch, Interlagos, Watkins Glen and others) are not included.
- Also from the command line: `course_tracks.py circuits` and `course_tracks.py circuit <name> <slot>`.
- Checked here: Silverstone built on a track made in the game showed in My Tracks with its own map, and the race loaded with the grid, gantry and pits in place.

🗺️ **GT5 Course Maker: start line, start area, maps**
- The start and pit stretch (about the first 800 m) can't be moved any more; it is shown hatched. The game keeps its guardrails, tents and pits where they were, so moving the road there put a guardrail in the lane.
- New tracks have the start gantry, the timing line and the map's start mark in the same place (they were about 150 m apart).
- Point-to-point tracks can be saved now. They need their start at least 250 m in and their finish at least 200 m before the end, and they are marked experimental: the race still shows "Lap 1/2" and the finish line hasn't been tried.
- Saving a reshaped track redraws its map and its picture in My Tracks, so they show the new shape.
- New tracks get a scenery that matches the look you picked, and the editor opens only once at a time.
- On update 2.11 with the Master Mod, the editor and the track tools name the extra Course Maker themes the mod opens.

🧩 **Tracks and ghost laps: safer to change**
- One program at a time writes to a save, and a write that fails puts everything back. Only the newest 10 backups of the track list are kept.
- Damaged shared files get a plain message, and long titles or wrong-size pictures in a shared track are fixed when it is added.
- The Ghosts window has **Remove...**, refuses a ghost from a course your game doesn't have, and finds the code in a pasted Discord message.
- On update 2.11: an added track gets the weather and time settings 2.11 keeps for each track, and an added ghost gets the replay-list value 2.11 adds. Car stats mods work on 2.11 (checked on EU 2.11 with the Master Mod).

🌐 **Online parties**
- The lobby's relay now runs one relay per party, close to its players: about 50 ms each way from the test PC instead of 79, and players in Asia no longer go through a relay in America. This needed no update and has been live since this morning.
- A party with no name, opened with your name hidden, is called "Online party" instead of "<your name>'s party".
- The launcher no longer misses that a party has closed, and the party list stops waiting after 8 seconds when the lobby doesn't answer.

🏷️ Released as **v0.1.160**

🗺️ **GT5 Course Maker: a track editor**
- Launcher > **Mods** > **Course Maker...** opens a separate program. Open one of your Course Maker tracks from the game and you see its real road, its sections, an elevation strip and its numbers (length, corners, longest straight, height difference).
- Reshape the road: pull it, smooth it, raise or lower it on the elevation strip, with undo. A new track starts as a preview from the settings and becomes a road you can shape.
- **Save to game** replaces a track (the old one is kept as a backup) or adds a new one. It checks the road against the game's rules first, and won't save while the game runs.
- Good to know: a reshaped track keeps its shape unless you edit it again in the game's own Course Maker, which builds it anew from the settings. Buildings near the start and the pits stay where they were. The map picture in My Tracks keeps the original shape; the length and other numbers update.
- In every launcher language.
- Checked here on the European 1.00: an added track showed in Arcade > My Tracks and raced, and a road raised by 25 m on the main straight raced over the new hill.

🧩 **Mods page: Course Maker tracks, the Master Mod's Debug Cam, RPCS3's patch list**
- **Tracks...** lists your Course Maker tracks with their pictures. **Export** puts one in a zip to share; **Import** adds someone's zip as a new track in your game's list. Close the game first.
- With the Master Mod installed, a tick turns on its **Debug Cam add-on** (from the mod's own zip). Untick it and the mod's files are put back.
- The RPCS3 patches window has **Get RPCS3's GT5 patches**: it downloads RPCS3's patch list when you press it, then shows which patches fit your game.

👻 **Ghost laps to share** (off unless you tick it)
- Tick **Ghost sharing** on the Mods page, then **Ghosts...** lists your Time Trial ghosts. **Share this ghost** gives a 6-letter code and a line to paste in Discord; **Add the ghost** takes a code. In the game: Time Trial > Load Ghost Replay.
- Only between the same game version (1.xx or 2.xx). A code lasts 90 days after its last share. A shared lap holds the lap, the driver name, the game version and when it was saved.
- Checked here: a ghost added by code showed in Load Ghost Replay and loaded.

🏁 **Online parties: a live list, private parties, and a relay when players can't connect**
- The Online parties page keeps the list of open parties up to date by itself: who's in each, players, game version, region. Join from the list.
- Open a party as **Public** (listed) or **Private** (joined by code only). Untick **Show my name in public lists** to show as "Hidden driver".
- Two players whose connection can't go straight through now play through the lobby's relay after about 10 seconds, instead of waiting on "connecting". Each player shows as connected, through another player, or through the lobby relay, and if nothing works there's a plain message after about half a minute.
- The Discord server has an **open-lobbies** channel listing the open public parties, updated every minute.
- Checked here: all of it on one PC against the live lobby. Not tried yet: the relay between two real PCs with the game.

## 3 Dec 2026

🏷️ Released as **v0.1.159**

🔧 **A Car stats window in the launcher**
- Launcher > **Mods** > **Car stats...**: pick a car from your game's list, type a new weight, power or torque (a number, `x1.5` or `+20`), and **Save**. It writes the car-stats mod for you, shown on the Mods page with a tick like any other mod.
- The list of cars comes from your own game: the first time, save with no cars and start the game once, and the list is there.
- In every launcher language.
- Checked here: the window and the Mods page on screen; a start with an empty car-stats mod wrote the list of 1,088 cars, and a race looked as before (picture check).

🏷️ Released as **v0.1.158**

🏎️ **Car-stats mods: a car's weight, power and torque**
- A mod in `GT5\mods` can change cars' numbers with a `"cars"` part, by the game's car label: `weight` (kg), `power` (PS) and `torque` (kgfm), set to a number, multiplied (`"x1.5"`) or added to (`"+20"`). Power and torque scale the engine's whole torque curve. Any other column of the game's car database can be named by its table and place in the row. [MODDING.md](MODDING.md) has an example.
- The game's files don't change and nothing is built: the numbers change as the game reads them, from the next start. With the mod off the car is as it always was.
- After a start with such a mod on, `GT5\mods\car_labels.txt` lists every car label of your game.
- In LAN play and online parties, a player with a car-stats mod on has `-mod` at the end of their name, so the others can see it. The launcher's Mods page says so next to such a mod.
- Checked here: on the European 1.00, the game's car database read when the game first reads a car (63 tables, a third of a second), and a test mod's changes to the Fiat 500 F '68 written as the game read it (520 to 777 kg, 18 to 36 PS), and the car screen showing 35 BHP, 6.20 kgfm and 777 kg; with no mod on, a race looks as before (picture check). Not tried yet: the European 2.11.

🏷️ Released as **v0.1.157**

🧩 **A Mods page in the launcher, with RPCS3's community patches**
- The launcher has a new **Mods** page with the ways a player mods the game in one place: the mods in `GT5\mods` with a tick each (and their settings), **Add patches from RPCS3**, the GT5 Master Mod and other mods for the game's files, and texture packs. The Master Mod is still under **Help** too. The page is in every launcher language.
- **Add patches from RPCS3** > **Get the newest list** fetches RPCS3's community patch list from rpcs3.net and shows the patches made for your copy of the game (release and update). The ones that can work in this port can be ticked, with their settings (Aspect Ratio's screen shape, for one); the rest are greyed with the reason, such as a patch that adds code of its own. On the European release with update 2.11 that is 9 of its 19 patches, on the European 1.00 2. The patches are their authors' work and stay on your PC.
- A patch that changes the game's data takes effect the next time you start the game. One that changes the game's code is built into it: the launcher offers **Build the game again** (about 10 minutes).
- Texture packs: each folder in `GT5\textures\replace` shows as a pack with a tick (an unticked pack waits in `GT5\textures\off`). **Install a texture pack** unpacks a pack's zip into a folder of its own, and **Save the game's textures** saves them for pack makers.
- For mod makers: a `mod.json` can have a `"data"` list of byte changes, written when the game loads and only where the original bytes match, with no rebuild. [MODDING.md](MODDING.md) has the details.
- Checked here: RPCS3's current list read against the European 1.00 and 2.11 executables, and Aspect Ratio made into a mod; a data mod written at a real start (the log says so); the Mods page and the RPCS3 window on screen; a race looks as before (picture check). Not tried yet: a code patch built in with **Build the game again**.

🏷️ Released as **v0.1.156**

🌍 **The launcher and the F1 menu in Spanish, Portuguese (Brazil), French, Italian and German**
- Both now come in English, Spanish, Portuguese (Brazil), French, Italian, German and Chinese, and start in your Windows language when it is one of these. **Launcher language** in the launcher (or **Menu language** in the F1 menu) picks another.
- Players with Chinese Windows now get the Chinese launcher without changing anything.
- The game's own text is unchanged: it follows **Game language** and comes from your disc.
- The translations are plain text files in `GT5/lang`, shared by the launcher and the menu. A text with no translation yet shows in English.

## 2 Dec 2026

🏷️ Released as **v0.1.155**

❓ **Online parties: a Help button with tips, and hover tips on each field**
- The **Online parties** page has a **Help** button that explains hosting, joining, what everyone needs, what the ping numbers mean and what to do when something does not work. Resting the mouse on a field or button shows a short tip.
- The Help window has **Ask on Discord** and **Save logs for a report** buttons.
- **Save logs for a report** now includes the party connection's log, with internet addresses left out.

🏷️ Released as **v0.1.154**

🌐 **Online parties, a test version you can turn on: LAN play over the internet** (thanks Desturno and 6.2Destroyer, who asked for internet play)
- Off unless you tick **Online parties (test version)** at the bottom of the launcher's **LAN play** page. That adds an **Online parties** page: the open parties, **Join** with a party's 6-character code (and its password if it has one), or **Open a party** with a name, 2 to 16 players, an optional password and a note. The same list is on [gt5-lobby.lack-age-im.workers.dev](https://gt5-lobby.lack-age-im.workers.dev).
- One player hosts the game's room, as in LAN play, and the race goes straight between the players' PCs: the list only brings you together. The new GT5Link.exe (built with the launcher) carries the game's LAN traffic between the party's PCs, encrypted with a key only the party's members get, with no VPN to install. A dropped connection reconnects by itself, and a PC that restarts gets its place in the party back within 2 minutes.
- In a party the page shows each player with their connection and ping, your ping to the host, and the highest and average ping with each player as the host; when another player would clearly be a better host, it says so. **Copy invite** copies a line with the code to paste in Discord. **Play** starts the game in the party; then Online Race > LAN Battle.
- Needs game update 2.11 with the Master Mod on every PC, as LAN play does. Windows may ask once whether GT5Link may use the network.
- Not tried yet: the game between two real PCs through it. Checked here: two and three links on one PC (data both ways, a 3-second dropout, a restart, leaving, a wrong code) and the launcher page (a party opened, a second player joining, the party's play.bat, the launcher closed and opened again, Leave).

🏷️ Released as **v0.1.153**

🎮 **Vibration: the log now shows what the game asks of the motors** (thanks daijingwen477-byte, [#69](https://github.com/MormonFTP-hub/gt5-recomp/issues/69))
- A player's Xbox One controller vibrates weakly, or stops partway through a race, on the Traditional Chinese version and normally on the European one, and the logs had nothing on vibration. Now, while the game asks for vibration, a `[rumble]` line every 5 seconds says how often it asked, the longest pause between two requests (after half a second without one the port stops the motors until the next), how strongly it asked the large motor to run and how often the small one, and whether the controller took it. Nothing about the vibration itself changes.
- Checked here: in a race the European 1.00 asks 60 times a second (never more than 78 ms apart), the large motor up to about 170 of 255; a race looks as before (picture check).

🏁 **LAN play: the README says the game closes when you create a room without a car** (thanks Desturno and 6.2Destroyer, who raced each other from Asia to the US over a VPN)

🏷️ Released as **v0.1.152**

👤 **With DLC installed, the game shows your player name again, not "PS3Player"** (thanks ToySbinotto, [#78](https://github.com/MormonFTP-hub/gt5-recomp/issues/78))
- When DLC is installed, the port signs the game in to a stand-in PSN account so the Downloadable Content screen works, and a signed-in GT5 shows the account's online name instead of the PS3 user name. That online name was always "PS3Player", so the launcher's **Player name** was replaced by it as soon as DLC went in. Now the online name is the Player name, in the characters an online name may have: 3 to 16 letters, digits, `-` and `_`, starting with a letter ("Toy Torpedo" shows as "ToyTorpedo"). A name that can't be written that way, such as one in Chinese characters, still shows as "PS3Player".
- Only the name changes. The console identity that saves can be tied to stays as it was, so saves load as before.
- Checked here: with the stand-in sign-in on and the Player name "Test Driver", the game's log shows its online name as "TestDriver"; a name with no letters an online name can use still gives "PS3Player" (unit test). A race on the new build looks as before (picture check).

🧩 **Adding DLSS or FSR: files missing after the download are fetched again** (thanks Matthieu)
- A player's DLSS download came back at the right release with a file missing, and the message said the SDK "isn't the expected release" while showing the same release number twice. Now the add script asks git once more for any missing files, and if some are still missing, the message names them. A different release still stops the add as before.
- Checked here: NVIDIA's SDK fetched the add script's way (all files there), then a DLL and the licence deleted: both came back on the retry. A file that can't come back is named in the message.

🏷️ Released as **v0.1.151**

🐧 **Steam Deck: setup says how to let the game set its thread priorities inside the distrobox** (thanks zarif98, [#77](https://github.com/MormonFTP-hub/gt5-recomp/pull/77))
- The game asks for a higher priority for its busiest threads and a lower one for housekeeping threads, as on Windows. Inside an unprivileged distrobox those requests were quietly refused, so every thread ran at normal priority. `setup.sh` now prints the one command that lets them take effect (`sudo setcap cap_sys_nice+ep` on the built game, run outside the container), only when it isn't set yet, and the README's Steam Deck section explains it. It is optional and has to be run again after each rebuild.
- Checked by zarif98 on a Steam Deck OLED: with it set, the game's threads get the priorities it asks for. Its effect on speed wasn't measured on its own, only together with the Steam Deck changes still waiting in [#44](https://github.com/MormonFTP-hub/gt5-recomp/pull/44).

🏷️ Released as **v0.1.150**

📦 **Installing a game update from a .pkg always ends with the right executable and a rebuild** (thanks daijingwen477-byte, [#69](https://github.com/MormonFTP-hub/gt5-recomp/issues/69))
- A package was taken for an update only when its file name said so (`...-A0201-V0100-...`). The disc's own `PS3_GAME\INSDIR\DATA000.PKG` (update 2.01 on the Asian 2013 discs) has no version in its name, so it went in as DLC: its data and executable were put in place, but the installer never said to run setup, and the game, still built for 1.00, ran 2.01's code to a black screen. Now what the install changed decides it: when a title's version or `GT5\input\EBOOT.elf` changes, the last line says to run setup, whatever the package is called.
- Installing a newer update on top of an older one (2.01, then 2.02 to 2.17) left the older update's executable in `GT5\input\EBOOT.elf`; only the disc's was ever replaced. The game was then built from 2.01 for 2.17's data and stopped 4 seconds after starting. Now an installed update's executable replaces the older update's too. One put there by hand (a mod's, for example) is still left alone unless an install changes the game's version.
- Checked on a test install of the European version: update 1.05 renamed to `DATA000.PKG` now ends with "Next: run setup" and 1.05's executable in place; 1.06 on top of it then swaps in 1.06's executable and asks for the rebuild again.

## 1 Dec 2026

🏷️ Released as **v0.1.149**

📋 **Problem reports include the logs of game updates, DLC, the Master Mod and rebuilds** (thanks daijingwen477-byte, [#69](https://github.com/MormonFTP-hub/gt5-recomp/issues/69))
- **Help > Save logs for a report** now also adds `game_version.log`, `install_pkg.log`, `master_mod.log` and `setup.log` from `GT5\logs` (their last 1500 lines), with user names and folders replaced as in the other logs. A black screen or a stop right after changing the game's version is explained by those logs, not by the game's own, and before this they had to be found and attached by hand.
- Checked: a report saved from a test install holds its `game_version.log`, `install_pkg.log` and `setup.log`, with the user's folder replaced by `%USER%`.

🏷️ Released as **v0.1.148**

🎮 **Xbox symbols: START in a replay's pause bar and in Photo Travel** (thanks daijingwen477-byte, [#69](https://github.com/MormonFTP-hub/gt5-recomp/issues/69))
- With the Xbox button symbols, a replay's pause bar ("START Unpause") and Photo Travel's object movement map ("START Toggle Target", on 2.xx) still showed the PlayStation START picture. Both show the Xbox Menu button now. It is one picture, from the same set as the Photo Mode buttons fixed in v0.1.144, and its printed "START" goes with it, as SELECT's does.
- Checked on the European version with Xbox symbols: a replay's pause bar shows the Menu button. Not looked at: Photo Travel's object movement map, which needs a 2.xx game.

🏷️ Released as **v0.1.147**

🔐 **LAN play: an optional password that encrypts the game's traffic**
- The launcher's **LAN play** page has a new **LAN password** row. With a password, everything the game sends on the network is encrypted with a key made from it, and only PCs with the same password see each other's rooms and can join: a PC without it, or with another one, sees no room and is not let in. Every PC types the same password (letters, digits, spaces, `-` and `_`). Leave the row empty and LAN play works as before, in the clear, as a PS3 does.
- What it protects. The room search and the race itself: each packet is sealed (ChaCha20-Poly1305), so nobody else on the network can read it, change it or play an old one back. The room connection: it can't be read or joined without the password, but it is not protected against someone altering packets on the way. The key is made from the password with PBKDF2; the password itself is kept as plain text in `settings.bat`, so don't reuse one that matters elsewhere.
- If rooms stop showing up after someone set a password: everyone needs the same one, or none. The game's log says so once when it gets a packet it can't open.
- With a password each packet is 32 bytes longer. A PC on a version before this one can't play with PCs that use a password.
- Without the launcher: `set "GT5_LAN_PASSWORD=<the password>"` in `settings.bat` (`export` in `GT5/settings.sh` on Linux).
- Checked: the encryption code gives the same results as Python's own implementations (77 message sizes, at each processor level the game is built for), and on real sockets on one PC a wrong password, a changed packet and a replayed packet are all refused. In the game, two copies on one PC with the same password: the room is found, joined, both cars on the track and the race countdown on both; with a different password on the second copy, its room list stays empty and the host's log says a packet was refused. Not tried: two real PCs, three or more players, Linux.

🛠️ **Setup gets past "error adding trust anchors" on the second download too** (thanks iced, on Discord)
- When the Git already on a PC has lost its certificate file ("error adding trust anchors from file ... ca-bundle.crt"), the installer reaches GitHub through Windows' certificate store instead ([#46](https://github.com/MormonFTP-hub/gt5-recomp/issues/46)), but that setting stayed in the port's own folder: the next download, the recompiler (ps3recomp, a repository of its own), still used the broken file, and setup stopped at "[6/7] Converting the game" with "couldn't clone ps3recomp". That clone now takes the same setting, and tries Windows' certificate store by itself when the plain clone fails.
- If setup stopped there for you, run GT5-Installer.bat again: it takes this version and carries on. Or run `git config --global http.sslBackend schannel` once in a Command Prompt and press **Try again** (that makes Git use Windows' certificates everywhere).
- Checked with a Git whose certificate file was missing: the clone stopped there before and gets through now; with the setting already in the port's folder and with a normal Git it clones in one go.

🏷️ Released as **v0.1.146**

🛠️ **The installer gets past "CRYPT_E_REVOCATION_OFFLINE"** (thanks maxtron11-sudo, [#76](https://github.com/MormonFTP-hub/gt5-recomp/issues/76))
- On some networks Windows can't reach the server that says whether a website's certificate was withdrawn, and curl, which the installer uses for its downloads, then stopped with `CRYPT_E_REVOCATION_OFFLINE` ("Downloading Git ... failed"). The installer and the compiler tools download (`get-toolchain.ps1`) now try once more without that check, and after that with Windows' own download, which also follows the PC's proxy settings. Every file is still checked against its SHA-256 before it is used.
- If the installer stopped there for you, download [GT5-Installer.bat](https://github.com/MormonFTP-hub/gt5-recomp/releases/latest/download/GT5-Installer.bat) again and run it: it carries on from where it stopped.
- Checked against a test site whose certificate fails curl's revocation check with the same error code (a withdrawn certificate): both downloads stopped there before and get the file now. Not tried on a network that blocks the check.

📝 **Car detail measured on a processor that sets the frame rate** (thanks JohnnyGusta): the same 16-car race on a Ryzen 5 7600X3D went from 19 fps as in the game to 39 fps at 50 % (numbers in the 30 Nov entry below).

## 30 Nov 2026

🏷️ Released as **v0.1.145**

🚗 **Car detail: simpler far cars for a busy processor** (thanks JohnnyGusta)
- GT5 picks each car's detail from how big the car looks on screen: cars further away are drawn with simpler models. That is why a wider outside view made one 16-car race run much faster on a 6-core processor (22 to 39 fps at +40°): every car looked smaller. The new **Car detail** setting (F1 menu, Performance page, or `PS3_CAR_DETAIL` in `settings.bat`) moves that switch without changing the view: at 50 % the cars switch to their simpler models at half the game's distance, at 200 % at twice the distance (25 to 400). The track and the view are left as they are, and "As in the game" (the default) changes nothing.
- Measured on Europe 1.00 at the start of a 12-car race, switching between 100 % and 35 % every 12 seconds in one run: about 11 % less processor time at 35 % (5.6 against 6.3 cores busy), at the same frame rate on this PC. On the paused start, the car ahead switched to its simpler model at 35 % and nothing else in the picture changed. On a Ryzen 5 7600X3D, where the processor sets the frame rate (JohnnyGusta, 1 Dec: Europe 1.00, the same 16-car race each time with the field ahead), the race's median went from 19 fps as in the game to 31 at 70 %, 39 at 50 % and 41 at 35 %.
- At low settings the simpler models show closer to the camera; below about 35 % your own car in the chase view may lose some parts. Replays and Photo Mode follow the setting too. Found the same way on Asia 1.00 and 2.01 and Europe 2.11 and 2.17 by reading their code; not run there, and not on a US disc.

🏷️ Released as **v0.1.144**

🎮 **Xbox button symbols in Photo Mode and Photo Travel** (thanks daijingwen477, [#69](https://github.com/MormonFTP-hub/gt5-recomp/issues/69))
- With the Xbox button symbols on, Photo Mode's help bar (from a replay), Photo Travel's and the camera screen's buttons still showed PlayStation symbols: they are pictures of their own that the swap didn't know. They now show A, B, X, Y, LB, RB and View like the rest of the menus. The sticks, the d-pad and the motion-control picture keep the game's own, as on the controller picture in the settings. The keyboard symbols use the same pictures.
- Checked on Europe 1.00 in Photo Travel (Kyoto - Gion) with the Xbox symbols: the location map, the walking view and the camera screen. A replay's Photo Mode shows the same pictures in the screenshot from #69 but was not opened here, and neither were the keyboard symbols. Other releases get it where their pictures are the same; not checked on 2.xx, US or Asian discs.

🏷️ Released as **v0.1.143**

🔁 **An update that was stopped half-way finishes on the next try**
- If an update was stopped while it was building the game (its window closed, the PC switched off, a build error), the folder already carried the new version's name with the old game still in it, and the next update said "Already on" and did nothing. An update now leaves itself a note while it converts and builds; the next update, or **Update now** in the launcher (which stays lit until then), finishes the job. v0.1.142 rebuilds the whole game, which takes long enough for this to happen.
- If your update to v0.1.142 was cut short, updating to this version puts it right.
- Checked on Europe 2.11 with a copy in that state: the update said it was finishing and started building, and after being stopped by force in the middle of the build its note was still there for the next try. Not run through to the end of that build, and the launcher's line for it was only compiled, not seen in a real run.

🏷️ Released as **v0.1.142**

🧓 **Older processors: the game is built for processors without AVX2**
- The game is compiled on your PC, and until now always for processors with AVX2 (Intel from 2013, AMD from 2015), so the installer turned older ones away. It is now built for the processor it is on: AVX2 as before, AVX with FMA (AMD FX-4300 / 6300 / 8300, A8 / A10 from 2012 to 2014), AVX (Intel Core 2nd and 3rd generation, AMD FX-4100 / 6100 / 8100) or SSE4.2 (Intel Core 1st generation, most Pentium, Celeron and Atom without AVX). Setup and every update pick the level; there is nothing to choose. Only processors without SSE4.2 are still turned away.
- Below AVX2 the game is the same and gives the same results, more slowly: the four geometry jobs written in AVX2 run as translated PS3 code, and some floating-point steps take a longer way. `set GT5_CPU=avx` (or `avx2`, `avx-fma`, `sse42`) before `GT5\scripts\build.cmd gt5` builds for a chosen level; on Linux `GT5_CPU=avx bash setup.sh`.
- The game now checks the processor before anything else runs. A copy built on another PC that has more than this one used to stop at once with no word; now it says so, and **Update now** in the launcher (or `Update.bat`) builds it again for this PC, also when it is already on the newest version. On Linux the message says to run `bash setup.sh`.
- With AVX2 the game code is compiled with the same options as before.
- Checked on this PC (which has AVX2): the AVX2 build and an SSE4.2 build each passed the picture check on Europe 1.00 (car screen and a race); on Europe 2.11 the install's own build picked AVX2 and the game ran at 60 fps; and the moved-copy case was played through by making the game believe the processor was older: it refused to start with the new message, the updater then built an AVX copy, and that copy started. Not tried on a real processor without AVX2, and the Linux build was not built: if you have one, [tell us how it runs](https://github.com/MormonFTP-hub/gt5-recomp/issues/new?template=1-tried-it.yml).

🧩 **The last PS3 helper-processor routines that could fall back to the interpreter are converted code**
- The game's programs for the PS3's helper processors (SPU) are converted to PC code on your PC. The converter read only part of some jump tables, so a few routines reached through them were not converted and would have run in the slow interpreter when the game got to them. It now reads the whole table. Five programs gain routines: one on Europe 1.00, two on Europe 2.11, two on Asia 2.01.
- **This update converts the game's code again and compiles the whole game once, on every PC: it takes about as long as the first install.** There is nothing to do but let the update finish.
- Checked: a build with the interpreter taken out entirely raced on Europe 1.00 and on Europe 2.11 with the GT5 Master Mod (16 cars at Rome) with nothing missing, and the game's own cross-check of the new jumps ran through those races without a mismatch; 200,000 random test programs gave the same results before and after. The released game keeps the interpreter as a fallback. Not run on US or Asian discs.

🏷️ Released as **v0.1.141**

🌐 **LAN play: race other PCs on your network** (update 2.11 with the GT5 Master Mod)
- GT5's online servers are gone, but the game still has its LAN mode, and the Master Mod puts it on the menu: **Online Race > LAN Battle**. One PC makes a room (Create New > OK), the others see it in the list and join, everyone presses Go to Track and the host starts the race. No server and no sign-in to anything: one game hosts and the others find it on the network.
- Turn it on in the launcher's new **LAN play** page: tick *Play on a local network*, give yourself a name and pick this PC's network. *Other PCs* is only for networks where the rooms don't show up by themselves (some VPNs). The page is greyed until the game is at update 2.11 with the Master Mod (*Help > GT5 Master Mod* does both). Windows may ask once whether the game may use the network: allow it.
- Names show with the last number of the PC's address, like `Jess-23`: the game tells players apart by name, and two PCs with the same name would count as one player.
- With LAN play off, nothing changes: no network code runs. With it on, the game only talks to the network you picked: it never looks up or contacts the game's old servers.
- Tried so far with two copies of the game on one PC only (host, find, join, track, race start, leaving a race back to the room). Not tried: two real PCs, three or more players, finishing a race, Linux. Voice chat and text chat don't work (don't open the chat: it freezes the game), nor rankings or anything else that needed the servers; play over the internet needs a VPN that puts the PCs on one network. If you try it with a friend, [tell us how it went](https://github.com/MormonFTP-hub/gt5-recomp/issues/new?template=1-tried-it.yml).

🏷️ Released as **v0.1.140**

🌲 **Softer edges on fences and tree leaves** (thanks cilliersprins)
- GT5 draws the catch fences and the trees as cut-out cards with alpha-to-coverage: on a PS3 a card's transparency becomes partial coverage of each pixel's samples, and the edge comes out soft once the samples are averaged. The port cut them hard at half transparency, which gave stair-stepped tree edges and dotted fence wires. These draws now spread their transparency over a small fixed pattern wherever the picture is averaged afterwards, so the edges come out soft again:
  - in the game's 720p mode (the game averages the four samples of each pixel itself);
  - with Resolution at twice the window's size or more, for example 4K in a 1080p window or 5K in a 2560x1440 one (scaling down to the window averages the pattern). Not yet at 21:9 and wider, where the picture is wider than the game's own.
- Everywhere else the edges are drawn as before: in the default 1080p mode at the window's size (the game doesn't average there, and the pattern showed as dotted wires), and with DLSS, DLAA or FSR (tried with DLAA: the pattern stayed as dashed wires).
- `LD_A2C=0.5` in `settings.bat` brings back the old hard edges everywhere; `LD_A2C=0` draws the cards solid.
- Checked on Europe 1.00 (Arcade, High Speed Ring) with DirectX 12 in the 720p mode and at 4K in a 1080p window, with and without SMAA, and in the 720p mode on Vulkan (Vulkan has only that case for now). No change in frame rate. Not tried on 2.xx or on AMD or Intel graphics. In those settings the first race after the update builds a few new shaders.

🏷️ Released as **v0.1.139**

🐢 **Small CPUs: the race keeps real time when the processor is short of cores**
- GT5 steps its race 60 times a second on a thread of its own, and a step that comes late is not made up: the race runs slower than the clock (slow motion, even when the picture looks smooth). On a PS3 that thread had a processor thread to itself; here it shares the cores with seven SPU threads, the drawing threads and the main game thread. When the race falls behind while that thread is waiting for a core, it is now put first (above-normal priority) until it has room again.
- Measured on 4 slow cores of the test PC, 12 cars, with other programs busy on the PC: 0.47 to 0.59 of real time before, 0.87 to 0.99 with it. On 26 Nov, switched on and off inside one race: 0.63 to 0.99 on 4 cores, 0.43 to 0.92 on 3. On a quiet PC 4 cores already kept 0.98 to 0.99 (now 1.00), and with 6 cores or more the race keeps time by itself and the thread is left alone.
- `GT5_TICK_PRIO=0` in `settings.bat` turns it off, `1` keeps the thread first always. `GT5_TICK_LOG=1` writes the race clock's speed to `play.err` every 5 seconds (`clock 0.99x`).
- There is no "two steps per frame" limit in the game, as the notes of 16 Nov had it.
- Windows only for now (not Linux or the Steam Deck yet). Raced on Europe 1.00 with DirectX 12; on Europe 2.11 with the Master Mod it was started and counted the steps in the menus, not raced. Not tried on a real 4-core PC: if races ran in slow motion for you, [tell us](https://github.com/MormonFTP-hub/gt5-recomp/issues/new?template=1-tried-it.yml) what changed.

🧵 **The drawing thread wakes its helper less often**
- The thread that reads the game's drawing commands woke the recording thread about 1,500 times a frame on a slow processor, each a system call and a thread switch. It now wakes it every 8th time, at the end of each pass and whenever it waits for it; the same calls are recorded in the same order.
- Switched on and off inside one race on 4 slow cores: 10 % less processor time a frame and 2 % more frames today (a busy PC), 9 to 11 % more frames in three runs on 26 Nov; on every core 4 % more frames. `LD_REC_WAKE=0` puts the old way back.

🏷️ Released as **v0.1.138**

🛞 **Force feedback strength now works on every wheel** (thanks amizz)
- The launcher's force feedback strength (`PS3_WHEEL_FFB`) was passed to Windows as the wheel's overall gain, a DirectInput setting that some wheel drivers ignore: on a Thrustmaster T-GT, 50 % and 10 % felt the same as 100 %. The strength now scales each force the game sends (the steering forces, the centring spring and the vibrations), which every driver follows, and the overall gain stays at 100 % so wheels that did follow it don't get the strength twice. A change in the F1 menu now resends every force straight away, and so does switching the direction.
- At 100 % (the default) nothing changes. Not tried on a real wheel here (there is none on the test PC).

📝 **README: shorter, and out-of-date answers fixed.** Game updates, Resolution up to 5K, Vulkan, steering wheels and Linux were described as they were weeks ago.

## 29 Nov 2026

🏷️ Released as **v0.1.137**

👀 **Cockpit view: look into turns** (thanks Arpadiam)
- A new setting on the launcher's Game page under Camera and on the Game page of the F1 menu: **Look into turns** (`PS3_COCKPIT_LOOK`, 10° to 60°). The cockpit view turns toward your steering, by that angle at full lock and less as you straighten up, like the head movement with mouse steering in Assetto Corsa Competizione, Live for Speed or rFactor 2. It follows a wheel, mouse steering or the controller's left stick, smoothed over a few frames, and turns about the view's own "up", so with **Keep the horizon level** on it stays level. Off by default.
- Checked here on Europe 1.00 (Arcade, cockpit view, 45° with the horizon level): full left on the stick turns the view to the left door window, full right to the right one. The picture check passes with it off. Not tried with a real wheel or mouse steering, or on 2.xx.

🏷️ Released as **v0.1.136**

🎥 **Cockpit view: keep the horizon level, and turn the head movement down** (thanks Arpadiam)
- Two new settings on the launcher's Game page under Camera, and on the Game page of the F1 menu (they change while you race): **Keep the horizon level** (`PS3_COCKPIT_LEVEL=1`) and **Head movement** (`PS3_COCKPIT_HEAD`, the share kept: 75, 50, 25 % or none). Both are off by default, and then the camera is the game's.
- Measured in races first: nearly all of the cockpit view's tilt and its sideways shake come from the car body the view is fixed to (up to 20-25° leaning on High Speed Ring's banking and in corners), not from the driver's head, which GT5 moves only a few tenths of a degree. Level horizon builds the view's "up" from the world's instead of the car's: the view keeps its direction, the tilt and the sideways shake measure 0.00°, and the cockpit around you leans instead (like "horizon lock" in other racing games). Hills and braking still move the view up and down.
- Checked here on Europe 1.00 (Arcade, High Speed Ring, cockpit view): level on, head movement at none and at 50 % (the result lands halfway between, as it should), and the picture check with neither set. Not tried on 2.xx; the in-car camera is found by name, as for the cockpit field of view.

🏷️ Released as **v0.1.135**

📐 **Ultrawide: menu text is no longer cut off at half its width** (thanks TacticalTurtleneck, [#70](https://github.com/MormonFTP-hub/gt5-recomp/issues/70))
- At 21:9 a car's description in the dealerships, the Information dialogs and the Tuning Shop's dialogs cut their text off along a vertical line. Those boxes aren't scissors: GT5's font fades each letter against a box in its vertex program, and the game makes that box from the menu canvas's width without its left edge. On a PS3 the canvas always started at 0; told the screen is wider, it starts left of the picture (at -320 for 2560x1080), so the box sat a quarter of the screen left of its text.
- Wider than 16:9 only, the font's box is moved by the canvas's left edge before each draw (the font is found by its vertex program; nothing else reads that box). Every renderer gets the same correction. `GT5_TEXT_CLIP=0` turns it off; at 16:9 nothing changes.
- Found by an AI helper; checked here on Europe 1.00 at 2560x1080: the NSX '91 description, the Licence Centre and Dealerships Information dialogs are whole, and the picture check passes at 16:9. Not tried on 2.11 + Master Mod (the reporter's game) or with Vulkan.

🏷️ Released as **v0.1.134**

💨 **Big smoke and dust clouds no longer turn into lines (DirectX 12)** (thanks How3010 and TacticalTurtleneck, [#62](https://github.com/MormonFTP-hub/gt5-recomp/issues/62))
- With few particles GT5 draws smoke straight into the scene; with many it switches to a smaller, lower-resolution particle pass. That pass first copies the scene's depth into an ordinary colour picture, and each particle reads it back through a channel remap (the depth's top byte sits in the picture's alpha) to fade out where it meets the road or the ground. The DirectX 12 renderer read pictures the game had drawn itself with their channels as stored and ignored the remap, so the depth came out as a sawtooth and each particle survived only as thin horizontal lines across the screen.
- A picture the game drew is now read through the remap the game asks for, as pictures loaded from memory already were (and as the Vulkan renderer already did). `LD_SURF_REMAP=0` turns it off.
- Found by an AI helper; checked here on Toscana in a dust cloud: the low-resolution particle pictures went from one-row lines to whole clouds (0 lines left in 16 of them), and the picture check passes. Not tried with heavy tyre smoke on tarmac at 1080p.

🏷️ Released as **v0.1.133**

🪞 **The rear-view mirror is back in the bumper view (DirectX 12)** (thanks TacticalTurtleneck, [#68](https://github.com/MormonFTP-hub/gt5-recomp/issues/68))
- GT5 draws the bumper view's mirror into the scene first, in a small window at the top centre, then clears only that rectangle's depth to the near plane (the value 0), so the main view drawn after it can't cover it. The DirectX 12 renderer read a depth-clear value of 0 as "never set" and cleared to the far plane instead, so the main view painted over the whole mirror. The value is now read as the game wrote it, as the Vulkan renderer (which always showed the mirror) already did. Same on the disc version and on 2.xx; it isn't a Master Mod feature.
- Found by an AI helper on Europe 2.11 + Master Mod 2.0.1 and Europe 1.00; checked here: the mirror shows at the top centre in a 1.00 race, and the picture check passes. Not tried at 21:9 or on 2.11 with the fix.

🏷️ Released as **v0.1.132**

🎮 **Xbox button symbols: Square shows X too** (thanks daijingwen477-byte, [#69](https://github.com/MormonFTP-hub/gt5-recomp/issues/69))
- With *Button symbols* on Xbox, the *Garage* button on GT Mode's event screens still showed the PlayStation Square. The symbols are swapped picture by picture, and the list had Cross, Circle and Triangle but not Square's picture: it is added (read from the game's memory next to the Cross symbol, the same size and format).
- Checked here: the picture is recognised and swapped on Europe 1.00. Not looked at on the event screen itself.

🏎️ **A G923 (PlayStation) set up through G HUB gets its clutch pedal** (thanks How3010, [#62](https://github.com/MormonFTP-hub/gt5-recomp/issues/62))
- G HUB reports that wheel's clutch on a slider axis, and the port only looked for it where Logitech usually puts it (Z), so the log said `clutch none` and the pedal did nothing. When the usual axis isn't there, the clutch is now read from a free slider; the log says so. A slider resting in the middle is still no clutch, and `PS3_WHEEL_PEDALS=clutch=none` turns it off.
- Not tried with a G923 here.

🏷️ Released as **v0.1.131**

📦 **Every release now also has a .zip with all of the port's files** (asked for by RecompLauncher's review)
- Until now a release's only download was `GT5-Installer.bat`, which fetches the port's code from GitHub itself. RecompLauncher, the PC store for recompiled games, installs a release from a `.zip` and could not use a lone script. Each release now also carries `GT5-Recomp-<version>-Windows-x64.zip`: the installer together with every file of this repository at that version (code and scripts only, as ever: nothing from the game, no keys, no ready-made `gt5.exe`).
- `recomplauncher.json` (new, at the top of the repository and of the zip) tells RecompLauncher which file to start: the installer. The game is still built on your PC from your own disc, and the installer and updates work as before.
- For everyone else nothing changes: `GT5-Installer.bat` is still the download to use. Not tried in RecompLauncher itself yet.

## 28 Nov 2026

🏷️ Released as **v0.1.130**

🧩 **The Master Mod button works on update data copied in by hand** (thanks Arpadiam, on Discord)
- Arpadiam's North America 2.11 showed as **version 1.00** in the new *GT5 Master Mod* window, which then offered to download 4.2 GB of updates. Their 2.11 data was copied in by hand (before the launcher could install updates) without the update's `PARAM.SFO`, the file the version is read from.
- An update's data without its `PARAM.SFO`, next to an update's executable (not a disc's), now reads as "a game update whose version can't be read" in both *GT5 Master Mod* and *Game version and DLC*. The Master Mod button then installs straight away and lets the check of the game's own files decide: over an older Master Mod copied in by hand, the zip's name must name your game and at least one of the game's own files must still be exactly the zip's original. A game whose `PARAM.SFO` says another version (2.17) is still refused.
- *Game version and DLC* offers 2.11 first for such a game, not 1.00 (which would remove the update's data).
- Checked here on the European 2.11 stand-in without its `PARAM.SFO` and a hand-copied 2.0.0: installed, and Remove gave the game's files back byte for byte; with a `PARAM.SFO` saying 2.17 the zip was refused.

🏷️ Released as **v0.1.129**

🧩 **The GT5 Master Mod is one button: Help > GT5 Master Mod > Install it** (thanks Arpadiam and Keduboneur78, on Discord)
- Master Mod 2.0.1 came out today, and the launcher's *Install a game mod (.zip)* refused it for anyone who had copied a Master Mod into the game by hand: the button checks the zip's two original game files against the game, and a hand-copied mod had already replaced one of them.
- The new window shows your game, the Master Mod you have and the newest one on the mod's site (gt5mm.gt-mod.site), and one button does the rest: it takes the game to update 2.11 if it isn't there (Sony's own updates, as *Game version and DLC* does), downloads the Master Mod made for your release of the game from the mod's site, installs it, and builds the game for 2.11 when the version changed. When a newer Master Mod is out, the button reads *Update to x.y.z*. *Remove it* and *From a zip...* (another mod, or a zip you downloaded yourself) are in the same window.
- Installing over a Master Mod copied in by hand works now: the same version is recognised by its files, an older one by the zip's name (the game's ID and 2.11 in it, as the mod's own downloads are named), and the zip's original files are what *Remove it* puts back. A wrong region or version is still refused before anything changes.
- Checked here on a European 2.11 stand-in: a fresh install, 2.0.0 to 2.0.1, a hand-copied 2.0.0 and 2.0.1, each followed by Remove (the game's files came back byte for byte), the wrong region refused, and the script's own download from the mod's site. Without the launcher: `GT5\scripts\master_mod.ps1 -Get`.

🎮 **A gamepad with a vibration driver no longer crashes the game at start** (thanks OkurwaBobr, [#67](https://github.com/MormonFTP-hub/gt5-recomp/issues/67))
- Since v0.1.113 the port took any controller with DirectInput force feedback that isn't marked a gamepad for a steering wheel (so wheel bases that don't call themselves a wheel are found). A "4Axis 12Button USB Vibration Gamepad" calls itself a joystick and has a vibration driver, so it was opened as the wheel, and its driver (RFVibra264.dll) crashed the whole game a second after Play.
- A controller whose name says pad, joystick, controller or vibration, and nothing about a wheel, is no longer taken for one. And a controller driver that crashes on the wheel's thread now only switches the wheel off for that session, with a line in the log: the game carries on.
- Checked here with a crash forced on the wheel's thread: the log has the line and the game kept running. Not tried with that gamepad.

🏷️ Released as **v0.1.128**

🚗 **Car reflections no longer turn into coloured noise in long sessions** (thanks SpaceBoi, on Discord)
- After about half an hour of races and menus, the paint of your car and the cars near it could reflect a speckled, rainbow-coloured noise instead of the surroundings, until the game was restarted. SpaceBoi's log shows when: the screenshot is from three minutes after the port's table of the game's pictures filled up.
- The port keeps a table of the pictures GT5 draws on the graphics card (192 places). GT5 puts them at new places in video memory for each scene, and the table never let go of old ones, so after enough scenes it was full and every new picture was dropped. When a race then put its reflection map somewhere new, the reflections were read from memory the graphics card had never written: the noise. Other dropped pictures could break other things the same way.
- A full table now gives a new picture the place of one that a larger picture replaced, or of the one unused the longest (30 seconds or more). `LD_SURF_IDLE=0` brings back the old behaviour.
- Checked here with the table made small enough to fill before the car-select screen: without the change the showroom and the car vanished (only the car's mirror image was left) and the race was never reached; with it the showroom, the car's reflections and the race look as they should. A short session uses about a third of the table, so it behaves as before.

🏷️ Released as **v0.1.127**

🛠️ **DLSS, DLAA and FSR keep more of the road's detail in motion** (thanks cilliersprins-afk, How3010 and Arpadiam: [#64](https://github.com/MormonFTP-hub/gt5-recomp/issues/64), [#62](https://github.com/MormonFTP-hub/gt5-recomp/issues/62))
- With the temporal anti-aliasing modes the asphalt's grain turned into a smooth smear that grows with speed (the "pixel river"). A day of measuring showed what the port hands the upscalers is right: the motion vectors match the real motion to about a hundredth of a pixel, the camera jitter's direction and size are right, and the depth lines up with the picture.
- What was missing: textures are now picked one step sharper in these modes (a texture LOD bias of -1, the rule AMD and NVIDIA give for their upscalers). DLAA and FSR Native AA had no bias at all, DLSS Quality and below only the size difference. The upscaler resolves the finer texture from its shifted frames: about 10 % more fine detail on the road with DLAA here. SMAA and Off are unchanged.
- The bigger difference is NVIDIA's model: **DLSS model K** (in-game menu F1 > Display) kept about 30 % more of the road's detail than the default model in the same test, 45 % with the new bias. The temporal modes still soften fast-moving texture at 1080p, as these upscalers do; a higher Resolution helps, and SMAA keeps the game's own sharp picture.

🏷️ Released as **v0.1.126**

🛠️ **Installing on Japanese (and Korean) Windows no longer stops at "Converting the game"** (thanks JIMARO19720710, [#66](https://github.com/MormonFTP-hub/gt5-recomp/issues/66))
- Step 6/7 stopped with `UnicodeEncodeError: 'cp932' codec can't encode character '—'`, twice, and setup gave up. Python writes the converted code in Windows' own code page, and the code's comments have an em dash (—), which the Japanese code page (932) and Python's Korean one (949) don't have.
- On such a PC the conversion now writes UTF-8 instead (it checks which code page Python uses). Every other PC keeps writing as before, so the files it already has stay the same and nothing is converted or built again. Checked here: a full conversion in UTF-8 mode finishes (77,940 functions); not tried on a Japanese Windows.

🏷️ Released as **v0.1.125**

🖥️ **Ultrawide screens get the whole screen again** (thanks TacticalTurtleneck, [#61](https://github.com/MormonFTP-hub/gt5-recomp/issues/61))
- On a 21:9 monitor with **Screen shape** *21:9* or *Auto*, the race and menus showed the wider view but squeezed into a 16:9 box in the middle of the screen, with black bars at the sides: everything looked narrow and tall.
- In 1080p mode (the default) GT5 draws its wider view into the same 1920x1080 picture, squeezed, and the step to the screen widens it again. That step had learnt to keep "the picture's own shape" (so a 4:3 or 16:10 screen gets bars instead of a stretched picture), and it took that shape from the picture's pixels, 16:9. It now takes the shape GT5 was told to draw for. Both renderers (DirectX 12 and Vulkan). The same applied to screens wider than 21:9 in 720p mode.
- Checked here in a 2560x1080 window: the race fills it, with the HUD and the gauges in their right shape.

🎮 **The Xbox button can open the in-game menu** (asked for by Keduboneur78)
- In-game menu (F1) > Controls > **Menu buttons on a controller** has a new choice, **Xbox button (PS button)**: one press opens or closes the menu, instead of holding Select + Start. The game never sees that button, so nothing else changes. The default stays Select + Start.
- Windows' Game Bar opens on the same button unless it's switched off (Windows Settings > Gaming > Game Bar). A DualSense or DualShock 4 read directly uses its PS button.
- The button is read with the same hidden Windows call SDL uses (Windows' standard one leaves the Xbox button out). Not tried with a real Xbox pad here.

## 27 Nov 2026

🏷️ Released as **v0.1.124**

🛠️ **Switching anti-aliasing while playing now really switches** (thanks Keduboneur78)
- Changing **Anti-aliasing** between **DLAA**, **FSR: Native AA** and **SMAA** in the in-game menu (F1) kept the one that was running before: all three work at the picture's own size, and the port only rebuilt the anti-aliasing when the size or the mode's number changed, not when the method did. Going from DLAA to SMAA left no anti-aliasing at all (DLAA waited for motion data that SMAA turns off, then gave up); going from SMAA to DLAA kept SMAA on a jittering picture. Since v0.1.121 (DLAA and FSR). Choosing in the launcher before starting the game was not affected.
- Now a change of method rebuilds it at once. Checked here in a race, switching between SMAA and DLAA every 15 seconds: each switch made the chosen one, at 54 to 60 fps either way.

🏷️ Released as **v0.1.123**

✨ **SMAA anti-aliasing, built into the game, on any graphics card** (asked for by Arpadiam)
- **Anti-aliasing** (in-game menu F1 > Display, and the launcher's Display page) now has **SMAA**: it smooths the stair steps on edges (the horizon against the sky, poles, wires, barriers) without the softness DLSS and FSR bring in motion. It looks at each frame on its own, with no camera jitter, no frame history and no motion vectors, so nothing smears when the car moves.
- No add-on and no download: it is the reference SMAA by Jorge Jimenez and colleagues (MIT licence, unmodified in `GT5/third_party/smaa`), preset High, run as three compute passes on the 3D picture before the game's own exposure, bloom and HUD, so the HUD stays sharp. It works on AMD, NVIDIA and Intel cards with DirectX 12; with Vulkan it stays greyed. The shaders are compiled the first time it is used (under 0.1 s here) and kept in `logs\smaa_shaders.bin`.
- Checked here on an NVIDIA card (European disc, High Speed Ring): before-and-after pictures of the same race frame show the stair steps gone on the edges and the textures untouched (SMAA changed 0.7 % of the pixels); it took 0.16 ms of the graphics card at 2304x1296. Not tried on an AMD or Intel card.

🏷️ Released as **v0.1.122**

🎮 **Throttle and brake on the triggers stays in races: GT5's menus get the PS3 pad's buttons again**
- With **Triggers** set to *Throttle and brake*, GT5's own menus had that layout too: pulling the right trigger pressed ✕, the left □, and the bumpers pressed R2 / L2 instead of L1 / R1. It happened on every release, and had since the setting came in.
- The cause: GT5 updates the player's race input every frame from the start, at its menus as well (its input service updates every controller it knows, always as "driving"), so the port took the menus for a race. The port now also watches the race view: the layout is on only while GT5 is drawing a race (a race, the 0-400 m mode, their pause and the screen before the start), and the menus are as on a PS3 pad. It is the same race camera the free camera (F6) uses, found by name, so it works on every release.
- Checked here with *Throttle and brake* on: European disc, the menus stay as on a PS3 pad and in the race the right trigger is 100 % throttle and the left 100 % brake; European 2.11 with the Master Mod, the triggers pulled in GT Life's My Home no longer press anything. Replays weren't tried: GT5 reads the controller there in its replay mode, which now also counts as not driving. *As on a PS3 pad* (the default) is unchanged.

🏷️ Released as **v0.1.121**

✨ **AMD FSR anti-aliasing, on any graphics card** (asked for by Arpadiam)
- **Anti-aliasing** (in-game menu F1 > Display, and the launcher's Display page) now offers AMD's FSR next to NVIDIA's DLSS: **FSR: Native AA** smooths the edges at the picture's own size (a temporal anti-aliasing, like DLAA), and **FSR: Quality / Balanced / Performance** draw the 3D picture smaller and rebuild it, for more speed. It runs on AMD, NVIDIA and Intel cards with DirectX 12; with Vulkan the FSR modes stay greyed.
- It is AMD's FSR 3.1 upscaler, from AMD's own files: the FSR add-on that frame generation already uses fetches it, so the next update downloads about 34 MB more, once. Until it is there the FSR modes are greyed, with a line saying so. As with DLSS, races and the other 3D screens get it; menus are shown as drawn.
- Checked here on an NVIDIA card (European disc, High Speed Ring): Native AA and Quality, before-and-after pictures of the same frames: the stair steps on the kerb marks and lines are gone, nothing else changed; the call takes about 0.1 ms of the processor. Moving cars are a little softer, as with any temporal anti-aliasing. Not tried on an AMD or Intel card.

🏷️ Released as **v0.1.120**

🎮 **Triggers as throttle and brake now work on the game updates (2.00 and later)** (thanks StefMel, [#60](https://github.com/MormonFTP-hub/gt5-recomp/issues/60))
- With **Triggers** set to *Throttle and brake* (in-game menu, Controls), a game updated to 2.xx kept the triggers on the gear shifts, as on a PS3 pad: the setting did nothing there, whatever the pad (StefMel's Xbox 360 and Xbox One pads on European 2.11).
- GT5's updates added an eleventh wheel to the game's list of controllers, which moved the number the game gives a pad by one. The port looked for the 1.00 number, didn't recognise the pad and left the layout alone. It now reads those numbers from the game's own code, so each release gets its own (checked in the executables of Europe 1.00, 2.11 and 2.17 and Asia 1.00 and 2.01). On 1.00 nothing changes.
- Checked on European 2.11 (with the Master Mod) here: the right trigger pulled all the way is 100 % throttle, half way 51 %, the left trigger 100 % brake. The US disc and real Xbox pads weren't tried here.
- Not fixed yet, on every release: with *Throttle and brake* on, the triggers and bumpers also follow that layout at GT5's own menus, because the game keeps a demo race running behind them. *As on a PS3 pad* (the default) isn't affected.

## 26 Nov 2026

🏷️ Released as **v0.1.119**

🔢 **Cockpit screens show their numbers again, not white boxes** (thanks Arpadiam)
- In some cockpits the digital displays drew a white box where each number should be (the gear in the Ferrari 599's rev counter and the Enzo's display in Arpadiam's pictures; the clock, odometer and range on the McLaren MP4-12C's screen here).
- GT5 draws those numbers from small pictures in a format the DirectX 12 renderer had no case for (D8R8G8B8: colour with no transparency), so it fell back to plain white. They are now read like the usual colour pictures, with full opacity. Vulkan already read them.
- Checked on the McLaren in an Arcade race (European disc): its screen shows 16:09, 2.8 km and 0 km, and the log has no more "decode failed" lines. The 599 and the Enzo aren't in the test save's Arcade list, so they weren't driven here.

🪪 **Your own name instead of "User"** (thanks 6.2Destroyer)
- The launcher's **Game** page has a **Player name** box: the name GT Life and the race screens show, up to 16 characters, accents and other alphabets included. Empty keeps "User". It is used from the next start of the game, and saves aren't touched.
- On a PS3 the name comes from the console's user account; the port has one user. In `settings.bat` it is `set "PS3_USER_NAME=..."`, read by the game itself as UTF-8 so letters like é survive.

🏷️ Released as **v0.1.118**

🛞 **No clutch pedal? Braking hard no longer leaves a manual car in neutral** (thanks JohnnyGusta)
- On a wheel without a clutch pedal, the port could put the clutch on the brake's own axis. Pressing the brake past about 80 % then also pressed the clutch, and in a manual car the gearbox went to neutral and stayed there (a Logitech Driving Force Pro). A clutch that would sit on the throttle's or the brake's axis is now left out, and `play.err` says so. A clutch you name in `PS3_WHEEL_PEDALS` is kept as given; `clutch=none` says "no clutch" outright.
- The Driving Force Pro gets a layout of its own: throttle Y, brake RZ, no clutch. Before, its brake pedal was taken as the clutch unless the pedals were set by hand.
- A two-pedal wheel whose brake isn't where the usual layout puts it now uses its second pedal as the brake.
- Checked with a test of the pedal mapping on ten layouts (his Driving Force Pro before and after, a G27, pedals named and not); not tried with a real wheel here.

🧪 **Test builds are easy to find, and every one has its notes**
- The launcher's **Updates** page has a **Try test build N** button right next to **Update now**: amber when there's a test build newer than the release, greyed ("No test build now") otherwise, with a line saying what a test build is. It asks once before switching.
- On a test build, **Update now** reads **Back to the release**, and a newer test build shows as **Update to test build N**. Saves and settings stay either way.
- Every test build has its own notes: on the launcher's Updates page (a **Test build N** tab beside the release's notes), as a **pre-release** on GitHub's Releases page (tag `test-build-N`), and as a post in the Discord's new **#gt5-test-builds** channel.
- `update.ps1 -Test` no longer takes a copy back to a test build older than the newest release: it says so and stays.

## 25 Nov 2026

🏷️ Released as **v0.1.117**

💾 **The game's own "Installing data" no longer stops at about 18 %** ([#59](https://github.com/MormonFTP-hub/gt5-recomp/issues/59), thanks juhhblink-code)
- On a game update (1.05 and later), answering Yes to "Data Installation Recommendation" copied about 2,200 files and then stopped for good at about 18 %, and Cancel did nothing.
- The same fault could leave a black screen after the first screens (seen in a player's log from the US disc) or stop the game loading anything partway through a long session (a US 2.11 log).
- The cause was in the port, not the game: the part of the game that unpacks data ends each piece of work with a jump back that the port didn't count, and after about 4,000 of them the port stopped running some of that part's code. It now counts them back.
- Tested on the European disc with update 2.11: the install finishes (4.6 GB in about 7 minutes here), Cancel closes the box, an install that was cut off carries on where it stopped, and races run from the installed data. Not tried: the US disc, updates 1.05 and 2.17.
- `GT5_LONGJMP_DEPTH=0` in `settings.bat` puts the old behaviour back, for comparing.

🌙 **A night cockpit at 4K or 5K is no longer too dark** ([#51](https://github.com/MormonFTP-hub/gt5-recomp/issues/51), thanks Keduboneur78)
- GT5 sets the picture's brightness from a tiny thumbnail of the scene that it reads back every frame. Above 1080 (Resolution 4K, 5K and the steps between) the port read only a quarter (4K) to a seventh (5K) of that thumbnail, so a small bright thing that stays still on screen, such as a lit gauge, could make a night cockpit nearly black. It now measures the whole picture, as at 1080.
- Measured on a paused race: the brightness at 4K was 8-10 % off the 1080 value before, and within 1.5 % now (DirectX 12 and Vulkan). Not tried: the Zonda of the report, the US disc, 5K pictures.
- `LD_RB_POINT=1` in `settings.bat` puts the old way back, for comparing.

🧮 **Test build 38: less work per frame on the drawing thread; split screen with DLSS; field of view for the outside views**
- Where the game's own SPU jobs write a car's vertices and its list of triangles afresh every frame (the car on show in the menus, a pack of cars close by), the port turns about 166,000 vertices a frame into the form the graphics card is given. That code decided how to read each value again for every attribute of every vertex. It now decides once per attribute and runs one tight loop for each kind: the same bytes out, 2 to 6 times as fast. Checked two ways: offline, against the old code on 500,000 random draws (0 different), and in the game, converting both ways and comparing every draw (`LD_VX_RUN=2`: 0 different).
- The same draws were walked two more times than needed before their vertices were de-duplicated; what the first walk finds is now kept.
- Calls handed to the recording thread are passed on once per draw, not once per call.
- Measured on the test PC on the car screen in Arcade (1,049 draws, 166,000 vertices a frame), Europe 1.00, DirectX 12: the drawing thread's work per frame went from 12.5 ms to 11.2 ms. That screen already ran at 60 frames a second and still does: this is room to spare, not a higher frame rate.
- **Split screen with DLSS on showed player 1 in both halves** ([#50](https://github.com/MormonFTP-hub/gt5-recomp/issues/50)). DLSS replaced the scene's picture for the rest of the frame, and in two-player split screen the game draws the second view into the same picture afterwards. DLSS now steps aside while two views are on screen (the F1 menu says so); one-player racing is unchanged. Not checked: frame generation in split screen.
- **A PS4 controller (DualShock 4) connected by Bluetooth was never read** ([#58](https://github.com/MormonFTP-hub/gt5-recomp/issues/58)): Windows hands its reports at 547 bytes and the port read into 128, so every read failed and the pad was opened again in a loop. The read now takes the controller's own length, and a pad that gives no report is tried again after a pause with the reason in the log. Not tried with a real DualShock 4 here.
- **Launcher: the mouse wheel changed settings by itself.** Scrolling a page with the wheel moved whatever list or number the pointer passed over, without a click; on the Display page that could switch Renderer from DirectX 12 to Vulkan. The wheel now scrolls the page; an open list and a number you clicked into still take it. If your launcher shows Vulkan and you did not choose it, set Renderer back to DirectX 12.
- **New: field of view for the outside race views** (bumper, roof and chase), like the cockpit one (asked for by Arpadiam on Discord): "Outside views: field of view" on the Game page of the F1 menu (changes live, mid-race) and "Outside views' field of view" on the launcher's Game page, where the "Cockpit view" group is now called "Camera". Left at "As in the game", nothing changes. In `settings.bat` it is `PS3_OUTSIDE_FOV` (degrees, negative is narrower).
  - The cockpit view and its mirror, the replay's TV cameras, the free camera and the menus are not affected. The small rear-view mirror at the top of the bumper view widens and narrows with it.
  - Tried on the European disc 1.00 with DirectX 12 and Vulkan. The camera code it needs is also in the Asian disc, 2.01, 2.11 and 2.17 (found by name, not tried in the game); no US disc was at hand. Not tried: split screen, the look-back button.
- Tried and left off: a helper thread that converts while the drawing thread goes on (`LD_VX_ASYNC=1`: 0.3 ms less on that screen for one more busy core), and keeping converted vertices across frames by their arrays alone (`LD_VC_RANGE=1`: on that screen the game moves the vertices every frame too, so there is nothing to keep).
- Measured and ruled out: a 120-a-second screen-refresh beat does not give more real frames (the game then drew 49 a second and its menus stopped taking input), and making every game thread prefer the fast cores of a mixed CPU cost frames (60 down to 44 on that screen).
- `LD_VX_RUN=0` and `LD_REC_BATCH=0` in `settings.bat` put the old ways back, for comparing.

⏱️ **Test build 37: frames come evenly spaced** (the game looked less smooth than its frame rate said)
- At a steady 60 frames a second the frames were not 16.7 ms apart: in a race they came anywhere from 12 to 21 ms apart, often a short one after a long one, and with frame generation the made frames inherited that (steps of 4 to 13 ms). The frame rate counter still said 60.
- The cause was the port's own clock for the screen refresh ("vblank"), which the game starts every frame on. The port fired it from the loop that also walks the game's drawing commands: only after that loop's wait of up to 4 ms, and never while it was busy drawing, so each beat reached the game up to 4-8 ms late, by a different amount each time.
- The beat now has a thread of its own that fires every 16.683 ms whatever else is going on, and that thread calls the game's refresh and flip handlers itself, as the PS3's own interrupt thread does.
- Measured on the test PC over 300 race frames in a row, Europe 1.00, DirectX 12: with DLSS, frame generation 2x and vertical sync off, frames within 1 ms of 16.7 ms went from 22 % to 99 %, and the average change from one frame's time to the next from 5.1 ms to 0.4 ms. At default settings: 58 % to 99 %, 3.0 ms to 0.3 ms. The frame rate itself is unchanged.
- `PS3_VBLANK_THREAD=0` in `settings.bat` puts the old clock back, for comparing.

## 24 Nov 2026

🎥 **Test build 36: a free camera** (asked for on Discord: Arcade has no Photo Mode)
- In a race or a replay, **F6** takes the camera off the car and lets you fly it anywhere; F6 again goes back. It starts exactly where the game's camera was, and the car gets no input meanwhile. Pause first (Start) to look around a frozen moment.
- Keyboard and mouse: W A S D move, Q / E down and up, Shift faster, Ctrl slower, the mouse looks, the wheel (or + / -) zooms, the middle button (or R) puts the zoom back. Controller: left stick moves, right stick looks, the triggers go down and up, L1 / R1 slower and faster, the d-pad zooms, R3 puts the zoom back.
- In-game menu, Game page: **Free camera** switches it, **Free camera key** changes F6. Off until you use it; the game is untouched until then.
- Works on every renderer and release that has GT5's race camera (found by its name, checked on Europe 1.00, 2.11, 2.17 and Asia 1.00, 2.01; run on Europe 1.00 with DirectX 12 and Vulkan, in a race, paused, and in a replay). Not tried: a real mouse with the window in front, a real controller, North America.

🖥️ **Resolution 5K in the 1080 video mode**: the right part of the 3D picture no longer goes black, and DLSS keeps working there (it switched itself off before) ([#57](https://github.com/MormonFTP-hub/gt5-recomp/issues/57), thanks Keduboneur78). The depth buffer may now hold two frames' worth of points (it was cut at one, which on the US 2.11 game's wider race picture cut the right part off), and when a picture is wider than DLSS takes, DLSS makes the largest one of the same shape it does take. Run on Europe 1.00 at a resolution high enough to reach both limits; the US 2.11 game itself could not be run here. DirectX 12 only (Vulkan already lowered the scale to fit).

Checked on the test PC: the picture check, a race with DLSS, frame generation and a 1440p render target at 57-60 fps, as before.

⚙️ **Test build 35: the SPU code runs without the run-time dispatcher**
- In a race the converted SPU code asked the dispatcher "where does this branch go" about a million times every 5 seconds. On Europe 1.00 it is now about 3,800 times: the rest are answered at build time. What is left are interrupt returns and three return points that have to pass the dispatcher.
- **This is not a speed-up**: two alternating before / after pairs on the test PC gave the same CPU use and the same frame rate. It is a step of making the SPU side static.
- Every SPU program in the executable is now found by what it is, not by a list, and converted at setup. Setup says so plainly when one can't be prepared; a game copy nobody has converted yet falls back to converting what can be, as before.
- **Game updates get it too.** On Europe 2.11 with the Master Mod, in a 16-car race at Rome, a copy updated and built the way a player's is went from about 1.5 million look-ups every 5 seconds to about 15,000. One job that only the updates have keeps 24 routines the converter doesn't convert (its jump table is longer than the converter reads), so the SPU interpreter stays in the game as the last resort: a build without it stopped that job and hung 2.11 on the test PC, and was never published. Converting those routines is written but not proven yet.
- Checked on Europe 1.00: a compare race with every direct branch checked against the dispatcher (595 million in the car cull job, 197 million in the job manager, 155 million in the drawing job: 0 mismatches) and the picture check. Checked on Europe 2.11 with the Master Mod, in the test install after a player's update: a 16-car race at Rome at 56-58 fps, nothing interpreted in that run. Not run: North America, Asia, 2.01, 2.17.
- Every copy converts the game code again once with this build (about 3 minutes on the test PC) and rebuilds.

🖥️ **Ultrawide on game updates and the Asian disc**: the picture-shape constants were known for the European 1.00 disc only; they are now found by the code that reads them, on every release (2.11 and 2.17 keep three). Seen on Europe 2.11: menus stay a centred 16:9 block, the race view is wider with the HUD centred. Not run on the others.

🧩 **One missing system function filled in** (`cellVideoOutGetScreenSize`, which only the game updates ask for).

📝 **Shaders before the first start: tried, measured, not switched on.** The game can now look through all of its own files for shader programs without a window (18,813 files in about 6 minutes, 27,400 programs). But from a cold start over the same driven route, making nothing ahead gave 3 slow frames (1.4 s in all); every vertex shader ahead (44 s, 104 MB) gave 3 (1.2 s); four guessed variants of every pixel shader as well (18 minutes on 32 threads, 9.8 GB) gave 3 (2.5 s). The background compile and the stand-in already carry a first visit, so this stays a tool (`gt5.exe --collect-shaders`, off) and is not part of setup.

🏷️ Released as **v0.1.116**

🚚 **Move the game to another drive (an SSD) without installing it again**

- **An install folder can be moved or copied to another drive** (asked on Discord: "put everything on my SSD or install everything again?"). Move the whole folder; game files, saves, settings and the shader cache go with it. How to: README, [Move the game](README.md#move).
  - The launcher, started from the new place, points the desktop shortcut there, and only when the shortcut leads nowhere (another install's shortcut is left alone).
  - The next update (or `setup.bat`) makes the tools' Python environment again from the port's own Python, which moved along, when it still names the old place or another copy's.
  - The build folder is set up again and the game compiled once more (`scripts\build.cmd`): CMake keeps the folder's full path and wouldn't build anywhere else. It tells a moved or copied build folder from its own by a file it puts there, so letter case, slashes and links in the path don't matter.

🏷️ Released as **v0.1.115**

🧹 **Setup needs only your game: no PS3 system software file, and RPCS3 is not used anywhere**
- **The installer asks for two things now: your game and a folder.** `PS3UPDAT.PUP` is no longer asked for. The game never reads the PS3's system files: neither the 1.00 nor the 2.11 executable names that folder, every system function the game calls is the port's own code, and with the folder empty and every file access logged, Europe 1.00 and Europe 2.11 with the Master Mod both went from start through the menus into a race without one access to it. GT Mode and Photo Mode were not driven in that check.
  - An existing install needs nothing done; its `GT5\dev_flash` folder is no longer used and can be deleted (about 190 MB).
- **Game updates and DLC packages (`.pkg`) are unpacked by the port's own tool**, no longer by RPCS3 (which was fetched for it, and whose window had to be answered by a script). Each package's own checksum is checked before anything is written, updates go in order, and a file that is there is replaced only where the package says so.
  - Checked against RPCS3: Europe's updates 1.05 to 2.11 give the same 21,531 files (3.9 GB), byte for byte.
  - **Help** > **Game version and DLC** uses it too: the disc version to 2.11 took 96 seconds on the test PC with the packages already downloaded; going on to 2.17, back to 1.06, to 1.00 and to 2.01 all worked, and the 2.11 and 2.17 executables came out byte for byte as RPCS3 unlocks them.
  - An update given without the ones before it, and a damaged package, are refused before anything is written.
  - Not checked: DLC packages (none on the test PC) and the other regions' packages.
- **An update's executable is unlocked by the port's own tool** (as the disc's already was). The installer no longer fetches RPCS3 as a fallback.
- **Setting up by hand** (`setup.bat`, and `setup.sh` on Linux): setup unlocks your disc's `EBOOT.BIN` itself; the steps "install the firmware in RPCS3" and "decrypt the executable in RPCS3" are gone. Not run on a Linux PC yet.
- The keys still come from a public text file (RPCS3's source on GitHub, at a pinned commit, checked by SHA-256): this project publishes no keys.

🏷️ Released as **v0.1.114**

🐧 **Linux: no more black screen at start when the sound goes through PulseAudio or PipeWire**

- **Linux: the game no longer hangs on a black screen at start when the sound goes through PulseAudio** (or PipeWire's PulseAudio service), [#20](https://github.com/MormonFTP-hub/gt5-recomp/issues/20), found by melroy89. SDL 2.30.0, the version Ubuntu 24.04 and Linux Mint 22 ship, starts a helper thread with a 256 KiB stack. This program's smallest thread stack is about 344 KiB because its per-thread data is large, so that thread never started and SDL waited for it forever.
  - The game now gives a thread like that a second try with a bigger stack (1 MiB) and says so in the log: `[threads] a library asked for a 256 KiB thread stack...`. A thread that starts the first time is untouched.
  - SDL 2.30.12 and later no longer wait for a thread that didn't start; the fix works with either. `SDL_AUDIODRIVER` overrides in `settings.sh` aren't needed for this any more. Windows is not affected.

🏷️ Released as **v0.1.113**

🎮 **Wheels: each pedal can be on a device of its own**, and the in-game menu takes a pedal from whichever device you push it on
🎡 **Wheel bases that don't call themselves a wheel are found by themselves** (a MOZA R5 Base was passed over)

- **Each pedal can come from a device of its own** (asked for on Discord: a player's throttle and clutch are one USB device and his brake another).
  - In the game, **F1** > **Controls** > **Wheel buttons and pedals**: press Enter on a pedal's row and push that pedal down. While the menu is open the port now reads every connected controller, and the pedal keeps both the axis and the device it moved on; the row shows that device's name. Restart the game afterwards, as for the other rows.
  - Or in `settings.bat`: `PS3_WHEEL_THROTTLE_DEVICE`, `PS3_WHEEL_BRAKE_DEVICE` and `PS3_WHEEL_CLUTCH_DEVICE` (part of the device's name or its `VID:PID`, or `wheel` for the wheel's own pedal), over `PS3_WHEEL_PEDAL_DEVICE` for the rest. The axis is still the one `PS3_WHEEL_PEDALS` names (unset: that device's first axis).
  - Throttle and brake on one shared axis (older wheels) still work as before when both are on one device. Not tried with real pedals here: the test PC has no wheel.
- **Wheel bases that don't call themselves a wheel are found by themselves** (Discord): a MOZA R5 Base was listed in the log but passed over, as Windows calls it neither a driving device nor a wheel and its name has no "wheel" in it. Any device with force feedback that isn't a gamepad now counts as a wheel. Until now `set "PS3_WHEEL=MOZA"` (part of its name) was the way round it, and still works.

## 23 Nov 2026

🏷️ Released as **v0.1.112**

🔢 **Pick the game's version in the launcher** (Help > Game version and DLC): 1.00 to 2.17, or 2.11 for the Master Mod, with Sony's own updates downloaded and checked for you

- **Pick the game's version in the launcher**: *Help > Game version and DLC* shows the version the game is at and changes it to any other: 1.00 (the disc), any official update up to 2.17, or 2.11 for the Master Mod (asked for on Discord). How to: README, [Game version](README.md#game-version).
  - The updates come straight from Sony's update server, the packages a PS3 or RPCS3 gets. Each one is used only when its size and SHA-1 are the ones in Sony's own list (`GT5\scripts\gt5_updates.txt`, read over HTTPS checked against the Sony root certificates in the PS3's own firmware), so the plain-HTTP download can't be swapped for anything else.
  - Then they're installed through the install's own RPCS3 (`tools\rpcs3`, never yours) and the game is built for that version, as after Install .pkg. Going back installs from 1.05 again; 1.00 removes the update data. The installed data and executable are set aside first and put back if anything fails. Downloads are kept in `downloads\game-updates`.
  - Not while a game mod is installed. Europe, North America, Asia and Japan.
  - DLC is bought content and can't be downloaded: the window's *Install DLC (.pkg)* button takes the packages you have, as before.

🏷️ Released as **v0.1.111**

Everything from test builds 26 to 33 in one release. The update converts the game code again once and
rebuilds (about 10 to 20 minutes); saves and settings stay. In short, with the details below and under 22 Nov:

⚡ **All SPU code runs as converted code, and the first geometry jobs are native**
🏁 **Shorter stalls while the game loads and streams data** (a likely cause of Rome's 3-5 fps, #52)
🧰 **A batch of small speed and stability fixes**: waiting threads, SPU job order, drawing
🧩 **The GT5 Master Mod installs from the launcher** (Help > Install a game mod)
🔁 **Game updates: the launcher builds the game by itself afterwards**, and 2.xx gets the faster SPU code too
🎮 **Wheels whose pedals or buttons are a USB device of their own** (#55)
💾 **Saves go into the game's own folder on every PC**
🖥️ **Frame generation on 60 Hz screens** (#53), Vertical sync in the launcher, a `[SLOW]` report in the log

- **Wheels whose pedals or buttons are a USB device of their own** ([#55](https://github.com/MormonFTP-hub/gt5-recomp/issues/55)): a direct-drive base with separate pedals, a rim or a button box on its own USB. Until now the port read the steering, the pedals and the buttons from one device, the base. Now the pedals and the buttons can each come from another device, as RPCS3's G27 lets each part come from any device; the base keeps the steering and the force feedback.
  - In the game: **F1** > **Controls** > **Wheel buttons and pedals** has **Pedals from** and **Buttons from**, which step through the controllers found. The pedal and button rows below then set that device's pedals and buttons by pressing them, as before.
  - Or in `settings.bat`: `PS3_WHEEL_PEDAL_DEVICE` and `PS3_WHEEL_BUTTON_DEVICE`, part of the device's name or its `VID:PID`. Unless `PS3_WHEEL_PEDALS` names them, a pedal device's first three axes are throttle, brake and clutch.
  - That device is only read, never held: its own software and other programs keep working. Each one gets the same care as the base: rest points from its first real report, pedals released and buttons up while it doesn't answer, looked for again when it's unplugged.
  - Not tried with real separate pedals yet (the test PC has no wheel): `PS3_WHEEL_TRACE=1` logs the pedals' device's axes too.
- **Saves go into the game's own folder on every PC.** On one player's PC the game saved straight into `savedata\` instead of `savedata\BCES00569-GAME`, and then found nothing to load at the next start. The port handed the save folder's name on with the wrong kind of address, which only goes wrong where Windows puts the game's memory low in the address space (as with Windows' memory randomisation switched off): there the name came out empty. Every other player's log has the right folder.
  - If you've been copying your save into `BCES00569-GAME` by hand: from this build the game saves there itself. Once it has saved once, the leftover `GT5.0`, `ICON0.PNG` and `PIC1.PNG` straight in `savedata\` can go.
- **Linux: the build links again** ([#20](https://github.com/MormonFTP-hub/gt5-recomp/issues/20)). Since test build 26 the converted SPU code has a second file per job (`spu_anyaddr.c`), which the Linux build didn't list.
  - For the black window that stops at `[cellAudio] Init()`: `play.err` now names each step of starting the sound (SDL's sound part, its driver, opening the device, playing), so a log shows which one it stops in. Not fixed yet; `SDL_AUDIODRIVER=dummy` starts the game without sound meanwhile.

- **Shorter stalls while the game loads and streams data**, a likely cause of Rome dropping to 3-5 fps ([#52](https://github.com/MormonFTP-hub/gt5-recomp/issues/52)). While it loads, GT5's job manager repeats one small memory transfer a fixed number of times (375). The port took anything past 256 repeats for a job that was stuck waiting, and slept between the rest, a millisecond at a time by Windows' timer, with the frame waiting for it: about 140 ms per such wait at best, and about 600 ms where Windows gives the game a coarse timer (a covered or minimised window). Now nothing sleeps in the first 10 ms of such a wait, and a wait that really is long naps half a millisecond at a time on a precise timer.
  - Measured on Europe 2.11 with the Master Mod, from the menus into a 16-car race at Rome: slow frames added up to 16-22 s before and 7 s after, and the fixed-count waits went from 60-600 ms each to under a millisecond.
  - Not yet confirmed by a player at the part of Rome where it drops: please try it there.
  - The GT6 port [Project Grand Tourer Advanced](https://github.com/PrimeTimerer/Project-Grand-Tourer-Advanced) had found the coarse clock in the same code of the shared engine; reading their fix is what pointed here.
- **A batch of small fixes that add up**, most of them found by comparing with the GT6 port [Project Grand Tourer Advanced](https://github.com/PrimeTimerer/Project-Grand-Tourer-Advanced), which had met the same things in the shared engine:
  - **Waiting and threads:**
    - A thread woken from a condition wait now gets its lock handed over, as on the PS3. Before, another thread could take the lock first and a wake-up could be lost: a possible cause of the rare freezes on loading screens (`PS3_LWCOND_HANDOFF=0` is the old way).
    - A game thread that ended could leave its slot marked as still in use, for good. After enough of them the game could start no more threads.
    - Sleeps of a millisecond or more use a precise timer; before, they were as long as Windows' timer tick, which is coarse when the game's window is covered.
    - The frame loop asks Windows for window messages at most once a millisecond (it asked thousands of times a second), and three settings it read on every pass are read once.
  - **SPU jobs:** the job workloads take the SPUs in the order of their priorities, as the PS3's own scheduler does (ours took turns; in a 16-car race the game's highest-priority workload found every SPU taken 1,500-2,000 times a second). Two small speed-ups in the converted job code (whole-number to float conversion, and the check after every call).
  - **Drawing:**
    - A full vertex cache gives up its least-used eighth; it used to wait for the graphics card and empty all of itself, then convert everything again.
    - The memos for shader programs hold 1024 vertex programs and 2048 fragment programs (8 and 128 before); the pipeline lookup went from 0.85 to 0.65 ms a frame in a 12-car race on the test PC.
    - Draws whose indices cover nearly all of their vertex range skip the de-duplication step.
    - Textures and render targets are found through an index, not by scanning their lists.
    - The command ring ends one word early, as the PS3's library leaves it.
  - **Launcher:** after a game update is installed, the launcher builds the game for it by itself (it used to say "run setup.bat"). `Update.bat` no longer stops at "Already on ..." when the game's executable has changed since the last build.
  - Checked on Europe 1.00 (the driven race and the picture check: the drawing thread's work per frame went from 5.1-5.6 to 4.5-5.0 ms, the frame rate itself is the same 55 there) and on Europe 2.11 with the Master Mod at Rome. Each part can be switched off by itself if something turns up.
- **The GT5 Master Mod installs from the launcher**: **Help** > **Install a game mod (.zip)** (or `GT5\scripts\install_mod.ps1 <the zip>`). Until now it took installing the mod in RPCS3 and copying folders over by hand. How to: README, [Game mods](README.md#game-mods).
  - It needs the game at update 2.11 and the mod's zip for your release of the game (Europe, North America ...). The zip is checked against the installed game first: a wrong version or another region's zip is refused before anything is changed.
  - The game files the mod replaces are kept, so the same button removes the mod again (it reads **Remove the game mod** while one is installed).
  - Checked with the Master Mod 2.0.0a on Europe 2.11: the result is file for file what copying the mod by hand gives, the game shows the mod's menus and news and Arcade's Master level, and a 16-car race and a time trial at Rome ran at 55-58 fps on the test PC. Removing it gives back the plain 2.11 files exactly. The North America zip passes the same checks against its own original files and is refused on the European game; the North America game itself hasn't been run here.
  - With the mod the game copies files from the disc again the first time each track or car is used, and stutters while it does (slow frames of 0.3 to 1 s for some seconds on the test PC).

## 22 Nov 2026

- **All SPU code runs as converted code**: nothing is interpreted during play any more (it was about 186,000 instructions a second), every address of every job image can be entered as converted code, and run-time branch look-ups are down by about nine tenths. Every copy converts the game code again once after this update (a few minutes), then rebuilds (the build is about two and a half minutes longer).
- **Three geometry jobs run as native code**, generated on your PC at build time from your own game files (Europe 1.00): the car cull job about 12 % less time per job, two others 38 % and 4 %. The model drawing job stays as converted code: with the static conversion it is faster that way.
- **The car cull job's batch routine is hand-written native code** (about twice as fast).
- **Fix for a rare freeze** at start-up or on a loading screen: a newly added job workload could lose its limit to a job thread writing the same memory at that instant, and then never ran.
- **Missing system functions** filled in. One was a real fault: the music decoder's memory was set up at address 0.
- 36 small maths and string functions of the main-CPU code as native code, and the way to add more without converting the game again.
- Groundwork, switched off for now: the game can read the shader programs in its own files (about 12,800 found in a test) without filling the game's hard-disk cache. Preparing them before the game starts is not finished.
- **Frame generation on 60 Hz screens** ([#53](https://github.com/MormonFTP-hub/gt5-recomp/issues/53)), two fixes that go together:
  - At **Frame rate 30** the game draws 31-32 frames a second, which on a 60 Hz screen counted as "no room" for a made frame, so frame generation switched itself off at exactly the setting it is for. Where the drawn rate is within 8 % of its steady share of the screen, the room is now counted at that share (30 drawn, 60 shown).
  - When it did make frames, a 60 Hz screen could settle at **half the drawn rate** (15 drawn, the game waiting 55-83 % of the time). The frames were paced on the measured time between drawn frames, which included the game's wait for the presenter: a present that missed a refresh waited for the next, the wait made the step longer, and it fed itself. Frames are now paced on the game's own frame time, without that wait.
  - Worked out from players' logs; not yet tried on a 60 Hz screen.
- **Linux: SDL's start-up one part at a time** ([#20](https://github.com/MormonFTP-hub/gt5-recomp/issues/20)). The sound, the controllers and the Vulkan window started SDL on three threads at once, which SDL2 doesn't allow; on one PC the game stopped for good at the sound's start (black window). Not yet tried on that PC.
- **A `[SLOW]` report in the log** ([#52](https://github.com/MormonFTP-hub/gt5-recomp/issues/52)): when the game keeps drawing but under 6 frames a second for 6 seconds, `logs\play.err` says which threads are busy and what they run, as the `[HANG]` report does for a stop. For Rome's 3-5 fps on 2.11 + Master Mod. `PS3_SLOW_FPS=0` turns it off.
- **Launcher: Vertical sync** on the Display page, the same setting as in the game's menu ([#48](https://github.com/MormonFTP-hub/gt5-recomp/issues/48)).
- **Game updates (2.01, 2.11, 2.17) get the converted and native SPU code too.** The lists behind the lines above named each job by its address in the 1.00 disc's executable, and the updates moved every job: on an update about 70,000 instructions a second were still interpreted and the native car cull job was not used. Jobs are now recognised by their contents, whatever the release. Checked on Europe 2.11 in an Arcade race at Rome: nothing interpreted, the native cull job runs, the picture is right. 2.17 carries 2.11's jobs byte for byte; 2.01 and 2.17 themselves have not been run yet. Every copy converts the SPU code again once after this update (the 1.00 discs get the same code as before).
- **Installing game updates with the newest RPCS3.** RPCS3 0.0.43 asks its question differently (an Install button, with "Precompile caches" ticked), so **Help** > **Install a game update or DLC (.pkg)** stopped at "RPCS3 didn't offer to install it". It answers that form too now, with every tick box cleared (no shortcuts, no cache precompiling). Checked by installing Europe 1.06 to 2.11, 20 packages in a row.

🏷️ Released as **v0.1.110**

📦 **Installing game updates (.pkg) no longer stops at "RPCS3 wasn't found"**
- The launcher's **Help** > **Install a game update or DLC (.pkg)** installs the packages with RPCS3. Installs
  since v0.1.105 no longer bring RPCS3 along, so a player without it, or with RPCS3 in a folder the search
  didn't look in, got "RPCS3 wasn't found" and a command-line option to fix it (reported on Discord).
- It now also looks in the packages' own folder and the folders above it (a `PS3` folder that holds both
  RPCS3 and the downloaded updates). With none on the PC, it gets RPCS3 itself into `tools\rpcs3`, once:
  the newest Windows build from RPCS3's GitHub releases, checked against the SHA-256 published with it,
  without its welcome box or update check. Then it goes on as before.
- Checked with RPCS3 two folders above the package (found), and with none on the PC (downloaded, checksum
  matched, unpacked, and reused by the next run). The package install itself is unchanged.

📝 **README: where saves are, and how to bring one over from RPCS3** (FAQ, `#saves`)
- The save folder named after your disc, the whole-folder copy from RPCS3's `savedata`, and why files put
  straight into `savedata` aren't seen (#47).

## 20 Nov 2026

🏷️ Released as **v0.1.109**

- **Installer:** when Git can't use its own certificate file ("error adding trust anchors", a damaged Git for Windows, #46), downloading the code is tried again through Windows' certificate store, and the install keeps that setting so updates work too. Checked with a broken certificate file in Git's global settings (the retry gets through) and on a normal PC (nothing changes).
- **Nothing left out while shaders build** (DirectX 12, part of Asynchronous shader loading): an object whose own shader is still being built is drawn at once with a general stand-in and switched over when the real one is ready. The stand-in's own shaders are built once in the "Preparing shaders" step (about 20 seconds). On a PC that has not played yet, about one part in fifty still goes missing for a moment (55 draws in a first race, against about 2,500 before); with a new car or track on a PC that has played, about one in twenty. The stand-in also draws most of the passes the game used to wait for (shadow maps, passes that read a rendered picture), so a first session waits about 0.3 seconds in all where it waited over a second.

## 19 Nov 2026

- **Button symbols** (Controls, a choice; the game's own by default): the game's menus can show Xbox buttons or your keyboard keys in place of the PlayStation symbols, on the help bars and on the Options controller picture. Checked on Europe 1.00; a release with other pictures keeps its own.
- **After a crash or a freeze** the launcher offers **Save a report**: one ZIP of the logs with your user name and folders taken out, to attach on the report page. Nothing is sent by itself.
- The log's frame generation line no longer repeats many times a minute.
- The two extra job threads follow the priorities of the SPU they stand in for.
- **Frame generation** makes frames on every screen: replays, the pre-race screen, menus and pause, at 30 drawn as well as 60.
- **Shaders are prepared before the game starts** (a short step in the launcher, after updates and when graphics settings change).
- **Shorter freezes** when new shaders are needed: they build on all the PC's cores.
- **Asynchronous shader loading** (Display, on by default): no pause when a car or track first appears; a part can show up a moment late instead.
- **Faster start with a big shader cache**: the cache is usable at once; a long pause at the first menu is gone.
- If the game ever stops drawing for 8 seconds, the log now says where it is stuck, with the state of the game's job system.
- Long sessions: the runtime's lock table no longer fills up (a fix first made in Project Tourline 5, MIT, adapted).
- Groundwork for building shaders before you reach a new car or track: the game can look through its own model files in the background (Europe and Asia 1.00; it stays idle until a list of known shaders ships).
- **Pixel shaders build about a third faster.** Every PC builds them again once after this update (before the game starts where it can).

## 18 Nov 2026

- **Lighter on the CPU**: less work around every SPU job, the first native code for the biggest one, and SPU code that branches straight to where it is going.
- **Frame rate**: 60 or 30 (in the game's menu and the launcher); Frame generation doubles either.
- **Controller**: the buttons are the game's own again by default; throttle and brake on the triggers is a choice (Controls, Triggers).
- **Vulkan**: the Resolution setting (up to 5K) and NVIDIA DLSS / DLAA work.
- **DirectX 12**: frames no longer wait on the graphics card's whole queue; a little less work for the render threads.

🏷️ Released as **v0.1.108**

- **Fills the screen**: no black border.
- **Shadows**: sharper, with a new Shadows setting (Standard / High / Ultra), and several fixes.
- **Sharper textures** on the road and on cars.
- **DLSS / DLAA and Resolution** work on every 3D screen, not only in races.
- **Frame generation**: one switch. Uses NVIDIA DLSS, AMD FSR 3 or the built-in generator, and shows which.
- **In-game menu (F1)**: readable at any window size, fewer options, one Resolution setting.
- **F11 / Alt+Enter**: full screen.
- **Less stutter** when a car or a track loads.
- **Controller**: the triggers are throttle and brake (analog), the bumpers shift.
- **Quitting**: Esc asks in the game, with a controller too, and saves are flushed.
- **Sound**: follows the Windows output device; new Volume and Mute in the background.
- **Window**: starts borderless, sharp at any Windows scaling, keeps its shape at any size.
- **Vulkan**: the in-game menu (F1), F11, fills the screen, starts borderless, sharper shadows and textures, vertical sync Off; set up at install.
- **In-game menu (F1)** pauses the race and resumes it when closed.
- **Launcher**: resizable, no console windows, settings match the game's.
- **Installer**: checks the PC first; Vulkan and FSR 3 are set up during the install.

## 17 Nov 2026

🏷️ Released as **v0.1.107**

🧪 **A test channel**
- `update.ps1 -Test` switches an install to the test build: changes that are still being tried out, kept on
  a branch of their own (`test`) that releases, new installs and the launcher's Update never point at.
  A plain `update.ps1` (or Update.bat, or the launcher's Update) goes back to the newest release. When
  there is no test build it says so.

🏷️ Released as **v0.1.106**

🎨 **Installer: a calmer look and plainer words**
- The header is dark slate with a blue progress bar and spinner (it was a large red band, which looked
  alarming); red is kept for an actual failure. The window is titled **GT5 Recomp**.
- The steps and status lines say what is happening in a few plain words ("Build tools", "Converting the
  game", "Done") without tool names or file names. The specifics are still in Details and in the log.
- Notes that don't need the player (a fallback that worked, a compiler retry, processors left out by the
  check) no longer appear in the main window; they are in Details and the log.

🏷️ Released as **v0.1.105**

🪟 **The installer is one window now, installs nothing into Windows, and no longer needs RPCS3**
- **One window from start to finish.** After Install the same window shows the eight steps (done,
  running, waiting), one line saying what is happening and roughly how long it takes, a progress bar
  with real figures (download bytes, files copied, functions generated, the compiler's file count), and a
  Details button with the full text. The command prompt that used to scroll for an hour is gone (the
  .bat's own console closes after a fraction of a second).
- **Questions are part of the window.** Microsoft's licence for the compiler libraries is a page with
  the link and a tick box that only you can tick (it used to be "type yes" in the console). Nothing else
  asks anything.
- **When something stops**, the window says what in a sentence, with Try again (it resumes: finished
  steps are skipped), Open the log, Copy details and Report a problem. Cancel, or closing the window,
  asks once, stops everything it started and says it is safe to run again.
- **Finish page** with Play and a tick box for the desktop shortcut.
- **No RPCS3 for the unlock steps.** The game's `EBOOT.BIN` and Sony's firmware file are now unlocked by
  the port's own small tool, `GT5\scripts\ps3_unlock.py` (Python standard library only; about 3 s for
  the firmware, under a second for the executable). It was checked byte for byte against RPCS3's output:
  the executable of the Europe 1.00 disc (and, by the tool's own tests, the Asian 1.00 disc and the 2.01
  and 2.17 updates) and all 1,075 files of firmware 4.92. Sony's keys are still not in this repository:
  the tool fetches the key tables (about 50 KB) from RPCS3's public source at a pinned commit, checked by
  SHA-256. If that fetch or the tool fails, the installer falls back to RPCS3 as before, now started
  hidden; RPCS3 is downloaded only then. Installing game-update `.pkg` files still uses RPCS3.
- **Nothing is installed into Windows any more.** Git was the last thing (winget, with a permission
  prompt): when the PC has no Git, the port fetches a portable one (Git for Windows' MinGit 2.56.1,
  38 MB, SHA-256 and signature checked) into `tools\git`, and the installer, `setup.ps1`, `update.ps1`
  (so Update.bat and the launcher's Update button), `add_vulkan.ps1` and `add_dlss.ps1` use it.
- **A PC whose processors calculate wrongly no longer breaks the install.** A fresh install on an
  i7-14700KF kept stopping in code generation with Python errors that the tools' own lines cannot
  raise. A deterministic job run on each of its 28 logical processors showed why: two of them failed it
  most of the time, the other 26 never. Setup (and the installer, before it unlocks anything) now makes
  that check, a minute or two, with the new `GT5\scripts\pc_check.py`; processors that fail are left
  out of the whole install, the player is told which, and the result is kept for 30 days. If code
  generation still stops, the check is made again with one of the lift's own jobs before the second
  try. `pc-check.ps1` runs it by hand; README, "A processor that calculates wrongly".
- Also fixed: running the installer on an existing install updates it first (the tools used to run from
  the old scripts); a download or copy that was cut short resumes (it used to count as done, or block
  the folder); an .iso is dismounted properly; output of every program reaches the log.
- Tested on this PC up to the build (new install with no Git, existing install, the licence page,
  a forced failure, cancel, both unlock routes). **Not tested: a whole install through the hour-long
  build with the new window**; that run is being made after this release.
- No re-lift: nothing the code generation is made from changed.

🏷️ Released as **v0.1.104**

🐍 **The port brings its own Python: none has to be installed, and the PC's own is no longer used**
- Why: the tools that turn the game's code into C++ are Python programs, and until now they ran on
  whatever Python the PC had (or the installer put Python 3.11 on the PC with winget). A fresh install
  on a player's PC stopped in "spu_jobs" with `TypeError: 'int' object does not support the context
  manager protocol` on a line with no `with` in it: an error from inside that PC's Python, which the
  tool's own line cannot raise.
- Now `setup.ps1` (and the installer, right after it downloads the code) runs the new `get-python.ps1`:
  python.org's own build of **Python 3.11.9**, the version every release is generated with, from the
  package the Python Software Foundation publishes on nuget.org. 17 MB, 43 MB unpacked, into
  `tools\python` of the install folder. The download is checked against a SHA-256 and `python.exe` must
  carry the Python Software Foundation's signature. Nothing is installed in Windows, no administrator
  rights, PATH untouched; delete the folder to remove it.
- The tools' environment (`venv`) is made from that copy. An install that already works keeps its
  environment as it is. Running `GT5-Installer.bat` again switches an existing install to the port's
  own Python (that is the fix for the install above: download the new installer and run it again).
- `GT5-Installer.bat` no longer installs Python; of the things it used to put on the PC only Git is
  left. `get-toolchain.ps1` uses the port's Python too.
- If generating the game code still stops once, `setup.ps1` and `update.ps1` run it a second time from
  the start before giving up, and the message names the Python version.
- The lift scripts themselves are unchanged, so nobody has to regenerate the game code for this update.
- Checked on made-up install folders: fetch (and a second run finding it there), a new environment made
  from it with the tools' packages installed, an existing environment kept, and one made again when the
  installer asks. The player's failure itself could not be reproduced here.

🧰 **The installer no longer installs or changes Visual Studio**
- `GT5-Installer.bat` used to install Microsoft's C++ Build Tools (about 7 GB) when no Visual Studio with
  the Clang tools was found, and on a PC that had a Visual Studio without them it opened the Visual
  Studio Installer and added several GB of workloads to it (seen on a PC with Visual Studio 2026: it
  started modifying that). Neither happens any more.
- Now: a Visual Studio that already has the Clang tools and a Windows SDK is used as it is. Otherwise the
  installer runs `get-toolchain.ps1` right after downloading the code: LLVM 19.1.5, CMake, Ninja and
  Microsoft's C/C++ libraries and Windows SDK, about 1.5 GB, all inside the install folder
  (`tools\toolchain`). No administrator rights, nothing installed in Windows, the same compiler version
  the releases are tested with; delete the folder to remove it. Microsoft's part is under Microsoft's
  licence: the installer shows the link and goes on only when you type `yes`.
- Git and Python are still installed with winget when they are missing.
- Checked on made-up install folders (a usable Visual Studio; tools already fetched; licence declined:
  nothing downloaded and a clear message; an old checkout). A whole install through this route was not
  run here, because Microsoft's licence is the player's to accept; the tools and `build.cmd`'s use of
  them are unchanged since v0.1.28.

🏷️ Released as **v0.1.103**

Superseded by v0.1.104 straight away (the same change); install v0.1.104 or later.

🏷️ Released as **v0.1.102**

🧰 **The installer no longer installs or changes Visual Studio**
- `GT5-Installer.bat` used to install Microsoft's C++ Build Tools (about 7 GB) when no Visual Studio with
  the Clang tools was found, and on a PC that had a Visual Studio without them it opened the Visual
  Studio Installer and added several GB of workloads to it (seen on a PC with Visual Studio 2026: it
  started modifying that). Neither happens any more.
- Now: a Visual Studio that already has the Clang tools and a Windows SDK is used as it is. Otherwise the
  installer runs `get-toolchain.ps1` right after downloading the code: LLVM 19.1.5, CMake, Ninja and
  Microsoft's C/C++ libraries and Windows SDK, about 1.5 GB, all inside the install folder
  (`tools\toolchain`). No administrator rights, nothing installed in Windows, the same compiler version
  the releases are tested with; delete the folder to remove it. Microsoft's part is under Microsoft's
  licence: the installer shows the link and goes on only when you type `yes`.
- Git and Python are still installed with winget when they are missing.
- Checked on made-up install folders (a usable Visual Studio; tools already fetched; licence declined:
  nothing downloaded and a clear message; an old checkout). A whole install through this route was not
  run here, because Microsoft's licence is the player's to accept; the tools and `build.cmd`'s use of
  them are unchanged since v0.1.28.

🏷️ Released as **v0.1.101**

✨ **NVIDIA DLSS and DLAA, a frame generator that uses the game's real motion, and menu fixes (DirectX 12)**
- **Anti-aliasing with NVIDIA DLSS** (RTX graphics cards). In the launcher (Display, **Anti-aliasing**) or
  in the game's menu (F1, Display): **DLAA** draws the 3D picture at full size and cleans its edges;
  **DLSS Quality / Balanced / Performance / Ultra Performance** draw it smaller and rebuild it, for slower
  cards; **custom scale** takes any share from 33% to 100% (the "DLSS custom scale" row). A **DLSS
  model** row picks NVIDIA's model (default, K, M, J, L). All of it can be changed while racing.
- DLSS is NVIDIA's software and no part of it is in this project. The first time you pick a DLSS mode
  the launcher offers to add it: it fetches NVIDIA's DLSS SDK (about 150 MB) from NVIDIA's own GitHub
  page, shows NVIDIA's licence for you to accept, checks that `nvngx_dlss.dll` is signed by NVIDIA, and
  builds a small plug-in (`gt5_upscale_dlss.dll`, this project's own source in `GT5/src/upscale`) next
  to `gt5.exe`. `GT5\scripts\add_dlss.ps1` is that step; `-Remove` takes it out again. Without it the
  game is the same as before and the DLSS choices are greyed out with the reason.
- How it fits GT5: the renderer finds the moment the 3D scene is finished and the HUD starts, gives
  DLSS the scene, its depth, a sub-pixel camera shift each frame and real motion vectors for every
  object (cars, the cockpit interior and the mirror each have their own), and hands the result to the
  game's own exposure and bloom. It works on races and replays' 3D picture; menus and the car-select
  screen are left as they are. The output is the size of the picture on screen, so it pairs with
  **Render resolution** (1440p + DLAA is a good start on a 1440p screen).
- Measured in races on an RTX 4070 Ti SUPER: DLAA in the 1080p mode cost 1 to 2 frames a second (58.5
  against 59.8, switched on and off every 10 s in one race); DLAA at a 1440p render resolution 59 fps;
  DLSS Quality there (2048x864 drawn, 3072x1296 out) 59 fps. Edge roughness on a dumped frame fell from
  20-26% of edge pixels to 12%.
- **Frame generation, presentation fixed.** Made frames were spaced as if the game always ran at exactly
  60 and, with vertical sync off, were still held to a refresh by Windows, which gave an uneven
  6 / 12 ms pattern on a 165 Hz screen. They are now spaced from the measured frame time, anchored to
  the last frame shown, and with vertical sync off presented with the tearing-capable flag (even on a
  variable-refresh screen). In a race with 2x: the game stayed at 59.5-59.9 fps, about 125 shown a
  second. A stall no longer switches it off for the rest of the run. `LD_FG_PRESENT=0` restores the old way.
- **Frame generation from the game's own motion** (menu: **Frame generation: how**; `LD_FRAMEGEN=2`).
  The old generator guesses motion from two finished pictures, HUD included, which warps the HUD and
  wobbles on fences. The new one uses the same motion vectors and depth DLSS gets and never touches
  the HUD. It makes frames in races only (menus are shown as drawn). New and still being judged; the
  old one stays the default.
- **Menu fixes.** Frame generation "Off" did not turn it off when only the multiplier was set (the row
  showed Off while it stayed on): fixed. Rows that depend on another setting are greyed out with the
  reason until they apply (DLSS model and custom scale, "how" for frame generation, window size outside
  window mode, mouse steering's numbers, the wheel's rows). The anti-aliasing and frame generation rows
  say what they are doing right now. "Resolution" is now called **PS3 video mode**, apart from Render
  resolution.
- **F8: a snapshot for bug reports.** If you see a picture fault, press F8 with the game in front: every
  picture and depth buffer the renderer holds is written to `GT5\logs\snap_<date>_<time>\` (about a
  second's pause, some hundred MB). Attach or mention it in a report. `LD_SNAP_KEY=0` turns the key off.
- Vulkan: none of this yet. No re-lift: the update rebuilds the runtime, the game's own sources and
  the launcher.

🏷️ Released as **v0.1.100**

🎛️ **In-game menu: cockpit view, mouse steering and force feedback apply while playing**
- Changed in the menu (F1), these now count at once instead of from the next start: the cockpit view's
  field of view, seat position and seat height; mouse steering's speed and self-centring; force feedback
  strength and direction. Tried in a race from the driver's seat: field of view +30 set in the menu, the
  view widened from 52.4 to 82.4 degrees there and then.
- The cockpit view's wrapper is still only put in the camera's way once one of its three settings is
  set, so a game with none of them set is untouched, as before.
- A wheel that was opened without force feedback (strength 0) is opened again with it when the strength
  comes up.
- While the menu is open the steering wheel reads centred with the pedals released, as the controller
  reads at rest.
- The menu's wheel map ("press a button on the wheel") now sees the PC wheel's own buttons and axes.
- Still from the next start, and marked so: the game's 720p / 1080p mode and screen shape, the
  renderer, the game's language, which wheel is used and its rotation, and whether the mouse steers
  (the game looks for its wheel once, at boot).
- No re-lift.

🏷️ Released as **v0.1.99**

🖥️ **Render resolution up to 5K, and a settings menu inside the game (F1) (DirectX 12)**
- **Render resolution** (launcher, Display; or the new menu): the picture is drawn at 1080p, 1440p, 4K or
  5K, whatever the game's own 720p / 1080p mode is. The game still thinks it draws its PS3 picture; every
  screen-sized target it draws into (the race, the HUD, the menus, the passes behind them) is made that
  much larger on the graphics card. Sharper, and far fewer jagged edges; on a screen smaller than the
  picture it is filtered down to the window, which smooths edges further. `LD_RES_TARGET=<lines>`
  (or `LD_RES_SCALE=<factor>`, 0.25 to 8; below 1 draws fewer pixels for a slow graphics chip).
- Measured in a race in the 1080p mode on an RTX 4070 Ti SUPER, switching to 4K while driving: 57 to 60
  frames a second before and after. The cost is the graphics card's alone; an older card will feel it.
- **The menu: F1**, or hold Select + Start on the controller. Display, Performance, Controls, Game and
  About, over the running game, with the keyboard, the mouse or the controller. It reads and writes the
  same `settings.bat` as the launcher, so the two always agree.
- Each row says when it counts. **Applies now:** render resolution, frame generation and its multiplier,
  vertical sync, window mode and window size, watch mode and how much it draws, the 30 fps Speed
  setting, how waiting threads wait, the keyboard keys (with a "press a key" map), controller in the
  background, keeping the mouse in the window. **From the next start:** the game's 720p / 1080p mode
  and screen shape (the game sizes itself from them once, at boot), the renderer, the game's language,
  the steering wheel and mouse steering, the cockpit view. Those rows say so.
- The Performance page shows the game's and the drawn frame rate, cores busy, the frame's size, the
  screen's refresh rate and the draw count; the same as a small corner readout if you switch it on.
- The game is not paused by the menu: in a race, pause first. While it is open nothing you press reaches
  the game.
- The anti-aliasing / upscaling row is there and greyed out: those modes are the next step. Until then
  a render resolution above your screen's is the anti-aliasing (4K on a 1440p screen is 2.25 samples a
  pixel).
- The menu is drawn with Dear ImGui 1.93.0 (MIT licence, unmodified, in `GT5/third_party/imgui`).
- Vulkan: neither yet. No re-lift: the update rebuilds the runtime, the game's own sources and the
  launcher.

🏷️ Released as **v0.1.98**

🎞️ **Frame rate multiplier: 2x, 3x or 4x on screens faster than 60 Hz (DirectX 12)**
- Frame generation could only fill frames the game left out (watch mode, 30 fps). It can now multiply:
  for every frame the game draws, one, two or three more are made on the graphics card and shown between
  the drawn ones, evenly spaced. Launcher, Display: **Frame rate multiplier** (`LD_FRAMEGEN_MULT=2..4`;
  it turns frame generation on by itself).
- It never makes more than the screen can show: 2x needs 120 Hz, 3x needs 180 Hz, 4x needs 240 Hz. A 144
  or 165 Hz screen gets 2x. The refresh rate is read from the screen the window is on.
- Measured in a race on a 165 Hz screen: 287 drawn and 301 made frames in 5 seconds (about 118 a second
  on screen) with the game itself at 57 frames a second, the same as without it; the thread that draws
  did not wait for the presenter at all.
- Two things had to change to get there. The first version spaced each group of frames over the whole
  frame time and waited for the screen's refresh at every present: the presenter was inside the driver
  most of the time, the drawing thread queued behind it and the game fell to 17-22 frames a second. Now
  a group's frames are timed by the presenter's own clock and presented without waiting for the
  refresh, and it stops spacing a group the moment a newer frame is waiting.
- The game still runs at 60; the newest drawn frame reaches the screen about half a frame later. Made
  frames have the usual limits: fast detail close to the camera can smear. Still marked beta.
- No re-lift: the update rebuilds the runtime and the launcher.

🏷️ Released as **v0.1.97**

🧹 **Fix: after many cars, new ones were no longer drawn (DirectX 12). And a picture check before every release**
- **The bug.** The DirectX 12 renderer kept every pipeline it ever built (one for each combination of a
  car's shaders and render states) in a table of 8192 that only grew. A long session through the
  dealerships fills it, and from then on every new pipeline's draws were dropped: new cars and scenes
  came up with parts missing until the game was restarted. A player's log showed it: 8192 pipelines,
  461,803 draws dropped ("shaders stopped compiling after visiting a few dealerships"). It is older than
  the body-panel fault of v0.1.92-v0.1.95 and has nothing to do with it.
- **The fix.** When the table fills, the pipelines no draw has asked for lately are released (idle for 30
  seconds, less if that frees too little; never one used in the last two frames, never one still being
  built), and one that is needed again is built again from the shader caches. Tested with the table made
  small (`LD_PSO_CAP`): 600 entries, one fill in a race, 257 released, no draw dropped; 150 entries, less
  than a race needs at once, 128 fills without a crash. Vulkan has the same limit in its own table; that
  one is still to do.
- **A picture check before every release.** v0.1.92-v0.1.95 went out with cars missing their body while
  every test that compares code with code passed; the test runs' own frames showed the broken car and
  were not looked at. From now on the frames of a driven run of the build (car select with the car at an
  angle, the race) are compared by a program with a known-good run, a side-by-side sheet is looked at, and
  the release script refuses to publish a change to the game's code without a passing record for exactly
  those sources. Run on tonight's builds it fails every one from v0.1.92 to v0.1.95 and passes v0.1.91 and
  v0.1.96. It looks at one car and one track, so it catches a fault like that one, not every fault.
- No re-lift: the update rebuilds the runtime.

🏷️ Released as **v0.1.96**

🚨 **Fix: cars missing body panels since v0.1.92. And the waiting threads sleep: a fifth less CPU on big processors**
- **The bug.** From v0.1.92 to v0.1.95, premium cars lost parts of their body: in car select while the car
  turns, and in races (bonnet, doors, panels gone, the inside showing). Reported by two players on the
  Discord, on DirectX 12 and Vulkan; the same here once looked for. The cause was one of the two changes
  to the SPU translation in v0.1.92: float chains ran on values that had not had the SPU's "a zero is +0"
  rule applied yet ("twins"), and somewhere an operation got a twin that no longer belonged to its
  value. It passed 4.27 million differential runs on six job images and every compare race, and it was
  wrong in the game. It is switched off (the helpers compute from the values again; no re-lift), and it
  stays off until the fault is found and the car-select picture is part of the check. My test runs had
  the broken picture in their frames all along and I had not looked at them: releases now get the car
  looked at, at an angle and in a race, old build next to new.
- **Waiting threads sleep instead of spin, on every processor.** The thread that walks the game's graphics
  commands and the one that records them for DirectX 12 spun while they waited, on processors with more
  than 12 threads (smaller ones already slept). Switched off and on every 10 seconds inside one race on a
  32-thread i9: cores busy 3.53 to 2.96 (-22% +-3%), frames a second +0.7% +-0.3%. On 16 slow cores alone:
  -10% CPU and -2.5% frames a second (there the CPU is the limit). `PS3_SPIN_SLEEP=0` spins as before.
- **Float operations with a lane out of range** (real game vectors often carry something that is not a
  number in their fourth lane) were redone one lane at a time in slow exact code; they are now done for
  all four lanes in double precision on the CPU's vector unit, with the same results: 2.4 billion random
  lanes per operation and all pairs of an edge set against the exact reference, no difference; 2.5 to 6
  times faster per such call. Those routines were 3.8% of the SPU workers' time.
- **Native 0x66A8 and 0x6418** (job `w0163C080`) no longer hand a call back when a lane is out of range:
  counted in a race, 0 calls handed back (it was 79% and 100%), and on 96 inputs captured from the game
  6-8 ns a call against 43-47 ns.
- Measured before the fix above was in (so with the faulty translation feature still on, which was a
  little faster): against v0.1.95 on 8 slow cores, three pairs, the whole game about 4% less CPU. The
  numbers for this exact build are still to be measured.
- No re-lift: the update rebuilds the SPU jobs and the runtime.

🏷️ Released as **v0.1.95**

💤 **The SPU workers are woken one at a time: 6% less CPU for the whole game**
- The job scheduler kept one wake-up signal for all seven SPU worker threads and the coordinator. Every
  job dispatch and every finished job woke all of them, thousands of times a second, and each idle worker
  took the scheduler's lock, saw that the slot was not its own and went back to sleep. A profile of
  v0.1.93 had a quarter of the workers' running time in that.
- Each worker now has its own signal, and a dispatch wakes only the worker it filled. The code had been
  there since 13 Nov, switched off: it was judged by frame rate on 4 slow cores then and showed nothing.
  Judged by CPU it is the biggest single saving of this round.
- Measured by switching it off and on every 10 seconds inside one race (so both halves see the same load):
  8 slow cores, cores busy -5.7% +-1.6%, frame rate +0.9% +-0.7%; all cores, -8.3% +-1.7%, frame rate the
  same; 4 slow cores, where the CPU is the limit, frame rate +3.9% +-2.5%. As whole races against v0.1.94
  on 8 slow cores, two pairs: the whole game 516 to 485 (hundredths of a core), the SPU workers 343 to 314.
- `SPURS_SLOT_WAKE=0` brings the shared signal back.
- No re-lift: the update rebuilds the runtime.

🏷️ Released as **v0.1.94**

🔧 **The native grid pass and pack pass now really run in the game (a correction to v0.1.93)**
- v0.1.93 said the grid pass (`w01606C00` 0x8038) and the pack pass (0x7DC8) run as native code. In the
  game they did not: both stood aside whenever SPU interrupts were enabled, and GT5's worker jobs keep
  them enabled the whole time (the job manager's handler). A test build that counts what each native
  function does showed it: 0 of 270,000 calls of the grid pass taken natively in a race. The test harness
  had only run them with interrupts off, and the side-by-side compare mode skipped the calls it could not
  take, so neither showed it. The fill loop, 0x66A8 and 0x6418 were not affected by this.
- Now they run whenever no enabled event is pending when they start (none ever was in the race). An event
  raised while one runs is taken at the next label of the translated code that follows, a few microseconds
  later; with none pending the translated function's own checks do nothing, so the results are the same.
- Counted in a race with this build: the grid pass natively on all 278,000 calls and all 572 million
  cells (none handed back), the pack pass fast-forwarding 283 million passes. Compared side by side with
  the translated functions on every call, real data: 150 million calls, no difference.
- Still handed back most of the time, and next: 0x66A8 (79% of its calls) and 0x6418 (all of them), because
  the fourth lane of the vectors they work on holds values outside the PC's float range in the real data.
- Measured against v0.1.93 on 8 slow cores, races run back to back: the SPU workers use about 3% less CPU
  (pairs: -1%, -5%; one more pair was unusable). So the natives of v0.1.93 and this fix together are a few
  percent of the workers' time, not the large step the functions' own numbers (4 times faster alone)
  suggested: those functions are about 8% of what the workers do.
- `cmake -DGT5_NATIVE_STATS=ON` builds the counting version (`[native-geo-stat]` every 5 seconds), for
  checking that a native function is really taken before believing a measurement.
- No re-lift: the update rebuilds two SPU jobs' native files and links.

🏷️ Released as **v0.1.93**

🧱 **Native code for the busiest geometry functions, and a cheaper path from SPU code to the runtime**
- Five functions of the two geometry jobs that run on the SPU workers every frame now run as PC code:
  the grid pass (`w01606C00` 0x8038, about 4 times faster measured alone on a 16x128 grid), its fill loop
  (0x5BA8, 2 to 7 times) and the pack pass after it (0x7DC8, 3.8 times); in `w0163C080`, 0x66A8 (2 times)
  and 0x6418 (1.4 times). Each was run 3 million times against the translated function with every register
  and the whole local store compared, and with one bit flipped on purpose to see the check catch it.
- In the game, with both versions run side by side on every call: 152 million calls in a race, no
  difference. `GT5_NATIVE_GEO=0` runs the translated code, `=2` runs both and logs any difference
  (`[native-geo]`).
- The grid pass keeps the parts its fast path does not cover as the translated statements themselves. Those
  are cut out of your own copy's translation when the game is built (`src/native/gen_*.py`), so no game
  code is in the repository. `natives.txt` can now say which translation a native function was written
  for (`lift-sha1`): with any other (another release of the game), that job simply stays translated.
- Runtime, on by default: the hook every SPU write to graphics memory goes through kept one shared ring
  that all workers wrote (110-130 ns a call with 7 threads; now a ring per thread, about 8 ns); writes to
  the DMA channels and status reads take a short path (a 128-byte PUT: 60 to 26 ns). The old paths stay
  in the build and were checked against the new ones (`GCM_PUT_HOOK=old|check`, `SPU_CH_FASTPATH=0`,
  `SPU_DMA_FASTPATH=0`, `SPU_MFC_CTX_CACHE=0`).
- Measured against v0.1.92 on 8 slow cores, three pairs of races run back to back (before the pack pass
  was added): the SPU workers use 3.6% less CPU (2.8%, 4.9%, 3.1%), the whole game 1.5%. Both builds hold
  57 frames a second there. Smaller than the functions' own numbers: a fresh profile shows the workers
  now spend a quarter of their time going to sleep and being woken, and that is the next thing.
- In the build but off until raced: `SPURS_WAKE_FILTER=1`, `SPURS_NATIVE_WORK=1` and `SPU_SN_ONCE=1`
  (fewer wake-ups of the job scheduler, a native look at a job list before running its manager, one
  interrupt per stall instead of two).
- No re-lift: the update rebuilds the SPU jobs and the runtime.

🏷️ Released as **v0.1.92**

🧱 **The SPU translator writes faster code, and the reverb and the EQ's FFT are native**
- Two changes to how SPU code is translated (`tools/spu_lifter.py`, both on by default):
  - A read of a register's first word (the SPU's "preferred slot", used for every address, counter and
    branch test) is written so the compiler keeps the register in one machine register. Before, each such
    read made it keep a second copy in memory or move the value between vector and integer registers.
  - The SPU rule "a zero result is +0" was applied after every float operation, three operations in
    series on every chain of float maths. It now runs where a value leaves the chain (a store, a compare,
    a shuffle); inside the chain the unfixed value is used, which gives the same results (the sign of a
    zero operand cannot change a non-zero result, and a zero result is fixed where it leaves).
- Same results: 4.27 million runs of the old translation against the new one on six job images (every
  register and the whole local store compared), no difference. Measured alone, the busiest geometry
  function is 1.3 times faster and the reverb's loops 1.4 to 3.6 times; the generated code is 3 to 8%
  smaller.
- Native code for the reverb (9 functions) and the EQ's FFT (6 functions), next to the mixer of v0.1.91.
  Each was run 3 million times against the translated function without a difference, and is 1.8 to 5
  times faster measured alone. `GT5_NATIVE_SND=0` runs the translated code, `=2` runs both and logs any
  difference (`[native-snd]`).
- In the game: with both versions of every native sound function run side by side (mixer, reverb, EQ),
  159 million calls in menus and a race, no difference. The sound jobs together take 17% less time than
  in v0.1.91 (two pairs of races run back to back on all cores: 2.21 to 1.84 and 2.18 to 1.84 seconds of
  job time per 10 seconds).
- What it does not show yet: the whole game's CPU use. On the test PC both builds hold 57-58 frames a
  second on the fast cores and on 16 slow cores, and the busy-cores figure differs less between the
  builds than between two races of the same build (about 5%). The gain in the geometry jobs is there in
  the isolated measurements, not yet in a number from a race.
- One re-lift: the update regenerates and rebuilds the game code once more (about 10 minutes plus the
  build). The native functions that follow build on this translation and will not need another.

## 16 Nov 2026

🏷️ Released as **v0.1.91**

🧱 **First native code in place of translated PS3 code: the sound mixer's inner loops, 44% less time for the mixer**
- Until now every SPU function ran as a step-for-step translation of the PS3's code. The sound mixer's hot
  loops (its two biquad filters, the resampler, the mix into the buses and the ADPCM block decoder) now run
  as code written for a PC: filter state in scalars, one window load where the SPU code did three loads and
  three shuffles, a whole ADPCM block decoded before its clamp is looked at.
- Same output, bit for bit: 14 million test cases against the translated functions (every register and the
  whole 256 KB local store compared, with audio-like data, edge values and unaligned or overlapping
  buffers), and a race with both versions run side by side on every call: no difference.
- Measured in a race (the game's own job timer, the same build, three races): the mixer job takes 0.88 ms
  per 5.33 ms sound block, down from 1.56 ms. Per function it is 1.5 to 4.4 times faster. On small CPUs the
  sound thread is the one that runs out first, so this is where stuttering sound should ease; that has not
  been measured on a small CPU yet.
- `GT5_NATIVE_MIXER=0` runs the translated code as before, `=2` runs both and logs any difference
  (`[native-mixer] MISMATCH`; slow, for testing).
- How it is built in: `GT5\src\native` holds the native functions and `natives.txt` lists them; the build
  compiles the mixer from a copy in which those five functions are renamed and the native ones take their
  place (`scripts\spu_native_patch.py`). No re-lift: the update rebuilds the mixer and links.
- Only where the mixer is the disc version's image (`jD58063CD`). A copy whose mixer is another image (game
  update 2.17 has its own) keeps the translated code for now. Windows only for now.

🏷️ Released as **v0.1.90**

🎞️ **A 30 frames-a-second game at real speed, filled back up to 60 by the graphics card (new mod: half-rate)**
- Found while measuring: GT5 does not go into slow motion the moment it drops under 60. As on the PS3, it
  steps its simulation twice for a frame that took two screen refreshes, so it runs at real speed from 30 to
  60 frames a second and in slow motion only below 30. (Earlier notes here said its clock counts frames;
  that is only true below 30.)
- `GT5\mods\half-rate` (off by default; turn it on in the launcher's mod list or with
  `GT5_MOD_HALF_RATE=1`): the game's own frame pacer waits two refreshes per frame. The game then draws 30
  frames a second at real speed, with about half the frames to work out.
- Frame generation (launcher, Display) now also fills the empty refresh between two such frames
  (`LD_FRAMEGEN_FILL`, default 1, 0 = as before; until now it only made the frames the Speed setting left
  undrawn). In the test race: 29 game frames and 28.6 made frames a second, about 58 on screen.
- Measured on all cores of the i9-14900KF with other programs running, the same build, one race each: mode
  on, 28.8 game frames a second, the race clock ran 49.2 s in 51 s, 4.2-5.2 cores busy late in the race;
  mode off, 46-55 frames a second (the graphics card was shared) and 5.4-7.8 cores. So roughly a third less
  CPU; one race each on a busy PC, not a precise figure.
- Mods can name their place by the code around it (`"find"`, in a list under `"*"`) instead of an address
  per release, and two mods may replace the same instruction (unlock-fps and half-rate both set the pacer's
  wait). half-rate's place is found in the European 1.00, Asian 1.00, Asian 2.01 and European 2.17
  executables; other releases get it the same way if the code is there. See MODDING.md.
- Not tested yet: long sessions, replays and menus in this mode; Vulkan (the frame fill is DirectX 12).
- One re-lift: the update regenerates and rebuilds the game code once more.

🏷️ Released as **v0.1.89**

🧮 **The game's vector and float maths, done the way RPCS3 does it: the main game thread does 17% less work (one re-lift)**
- From Whatcookie's two RPCS3 videos: do the PS3's vector instructions as whole vectors, handle the special
  cases (NaN, denormals) only when one turns up, and use the PC's byte shuffle where the PS3 shuffles bytes.
- **Vector float** in the game's own code (AltiVec): add, subtract, min, max, the compares, reciprocal,
  reciprocal square root and the int/float converts ran one lane at a time, with three NaN tests per lane.
  They now run four lanes at once, and the NaN rules run only for a vector that has a NaN in it.
  Multiply-add already did (v0.1.42); add and subtract were the next most used (3,131 places in GT5's code).
- **Byte moves:** `vperm`, `vsldoi`, `lvlx` and `lvrx` (4,404 places) were sixteen-step byte loops, and the
  sixteen one-byte stores then held up whatever read the register next. Each is now one or two byte shuffles,
  the way RPCS3 does the SPU's `shufb`.
- **Scalar float:** a result that isn't a NaN no longer has its operands checked for one: one test where
  there were three, on every add, subtract, multiply, divide and multiply-add.
- **SPU float compares** (`fceq`, `fcgt`, `fcmeq`, `fcmgt`) use the PC's own compares, and the longer exact
  form only for a vector the PC reads as holding a NaN.
- Every one gives the same bits as before: the new forms were run against the old ones on 127 million random
  and edge-case inputs with no difference (`runtime/ppu/tests/test_vmx_float4.cpp`,
  `runtime/spu/tests/test_spu_fcmp_rz.c` in ps3recomp).
- Measured: an Arcade race at High Speed Ring with the game held to 4 efficient cores of the i9-14900KF and
  other programs running, the published build and this one raced in turn, four races each. The main game
  thread used 41.7 million CPU cycles per game frame, down from 50.0 (-17%; every new race below every old
  one). The second game thread, the SPU workers and the frame rate came out within the race-to-race spread
  on that busy PC, so no frame-rate gain is claimed. Per operation the vector forms are 3 to 5 times faster.
  On all cores the new build raced at 57-58 fps with clean sound.
- This update regenerates the game code and rebuilds all of it once, so the first update to it takes about
  as long as a fresh build.
- Found on the way, not changed here: the Windows compiler (clang-cl) ignores two options the build passes
  (`-ffp-contract=off`, `-fwrapv`), which the Linux build honours.

🏷️ Released as **v0.1.88**

🧩 **RPCS3 patches that change instructions in place can become mods**
- `GT5\scripts\rpcs3_mods.py` reads RPCS3's `patch.yml` (Keduboneur78 shared one) and finds the
  patches written for exactly your copy: it works out RPCS3's ID for the game's executable from your
  `EBOOT.elf`. It lists them, says which fit, and `--add "<name>"` turns one into a mod in `GT5\mods`
  (shown in the launcher's mod list) after a relift and build. See MODDING.md.
- What fits: patches that only change instructions in place, including byte-sized edits and RPCS3's
  shared write lists. Patches that add code of their own (most long ones), change data or take a
  configurable value are left out whole: RPCS3 writes them into the game's code as it runs, and here
  that code was turned into PC code before the game starts.
- Checked on the European release: 1.00's Unlock FPS comes out identical to the port's own
  `unlock-fps` mod (and is refused as a duplicate of it), and 2.17's Unlock FPS becomes two instruction
  changes the mod builder accepts. Not yet built and played as a converted mod.

🏷️ Released as **v0.1.87**

🧰 **Installer and updates work on exFAT and FAT32 drives (#41)**
- Installed to a drive that doesn't record who owns a file (exFAT, FAT32, many USB drives), setup stopped
  with "fetching or patching ps3recomp failed": git refuses to work in a folder on such a drive ("detected
  dubious ownership"), and the first update reported it as "couldn't reach GitHub".
- The installer, `setup.ps1`, `update.ps1` and the Vulkan add-on script now tell git to trust the folders
  they work in, for their own git commands only; your own git settings are not changed. Tested on an exFAT
  drive: git refused the folder before and works in it now.
- An install that already stopped there: download **GT5-Installer.bat** again and run it. It picks up
  where it stopped.

🏷️ Released as **v0.1.86**

🚀 **Launcher: your own lines in settings.bat are kept, however and wherever you write them**
- A player's wheel mapping in `settings.bat` disappeared the next time the launcher saved (Gustingorriz).
  The launcher kept a line of the player's own only if it was written `set "NAME=value"` and sat above the
  Speed lines it adds at the end of the file when Speed is 30 fps. A line added at the very end, or one
  written `set NAME=value` without the quotes (which cmd takes just the same), was dropped.
- Now both forms are read anywhere in the file, a key set twice takes the later value as cmd does, and
  any other line of your own (a `REM` note, for example) is kept as written under "Your own lines".

🏷️ Released as **v0.1.85**

🖱️ **Mouse steering: the mouse works the menus too**
- With mouse steering on, at the menus and the pause screen the left button now presses Cross (OK), the right
  button Circle (back), and each notch of the mouse wheel moves the cursor up or down (asked for by Arpadiam).
  In races the buttons stay throttle and brake. A button already held when the menus come up (the click that
  brings the window to the front, or the throttle as a race ends) counts only after it is let go.
  `PS3_MOUSE_MENU=0` turns it off.

🏷️ Released as **v0.1.84**

⌨️ **Keyboard: one tap of an arrow key moves one place in the menus**
- In GT5's menus every arrow-key tap moved the cursor two places, on the top menu's icons, the tabs and the
  lists alike (Arpadiam, confirmed by brocolison). The arrows pressed the d-pad and pushed the left stick at the
  same time (the stick is what steers at full lock straight away in a race), and GT5's menus move one place
  for each: measured at the top menu and the track list, the d-pad alone moves one place, the stick alone one,
  both together two.
- Now Left/Right push the stick only and Up/Down press the d-pad only: one place a tap in the menus, and
  steering with the arrows in a race is as immediate and full as before. With mouse steering (or a wheel) on,
  the game itself says when it is at its menus: there all four arrows press the d-pad, in a race the d-pad and
  the stick, as before. `PS3_KEYS_ARROWS=split`, `dpad` or `both` picks one way for good.

🎮 **The keyboard works with a pad connected**
- With a pad on, the keyboard did nothing (Arpadiam). Now both work together: the buttons of both count, and
  each stick and trigger takes whichever is pushed further. Steam's desktop layout turns pad buttons into keys
  while it runs (Cross into Enter, which is Start here), so keys that go down within 60 ms of a pad button are
  taken for that and left out until they are released. `PS3_KEYS_WITH_PAD=0` turns the keyboard off while a pad
  is connected, as before.

🖱️ **Finer mouse steering speed**
- `PS3_MOUSE_STEER_SENS` takes decimals and goes down to 1 (it stopped at 10 before): 2.5 is forty times slower
  than normal (asked for by Arpadiam). The launcher's Controls page has a number box for it (1 to 1000, steps of
  0.5, the arrow keys or the mouse wheel step it) instead of the six choices. Settings you already have still work.

🏷️ Released as **v0.1.83**

🩹 **Build fix for v0.1.82**
- v0.1.82 named the new `[threads]` source file (`GT5\src\gt5_threadstats.cpp`) in the build but the release
  did not carry the file, so building v0.1.82 stopped with "Cannot find source file". This release has it.

🏷️ Released as **v0.1.82**

🧵 **A per-thread CPU line in the log**
- `logs\play.err` now gets a `[threads]` line every 5 seconds saying how busy each kind of thread was: the
  game's own threads, its SPU jobs, the drawing threads (`rsx walker`, which turns the game's drawing
  commands into DirectX 12 or Vulkan work, and `rsx record`) and sound, where 100 means one core busy the
  whole time. A single thread near 100 is the one holding the frame rate back, so a log now says which part
  of the PC is the limit. Asked for on Discord by Keduboneur78.
- `PS3_THREAD_STATS=0` turns it off; a number sets another period in seconds (1 to 60).

🏎️ **DirectX 12: the two drawing threads stop fighting over one cache line**
- The thread that walks GT5's drawing commands hands every DirectX 12 call (about nine a draw, 7,000-23,000 a
  frame in a race) to a second thread that records them. Both threads' positions in that queue, the walker's
  own counter and the sleep flag shared one 64-byte cache line, and each side read the other's position with
  a locked instruction on every call and on every spin while waiting, so each call moved that line between
  the two cores two or three times. Now the shared positions sit on lines of their own, the walker looks at
  the recording thread's position only when the queue is full, and the recording thread waits with plain
  reads. Nothing is drawn differently or in another order.
- Measured on this PC in two Arcade races, switching the change on and off every 15-20 s in the same race:
  the walker's time per handed-over call **136 -> 108 ns and 132 -> 107 ns** (-20%), the recording thread's
  CPU 45% -> 40% of a core. Race frame rate in the windows with it on: 33.7 -> 40.5 and 28.9 -> 31.7 fps
  (+13% +- 8% compared with the neighbouring windows in the second race); the busy PC's own swings are large,
  so take the frame rate as "not worse, probably a little better". On a heavy grid like AryaTwirl's (#10),
  where the walker hands over ~23,000 calls a frame, that is about 0.6 ms of the walker's ~30 ms.
- `LD_REC_FAST=0` goes back to the old way.

🏷️ Released as **v0.1.81**

🗂️ **Vulkan: the start-up shader list keeps what you play, and a full one no longer stalls the start**
- Since v0.1.77, Vulkan builds the shaders earlier sessions used while the game starts (`vk_pipelines.lst` in
  the shader cache). The list stopped at 8,192 entries, so once it was full (a player's was) nothing new was
  ever added: the start-up builder kept making what was seen first, and new cars and tracks were built from
  scratch every time. Finding an entry in a full list also re-hashed every entry: measured here with a full
  list, the first race shader froze the renderer for **11.3 s**, and looking shaders up cost **0.75 s** more
  per session.
- Now the list keeps the most recently used shaders: one used again moves to the newest end, the oldest
  unused ones drop off at 8,192, and the start-up builder makes the newest first. Repeats of the same Vulkan
  shader under different GCM settings count once. Same file format: an existing list is converted at the
  next start. Measured with the same full list: read in **31 ms** instead of 11.3 s, lookups **1-4 ms** a
  session instead of 747 ms, and **all 905** new shaders of a session added (before: 56 of 1,375); the next
  start had 537 of them ready before the game asked.
- `VK_PB_MRU=0` = the old list. `GCM_DRAIN_STAT=1` also names the images Vulkan takes from its pool most.
  Windows tested; Linux/Steam Deck (where the start-up list is opt-in, `VK_PIPELINE_PREBUILD=1`) only
  compile-checked.

🏷️ Released as **v0.1.80**

🧱 **Vulkan: new scenes no longer stay half-drawn for a minute on slow PCs** ([#38](https://github.com/MormonFTP-hub/gt5-recomp/issues/38), [#20](https://github.com/MormonFTP-hub/gt5-recomp/issues/20))
- On Vulkan, the shaders a new scene needs (a race start, another car) are built in the background, and
  anything whose shader isn't ready yet is left out of the picture until it is. On a 4-core laptop with
  Intel graphics that took one to two minutes: black sky, missing track or crowd, 25,000-57,000 objects
  left out every 5 seconds. Two builders at normal priority got a small share of a busy CPU, and Intel's
  driver needs about 25 ms of CPU or more per shader.
- Now:
  - **The same shader is built once.** GT5 asked for a third of its shaders two or more times under
    different settings that make no difference to Vulkan (blending factors with blending off, and so on):
    in one session 1,463 asked for, 967 different. The repeats now share the first one.
  - **The builders run above normal priority**, and there are half as many as the CPUs the game may use
    (an 8-thread laptop gets 4 instead of 2). They only run while something is waiting to be built.
  - **What the picture on screen needs is built first**, not leftovers from a loading screen.
  - **A shader still missing after 1.5 s is built by the renderer itself**, one a frame and at most a
    quarter of its time, so nothing stays missing however busy the PC is.
  - Shaders the start-up builder (v0.1.77) hadn't reached when the game asked for them aren't built twice.
  - The driver's compiled shaders are kept on disk too (`vk_pipeline_cache.bin` beside the shader cache),
    so the start-up rebuild of everything seen before is quick even with a driver that keeps no cache of
    its own. NVIDIA keeps one anyway; Intel and AMD untested here.
- Measured on this PC's 4 slowest cores with every shader build made to cost 100 ms (like a slow driver),
  from an empty shader cache, Arcade to a race: the longest stretch with things missing went from **61 s
  to 18 s**, and the objects left out over the whole session from **137,200 to 4,807**. Race frame rate
  afterwards unchanged (8.6-10.2 before, 8.9-10.9 after). At full speed on all cores the race starts
  behaved the same as before (2,468 and 2,500 left out over a session, gone within 1-4 s).
- 🪟 **Vulkan window back after minimising:** a minimised Vulkan window waits for the window to come back,
  and that was judged from SDL's "minimised" flag. A player's window came back black and stayed black
  with the game running on. Now the renderer asks the window's Vulkan surface whether it has a size again.
  Minimised and restored here: drawn again at once.
- `VK_SHADER_BOOST=0` goes back to the old way; `VK_SHADER_LOG=1` puts a line a second in `play.err`
  (`[vkq]`: draws, left out, queued, built, waiting); `VK_PIPELINE_DISK_CACHE=0` turns the disk cache off;
  `VK_WIN_SDL_FLAG=1` is the old window test. The Vulkan renderer is the only one on Linux, so this is for
  Linux too (except the priority, which Linux doesn't let a game raise); Linux builds untested this time.

🏷️ Released as **v0.1.79**

🧰 **Installer: a Visual Studio without the Windows SDK gets it added, instead of a failed build (#35)**
- A Visual Studio with the Clang tools but no Windows SDK stopped the build at CMake's first test with
  `could not open 'kernel32.lib'`. The installer now checks for the SDK as well and adds "Windows 11
  SDK" to that Visual Studio, with the C++ workload of its own edition (Community, Professional and
  Enterprise were asked for the Build Tools' one before). `setup.ps1` reports a missing SDK, and
  `build.cmd` says what to add, or uses get-toolchain.ps1's tools when they're there.

🏷️ Released as **v0.1.78**

🖼️ **Texture dumping and HD texture packs (DirectX 12)**
- `PS3_TEX_DUMP=1` (or the new tick box on the launcher's Display page) writes every texture the game
  shows to `GT5\textures\dump\`, once, on a background thread. DXT textures (nearly everything on the
  tracks and cars) come out as DDS holding the game's own compressed data, nothing lost; the rest
  (menus, HUD) as PNG. Each name starts with a 16-digit hash of the texture's pixels, so a texture has
  the same name on every PC and wherever GT5 keeps it in video memory (it moves textures around and
  keeps a copy per car). What the game keeps rewriting (movies, animated backgrounds), render targets,
  cube maps and 3D textures are left out.
- A file in `GT5\textures\replace\` (sub-folders are fine) whose name starts with that hash is used
  instead of the game's texture, at any size: PNG, or DDS in BC1/DXT1, BC3/DXT5, BC7 or 32-bit RGBA,
  with the file's own mipmaps or ones made when it loads. Files load in the background the first time
  their texture appears and stay for the session. `PS3_TEX_REPLACE=0` turns them off, `PS3_TEX_DIR`
  points at another folder. How-to, names and formats: [MODDING.md](MODDING.md#2-textures-and-hd-texture-packs).
  Dumped textures come off the game disc: share only your own work, never the dumps, and never on this
  project's GitHub.
- Tested in Arcade races. One run from the menus into a High Speed Ring race wrote 588 textures
  (1,392 files over the test runs, 160 MB, every one opens in an image viewer). The track's billboard sheet (1024x1024 DXT5) swapped for a recoloured
  4096x4096 PNG showed on the billboards at once, beside a 2048x2048 RGBA DDS with its own 12 mipmaps
  and a same-size BC3 DDS without mipmaps. With all 335 race textures replaced by tinted copies, the
  whole race came out tinted, files reused for each car's copy (one file at up to 5 addresses). At
  Eiger, with 452 tinted files, nothing on the track kept its own colours, and a 2048x2048 texture that
  turned up at a second address during the track load got its file there too.
- Costs: with no `replace` folder and dumping off nothing is hashed; old and new build alternated on
  the same busy PC gave 37.6 / 51.2 and 53.1 / 29.3 race fps, a spread between runs of one build
  larger than any difference. Dumping or replacing hashes each texture the game decodes: about 0.2 s
  in the first minute (start-up and menus), then under 0.5 ms per 10 s in a race (1.3 ms during the
  track load). 178 files loaded in 0.4 s on the background thread; no slow frame when the 4096x4096
  file reached the graphics card.
- Not yet: the Vulkan renderer (and so Linux), cube maps, and a new size for the few textures the game
  reads by pixel (`_rect` in the name: replace those at their own size).

🏷️ Released as **v0.1.77**

🌗 **Vulkan: races no longer washed out (or too dark)** ([#38](https://github.com/MormonFTP-hub/gt5-recomp/issues/38), [#20](https://github.com/MormonFTP-hub/gt5-recomp/issues/20))
- GT5 sets its exposure from a tiny copy of the race it makes on the graphics chip: it shrinks the
  picture into a corner of one big target, halves that twice in place, and reads the 16x8 result back.
  To halve in place, the port gives each step a copy of the part it reads, and on Vulkan that copy came
  from the first surface in its list covering that memory. An older, taller surface left from an
  earlier screen covered it too (the memory is reused), so each step was made from a frozen patch of
  that old screen, and the game set its exposure for whatever the patch showed: long washed-out white
  stretches, or a race too dark. Whether that old surface was still around depended on what had been
  shown since the game started, so some sessions were fine and others not. It's the mistake DirectX 12
  had in v0.1.46, in another place.
- Now the copy comes from the closest surface (the one being drawn). In one race, switching between the
  old and new way every 20 s: the 16x8 sample the game reads averaged **0.6 (black) the old way and 92
  the new way** (45-163, following the scene); the old way's stretches came out white, the new way's
  looked right once the game's exposure caught up (it adapts over a few seconds).
- The Vulkan renderer is the only one on Linux, so this is for Linux too. `VK_WIN_FIRST=1` goes back to
  the old way. DirectX 12 doesn't use this code. `VK_RB_LOG=10` puts the sample the game reads into
  `play.err` (`[rb-meter]` lines, alpha 0 = the exposure sample), like `LD_RB_LOG` on DirectX 12.

⚡ **Vulkan: small readbacks don't wait any more, and earlier sessions' shaders are ready at start** ([#38](https://github.com/MormonFTP-hub/gt5-recomp/issues/38))
- The small copies GT5 reads back every frame (the exposure sample above and its brightness chain) land a
  frame later instead of stopping the command thread until the graphics chip is idle, as on DirectX 12
  (`VK_RB_ASYNC`, on by default on Windows now). With the exposure fixed, switching it every 20 s kept the
  same picture (frames 94 vs 83 bright on average, 4% over 180 either way) at **26 instead of 15 game
  frames a second** on a busy PC (+12% on a quiet one). `VK_RB_ASYNC=0` turns it off.
- Every Vulkan pipeline made is now noted in `vk_pipelines.lst` beside the shader cache, and at the next
  start a background thread builds them all again (about 1,800 here, done in seconds with a warm cache),
  so what you've seen before doesn't skip objects while its shaders build. The same session with and
  without the list: **322 instead of 1,813 new pipelines, 479 instead of 2,790 draws skipped**, a race
  start 295 instead of ~950. A race whose shaders aren't in the list yet still builds them as it goes,
  so it gets better the more you play. On by default on Windows; `VK_PIPELINE_PREBUILD=0` turns it off
  (`=1` turns both on on Linux).
- Tried and left out: keeping two frames in flight at the present (31.3 vs 30.7 game frames a second,
  noise: the wait there is for the command batch two back, not the frame before), and filtering GT5's
  scaled 2D copies as the PS3 does (no change to the exposure).

🏷️ Released as **v0.1.76**

🐧 **Linux: your own keyboard keys, and the small-CPU setting from Windows**
- `PS3_KEYS` works on Linux too, with the same buttons, key names and rules as on Windows: put
  `export PS3_KEYS="cross:W,square:Space,l2:Q,r2:E,circle:LAlt"` in `GT5/settings.sh` (play.sh lists the
  buttons and keys). Letters are where they are on a US keyboard. `PS3_KEYS_TEST_FILE` and `PS3_KEYS_TRACE`
  work as on Windows.
- The v0.1.65 setting that lets waiting threads sleep instead of spinning now counts a PC with up to 12
  logical CPUs as small on Linux too (it was 8 there), with the same `PS3_SMALL_HOST_CPUS` to move the line.
  It counts the CPUs the game may use, so `taskset` counts, and `play.err` says which way it went.
- Checked in an Ubuntu 24.04 build: with `PS3_KEYS=cross:W`, W held for 2 s reached the game as Cross
  (`[pad] ... cross=255`), and W no longer pressed R1. 6 CPUs counted as small, and as big with
  `PS3_SMALL_HOST_CPUS=4`. The Windows build of both files is the same as before.

🏷️ Released as **v0.1.75**

🎥 **Cockpit view: a wider field of view and the seat moved** ([#36](https://github.com/MormonFTP-hub/gt5-recomp/issues/36), asked for by Arpadiam)
- New, and nothing changes unless you set it: the launcher's **Display** page has a **Cockpit view** group.
  **Field of view** widens (or narrows) the view from the driver's seat; **Seat forward / back** and **Seat
  height** move your eye from where the game puts the driver. In `play.bat`: `PS3_COCKPIT_FOV` (degrees
  added), `PS3_COCKPIT_SEAT` (cm forward, negative = back) and `PS3_COCKPIT_HEIGHT` (cm up).
- GT5 shows every car's cockpit at 52.4° from the top of the screen to the bottom (the PS3 had no setting
  for it). +20 makes it 72.4°: the whole steering wheel, the driver's hands and more of the side windows come
  into view. Only the cockpit view changes; the chase, bumper and roof views and the menus stay as they are.
- How: GT5 builds its race cameras out of small camera objects. The port now runs the game's own in-car
  camera and then moves the eye along the camera's own axes and widens the field of view the game gives
  its in-car views. The camera is found by its name in the game's code, not at a fixed address, so other
  releases get it too: the European 2.17 update, the Asian disc and 2.01 have the same camera code.
- Tested in Arcade races on the European disc (Fiat 500): with the settings at 0 the cockpit looks as
  before, at +20° / 10 cm forward / 10 cm up it's wider, closer and higher, and the bumper and chase views
  match the unchanged game. The 2.17 build started with it and found the in-car camera; a race on 2.17
  wasn't reached in the test (its test save stops at the data-install question first).

🏷️ Released as **v0.1.74**

⌨️ **Choose your own keyboard keys** (asked for by Arpadiam on Discord)
- New, and nothing changes unless you set it: the launcher's **Controls** page has a **Keyboard keys** list,
  one row per PS3 button, each labelled with what that button does in GT5. Click a row and press a key (Esc
  cancels); right-click a row to give it a second key, **×** clears it, **Reset to defaults** brings the old
  keys back. A key that's already used moves to the row you picked. Or in `GT5\settings.bat` / `play.bat`:
  `set "PS3_KEYS=cross:W,square:Space,l2:Q,r2:E,circle:LAlt"` (W gas, Space brake, Q / E shift down / up,
  Left Alt handbrake). Every button (the D-pad and the sticks' directions too) and key name (letters,
  digits, F1-F24, Space, the Shift/Ctrl/Alt keys left and right, arrows, Insert...PageDown, the number pad,
  punctuation by name, Mouse4/Mouse5) is listed under [Your own keys](README.md#keyboard-keys).
- What each row does was read from the game's own **Options > Hardware > Change Button Assignments**
  screen (its defaults): Cross accelerate, Square brake, **R2 / L2 shift up / down**, Circle handbrake,
  Triangle reverse, L1 rear view, R1 flash and high/low beam, L3 horn, R3 windscreen wipers, Select change
  view, Start pause, D-pad up ghost, right stick up/down accelerate/brake. Left View, Right View and Flash
  Lights have no pad button there by default: give one a free button in the game (the right stick's
  left/right, D-pad down), then bind a key to that button.
- A key you bind stops doing its old job (with W as Cross, W no longer works the headlights), Esc stays the
  quit key, and with Alt or F10 bound the game window no longer opens its window menu or beeps on them
  (Alt+Tab and Alt+F4 still work). Windows only for now.
- Works the same with **mouse steering** on: GT5 takes the pad's buttons alongside the steering wheel the
  mouse plays (checked with the pad's own buttons first: shift down, change view, rear view and pause all
  worked with the wheel attached), so the keys don't need the wheel's buttons.
- Tested in Arcade races at High Speed Ring with the manual gearbox, keys held from a test file
  (`PS3_KEYS_TEST_FILE`; the real keyboard is never read then), with
  `cross:W,square:Space,l2:Q,r2:E,circle:LAlt,start:P,select:C,l1:B`, once with mouse steering off and once
  on: Space braked the Fiat 500 from 30-32 mph to a stop, Q shifted 4th down to 1st one gear at a time, W
  took it from a standstill to 10-13 mph (it's a slow car), E shifted 1st to 2nd, Left Alt lit the
  handbrake light and held the car, C went to the cockpit view and then the bumper view, B looked back,
  P paused and P went on again. The game's pad log showed each key arriving as its button (W as Cross at
  full pressure, Q as L2, and so on). A third race with `PS3_KEYS` unset did the same with the old keys
  (A, 1, Z, 2, X, Tab, Q, Enter). Alt, Alt+W, F10 and the menu command sent to the game window left it out
  of menu mode.

🏷️ Released as **v0.1.73**

🌋 **Vulkan: frame generation, even frame pacing, and a cheaper command thread**
([#38](https://github.com/MormonFTP-hub/gt5-recomp/issues/38))
- **Frame generation now works on Vulkan too.** With the launcher's **Frame generation** ticked
  (`LD_FRAMEGEN=1`) and Speed 30 fps or watch mode, Vulkan makes the in-between frames the way DirectX 12
  does (the same motion search, run as Vulkan compute shaders) and a thread of its own presents them.
  Measured in a race, switching it on and off every 20 s: **57 new pictures a second, 16.6 ms apart**
  (85-89% of them 12-21 ms apart) against 26 a second, 33-36 ms apart, with frame generation off. The
  game's own speed didn't change (54 vs 52 frames a second, within noise).
- Even without the made frames, presenting moved off the command thread: it never waits for the screen.
  On a screen faster than 75 Hz the presents are spaced by the game's frame time.
- **The command thread (the one that walks the game's GPU commands) got cheaper**, on by default:
  - Images are reused instead of made and freed. GT5 made and freed about 900 images a second in a race
    (textures it rewrites, feedback copies, depth read as colour), and on Windows each one is a trip
    into the kernel. Alternating it every 20 s: **43 against 37 game frames a second** (+17%), the
    command thread busy 620 instead of 716 ms of every second. `VK_IMAGE_POOL=0` turns it off.
  - Converted car and track geometry is kept between frames, as DirectX 12 does (`LD_VCACHE`'s idea:
    reused while Windows says its memory is unwritten), and the 8 KB of vertex constants is copied once a
    draw instead of three times. Together: the command thread **402 instead of 484 ms** of every second.
    `VK_VCACHE=0` and `VK_CONST_DIRECT=0` turn them off.
- Tried and left out: a Vulkan pipeline cache kept on disk didn't reduce the draws skipped while new
  shaders build at a race start (450-720 skipped with it, 400-570 without), so it isn't in. Small
  readbacks without a wait (`VK_RB_ASYNC=1`, DirectX 12 does the same) gained 12% but feed GT5's
  auto-exposure, which needs more checking first: it's in, but off.
- Measured on the test PC with other games running, 1080p mode, Speed 30 fps, Arcade races. Vulkan stays
  experimental on Windows and DirectX 12 the recommended renderer.

🏷️ Released as **v0.1.72**

🖱️ **Steer with the mouse** ([#37](https://github.com/MormonFTP-hub/gt5-recomp/issues/37), asked for by Arpadiam)
- New, and off unless you turn it on: **Steer with the mouse** on the launcher's Controls page (or
  `set "PS3_MOUSE_STEER=1"` in `play.bat`). In races, move the mouse left and right to steer; **left button
  = throttle, right button = brake, middle button = straighten the wheel**. The keyboard and pads keep
  working alongside (Z still accelerates).
- The mouse plays the emulated Logitech G27 that real wheels use, so GT5 steers straight from it, with the
  wheel's fine steering (16,384 steps from lock to lock). Feeding the pad's left stick instead was tried
  too: it steers the car as well, but with 256 steps, and a stick held off-centre moves GT5's menu cursor.
- Only in races. At the menus and while paused (when GT5 plays the wheel's menu spring) the mouse
  steers, presses and moves nothing and the cursor is yours, so the menus work as before with the
  keyboard or a pad. While it steers, the cursor is hidden and kept inside the window, so a click can't
  land on another program mid-corner; Alt+Tab frees it at any time.
- Two settings: **Mouse steering speed** (`PS3_MOUSE_STEER_SENS`, percent; at 100, mouse movement about
  the width of a 1080p screen turns the wheel from straight ahead to full lock. The mouse is read raw, so
  Windows' pointer speed and acceleration don't change it) and **Wheel straightens by itself**
  (`PS3_MOUSE_STEER_CENTER`, off by default: once the mouse stops, the wheel goes back to straight ahead).
- A real wheel isn't used while mouse steering is on. Tested with a virtual mouse in Arcade races (the
  real mouse can't be moved here): GT5's own wheel driver read the steering step by step as the mouse
  moved, the left button took a Fiat 500 from standstill to 44 mph and the car turned with the mouse, and
  pausing with Start made the mouse do nothing until the race went on. At the menus, a mouse moving and
  clicking every 3 seconds changed nothing the game read, and the menus were driven to a race as usual.

## 15 Nov 2026

🏷️ Released as **v0.1.71**

🖥️ **Vulkan draws at 1080p in the 1080p mode, and its window title shows FPS and the resolution**
([#38](https://github.com/MormonFTP-hub/gt5-recomp/issues/38))
- In the 1080p mode (launcher: Resolution 1080p) the game draws 1920x1080 frames, and the DirectX 12
  renderer shows them at that size. The Vulkan renderer copied each one into a 1280x720 target first, then
  stretched that to the window, so on Vulkan the 1080p mode looked like 720p. Its target is now the video
  mode's size (1920x1080; wider on an ultrawide screen). The window still opens at the same size as before.
- The Vulkan window's title now shows what the DirectX 12 one does: `FPS: 29.97 (game 60) | 1920x1080`.
  FPS is frames drawn a second. The game's own rate is added when the 30 fps Speed setting or watch mode
  leaves frames undrawn, since that's the rate the game runs at.
- The DirectX 12 title said `1280x720` in the 1080p mode too: it gave the window's starting size, not the
  size frames are drawn at. It now says `1920x1080`.

🏷️ Released as **v0.1.70**

🏁 **Update now opens an update window instead of a console**
([#39](https://github.com/MormonFTP-hub/gt5-recomp/issues/39), ideas from Arpadiam, brocolison and wurtexxd-dot)
- The launcher's **Update now** used to open `update.ps1` in a black console window full of build text. It
  now opens a window of its own: your newest Photo Mode pictures behind it, changing every few seconds (the
  GT logo from your disc when you have none), the current step in plain words, and a car that drives along
  the progress bar. The bar follows the real work: the build's own count of steps ("1,234 of 2,000 steps"),
  and a slow creep through the steps that print no count (getting the new version, a re-lift).
- **Details** shows the full text. Everything also goes to `GT5\logs\update.log` (the one before is kept as
  `update.prev.log`). If the update stops, the window stays open with the reason, the text and a button
  that opens the launcher; when it finishes, it opens the new launcher by itself.
- How: the launcher has to close so the build can replace `GT5Launcher.exe`, so it starts a copy of itself
  (`GT5Updater.exe` in your Temp folder) as the window, which runs `update.ps1` without a console.
  `Update.bat` still runs the console version.
- This version's own update still runs in the console, because your current launcher starts it. The
  window comes with the next one.

🩺 **Crash reports name the DLL a crash happened in**
([#40](https://github.com/MormonFTP-hub/gt5-recomp/issues/40), brocolison: Vulkan closes at its first frame on Intel Iris Xe)
- `play.err`'s `[CRASH]` block gave a crash's place as an offset in "the module" without saying which
  one. In #40 the offset was the same in v0.1.60 and v0.1.64, so it wasn't gt5.exe, but the graphics
  driver, the Vulkan loader and SDL2 were all possible.
- The block now names the module and its file, the thread that crashed (the runtime names its threads),
  and the whole call stack from the crash on as `module+offset`. A crash inside a driver then also shows
  the first gt5.exe frame that called into it.
- `PS3_CRASH_TEST=dll` (or `=exe`) in `settings.bat` crashes on purpose at start, to see the report.

🏷️ Released as **v0.1.69**

🎮 **Steering wheels: Thrustmaster pedals the right way round, a button as a pedal, reverse on a button**
- Thrustmaster wheels (a player's T-GT, on Discord): the accelerator braked and the brake accelerated, because
  every wheel got Logitech's pedal layout. Thrustmaster wheels now get Thrustmaster's own: accelerator on Rz,
  brake on Y, clutch on the slider.
- In the Thrustmaster control panel's "combined" pedal mode both pedals share the Y axis, and the brake read
  half pressed all the time. A throttle axis and a brake axis that both rest in the middle aren't two pedals,
  so the port now splits Y, as it already did for wheels like the Genius Speed Wheel 3.
- The pedals' rest points were taken from the port's very first reading of the wheel, which comes before the
  wheel has sent anything: the T-GT's log showed every axis in the middle. The port now waits for the wheel's
  first real reading; until then the pedals count as released. A clutch axis resting in the middle is left
  out (half a clutch would slip in a manual car).
- A button can be a pedal, for a wheel with no pedals plugged in or a broken one:
  `set "PS3_WHEEL_BUTTONS=brake=4"` brakes fully while button 4 is held (`throttle=` and `clutch=` too).
- Reverse on a wheel without an H-shifter: `gearr=6` in the same line makes button 6 the shifter's R while it
  is held. GT5 takes it with the **manual gearbox (MT)**: hold it and accelerate to back up, then a shift-up
  paddle puts you in 1st again. With the automatic gearbox GT5 ignores the shifter, even one attached from the
  start, so automatic has no reverse on a wheel.
- Checked without a wheel: a desk test of the T-GT in both pedal modes and of the Genius's split axis, and
  races with a simulated wheel: button 4 stopped the car from 56 mph; button 6 with throttle backed up at
  10 mph in MT (R on the dashboard) and did nothing in automatic. The T-GT's buttons still follow the G29's
  numbers: if one is wrong, `PS3_WHEEL_BUTTONS` moves it (see the README's wheel section).

🏷️ Released as **v0.1.68**

🔊 **Sound on busy and small CPUs: no more 85 ms holes, and the sound no longer runs late** (the "audio lag"
reported on Discord with 2.11; it shows on any version once every core is busy)
- GT5 makes its sound in blocks of 5.33 ms on one thread (a chain of 13 SPU jobs) and keeps two blocks ready
  ahead of the sound card. When that thread lost the CPU for longer than that, the port played the missing block
  as silence and moved on. GT5's late blocks then landed behind it: the port played the whole 85 ms ring empty
  before it came round to them, and from then on everything sounded up to 80 ms late, until the next hole.
- Two changes, no re-lift:
  - The thread that runs the sound chain now runs above normal priority, so the SPU workers and waiting
    threads, all at normal priority, no longer hold it up when every core is busy.
  - When a block is still late, the port waits for it (that 5.33 ms plays silence, at most 16 in a row)
    instead of reading past it, so GT5 stays exactly two blocks ahead and nothing plays late.
- Measured on 4 efficient cores of the test PC with another game running, Arcade races at 6-12 fps, each change
  switched on and off every 10 s in one race:
  - priority: silent periods in the race 35% → 6% (in the menus too: 253 → 64 dropouts a minute);
  - waiting for late blocks, priority on in both halves: silence 7.6% → 2.1%, 85 ms holes 51 → 0, and the time
    the sound ran late (GT5 five or more blocks ahead, 27-85 ms) 32% → about 1%;
  - the frame rate was the same both ways.
- `SPURS_JC_PRIO=0` and `AUDIO_HOLD_MAX=0` in `settings.bat` bring back the old behaviour. When the port had to
  wait for sound, `play.err` says so once a minute (`[audio] waited for late sound blocks ...`).
- Also new in `play.err`: GT5's sound thread stops listening for the sound clock after a second without it, and
  its sound then comes in one-second bursts for the rest of the session. If that happens, a line now says when
  the clock last reached it. If you see `notify queue ... removed` in your log, please send it.

🏷️ Released as **v0.1.67**

🧰 **Launcher: lines you add to `settings.bat` by hand are kept**
- The launcher stays open in the background while the game runs and saves `GT5\settings.bat` each time
  you press Play. It saved the copy it had read when it started, so a line added by hand meanwhile, like
  a wheel's `set "PS3_WHEEL_PEDALS=throttle=B,brake=A"`, was gone again on the next Play (Discord, Thrustmaster TGT
  test report).
- It now reads the file again before saving. A setting you changed in the launcher keeps the launcher's
  value, everything else keeps what the file says, and a line of your own that you delete stays deleted.
  Lines that aren't `set "NAME=value"` are still dropped.
- Put your own settings in `settings.bat`, not in `play.bat`: updates replace `play.bat`.

🏷️ Released as **v0.1.66**

🔊 **The check that a job's code is still the same costs half as much (a little less CPU for the sound on small CPUs)**
- Every time an SPU job starts, the port makes sure the job's code is still the code it translated, by
  comparing it byte for byte with a copy: about 2,200 times a second in a race, 33.6 KB each time, most of
  them on the thread that runs the sound chain, the one thread that runs out of time on 4-core laptops.
- It now compares a 128-bit CRC32C of the code (four streams at once) with the CRC of that copy, which
  reads the code once instead of reading it and the copy. On 4 efficient cores of the test PC, switching
  between the two every 10 s in one race: 6.4-7.7 µs per check with the old compare, 3.3-4.5 µs with the
  CRC, about 7 ms of CPU a second less. Too small to show in the frame rate; the sound is unchanged.
- `SPU_FP_CHECK=memcmp` brings back the byte compare; `SPU_FP_STATS=1` logs what the checks cost.

🏷️ Released as **v0.1.65**

⚙️ **6-core/12-thread CPUs: the game's waiting threads sleep instead of spinning, 5-14% less CPU at the same frame rate**
- Since v0.1.28 and v0.1.41, on a PC with 8 logical CPUs or fewer the game's waiting threads nap or sleep
  instead of spinning on a core: a PPU thread waiting for an SPU result, the command-buffer walker and the
  DirectX 12 recording thread. The 6-core/12-thread CPUs most player reports come from (Ryzen 5 3600 and
  5600X, Core i5-10400F) still spun.
- They now get the same treatment. On the test PC's 6 hyper-threaded cores, switching it on and off every
  10 s during a race: the same game frame rate (−0.3% ± 2.8% and +0.4% ± 1.7% in two races) with 5% and 14%
  less CPU (7.7 → 7.1 and 7.4 → 6.5 cores busy). With 16 threads the difference was within the noise, so
  CPUs with more threads keep spinning.
- `PS3_SMALL_HOST_CPUS=<n>` in `play.bat` sets the limit (8 before); `PS3_YIELD_NAP=0` turns it all off.
  Windows only: the Linux build keeps its own 8-CPU test until it is measured there.
- Tried and left out: waits shorter than Windows' half-millisecond timer tick with the CPU's
  `umwait`/`tpause` (27% fewer frames on 4 small cores, where the waiting thread has to give its core back;
  no gain on 12 threads), and building the runtime with the game code's AVX2 instructions and with ThinLTO
  (no measurable change in two rounds of races).

🏷️ Released as **v0.1.64**

🐧 **Linux and the Vulkan renderer: races start at the right brightness, and car reflections and shadows are drawn in full**
([#20](https://github.com/MormonFTP-hub/gt5-recomp/issues/20), melroy89: scenes sometimes far too dark until the
licence test was restarted, flicker, and "rejected colour feedback" lines in the logs; Radeon RX 7900 XTX)
- Brightness: GT5 sets its exposure from the scene itself. It shrinks each frame step by step and reads the
  smallest copy back. Since v0.1.49 new shaders are built in the background, and a draw whose shader isn't
  ready yet is left out. At a scene's first frames, while most of its shaders were new, that included those
  shrinking steps, so GT5 measured a leftover image and opened the race far too dark (or too bright). Now only
  the scene's own objects wait for their shaders; full-screen steps like these, and the HUD, get theirs
  straight away (a few dozen per new scene, so no freezes come back). Checked on the Windows Vulkan test copy
  from an empty shader cache, Tokyo R246 in Arcade: at the start line the old way showed a near-black road
  under a deep blue sky, the new way the right picture. Here the old way recovered within a few seconds. If a
  scene still stays dark for longer, `play.err` now says which image each brightness reading comes from.
- Car reflections: each of the six sides of the reflection map gets its smaller, blurrier copies drawn in the
  rows below it, in the same image. The renderer refused the first of those draws, because it reads the side
  while drawing into the same image. So that level was never drawn, and every smaller one was made from it.
  Those refusals were the "rejected colour feedback" lines in melroy89's logs. That draw now reads a copy of
  the side.
- Shadows: GT5's shadow pass also reads a 1x1 texture at its own image's address. Those draws were refused
  too, hundreds a second already at the top menu, so objects were missing from the shadow map. They're drawn
  now.
- The flicker itself didn't show here: an NVIDIA card with the same renderer, presenting every frame the way
  the Linux build does, at the top menu, before a Tokyo R246 race and in it. Vulkan's validation layer, with
  its synchronisation checks on, found no errors from boot to a race. The reflection and shadow fixes change
  what is drawn every frame, so they may help with it; that is untested on AMD.

🏷️ Released as **v0.1.63**

⚡ **Less CPU for every frame: the Steam Deck work from a community pull request** (by AlexWooz, #33;
one re-lift of the game's code and SPU jobs, done by `update.ps1`)
- The pull request's six changes, measured on Linux by AlexWooz (a Steam Deck, about 4%: 109.5 to 105.2 ms
  a frame with the race paused on the grid) and here on Windows. Each has its own entry below. Five are on;
  the sixth, keeping PPU registers in host locals, is in but off.
- Windows, the tested rig limited to 4 of its efficient cores, with the same race paused on the grid,
  runs of the old and new builds back to back: **8% and 17% fewer** CPU cycles a frame in the two clean
  pairs (1,620 to 1,484 million, and 1,747 to 1,443), most of it in the SPU job threads. Another game and
  other test builds were running on the PC the whole time, so the frame rate moved too much between runs
  of the same build (4 to 12 fps) to show a gain of this size.

🧩 **Two kinds of SPU code no longer run in the interpreter** (#33, AlexWooz)
- A jump table placed right after its `bi`, with the table's address held in a register
  (position-independent code), had no `il`/`ila` naming it, so its handlers were never lifted. The Wws
  job at `0x015DF100` is a bytecode machine dispatched this way: 2 KB of handlers ran in the
  interpreter on every dispatch. `find_spu_functions.py` now tries the words after every `bi` as a
  table (three or more small offsets landing on instructions).
- A function that starts right after another's `bi` and is only called through a pointer kept in data
  was folded into the function before it, so every call missed the lookup. The instruction after an
  unconditional `bi` is now an entry.
- 38 Wws jobs: 27,624 to 27,910 entries, 9 KB more code lifted in five jobs. In a race on the Steam
  Deck the interpreter went from 6-8 million steps a second to 0.8 million (`SPU_INTERP_STATS=5`).

🔀 **The SPU dispatch cache outlives a job's code being loaded again** (#33, AlexWooz)
- The cache of resolved indirect-branch targets was keyed by a counter bumped on every change to a
  context's resident code, and a job manager loads a job's code for every job it runs: each short job
  resolved its branch targets from nothing, through the registry walks (`spu_lifted_lookup_full`,
  `spu_lookup`: about 4% of each of GT5's four graphics workers in a race).
- The key is now a 64-bit hash of what is resident (each slot's span, image and verify state), so a
  job's entries are still valid the next time it is loaded. 4,096 entries a thread, from 512, and the
  per-thread registry memo 2,048 from 512.
- Steam Deck, race paused on the grid: 105.2 ms a frame, from 107.3 (about 2%).

✍️ **A lifted guest store reads one byte before storing, not three globals** (#33, AlexWooz)
- Every lifted PPU store made its own three checks (the null-sweep and barrier-watch diagnostics and
  the SPU reserved-line bitmap): four loads and four branches, about twenty host instructions a store.
- A table with one byte per 4 KiB guest page (`g_ppu_st_page`, `spu_coh_bitmap.h`) now says whether a
  page needs any of that: an SPU has reserved a line of it (set just before the line's bit, never
  cleared), or a store diagnostic is armed (every page). A store reads that byte; only on a flagged
  page does it go on to the exact test, out of line.
- On x86-64 a lifted load or store also no longer tests whether its address is aligned: the atomic
  and the memcpy path are the same single `mov` there.
- Steam Deck, race paused on the grid: 106.5 ms a frame, from 109.5 (about 3%).

🎨 **Vulkan renderer: a draw no longer re-parses its two programs** (#33, AlexWooz)
- Every draw parsed its fragment program six times (its size twice, the sampled, gamma and
  sign-expansion units, the inline constants, the structural hash) and its vertex program four. The
  draw engine now keeps those answers with a copy of each program's bytes and reuses them while the
  guest's bytes still equal the copy (`RSX_ENGINE_PROGRAM_MEMO=0` parses every draw, as before).
  DirectX 12, the default renderer, already did this.
- `PS3_FTRACE` records the SPURS job chain: a span per job (who 200) and per guard wait.
- Steam Deck, race paused on the grid: the RSX thread works 755 ms of each second, from 800.

🐧 **Linux: the command-buffer walker sleeps and is woken, as on Windows** (#33, AlexWooz)
- On a CPU of 8 logical CPUs or fewer, v0.1.41's sleep-after-spin now works on Linux too: the walker
  spins 20 us, then waits on the kick event, which an SPU job writing the word it is parked on sets.
  Before, `ps3_host_sleep_on` was a `sched_yield` there. `PS3_SPIN_SLEEP`, `PS3_YIELD_NAP` and
  `GCM_WALK_SLEEP` work as on Windows; with the sleep off, Linux keeps its 50 us nap (`GCM_FIFO_NAP`).
- `PS3_AB_PERIOD` now works with the Vulkan renderer and reports CPU use on Linux (from `getrusage`).

⚙️ **PPU registers in host locals: in, but off** (#33, AlexWooz)
- The lifter can keep the GPRs, FPRs, CR, XER, LR and CTR a function uses in locals instead of in
  `ctx`, writing them back only before a call or a return. The compiler otherwise has to reload them
  after nearly every guest load and store, since each has an out-of-line slow path.
- It's off unless `PPU_REG_CACHE=1` is set for a re-lift. On Windows it made the generated code 43%
  larger (345 to 492 MB), the lift twice as long (229 to 479 s), a full build 44% longer (17.5 to 25
  minutes on 6 jobs) and gt5.exe 249 to 287 MB, and the paused-grid test found no gain: the game's PPU
  threads are about a tenth of a frame's CPU cycles here, and in two back-to-back pairs they used 6% more
  and 7% fewer cycles a frame with it: run-to-run noise. On the Steam Deck it measured about 7%, close to
  that race's run-to-run noise too.

⚡ **SPU lifter: GT5's sound filters no longer wait on their own memory writes**
- A loop that writes back the 16-byte block it just read now gets the written block straight from a
  register: exact, the same bytes memory holds.
- The sound mixer's job is about 4% cheaper per audio block (1.59 to 1.53 ms on this PC, two back-to-back
  pairs of races, and -4% in three earlier pairs; another game and other test games running); its biquad filter
  loop alone runs 17-22% faster.
- Checked with the differential lift test on every SPU image in the build except one (72,600 runs, 0
  mismatches) and in races with all SPU code re-lifted.

🏷️ Released as **v0.1.62**

💨 **Cockpit view: dust and smoke from the cars ahead no longer cover the dashboard** (Keduboneur78 on Discord,
Toscana in cockpit view, DirectX 12)
- GT5 draws dust, smoke and gravel at a lower resolution (640x360 down to 256x144, depending on load). To keep
  them behind anything closer, it first writes a small copy of the scene's depth into a picture, then
  uses that picture's memory as the depth buffer for the particles. On the PS3 a depth buffer is just
  memory, so this works there. The PC version keeps its depth buffers apart from pictures, so that depth
  never arrived: the particles' depth buffer stayed empty, all the dust passed the depth test, and in the
  cockpit it was drawn over the dashboard, the wheel and the roof.
- Now, before a draw tests against a depth buffer whose memory the game last wrote as a picture (same
  address and row length), the picture is turned into that depth first. `play.err` shows
  `[zeta-import] ... first time` once for each buffer; `LD_ZETA_IMPORT=0` turns it off.
- In the second screenshot, the car seen on the right of the windscreen is really there: it's alongside,
  seen through the glass.
- Checked here: update 2.17 (the one in his log) and the European disc, Arcade, Toscana, in the Ford Focus
  RS WRC and the Fiat 500 in cockpit view, at 1080p. Before: a cloud of dust over the dashboard as soon as
  the leader kicked it up. After: dust visible through the windscreen, the dashboard clear, and the dust
  still drawn behind the cars in the pre-race flyover. The Vulkan renderer wasn't checked.

🏷️ Released as **v0.1.61**

⏱️ **Updates recompile only what changed** (from the update after this one: this one is still installed by
the old update.ps1)
- An update that changed the port's runtime took the old ps3recomp patch out and put the new one in, which
  rewrote every patched file, about 100 of them, shared headers included. The build saw them all as new
  and recompiled all of the game's generated code: the 20 to 50 minutes players saw on most updates.
- `update.ps1` now notes each patched file's content and timestamp first, and afterwards gives the
  unchanged ones their timestamps back, so only what really changed is recompiled. It says how many
  changed ("8 patched file(s) changed in this version, 91 unchanged").
- Checked here on a scratch copy of ps3recomp, updating from v0.1.55's patch to v0.1.60's: exactly the 8
  files those versions changed got new timestamps, and the other 91 kept theirs. The generated PPU code (the
  long part) depends on one runtime header, `ppu_vmx.h`, so it's recompiled only when that changes; the
  lifted SPU jobs, a few minutes, when `spu_context.h` or `spu_helpers.h` does. A re-lift still rebuilds
  everything, as before.

🏷️ Released as **v0.1.60**

🛠️ **Adding Vulkan works with Visual Studio 18; setup no longer picks an incomplete Visual Studio**
- Adding Vulkan stopped at SDL2's link with Visual Studio 18 (clang 22): `undefined symbol: strlen` and
  `wcslen` (reported by brocolison on Discord). SDL2 was built without a C library, and newer clang turns
  its own string loops into calls to those functions. It's now built with the C runtime gt5.exe already
  uses, so nothing more needs installing. Run **Display > Renderer: Vulkan** again: the sources already
  fetched are reused.
- The build could stop at once with "The system cannot find the path specified" (#35). Setup, the
  installer and `build.cmd` took any Visual Studio folder with `clang-cl.exe` in it, and a copy left behind
  by an uninstall can keep that without `vcvars64.bat`, which the build calls first. All three now look for
  one with both, checking every Visual Studio installed, newest first. When none is complete, the
  installer installs the Build Tools as it does on a PC without Visual Studio. `build.cmd` now says which
  Visual Studio it builds with.
- Checked here: SDL2 builds with the C runtime (its DLL needs only what gt5.exe already loads), and a
  Visual Studio folder with `clang-cl.exe` but no `vcvars64.bat` is passed over for the complete one.
  Visual Studio 18 itself isn't on this PC.

🏷️ Released as **v0.1.59**

🎮 **Steering wheels: the steering and pedals no longer get stuck in a race on a busy PC**
(brocolison on Discord: on his laptop at about 20 fps the car kept turning the way it was last steered, with
the throttle or brake held on)
- GT5's wheel driver gets each report from the wheel through a queue of 40 events on its own USB thread, and
  asks for the next report once it has handled one. On a small PC at full load that thread falls behind, the
  queue fills up with force-feedback completions, and a report's event can be dropped. The game then never
  asked for another report and kept the last one, so the car steered and accelerated (or braked) on its own.
- Now a report the game hasn't taken within 1.5 s is sent again, and the wheel comes back by itself. Only one
  report at a time waits to be taken, and the port's two wheel threads run ahead of the game's busy threads.
- If the PC wheel itself stops answering for a quarter of a second (its driver stuck, or the PC too busy to
  read it), the rim is centred and the pedals released until it answers again.
- `PS3_WHEEL_TRACE=1` now also writes, every 10 s, how far the PC wheel moved, how many reports the game took
  and how often it read them, so a log shows where the input stops.
- Checked with a simulated wheel that never rests, like a real rim, with the game on 4 small cores (10-15 fps
  in the race): the queue overflowed as on the laptop. With one report's event thrown away on purpose every
  few seconds, the wheel came back 1.5 s later each time, in the menus and in the race. Not tried on a real
  wheel.

🏷️ Released as **v0.1.58**

🪟 **Vulkan's window takes the window size, resizes, and survives being minimised** (Arpadiam on Discord: the
Vulkan window didn't open at 1920x1080 windowed)
- The Vulkan window now opens at the launcher's **Display > Window size** (`PS3_WINDOW_SIZE`), as the
  DirectX 12 one does, and can be resized and maximised, with the picture stretched to fit. It was held at
  1280x720: SDL keeps a window that isn't marked resizable at its first size, so the setting and the
  maximise button did nothing (borderless worked, as it changes the window's style).
- Minimising the Vulkan window gave it up for good: Windows gives a minimised window no drawing area, the
  backend couldn't make its swapchain for that, and it went on with no window. Now nothing is shown while
  it's minimised and the window draws again when it's back (`play.err`: "window minimised" / "window back").
- Checked on this PC with the window at 1920x1080 windowed: it opened at 1920x1080, a resize to 1600x900
  rebuilt the swapchain at the new size with the picture in it, and after 8 s minimised it came back drawing.
  The v0.1.56 entry's "kept drawing after the window was resized" was wrong: that test's resize didn't
  happen, for the same reason.

🏷️ Released as **v0.1.57**

🔊 **Sound on small CPUs: GT5's audio chain a little cheaper, its EQ a third cheaper**
(players on 4-core laptops and on 2.11 hear the audio lag; GT5's sound runs on one thread, the one that runs
flat out on 4 small cores)
- GT5 makes its sound in blocks of 5.33 ms, each a chain of 13 small SPU jobs run one after another: Sony's
  mixer, EQ, delay, reverb, AC3, up- and downmix and compressor modules.
- Each job began by clearing all 256 KB of the SPU's local store: 5 µs on a fast core, 12 on a small one, 13
  times a block. Now only the part the previous job used is cleared, which leaves the store exactly as a full
  clear would (checked before every job through a whole race with `SPURS_JOB_LS_CHECK=1`). Every small module
  got 4-8 µs a block cheaper.
- The EQ module does part of its work in double precision, and the sound thread runs in the SPU's own
  rounding mode, so every double operation switched the processor's rounding mode and back: 13-20 ns each
  time, ten times the operation. It now rounds those doubles toward zero, a difference in the 16th digit.
- Measured on this PC (European disc, races at High Speed Ring, the game's own timer for each SPU job;
  WoW and other test games running): on all cores, three interleaved pairs of races, the whole chain
  3.13 → 2.96 ms per block (-5.6%) and the EQ 0.43 → 0.28 ms (-35%); confined to 4 small cores, two pairs,
  5.60 → 5.42 ms per block (the jobs besides the mixer -9%) and the EQ 0.66 → 0.49 ms. The recorded sound
  had no invalid samples in any race. On those 4 small cores the chain still takes a little more than a
  block's 5.33 ms when the PC is busy; the mixer, 2.9 ms of it, is next.
- Tried and left out: the mixer's quicker float rules for every sound module. The downmix module filled the
  sound with invalid samples under them.
- No re-lift: update.ps1 rebuilds.

🏷️ Released as **v0.1.56**

🧪 **Renderer choice: DirectX 12 or Vulkan (experimental)** (asked about by Arpadiam and brocolison on Discord)
- The launcher's **Display > Renderer** picks DirectX 12 (the default) or Vulkan, the renderer the Linux
  build and the Android work use. `set "GT5_RENDERER=vulkan"` in `GT5\settings.bat` does the same.
- A normal build has no Vulkan in it. The first time you pick it, the launcher offers to add it
  (`GT5\scripts\add_vulkan.ps1`). It fetches the source code of SDL2 2.32.10 and glslang 15.4.0 with git
  (about 60 MB, each checked against its release's commit), builds them into `GT5\deps\vulkan` with the
  game's own compiler, and rebuilds the runtime: 10 to 20 minutes, and the game's generated code isn't
  rebuilt. DirectX 12 keeps working whatever happens: `gt5.exe` loads SDL2 only when Vulkan runs, and
  without `build\SDL2.dll` play.bat stays on DirectX 12. `add_vulkan.ps1 -Remove` takes Vulkan out again.
- **Slower on Windows for now.** Same race and save, alternating runs from the same `gt5.exe` on the
  tested rig, with other programs open: DirectX 12 about 31 fps, using about 34 ms of CPU time per frame;
  Vulkan 17 to 22 fps, about 55 ms per frame. DirectX 12 has had months of speed work on Windows and Vulkan
  hasn't, so it's there to try and compare, and reports help it catch up.
- With Vulkan, frame generation, the F9 watch-mode key and the window size setting are DirectX 12 only
  (watch mode by itself and Speed: 30 fps are in Vulkan's draw path too, not yet tried with it on
  Windows). The window can be made borderless. (The window size and maximising came the same day, below.)
  Its shaders go in `GT5\shadercache` (ClearShaders.bat clears them too). Esc asks before quitting, as in
  the DirectX 12 window.
- Checked on this PC: Vulkan picked → the game came up on Vulkan (`[RSX vulkan] using device 0`, window
  "Gran Turismo 5 - Vulkan"); Vulkan picked with `SDL2.dll`
  missing → DirectX 12; Esc → the question, No kept playing, Yes quit. Adding Vulkan to a build here
  rebuilt 167 files (the runtime and the link), none of the generated code.

🏷️ Released as **v0.1.55**

⌨️ **Esc asks before it quits the game** (asked for by Arpadiam on Discord: with the keyboard it is easy to
hit by accident and lose what the game hadn't saved)
- Esc in the game window now shows "Quit Gran Turismo 5?". No is the default, so Esc or Enter on the box
  keeps playing; while it is open the game holds still. `set "PS3_ESC_CONFIRM=0"` in `play.bat` quits at
  once, as before. Closing the window with its X button still quits straight away. Windows only (on Linux
  Esc still quits at once).
- Checked on this PC: Esc showed the question and the game kept running; No went back to the game at full
  speed; Esc again and Yes ended it.

🏷️ Released as **v0.1.54**

🎞️ **Frame generation (beta): 30 fps and watch mode look like 60**
- The launcher's **Speed: 30 fps** and **watch mode** (B-Spec, replays, F9) leave every other game frame
  undrawn to spare the CPU, so the picture moved at 30. Tick **Display > Frame generation (beta)**
  (`set "LD_FRAMEGEN=1"` in `play.bat`) and the graphics card makes those frames from the drawn ones before
  and after: it finds how each part of the picture moved and places it halfway. What holds still (the HUD,
  the cockpit, the sky) stays sharp, and where it can't find a good match (very fast or repeating things)
  it shows the newer frame instead of smearing it. It does nothing while every frame is drawn.
- Presenting now happens on a thread of its own, so the game never waits for the screen. The version in
  v0.1.53 (switched off) presented on the game's render thread and slowed the game from 60 frames a second
  to about 24; now, switching it on and off every 10 s in one run on the title scene, the game ran the same
  either way (18.3 / 18.2, 19.7 / 21.0, 20.2 / 19.5, 17.4 / 17.0 frames a second, with another game
  running on the PC). `set "LD_FRAMEGEN_AB=1"` runs that comparison.
- The cost: a few small passes on the graphics card, and the newest frame reaches the screen one refresh
  later. Checked on this PC (European disc, watch mode always on): one made frame for every drawn one, none
  dropped, saved made frames compared with the frames around them. Windows only for now. Please tell us how
  it looks and feels on your PC.

🏷️ Released as **v0.1.53**

💾 **Saves over 2 MB load again** (brocolison and Keduboneur78 on Discord: after a long session, or after
getting every car, the game closed at every start and the progress seemed lost)
- Once GT5 2.xx's save data passes 2 MB, the game writes it as two files, `GT5.0` (exactly 2 MB) and
  `GT5.1`. Keduboneur78's log shows his save going from 387 KB in one file to 3.3 MB in two within one
  session. Nothing was wrong with those files.
- When loading, the game asks how big the save is, and the port answered 0 KB (a PS3, and RPCS3, give the
  real size). From that, GT5 read only `GT5.0`, had two thirds of its save, and stopped with its own
  error at every start.
- The port now reports the save's size the way the PS3 does (every file rounded up to 1 KB, plus 35 KB
  for the system files), puts the file list in the game's own buffer, and recognises the protected-file
  marks a save made in RPCS3 or on a PS3 carries. The log now prints the list the game is given
  (`[cellSaveData] stat:`).
- Checked on this PC with a save cut into `GT5.0` + `GT5.1`: before, the game read `GT5.0` only; now it
  reads both. **If your game closed at start: put your save folder back as it was, with `GT5.0` and
  `GT5.1` together, and start the game.** Please tell us if it loads.

🧹 Logs: when GT5 stops itself it prints `abort() is called from` and a list of the game's own addresses.
Just before that it writes a text the port never sets up, and the port copied 16 KB of zeros into
`play.out` for it, which looked like a lost error message. It now writes one line saying so.

🎞️ Under the hood: the first part of frame generation (making the frames that 30 fps and watch mode leave
out, on the graphics card) is in the code, switched off (`LD_FRAMEGEN`). It works, but in its present form
it slows the game itself (60 game frames a second down to about 24 in a test with the graphics card busy),
so it isn't in the launcher yet.

🎮 **Steering wheels: a wheel with no d-pad moves through the menus**
(brocolison on Discord: his Genius Speed Wheel 3 needed the keyboard for the menus)
- GT5's menus move only with the d-pad. A G27 has one on its shifter, but many cheaper wheels have
  none (that Genius has eight buttons and no d-pad), so the menus needed the keyboard. Now, on such a
  wheel, while the game is at its menus, turning the rim past a quarter of its travel is d-pad left or
  right, and the throttle and the brake are down and up; hold them to scroll. The wheel's buttons
  already reached the menus: Cross (button 1) chooses, Circle (button 3) goes back. The game plays a
  centring spring on the wheel at its menus and the pause screen and stops it when a race loads; that
  is how the port tells them from driving, so in a race the rim and pedals only drive.
- Any wheel can put the d-pad on spare buttons: `set "PS3_WHEEL_BUTTONS=up=7,down=8,left=5,right=6"`.
  A button given a job that way leaves the one it had by default, so `start=8` (for wheels without a
  button 10, where Start sits by default) makes button 8 Start only. `set "PS3_WHEEL_MENU=off"` turns
  the rim-and-pedals menu control off; `on` gives it to wheels with a d-pad as well.
- `logs\play.err` now says how many buttons the wheel has, whether it has a d-pad, and when the game
  goes to and leaves its menus.
- Checked with a simulated wheel with no d-pad (not yet on a real one): at the top menu each turn of
  the rim moved one icon left or right; Cross opened Arcade Mode, the throttle went down a row and the
  brake back up, Circle went back. In a race, steering, throttle and brake reached the game with no
  d-pad. The wheel's Start paused the race, and the pause screen counts as a menu.

🏷️ Released as **v0.1.52**

🐧 **Linux and the Vulkan renderer: new shaders are handed over a little faster on scene changes**
- Since v0.1.49 new shaders build in the background. A scene change brings a few hundred at once, and
  the renderer still did two slow searches for each one before handing it over: one through every
  shader made so far, for a free place in its table, and one through the shader's text sixteen times
  over, for cube-map textures. Each is now a single quick step. On this PC that saves about 18
  microseconds per shader, or a few milliseconds on a big scene change; slower processors save more.
  The Android port's measurements in the Android emulator pointed at it.
- When the renderer shuts down, shaders still waiting in the queue are dropped instead of built first.
  GT5 doesn't run that code when it quits, so players won't see a difference; the runtime's own test
  program does.
- Checked: the new cube-map search gives the same answers as the old one on 200,000 generated
  shader texts and on GT5's own; the Windows Vulkan test copy builds and runs, with shaders built in
  the background.

## 14 Nov 2026

🏷️ Released as **v0.1.51**

📷 **Photo Mode: Auto Focus no longer breaks the viewfinder, and photos after the first are exposed right**
(brocolison and Arpadiam on Discord: a ghosted viewfinder after Auto Focus, later photos too dark)
- Auto Focus: GT5 measures the distance at the focus point by copying a small patch of the scene's
  depth back to the game for a few frames, and it reads that copy straight away. The port delivered it a
  frame or more late whenever the renderer fell behind (in the viewfinder's first seconds, or with a busy
  graphics card), so the camera focused on whatever that memory held before. Everything came out far
  out of focus, and the viewfinder showed a fan of overlapping copies of the car and the scenery. Copies
  the game asks for only now and then now arrive before it looks; the auto-exposure copy it makes every
  frame still arrives a little late, as the game expects.
- Exposure after a photo (1080p): the camera meters a tiny version of the viewfinder image every frame.
  A photo leaves a large working image in video memory that overlaps where that meter is drawn, and
  after the first photo the meter's last two steps read that old image instead of the fresh one. So the
  camera metered a frozen picture and drove the viewfinder, and every later photo, much too bright or
  too dark. The meter now reads its own fresh image. 720p wasn't affected.
- Checked on this PC with the European disc in Photo Travel (Kyoto - Gion), at 720p and 1080p: Auto
  Focus right after the viewfinder opens, and with the renderer slowed down on purpose, now gives a
  clean, sharp preview, where it showed overlapping copies before. At 1080p the viewfinder keeps its
  brightness after a photo (before, it climbed to nearly three times as bright within 40 seconds), and
  three photos in a row came out equally bright. Replay Photo Mode wasn't tried.

🚗 **Garage: new cars get a proper thumbnail again, not a black or scrambled square** (found out on
15 Nov that v0.1.51 fixes this too; Arpadiam on Discord, US 2.11 + Master Mod)
- When you get a car, GT5 draws its picture for the Garage and copies it back from the graphics card in
  small pieces, the same way as the Auto Focus patch above, and saves it. The port delivered those
  copies late, so the saved picture came out black or as coloured noise; with update 2.17 here a late
  copy even landed in memory the game had already reused, and the screen went black.
- Checked on this PC with the European disc and with update 2.17: a car bought in the Used Car
  Dealership gets a correct picture. Pictures saved by older versions stay black: repainting the car
  at GT Auto (Paint Body, 2,000 Cr and a paint item; buying a car also gives you a paint item of its
  colour) makes the game draw a new one.

🏷️ Released as **v0.1.50**

🐧 **Linux: the game window opens on KDE Plasma under Wayland**
([#32](https://github.com/MormonFTP-hub/gt5-recomp/issues/32), lotushomerun: the game ran, with sound,
but no window ever appeared; Arch Linux, Radeon RX 5500 XT)
- To open its window the Vulkan renderer asks the graphics driver which picture formats the window
  can take. It made room for 64 answers. KDE Plasma on Wayland, with Mesa's driver, pairs every format
  with several colour spaces (for HDR) and gives well over 64. The driver then fills the 64 and says
  "there are more", which is a normal answer, but the renderer took it for an error, gave up on the
  window and carried on without one. It now takes all of them, and picks the ordinary (non-HDR) colour
  space when a format comes in several.
- If the window still can't be opened, `play.err` now says so in plain words, and that Ctrl+C in the
  terminal stops the game. On Wayland, `SDL_VIDEODRIVER=x11 bash GT5/play.sh` (through XWayland) is a
  way around it.
- Checked: with the same renderer on Windows the window still opens as before. There's no Plasma
  Wayland session here, so the case with more than 64 formats itself is untested.

🏷️ Released as **v0.1.49**

🐧 **Linux: no more freezes when something new comes on screen, and road markings sit on the road**
([#20](https://github.com/MormonFTP-hub/gt5-recomp/issues/20), melroy89: single frames of 0.3 to 0.7 s,
once 1.7 s, in races and licence tests on a Radeon RX 7900 XTX)
- The Vulkan renderer (the Linux build's) made every shader the game hadn't used before on the spot,
  while the game waited: translated into Vulkan's form, then compiled by the graphics driver. A new
  car, track or menu asks for 100 to 300 of them at once, so the picture stopped for up to seconds.
  Now they're built on spare CPU cores while the game keeps running (`PS3RECOMP_VK_ASYNC_SHADERS`, on
  in `play.sh`). The cost: something can be missing for its first few frames on screen.
  `export PS3RECOMP_VK_ASYNC_SHADERS=0` in `GT5/settings.sh` goes back to the old way.
- Checked on this PC with the Windows build of the same Vulkan renderer (NVIDIA card), from the title
  screen to the B-1 licence test with no shaders cached yet. Before: 16 frames of 250 ms or more, 10 s
  frozen in all, the worst 2.2 s (and 5.9 s with the driver's own cache empty too). Now: none of
  250 ms or more, the worst 210 ms, and the pictures were complete once the shaders were built.
- GT5 moves road markings, skid marks and its shadow maps a tiny step towards or away from the camera
  (the PS3's polygon offset), so they don't flicker against the surface under them. The Vulkan
  renderer ignored that and now applies it (`PS3RECOMP_VK_DEPTH_BIAS=0` turns it off). Whether it is
  also what made the car bodies flicker on the 7900 XTX isn't known yet: that didn't show here.
- `play.err` now has a `[slow-frame]` line for every frame of 250 ms or more, as the Windows build
  does, splitting it into new shaders (translation and driver), textures, waiting for the GPU and the
  rest (`PS3RECOMP_VK_HITCH_MS` sets the limit, 0 turns it off). A texture the renderer can't create
  is now logged too.
- Not seen on this PC yet (NVIDIA, European disc): the flickering car bodies, the see-through road in
  the B-2 intro, the missing textures in a braking test and the dark title-screen scene. With
  `PS3_SKIP_INTRO=1` (play.sh's default) the scene behind the title is GT5's own replay of a race at
  dusk or at night, drawn live, and it is just as dark in the Windows build. Questions for those are
  on #20.

🏷️ Released as **v0.1.48**

📷 **Photo Mode pictures have their real colours again: no more yellow-green tint or coloured ghost copies**
(brocolison and Arpadiam on Discord: tinted, ghosted and very dark photos)
- GT5 builds a photo from about 50 slightly shifted renders, averaged one after another into a
  high-precision image (that gives photos their smooth edges and depth of field). Each render is blended
  in with a weight the game sets as a constant blend colour. For this kind of image the PS3 keeps that
  constant in two registers, and the port read its second half (blue and alpha) from the wrong one, so
  blue was blended with a weight of 0 and kept whatever the image held before: black, which gave the
  yellow-green tint, or part of an older render, which gave the coloured ghost copies. The weight was
  also taken per colour channel where the PS3 uses the alpha value for all of them.
- Checked on this PC with the European disc in Photo Travel (Kyoto - Gion): before, the saved photo had
  no blue at all (pink blossom came out yellow, the night sky green); now its colours match the
  viewfinder, and a 3840 x 2160 photo (16:9, x2) has no ghost copies.
- Not fixed yet: after a photo is taken, the viewfinder and the next photos can come out much darker.
  That happened before this change too and is being looked into. Auto Focus did not show ghost copies
  on this PC.

🏷️ Released as **v0.1.47**

🛡️ **The game starts on PCs where Windows forces Control Flow Guard on every program**
([#31](https://github.com/MormonFTP-hub/gt5-recomp/issues/31), Fantomas3228: the game closed a second
after Play, with a log that just stopped)
- Windows Security's *Exploit protection* can turn Control Flow Guard (CFG) on for all programs. With it
  on, Windows checks every `longjmp` the program makes, and the SPU code's fast jumps (which skip
  unwinding, for speed) failed that check: Windows ended the game on the spot (fast fail, exit code
  `0xC0000409`) as the first SPU job ran.
- Now the game asks Windows whether CFG is on for it, and if so makes those jumps the standard way.
  play.err then says `[spu] Control Flow Guard is on for this process`. PCs without CFG forced on keep
  the faster jumps.
- Checked on this PC by starting the game with CFG switched on for that one run: before, it closed
  after 2 s with `0xC0000409` at the same line as in #31; now it runs normally. No Windows setting needs
  changing any more (Fantomas3228's workaround, `Set-ProcessMitigation -Name gt5.exe -Disable CFG`,
  can stay or be undone).

📺 **Options > Display no longer crashes the game** (reported by Arpadiam on Discord: the Resolution
list was empty, and leaving the screen with OK closed the game)
- The port described the TV's video modes to the game with a block of data missing (the TV's colour
  information comes before the list of modes), so GT5 read its list 20 bytes too early, found a mode
  with resolution 0, showed an empty Resolution list and failed when the screen was confirmed.
- The list now has the layout the PS3 uses, with one mode: the one the port draws (1080p or 720p, as
  set in the launcher), at 59.94/60 Hz, the way RPCS3 reports it.
- Checked on this PC with the European disc: Display Settings shows *1920 x 1080 59.94p*, and OK
  returns to Options with the game still running. The 2.11 update's Resolution row is not tested here.

🏷️ Released as **v0.1.46**

☀️ **Races at 1080p get the right brightness: no more blown-out white or too-dark tracks** (reported by
Keduboneur78 on Discord: Speed Test's track near-white even at −1.0 EV)
- GT5 sets each frame's exposure from a small 16x8 copy of the scene that it reads back from the
  graphics chip. In 1080p mode that copy sits in memory that a bigger image left over from an earlier
  scene also covers, and the Windows renderer read it from that leftover image. So auto-exposure judged
  every race by a frozen patch of whatever was shown before (often the title screen's white city), and
  a race came out as bright or as dark as that patch suggested: Speed Test blown out to white, or High
  Speed Ring almost black on this PC.
- It now reads the image the game actually measures into, as the Linux and Android renderer already
  did. 720p mode was never affected.
- Checked on this PC with the European disc: High Speed Ring at 1080p averages a brightness of 81, like
  the same start at 720p (84); before, with the leftover patch, it was 17. The play.err now says which
  image feeds the exposure (`[blit-readback] source now ...`). `LD_RECT_PICK=0` brings back the old
  behaviour. Speed Test itself is a DLC course not tested here.

🏷️ Released as **v0.1.45**

📦 **Install game updates and DLC from their .pkg files** (asked for by Keduboneur78 on Discord: "just
import PKG files the way RPCS3 does")
- The launcher's *Help > Install a game update or DLC (.pkg)* takes the packages you pick
  (`GT5\scripts\install_pkg.ps1 <files or folder>` does the same). Before, an update meant installing it
  in RPCS3, copying its folder into `GT5\hdd0` by hand and unlocking its executable.
- It reads each package's header, puts updates in version order, and has RPCS3 install them: RPCS3's
  window opens for each, and the script answers its *Do you want to install this package?* and closes
  it when the install is done. Updates RPCS3 already has are skipped, and its errors are passed on
  (*Update is for version 01.12, but you don't have any data installed*).
- Then the game's folder is copied from RPCS3's `dev_hdd0` to `GT5\hdd0` (all but `EBOOT.BIN`), and
  `update_exe.ps1` unlocks the update's executable into `GT5\input\EBOOT.elf`. What's left is one
  `setup.bat` to build the game for that version.
- Checked with the European updates 1.05 and 1.06 and a copy of RPCS3 0.0.37:
  - 1.05, already installed, was skipped; 1.06 installed with no clicks.
  - The folder landed in `GT5\hdd0` as version 01.06.
  - `EBOOT.elf` became 1.06's executable, with the disc's kept beside it.
- RPCS3 doesn't start from a temporary folder: run it from a normal one. DLC vouchers still need
  their licence keys (README, DLC).

🏷️ Released as **v0.1.44**

🩺 **The launcher says why the game stopped, when Windows knows** (for reports like
[#31](https://github.com/MormonFTP-hub/gt5-recomp/issues/31), where the game closed at once and its log
just stopped)
- Some crashes skip the game's own crash report: a "fast fail" (exception `0xC0000409`) ends the game
  on the spot. So does Microsoft Defender stopping it. Either way `play.err` stops mid-start with no
  error in it. Windows records both, so the launcher now looks when the game ends. It checks the
  Application log for an *Application Error* in `gt5.exe` (the exception, the module and the offset)
  and Defender's history, for the time the game ran.
- What it finds is shown in the launcher ("The game stopped. Windows says: ...") and added to
  `play.err` as a `[launcher] Windows says:` line, so *Help > Save logs* carries it into a report.
- Checked against this PC's own records: they hold three earlier `gt5.exe` fast-fails from test builds,
  read back with the code, module and offset. The update rebuilds the launcher (`Update.bat`, or the
  launcher's update).

🏷️ Released as **v0.1.43**

🎵 **Leaner SPU code: GT5's sound mixer 22% faster, all SPU jobs 14% less CPU** (one re-lift, done by
`update.ps1`)
- The sound mixer is one SPU job run on one host thread 187.5 times a second (once per 256-sample block
  of 48 kHz audio), and nothing else can share that work out. On a stand-in for a 4-core laptop (the
  tested rig's i9 limited to 4 of its efficient cores) it was the one thread running flat out: about a
  full core, and short of real time.
- Its hottest loops filter the sound sample by sample. In the lifted code, a loop that starts where its
  function starts wrote every SPU register it changed back to memory and read it again on every pass.
  Such a loop now keeps them in CPU registers from one pass to the next, as other loops already did.
- The SPU stores a single number by building a mask for its position and shuffling it into the 16
  bytes it writes back. Where that mask was just built, the shuffle is now a direct insert.
- Measured with the per-job SPU timer, alternating the old and new builds three times on all cores:
  the mixer from 1.99 to **1.56 ms** per block (−22%), all SPU jobs from 40.0 to **34.4 s** of CPU per
  minute (−14%). On the 4 efficient cores, with another game running at the same time: the mixer from
  3.9-4.2 to 3.1 ms per block.
- Checked by lifting every SPU job both ways and running both from every entry point on random states:
  the same registers, local store and channel traffic in about 15,000 runs (15 job images and the 4
  busiest Wws job images). A race looks and sounds as before.
- The lifter's `--no-loop-head-loads` and `--no-insert-peephole` give the old output, for comparison.
- Needs one re-lift (the SPU lifter changed); `update.ps1` does it.

## 13 Nov 2026

🏷️ Released as **v0.1.42**

🛞 **A steering wheel that stops answering no longer keeps driving the car** (reported by brocolison on
Discord, Genius Speed Wheel 3)
- Once, mid-race, the car accelerated by itself and steered left with no control. The button setting he
  added afterwards (`PS3_WHEEL_BUTTONS=cross=1,square=2,circle=3,triangle=4,start=10`) is the same as the
  defaults, so it can't be what fixed it. The likeliest cause is the wheel briefly not answering (a USB
  hiccup, a loose cable): the port went on giving the game the wheel's last state, throttle and steering
  included, for a second or more, then dropped the wheel and looked for it again only every few seconds.
- Now after 50 ms without an answer the rim is centred and the pedals released, with the wheel still
  attached. After a second it's closed and looked for every half second. When the same wheel comes back,
  it keeps the rest points measured at the start, so a pedal held at that moment doesn't count as released.
- `play.err` says `[wheel] not answering` and `answering again` when it happens. Not tried on a real wheel
  (this PC has none); it builds and the game runs as before without one.

📺 **Linux: the main menu at about 25-30 fps on a Steam Deck (was about 17)**
- With the waits above gone, the menu's GPU waits came from two places, both every frame: each new
  render target was cleared in a submission of its own, waited on after first waiting for the open
  batch, and each released target made the renderer wait for every batch before it destroyed its
  cached framebuffers. GT5's menu releases and recreates a target or two a frame.
- A new colour or depth target is now cleared in the open batch, before the draws that use it (and
  a new texture is readied there too: in a race those waits were about 1.2 s in every 5 s), and
  framebuffers go to the same deferred list as released images, destroyed once the batches that may
  use them are done. (When a batch's list has no room left, that batch is waited on and they go at
  once, where before the extra entries were dropped.)
- On a Steam Deck in the main menu: time waiting for the GPU from about 1.2 s to 0.01 s per 5 s, the
  median frame from 53-58 to 35-36 ms, about 25-27 frames a second, most of them at two vblanks.

🪟 **Linux: a present no longer waits for the frame to be drawn**
- Each frame is copied into the window, and that copy shared the present's command buffer, so it was
  waited on at once; it sits in the GPU queue behind the frame being drawn, so every present waited
  for the whole frame's GPU work: about 11 ms of the graphics thread per frame on a Steam Deck. The
  window copy now has three command buffers, fences and acquire semaphores of its own, and one is
  waited on only when its turn comes round again, three presents later.
- On a Steam Deck in the main menu: a present 11 ms to 0.4 ms, the median frame 62-64 to 53-58 ms
  (the menu is still paced to three or four vblanks).

⚡ **Game code: vector multiply-adds four lanes at a time (Windows and Linux)**
- The PS3's vector multiply-add (vmaddfp) and negated multiply-subtract (vnmsubfp) were done one lane
  at a time, with several checks per lane, and without the CPU's fused multiply-add: about a tenth
  of a busy GT5 game thread. Now all four lanes go at once with one fused multiply-add, the same
  flush and NaN rules applied to the four together. The results are bit for bit the same: checked on
  4 million inputs per operation (random values, zeros, denormals, infinities, NaNs, rounding
  midpoints, both flush modes) against the per-lane code.
- The recompiled game code is built with FMA for it (every AVX2 CPU has FMA). Floating-point
  contraction stays off, so no other result changes.
- On a Steam Deck in a race: the game thread from about 69% to 62% busy.

🧮 **Linux: texture binding no longer re-hashes every car's cube map at every draw**
- Each car's small ambient cube map was checked for changes at every draw that bound it, by hashing
  its six faces byte by byte: in a race on a Steam Deck, about 87% of the time spent binding
  textures, itself about 13% of the graphics thread. It is now checked once a frame, as the texture
  cache checks a texture, and hashed 8 bytes at a time: texture binding fell to about 0.2% of all
  the CPU time. The cars look the same.

⚡ **Linux on small CPUs: the graphics thread naps instead of spinning while it waits for SPU work**
- GT5's SPU jobs fill gaps in the graphics command stream, and the graphics thread waits at each gap
  (on a Steam Deck about 1,000-1,400 times a second in a race). It watches the gap so it carries on
  the moment it is filled, yielding between looks; on Linux that yield returns at once when nothing
  else is queued on the core, so the wait was a spin, about a fifth of the thread's time, on cores
  the SPU threads filling the gaps could have used.
- With 8 logical CPUs or fewer it now watches for the first 30 us, then naps 50 us between looks: a
  short wait still ends at once, a longer one at most 50 us late. `GCM_FIFO_NAP=0` spins as before,
  `=1` naps on any CPU.
- On a Steam Deck over the same ~70 s of a race: the graphics thread 70% to 56% busy, frames about
  135 to 110 ms on average (82-100 ms on the faster stretches).

🧊 **Linux: the shader cache survives updates**
- Each cached shader was stamped with the time its translator was built, and any other stamp counted
  as stale. Every update re-patches and rebuilds that code, so after every update the whole cache was
  thrown away and the next races compiled every shader again (on a Steam Deck, close to half the
  graphics thread for minutes). The stamp is now a version number, raised when the translator's
  settings change; the shader text and the glslang version still decide a hit as before.
- Checked on a Steam Deck: after the translator code was rebuilt, the menus wrote 7 shaders instead
  of all 295 again. Caches written by older builds miss once, the first time.

🌗 **Linux: race shadows read on the GPU, and the dark band ahead of the car is gone**
- GT5 reads its 1024x2048 shadow map as a 16-bit depth texture twice a race frame. The Vulkan
  renderer could convert depth on the GPU only for the other way GT5 reads depth, so each read
  waited for the GPU, copied the depth back, converted it on the CPU and uploaded it again. Now a
  compute pass rounds every depth to 16 bits on the GPU, in command order, exactly as the CPU did
  (round(d * 65535) in 32-bit integers), into the R16 texture the texture unit samples.
- The shadow map is drawn in three bands of 682 rows, and only the last band counted as drawn, so
  the copy through memory carried that band alone; the other two came from stale memory, which
  showed as a darker band a little ahead of the car. All three bands are read now.
- On a Steam Deck in a race: time waiting for the GPU from about 1.6-2.1 to 0.7-0.9 s per 5 s, the
  depth readbacks gone, frames about 113-143 ms.

⚡ **Linux: races about 30% faster on a Steam Deck (the CPU and GPU now work at the same time)**
- The Vulkan renderer waited for the GPU after every batch of draws and at every present, so the
  walker idled while the GPU drew and the GPU idled while the walker recorded the next batch (a Steam
  Deck's GPU went from 100% to 0% in turns). Now up to three batches are in flight, each with its own
  command buffer, fence, descriptor pool, share of the vertex, index, uniform and upload rings and
  list of objects to destroy; a full batch or a present is submitted and recording carries on. Only
  what needs the GPU done still waits for it: readbacks, destroying objects, the engine's own wait.
  `VK_ASYNC_FLUSH=0` brings back a wait after every batch.
- The present isn't waited on either: the next present finishes it, so the window shows a frame when
  the next one is presented.
- 16-car races kept only 8 of the cars' small ambient cube maps, so they evicted each other every
  frame, and each miss created a texture and decoded the cube again (about 7 a frame). Now 64 are
  kept: texture creations in a race went from 259 to 2 per 5 s.
- On a Steam Deck (OLED, SteamOS 3.9), same race: frames ~175-185 ms to ~122-127 ms (about 5.5 to
  8.3 a second), time waiting for the GPU from ~1.8-2.2 to ~1.4-1.5 s per 5 s; nothing drawn
  differently. Menus are unchanged: their frames are paced to four vblanks either way.

⚡ **Update 2.17: the sound job gets its fast floating-point setting back**
- GT5's sound job (the "soc-job" chain, run 125 times a second whatever the frame rate) is built
  with `SPU_X86_FAST_FLOAT`: its numbers are sound samples, so the exact SPU range and signed-zero
  handling can go. Update 2.17 replaces that job (`jD58063CD`) with a new version (`jCB9BD024`), and
  the setting named only the old one, so on 2.17 the heaviest job in a race ran the slower exact
  path. Both versions get it now, on Windows and Linux.
- On a Steam Deck in a race: the job's time went from about 390 to about 340 ms a second, its thread
  from 86% to 82% busy, and frames from about 135-150 to 130-140 ms. Sound unchanged.

🏷️ Released as **v0.1.41**

⚡ **Small CPUs and laptops: the graphics threads stop spinning while they wait**
- Where the CPU goes, measured on a stand-in for a 4-core laptop (the tested rig's i9 limited to 4 of
  its efficient cores, Arcade race at High Speed Ring): about a third of the CPU went to threads
  waiting, waking and spinning instead of running the game. The two worst were graphics threads. The
  thread that hands draws to Direct3D 12 spun between batches, about a third of a core at raised
  priority, for 12% real work. The thread that walks the PS3 command buffer spun for up to 4 ms each
  time it waited for the game or an SPU job to write more. On a 4-core CPU that spinning takes CPU from
  exactly the threads being waited for, and on a laptop it spends the power budget.
- On CPUs with 8 threads or fewer, both now spin briefly and then sleep. The command walker is woken
  as soon as an SPU job writes the word it's waiting on; otherwise it checks again within 0.1 ms.
- Measured on those 4 cores, with the change switched off and on every 10 seconds within one race:
  - **With nothing else running:** the same frame rate (28 game fps, 1% lower), with **20% less CPU**
    (3.1 → 2.5 cores busy, 109 → 89 ms of CPU per game frame). A laptop at its power limit can spend
    the saved power on clock speed.
  - **With the CPU shared** (another game and a second test copy of the port running at the same
    time): **+25% game frames** (7.8 → 9.7 fps; +29% in a second race).
- `PS3_SPIN_SLEEP=1` turns it on for bigger CPUs too, `=0` turns it off.
- Also in this release, off by default: a SPURS scheduler change that wakes one SPU worker per job
  instead of all of them (`SPURS_SLOT_WAKE=1`, `SPURS_PROBE_PACE=2000`). It made no measurable
  difference once the threads stopped spinning (+0.6% ± 4%).
- For testers: `PS3_AB_PERIOD=10` switches the new behaviour off and on every 10 s and logs `[ab]` lines
  with game fps and CPU for each half, so one race compares both.
- The update rebuilds a few files; no re-lift.

🏷️ Released as **v0.1.40**

🚨 **Car lamps show their lights again: red tail lights, headlights with their reflectors** (reported by
Angel4eva on GitHub, [#14](https://github.com/MormonFTP-hub/gt5-recomp/issues/14), a Lancer Evolution X's
tail lights, and by brocolison on Discord, "can't see headlight details")
- Tail lights and headlights showed a plain, pale mirror of the sky and trees instead of the lamp inside:
  the Lancer's red clusters were white-grey patches, and headlights were flat discs.
- GT5 draws a lamp's glass by reading the picture already drawn under it (the red lamp, the reflector)
  at its own spot on screen and tinting it. It works out that spot with the y axis counting up from the
  bottom of the screen, as the PS3 can be told to. The Windows renderer always counted from the top, so
  each lens read the picture upside down, sky where the lamp should be. It now uses the PS3's setting
  (the Linux and Android renderer already did).
- The lens tint is a fixed blend colour the game sets for the glass (amber on an indicator); it wasn't
  passed on either, and now is.
- Checked on this PC with the European disc at 1080p: the Lancer Evolution X at car select and in a race
  (chase camera, paused, before and after), the Fiat 500 and Alfa Brera at car select, and the menus,
  cockpit, bonnet and bumper views and a replay look as before.

🏷️ Released as **v0.1.39**

🚗 **Cockpit view with a game update (2.xx): the windows are clear again** (reported on Discord by
Arpadiam and brocolison with 2.11 and the Master Mod, licence test B-1)
- In the cockpit camera, the windscreen and side windows showed a big, blown-out, speckled copy of the
  screen: a second HUD ("Best Lap", "Target"), the dashboard and the pillars. The disc's own version
  01.00 never did this, which is why the plain disc looked fine.
- Since the updates, the glass uses GT5's "no texture": a 1x1 texture set to read as transparent black
  whatever memory holds (its channel mapping takes nothing from memory). It points at the very start
  of video memory, where the last finished frame sits. The port applied that mapping to textures it
  decodes from memory, but not to one that lands on a picture it has drawn itself, so the glass got the
  whole last frame, stretched over the windows, and the glass's own fine dither pattern turned into the
  speckles.
- A texture whose mapping takes no channel from memory now reads its fixed values, as on the PS3,
  wherever it points.
- Checked on this PC with the European disc and update 2.17, at 1080p: B-1 in the cockpit camera shows
  the track through clear glass, with one HUD and working mirrors; the roof and chase cameras, menus and
  an Arcade race look as before.

🏷️ Released as **v0.1.38**

🛞 **The first real steering wheel: a Genius Speed Wheel 3 Vibration** (tested by brocolison,
[#29](https://github.com/MormonFTP-hub/gt5-recomp/pull/29), whose README line is merged)
- Their test: with `PS3_WHEEL=0458:3017` the wheel attaches as the emulated G27, and the game sends it
  its wheel commands in a race.
- **It's found by itself now.** Windows lists this wheel as a joystick with no force feedback, so the
  port's wheel check skipped it. A controller with "wheel" in its name now counts as a wheel.
- **Throttle and brake on one axis.** Its two pedals share one axis that rests in the middle. Read as
  one pedal, resting there was half throttle, and there was no brake. When the throttle's axis rests in
  the middle and the wheel has no brake axis (or both are set to the same axis), the port now splits it
  where it rests: one way is throttle, the other brake, with a small dead zone. `play.err` says so
  (`[wheel] throttle and brake share the Y axis`); if they're the wrong way round,
  `set "PS3_WHEEL_PEDALS=throttle=Yinv"`.
- Not yet driven on that wheel with this change (there's no wheel here): brocolison, a quick race
  would tell.

🏷️ Released as **v0.1.37**

🧹 **Clear the shader cache from the launcher** (asked for on Discord)
- Launcher, Help, **Clear the shader cache**, or double-click the new `ClearShaders.bat` in the install
  folder, with the game closed. It says how many files and how much space first, then deletes the
  compiled shaders in `GT5\scratch\rsx_shader_cache_v2` (and the Linux build's `GT5/shadercache`) and
  nothing else: saves, settings and game files stay.
- The game compiles its shaders again as it needs them, so the first visit to each menu, car and track
  stutters again for a while, as after a fresh install. Use it to free the space (the cache grows with
  every car and track you see) or for a fresh start.
- It doesn't change what's drawn: a cached shader is only ever used for exactly the same source, so a
  game update, a mod or a new version of the port never picks up an old one.
- The launcher gets the button when you update (Update rebuilds it). README, FAQ: "How do I clear the
  shader cache?"

🏷️ Released as **v0.1.36**

🏁 **The GT5 Master Mod runs** (Nenkai's, 1.9.2 on update 2.11, US release; reported on Discord by
brocolison)
- With 2.11's and the mod's data in `GT5\hdd0` and the mod's executable unlocked into `GT5\input`: the
  mod's boot screen, the menus, its SELECT debug menu and an A-Spec race.
- `setup.ps1` names that executable (SHA-1 `266EE27115B2AAC6318AD0122DAE56EDE94B797F`), and README and
  STATUS list 2.11 with the Master Mod as working.

🏷️ Released as **v0.1.35**

🛠️ **An installed game update gets its executable by itself** (the fix for the 2.11 black screen below)
- `setup.ps1` and `Update.bat` now do step 2 of [Game updates](README.md#game-updates) themselves. When
  `GT5\hdd0` holds an update but `GT5\input\EBOOT.elf` is still a disc's 01.00, they find the update's
  `EBOOT.BIN` and unlock it with RPCS3 (the same tool and step the installer and README use for the
  disc's). The result becomes `GT5\input\EBOOT.elf`, the disc's is kept as `EBOOT.disc-01.00.elf`, and the
  game code is generated again for it.
- Where it looks: `GT5\hdd0\game\<title ID>\USRDIR\EBOOT.BIN`, then RPCS3's `dev_hdd0` (also where a
  mod's own `EBOOT.BIN` goes), with RPCS3 found in `GT5_RPCS3`, the installer's `tools\rpcs3`, PATH or the
  usual folders (Downloads, Games, Program Files...). An `EBOOT.BIN` that's already unlocked is used as
  it is. If neither turns up, setup stops and says what to do by hand.
- Tested on this PC with update 2.01's `EBOOT.BIN` from RPCS3 (Hong Kong release): both from `GT5\hdd0`
  and found through RPCS3's `dev_hdd0`, the result was exactly the known 2.01 executable. A disc-only
  install is left alone. The script is `GT5\scripts\update_exe.ps1`.

🏷️ Released as **v0.1.34**

🛟 **Setup catches an update installed without its executable** (a black screen before the main menu,
reported on Discord with update 2.11 and the Master Mod on the US release)
- The log showed the disc's version 01.00 executable running against update 2.11's data: GT5 reads
  updated files from the hard disk whatever its own version, so 01.00 ran 2.11's newer scripts, which
  call code 01.00 doesn't have, and stopped before the main menu.
- `setup.ps1` now stops when `GT5\hdd0\game\<title ID>` holds an update (its `PARAM.SFO` says a version
  newer than 01.00, or its `EBOOT.BIN` is there) while `GT5\input\EBOOT.elf` is still a disc's 01.00, and
  says which `EBOOT.BIN` to decrypt. README, Game updates: step 2 says why it can't be skipped.

🏷️ Released as **v0.1.33**

🐧 **Linux: races drawn full screen, the right exposure, and sound effects on time** (#20)
- Races were squashed into the top half of the picture, with bands of different brightness. GT5 draws
  a race antialiased into an image twice the size and shrinks it by pixel coordinates; the Linux
  renderer handed it the whole bigger image. It now gets just the part it reads, as on Windows.
  Checked at 720p and 1080p: Arcade and B-Spec races fill the screen.
- Images GT5 reads from partway down a bigger one (how it measures a scene's brightness level by
  level, and builds the smaller levels of the car reflections) now come from that picture instead of
  stale memory.
- Cut-out foliage such as the cherry blossoms in one title scene was drawn as solid grey cards; it is
  cut out now, as on Windows.
- Sound effects 30 seconds or more late: the Linux sound mixer ran about 4% fast, and the extra sound
  piled up in a queue, so everything you heard drifted later and later. It now keeps pace with the
  sound device (checked on Android: 187.5 blocks a second, the queue steady at 20 ms).
- The title screen's white model city is drawn white by GT5 itself (Windows shows it the same).

🏷️ Released as **v0.1.32**

⚡ **First-visit stutter about three times shorter: new shaders compile in parallel** (a community pull
request by AlexWooz, #28)
- A shader that isn't in the cache took 25-35 ms to compile, one after another on the graphics
  thread, and a new car or track brings a hundred or more at once. Now they go to up to 8 compile
  threads, and the graphics thread carries on to the next draws, whose new shaders compile
  alongside. The command recording waits for a pipeline only when it reaches it, so the GPU gets
  the same commands in the same order as before.
- Creating a new render target or depth buffer no longer waits for everything queued to be
  recorded (and so for every shader still compiling): a new slot's view was never used.
- Measured from an empty shader cache on the same route (menus, a few cars, a race start):
  stutter in all 26.6 s instead of 78.4 s; the race start with about 340 new shaders 3.4 s instead
  of 12.2 s; about 115 new shaders 1.1-1.4 s instead of 4.4 s; 3 freezes over a second instead of 16.
  No compile or pipeline errors, and nothing drawn differently. That was the US release with update
  2.17 on a Ryzen 7 9850X3D and Radeon RX 9070 XT.
- Checked again on the European disc (i9-14900KF, the same Arcade route from an empty cache, both
  builds compiling about 600 shaders): the car-select freeze with about 100 new shaders 2.1 s instead
  of 5.6 s, the pre-race screen reached 25 s sooner, no compile errors, and the race drawn the same.
- Visits after the first are unchanged: their shaders load from the cache, and building the
  pipelines from cached shaders took about half a millisecond each in a test.
- `LD_ASYNC_SHADERS=0` compiles one at a time as before. Only with the recording thread (on by
  default; `LD_RECORD_THREAD=0` turns both off).

📖 **README, Linux: the first test on a real graphics card** (melroy89, Radeon RX 7900 XTX, Linux Mint
22.3, #20)
- Setup, the build, the menus and an Xbox controller work, with no crashes. Races still draw in the
  top half of the picture, the intro's 3D scene has white textures, and sound effects play late: all
  listed under "Not there yet on Linux".
- How to turn on full screen so it survives updates: `export PS3RECOMP_VK_FULLSCREEN=1` in
  `GT5/settings.sh`.

📖 **README: the Linux setup in five steps** (a pull request by melroy89, #27)
- Install the build tools, get the firmware with RPCS3, copy the disc's `PS3_GAME`, decrypt the
  executable, then check and build, each with commands to copy, plus the file layout to expect.
  Requirements list Windows and Linux side by side; the Linux test report moved below the steps.

🏷️ Released as **v0.1.31**

🎁 **DLC works, offline, with your own licences** (US release, update 2.17; a community pull request by
AlexWooz, #25)
- The gift cars arrive in the garage, and every pack (Racing Car Pack, Car Packs 2 and 3, the 2012
  car packs, Course Pack, Speed Test, Twin Ring Motegi) is in Downloadable Content > Purchased
  Content and installs. What the game needed:
  - DLC files read the way the PS3 serves them: as stored for a plain open, decrypted for the
    licensed one. GT5 checks each voucher's header first and threw them all away when it saw the
    decrypted contents there (`PS3_EDAT_STRICT`, on in `play.bat`).
  - An answer to the PSN check of what you bought: "not owned", as for an account without
    purchases, instead of "success" with nothing filled in. The game then takes its DLC from the
    vouchers, and a voucher opens only with the key of your licence.
  - A PSN sign-in for the Downloadable Content screen: `play.bat` turns it on only when DLC is
    installed, with a local profile and no connection to anything (`PS3_NP_SIGNED_IN`).
  - Licence keys in `hdd0\home\00000001\exdata`, and the decrypted copies out of the
    vouchers' folder: the game opens every file there.
- Only DLC you bought unlocks. Tested on new saves: without the licence keys, or without the DLC
  files, the game shows no purchased content and no gift cars.
- How to install it: README, [DLC](README.md#dlc). Players without DLC see no change: on the European
  disc a race runs as before, the game opens no DLC files, and its PSN calls are the same as in v0.1.30.

📖 **README: Linux in Requirements** (asked in #20)
- Requirements now start with what the Linux build needs, and a Linux badge sits next to the Windows one.

🏷️ Released as **v0.1.30**

🏁 **Update 2.17 runs** (from a community pull request by AlexWooz, #23; one re-lift)
- 2.17, the last update, gets through menus, GT Mode and a full 16-car Arcade race at 60 fps on the
  US release (BCUS98114), tested by AlexWooz. It was built with a newer compiler than the disc, and the
  lift didn't know two of its patterns:
  - Switch tables whose address is built from constants (`lis`/`addi`) instead of read from the
    TOC. Every switch became a call into nowhere, starting with the game's start-up code: a black
    screen.
  - A switch table with more than 256 cases was cut at 256 when the index and the loaded entry
    share a register. The cases past it ran into garbage after the first menus.
  - The computed goto `version_addrs.py` finds is laid out differently too, and its labels are
    stored by code rather than copied from a table. It now finds both forms.
  - Four SPU jobs are new or changed in 2.17; setup finds them in the executable
    (`13 of 15, plus 3 that only game updates have` is complete for 2.17).
- The second fix reaches the disc too: the European 01.00 executable has one switch with more than 256
  cases, and its last 35 cases were skipped if the game ever got there (with an `unresolved indirect
  call` line in the log; none turned up in our play logs). They now run. Every other part of the disc's
  lift is unchanged, and `version_addrs.py` gives the same results as before on the European and Asian
  discs and on Asian update 2.01.
- **The European 2.17 runs too**, which the pull request couldn't test: with these changes its
  executable gives the same SPU jobs and almost the same lift as the US one (358 switches), and it
  gets through the update's first-start questions (data install, language, screen size), the opening
  movie and Arcade Mode into a 16-car race, with no missing SPU job and no unresolved call. Its frame
  rate isn't measured yet.
- Set an update up as in README, [Game updates](README.md#game-updates).

📖 **README: saves are in `GT5\gamedata`**
- The README said `GT5\hdd0`. Anyone moving to a fresh copy by hand should take `GT5\gamedata` (and
  `GT5\hdd0` if they set up a game update). `update.ps1` never touched either.

🏷️ Released as **v0.1.29**

⚡ **SPU code runs leaner: SPURS jobs take 20% less CPU, about 7% more frames on 4 cores** (one re-lift)
- Measured on 4 of the test PC's efficient cores, where the CPU is the limit as on a laptop, with five
  races per build taken in turns and timed while the car drives: 20.7 game frames a second on average,
  against 19.3 before. The CPU time per frame fell from about 208 ms to about 193 ms. The new build was
  ahead in 4 of the 5 rounds, but single races vary (19.7-22.1 against 17.6-20.7), so the frame-rate
  gain is about as big as that spread: expect it on average. The CPU saving is clearer: the sound
  thread needs 65% of a core instead of 74%, and on all cores GT5's SPURS jobs (the sound mixer and
  the other job-chain work) take 22.2 s of CPU per minute of driving instead of 27.6 s. The SPU worker
  threads (physics and the other Wws jobs) changed less than one race differs from the next. These
  races are timed while driving, so their frame rates are lower than v0.1.28's (timed partly after the
  finish): compare them with each other.
- **SPU registers stay in CPU registers.** The SPU lifter (`spu_lifter.py`) stored every SPU register
  to memory after every instruction and read it back for the next, and every local-store write made the
  compiler load them all again. A lifted function now keeps the registers it uses in local variables
  and stores them only where something else can look: before a call, a channel operation (DMA,
  mailbox), a stop or a branch out of the function; a loop inside a function keeps them from one pass
  to the next. `--no-reg-locals` gives the old output.
- **No ten-register save on every SPU function:** on Windows the compiler had to save and restore the
  vector registers xmm6-xmm15 in every lifted function that used them, and most are one basic block
  long. Lifted functions now call each other with the System V convention, which doesn't keep those
  registers; a small Windows-convention wrapper saves them once, when the runtime calls in.
- **Cheaper SPU instructions:** `shufb` handles its special selector bytes with one table lookup
  instead of three compares and two blends; `cbd`/`chd`/`cwd`/`cdd` and their `x` forms (how SPU code
  stores a byte, halfword or word) build their masks in registers instead of through memory, which the
  CPU could not forward (a stall of a dozen cycles each time); `nand`/`nor`/`andc`/`orc`, the immediate
  shifts and the quadword bit shifts are single vector instructions. Each is checked bit for bit
  against the old code.
- **Less copying per SPURS job:** each job got a fresh 256 KB local store from `calloc`, was copied
  into a context that had just been zeroed and was copied out again afterwards, about 1 MB of memory
  traffic per job at about 2000 jobs a second. Each job thread now reuses one context and builds the
  job in it. Lifted SPU code also skips the stack-cookie check (`/GS-`).
- Tried and dropped: lifting the SPURS jobs in merged pieces (`--merge-chunks`) made the sound mixer
  slower (1.42 ms a job against 1.06), and lifting the Wws jobs unmerged showed no difference.
- **Re-lift once:** the lifter changed, so `update.ps1` re-lifts by itself.
- Checked: a test runs the old and the new lift of the same SPU programs from every entry point on
  identical random states and compares registers, local store and DMA/channel traffic: no difference in
  20,316 runs (the sound mixer, a physics job, and the largest Wws job, merged and unmerged). Race sound
  recorded before and after: the same level and spectrum, no clicks.

🏷️ Released as **v0.1.28**

🚀 **About 10% faster on small CPUs**
- Measured on 4 of the test PC's efficient cores, where the CPU is the limit as on a laptop, with
  nothing else running and five races per build. They averaged 29.6 game frames a second, against 26.9
  before. The CPU time the game needs per frame fell from about 150 ms to about 135 ms. Single races
  vary a lot (21-33), so expect the gain on average, not in every race. Fast desktop CPUs, already near
  the game's 60, change little.
- **Waits that no longer spin:** GT5's threads wait for SPU results by "yielding" in a loop. On a CPU
  with few cores that loop spins at full speed, because nothing else is queued on its core, and on a
  laptop it eats the power the other game threads need. When the game may use 8 logical CPUs or fewer,
  a thread that keeps yielding now naps 50 microseconds on a high-resolution timer. The same goes for an
  SPU program re-reading memory while it waits. The idea comes from Hookshot (the Ocarina of Time recomp
  for Switch 2), which measured the same kind of gain. `PS3_YIELD_NAP=0` turns it off, `=1` turns it on
  on any CPU.
- **Four speed-ups from the upstream ps3recomp project (v0.19.0):**
  - SPU memory reads and writes in one instruction each (#637);
  - PPU vector multiply-add without a maths-library call per lane (#674);
  - per-thread caches for function lookups (#634);
  - lock-line waits that sleep after about 1 ms (#666).
- For testers: `SPURS_DISPATCH_STATS=1` prints how often each SPU workload runs and how long, every 5 s.

🧰 **Build without Visual Studio** ([#22](https://github.com/MormonFTP-hub/gt5-recomp/issues/22))
- `get-toolchain.ps1` gets the same compiler tools as Visual Studio, in one folder on any drive you
  choose: LLVM 19.1.5 (clang-cl), CMake and Ninja from their official GitHub pages, and Microsoft's C++
  libraries and Windows SDK through mmozeiko's portable-msvc.py.
- It downloads about 1.5 GB and keeps about 1.5 GB. No administrator rights, nothing installed into
  Windows, and every download is checked against a pinned hash.
- Microsoft's part comes under Microsoft's licence: the script shows the link and goes on only when you
  type `yes`.
- `setup.ps1` offers it when it finds no Visual Studio. The build uses Visual Studio when it's there,
  and these tools otherwise.
- Tested by building the game with Visual Studio hidden. The step that fetches Microsoft's part is
  the one piece not run here, so please report how it goes.

## 12 Nov 2026

🏷️ Released as **v0.1.27**

🏁 **B-Spec mode for laptops: watch mode can draw 1 frame in 3 or 4** (asked for by a laptop tester)
- Launcher, Display: **Watch mode draws** sets how many frames watch mode draws: 1 in 2 (as before),
  1 in 3 (laptops), 1 in 4 (the weakest PCs). With **Watch mode by itself** ticked, it comes on after
  10 s without touching the controls: B-Spec races, replays. F9 still switches it any time. The race
  keeps full speed; fewer drawn frames leave more of the CPU to the game. The window title shows the
  game's own rate next to the drawn one.
- In `play.bat`: `set "LD_WATCH_DRAW=3"`.
- Speed: 30 fps keeps drawing 1 frame in 2, whatever this is set to.

🎮 **Steam Deck:** the README has a route to try: the Linux build in an Ubuntu distrobox, not tried on
a Deck so far. On SteamOS, `setup.sh` now explains that route instead of failing, and inside a
distrobox it prints the line that adds the game to Steam.

🏷️ Released as **v0.1.26**

🔊 **The sound mixer costs about 12% less CPU** (from a laptop tester's HWiNFO log in the Discord)
- A tester's i5-1135G7 laptop was at its power limit 88% of the time, with its graphics only 30% busy.
  On a laptop every busy thread shares one power budget, so CPU work saved anywhere lets the cores
  that run the game clock higher.
- GT5's sound runs as an SPU job that mixes in real time, whatever the frame rate, and took about 85%
  of one core on the tested rig. Now it takes about 75%. Two changes in the SPU emulation make that
  saving:
  - The byte-shuffle instruction (`shufb`), one of the most used, does two shuffles instead of six.
    Checked against the reference version on 200,000 random cases. Every SPU program gains from it.
  - The lookup that finds the compiled code for each SPU job kept only 8 job images, while GT5 uses
    more in a race. So it kept re-reading and hashing whole images; it keeps 64 now.
- Frame rates weren't measured: the test PC's graphics card was busy with another game.

🏷️ Released as **v0.1.25**

🖥️ **The launcher fits 4K and other high-scaling screens** ([discussion #9](https://github.com/MormonFTP-hub/gt5-recomp/discussions/9))
- On a 4K screen at 200% the launcher's text grew with the scaling but its boxes didn't. The title, the
  page menu and the Play button were cut off, and scroll bars appeared.
- Now Windows scales the whole window and keeps the text sharp (Windows 10 1809 and later). At 100%
  nothing changes. Checked at 100% only: if it still looks wrong on your screen, a screenshot in #9
  helps.
- The game window itself: Display, Window, *Borderless full screen* (or *Maximized*) fills a big screen.

🏷️ Released as **v0.1.24**

🐧 **Linux: a native build** ([#20](https://github.com/MormonFTP-hub/gt5-recomp/issues/20))
- `setup.sh` does on Linux what `setup.ps1` does on Windows: checks the tools (`--install-deps`
  installs them with apt, dnf, pacman or zypper), fetches and patches ps3recomp, makes the Python
  environment, checks your game files, generates the game code from your `EBOOT.elf` and builds
  `GT5/build-linux/gt5`. `GT5/play.sh` starts it, like `play.bat`. Updating: `git pull`, then
  `bash setup.sh`.
- The game code generated on Linux is the same as on Windows (checked chunk by chunk). It's built
  with Clang with the Windows build's settings, and draws with Vulkan, the Android build's renderer.
  Window, keyboard, controllers and sound go through SDL2; movies and music through the system's
  FFmpeg (6.1 or newer).
- The keyboard works on Linux too (same keys as on Windows) while no controller is connected.
- Tested on Ubuntu 24.04 with no graphics card (Mesa's software Vulkan, a virtual display): setup
  from a fresh clone, the first-start screens (saved), the top menu with its 3D scene and menu music,
  GT Mode, and Arcade up to the pre-race screen with the 3D track. The race itself stayed black there;
  races on a real Linux PC with a graphics card are untested. Proton and Wine weren't tried.
- Fixed on the way, for Linux and the Android build: GT5 gives the graphics chip 5 seconds to finish
  a frame and otherwise rebuilds commands it hasn't run yet, which froze both the graphics and the SPU
  jobs for good. Windows already held that wait while the graphics side was still busy (compiling
  shaders on a new scene); Linux and Android now do too. Seen as a freeze after car select and on the
  race loading screen with the software driver.
- Windows: nothing changes in how `gt5.exe` runs (the new code is Linux-only or unused there).

🏷️ Released as **v0.1.23**

💬 **Discord server**: [MormonFTP's Workshop](https://discord.gg/xvhGcuD7Kk) for live help, test reports and new releases; linked from the top of the README, the issue forms and the New issue page.

⚙️ **Speed: 30 fps is now off unless you choose it, and a launcher bug that kept it on is fixed** ([discussion #1](https://github.com/MormonFTP-hub/gt5-recomp/discussions/1))
- A player's test (Ryzen 5 3600, GTX 1650 SUPER) showed what 30 fps does on a typical 6-core PC.
  It drew half the frames (15, 14 and 19 a second against 29, 27 and 35), but the game itself ran at
  the same speed. GT5's pace on most PCs is set by the CPU (the game's own threads), so drawing fewer
  frames only helps when the graphics card is the limit.
- The launcher no longer picks 30 fps by itself for small CPUs and laptops, as v0.1.20 to v0.1.22 did.
  Installs it set to 30 fps go back to drawing every frame once; you can choose 30 fps again under
  Display. The help text now says when it helps.
- **Bug fixed:** once Speed had been saved as 30 fps, the next launcher start read the extra lines it
  writes back as settings of their own. Setting Speed back to "Draw every frame" in a later session
  then left the game at 30 fps. The launcher repairs such a `settings.bat` once.
- While some frames go undrawn (30 fps, watch mode), the window title also shows the game's own rate,
  for example `FPS: 15.00 (game 30)`. The game number is the one that says how fast the game runs.

⏱️ **The 1 ms timer stays on when the window is hidden.** The game asks Windows for 1 ms timer steps,
because its short waits get much slower at Windows' default 15.6 ms. Windows 11 drops that request for
a program whose window is minimized or hidden. The game now asks Windows to keep it. Older Windows
versions ignore the request. Its effect on speed isn't measured yet: the test PC was too busy today.

🧾 **Installer:** it says the Hong Kong / Asian release (BCAS20108) runs. For a copy with an update
built in, it says update 2.01 is tested and that the update's data has to be copied too (README,
[Game updates](README.md#game-updates)). Before, it said updates don't work.

🏷️ Released as **v0.1.22**

🎮 **Game updates (2.xx) run, and the Hong Kong / Asian release is tested** ([discussion #18](https://github.com/MormonFTP-hub/gt5-recomp/discussions/18))
- Tested with the Asian release BCAS20108: its disc executable 01.00 and its game update 2.01. Both get
  through the menus and race in Arcade Mode (High Speed Ring); 2.01 also loaded a long-played career save
  made in RPCS3.
- What the update executable needed:
  - The lift scripts from v0.1.20: the jump table the game fills while it runs is found in any
    executable now, and the update reaches setjmp through linker stubs (its code needs more than one
    TOC), which count as setjmp calls.
  - Two SPU jobs (programs for the PS3's co-processors) changed in 2.01. Their new versions are on the
    list now, so setup says `SPU jobs found in EBOOT.elf: 15 of 15`. A job the port doesn't have can't
    run at all: the game stays black after the logos and `play.err` has a line ending in `is DROPPED`.
  - Two system functions 2.01 calls (the SPURS "workload flag") are in the runtime now. Without them
    it got an unset pointer back.
- **An update needs its data too.** Besides `EBOOT.BIN` it brings files the game reads from the PS3's
  hard disk (about 2.2 GB in `USRDIR\PDIPFS` for 2.01). Without them the game starts, but Arcade Mode
  has no courses to choose. How to set an update up: README,
  [Game updates](README.md#game-updates). The installer doesn't do it yet.
- Not tried yet: 2.11 (what the GT5 Master Mod needs), 2.17 (the last update) and other regions'
  updates. Each can change SPU jobs again; if setup finds fewer than 15, please post its lines.
- Frame rates on 2.01 aren't measured yet: the test races ran with shaders still compiling and other
  builds running on the same PC.
- Setup now names the Asian release's executables (01.00 and 2.01) when it checks `GT5\input\EBOOT.elf`.

🎬 **The opening movie is skipped, so it can't freeze the first start** ([#10](https://github.com/MormonFTP-hub/gt5-recomp/issues/10))
- Found while testing on a slower PC: under heavy CPU load GT5's opening movie (the Earth from space)
  could stop on one frame for good. The movie's decode jobs stopped coming, skipping did nothing, and
  only a restart helped. That fits the "stuck at the start, restarting got past it" reports.
- The port now tells the game the opening movie isn't there while it looks for it at startup, and GT5
  goes straight on to its menus: about 40 s quicker to the menus in a test run. GT TV still plays it.
- On by default (`PS3_SKIP_INTRO=1` in `play.bat`); the launcher's Game page has **Skip the opening
  movie** to switch it off.
- Speed on 4-6 core CPUs: the next step was measuring which SPU settings help; those runs were spoiled
  by other programs using the CPU at the same time, so there's no result to report yet.

🏷️ Released as **v0.1.20**

🔁 **Updating to v0.1.20 re-lifts the game once**, so it takes longer than a normal update. The lift
scripts learned about the executables of the game updates (2.xx, work in progress for the Hong Kong
release); on 01.00 discs they give exactly the same result as before.

💻 **Laptops draw on their dedicated graphics card**
- The renderer took whichever GPU Windows listed first. On a laptop with two GPUs that's usually the
  built-in one the screen is wired to, so a GTX 1650 laptop could end up drawing on Intel graphics. It now
  asks Windows for the high-performance GPU, and tells the NVIDIA and AMD drivers the same.
- `GT5\logs\play.err` now says which GPU draws: a line starting with `[gpu]`. `PS3_GPU=low` picks the
  power-saving one instead, `PS3_GPU=<n>` the n-th one Windows lists.
- Checked on the tested rig (one GPU: it picks it and logs it); not yet on a laptop with two.

🐢 **Speed setting in the launcher (Display)**
- **30 fps** draws every other frame and leaves that CPU time to the game, which keeps its normal 60 steps
  a second when it can (GT5 counts time in frames, so a frame limiter like RTSS slows the whole game down
  instead: discussion #1). Measured on 6 slow cores of the tested rig: races at about 24 game frames a
  second instead of 22, so a small gain there; more where drawing is what holds a PC back.
- The first time the launcher starts it picks for your PC: 30 fps and 720p on CPUs with 8 threads or
  fewer, and on laptops with 12 or fewer.
- What that test also showed: on those 6 cores the CPU wasn't full and the drawing wasn't the limit; the
  game's own threads handing work to each other set the pace. That's what's being looked at next.
- `LD_FRAME_SKIP=1` (experimental, off) now keeps the passes the game doesn't redraw every frame, like
  watch mode. In a full-speed test race it never needed to skip a frame.

🏷️ Released as **v0.1.19**

🧩 **Black screen from a game copy whose GT.VOL is in pieces, or missing** ([#12](https://github.com/MormonFTP-hub/gt5-recomp/issues/12))
- `GT.VOL` is the game's data (about 12 GB). Dumps made to a FAT32 USB drive split every file over 4 GB
  into pieces (`GT.VOL.66600`, `GT.VOL.66601`, ...), the installer copied them as they were, and the game,
  finding no `GT.VOL`, started to a black screen. Now `Update.bat`, setup and every build join the pieces
  into one file (new `GT5\scripts\fix_game_files.ps1`), and say plainly when `GT.VOL` is missing altogether.
- The launcher's Play page warns about it, and **Play** offers to join the pieces first.
- FAQ: what to look for in `play.err` when it's still black (`open FAIL ... GT.VOL`).

🏷️ Released as **v0.1.18**

📀 **The installer knows GT5 by its Chinese, Japanese and Korean names too**
([discussion #18](https://github.com/MormonFTP-hub/gt5-recomp/discussions/18))
- The Hong Kong release (BCAS20108, titled GT賽車5) was turned away with "not Gran Turismo 5", because
  only titles with "Gran Turismo" in them got through. Now GT賽車5 / GT赛车5, グランツーリスモ5, 跑車浪漫旅5
  and 그란 투리스모 5 do too (Prologue still doesn't), with the usual "not tried yet" note.
- A copy with a game update built in (its game version 2.xx instead of 01.00) now says so straight away:
  the port needs the disc's own 01.00 executable, and update executables don't work yet.

🏷️ Released as **v0.1.17**

⌨️ **Alt+Enter no longer freezes the picture** ([#10](https://github.com/MormonFTP-hub/gt5-recomp/issues/10))
- Alt+Enter froze the picture while the game kept running (found by Arpadiam): Windows' own Alt+Enter
  switched the window to exclusive full screen behind the renderer's back. The port now turns that off,
  so Alt+Enter does nothing. For full screen, use the launcher's **borderless full screen**.

🏷️ Released as **v0.1.16**

🛠️ **Wrong track textures fixed** ([#14](https://github.com/MormonFTP-hub/gt5-recomp/issues/14))
- Some track textures showed another texture's picture: sponsor banners across the road and noise on
  the fences at Chamonix in the snow, scrambled textures at Eiger for a player. GT5 moves textures
  around in graphics memory to make room for new ones (it defragments its texture memory), and moves
  the data with a copy command for the PS3's graphics chip (NV0039, "memory to memory format"). The
  port never carried that command out, so a moved texture showed whatever had been in its new place
  before, usually another texture of the same size. It now does the copy. Which tracks it hit depended
  on what the game had loaded before, which is why it differed from PC to PC.
- Checked at Chamonix in the snow and at Eiger in the rain: roads, fences, banners and buildings
  look right. A check of every texture in a Chamonix race went from about 100 mismatched to 26; a few
  (some trees and see-through masks) can still show another texture, and that is being worked on.
- The "Wrong textures" note further down (from earlier today) was wrong about the cause: the texture
  data was loaded and unpacked correctly all along; the copy afterwards was what went missing.

🏷️ Released as **v0.1.15**

🎛️ **The launcher** (asked for in [#14](https://github.com/MormonFTP-hub/gt5-recomp/issues/14))
- `GT5Launcher.exe` in the install folder, and **Gran Turismo 5 (PC)** on the desktop now opens it: one
  window with every setting, then **Play**. Display: 1080p/720p, screen shape, **borderless full screen**
  (or maximized, or a window size), watch mode, SPU threads. Controls: steering wheel, rotation, force
  feedback strength and direction, pad in the background. Game: the game's language, mods from
  `GT5\mods`. Updates: your version, the newest one and what's new, and **Update now**. Help: **Save
  logs for a report** (your logs on the desktop as `.txt`, which GitHub accepts), the logs folder, the
  problem form. In English or Chinese (asked for in discussion #18).
- It's built on your PC with the C# compiler that comes with Windows, each time the game is built, so it
  arrives with this update by itself. Settings go to `GT5\settings.bat`, which `play.bat` reads after its
  own lines, so `play.bat` still starts the game the same way.
- **Updating is a double-click:** the launcher's **Update now**, or `Update.bat` in the install folder.
- **README reorganised:** a link bar at the top (Install, Launcher, Updating, Version history, Changelog,
  Status, FAQ, Modding, Contributing, License), a table of contents, and the sections in order: getting
  started, how it's going, setting up by hand, about the project. The version history has its own page,
  [VERSIONS.md](VERSIONS.md); each release adds its line.
- The installer lets other GT5 releases (Japan, Asia) through with a warning instead of stopping: they
  haven't been tried, so please report how they go.

🏷️ Released as **v0.1.14**

🔧 **Update stopped with "Access is denied"** ([#15](https://github.com/MormonFTP-hub/gt5-recomp/issues/15))
- The build could stop with `ninja: error: ... GetFileAttributesEx(...GT5/spu/sources.cmake): Access is
  denied`. On Python 3.12.4 and newer, the step that compiles the SPU code made `GT5\spu` readable only
  by its owner, SYSTEM and Administrators; made from an Administrator window, a normal window then
  couldn't read it. The step now makes the folder with the install's normal permissions, and the build
  first puts them back on a `GT5\spu` an older version made (Windows asks once when only an
  administrator can do that).
- This version re-lifts once when you update (about 10 minutes), which also rebuilds `GT5\spu`.

🏷️ **Version in the window title**
- The window title shows the port's version, e.g. `Gran Turismo 5 (recomp v0.1.14) | FPS ...`, read
  from what `update.ps1` installed (asked for in #15).

📝 **Reporting problems**
- The problem form lists the installer and `update.ps1` as steps, asks for the port's version and, for
  a picture problem, the mode, track and its time or weather, and has a field for attaching logs.
  GitHub refuses `.err` files, so the form and the README FAQ say to rename `play.err` to
  `play.err.txt` (or zip it) first.

🔎 **Wrong textures on some tracks** ([#14](https://github.com/MormonFTP-hub/gt5-recomp/issues/14))
- Reproduced at Chamonix in the snow: sponsor banners across the road, noise on the fences. Traced to
  the game's texture streaming: the SPU job that unpacks each track texture into graphics memory works
  correctly (its output matches unpacking the same data on the PC), but some slots are handed another
  texture's compressed data. Which tracks it hits varies (Eiger for a player), so it looks
  timing-related. Ruled out so far: the renderer and its texture cache, file reading (including offsets
  past 4 GB in the 12 GB GT.VOL), the SPU job's compiled code (same result interpreted), extra SPU
  threads, and overlapping graphics memory. Still being narrowed down.

## 11 Nov 2026

🏷️ Released as **v0.1.13**

🩹 **Hotfix: v0.1.12 didn't install**
- Setup and `update.ps1` stopped with "this version's patch doesn't apply to ps3recomp"
  ([#15](https://github.com/MormonFTP-hub/gt5-recomp/issues/15), [#16](https://github.com/MormonFTP-hub/gt5-recomp/issues/16)).
  Two files of the patch were rebuilt for v0.1.12 without one stray carriage return that ps3recomp
  has in them, so the patch no longer matched a fresh copy. The game code is unchanged from v0.1.12.
  Stuck on that message? Run `update.ps1` again (or the installer).
- The release check now tests the patch on a copy of ps3recomp made the way setup makes it, which
  rejects the v0.1.12 patch; the old check folder converted line endings and let it through.

🏷️ Released as **v0.1.12**

🖥️ **1080p, fixed**
- The window's buffer now follows the video mode: 1920×1080 in the 1080p mode (still stretched to fit
  the window), so the whole picture is shown. `play.bat` is back to `PS3_VIDEO_MODE=1080`.
- Checked in what the window gets this time: the test frame dumps (`LD_FRAME_DUMP`) now save the part a
  present copies to the window, not the game's whole surface. A 1080p Arcade race and its menus and
  intro movie showed in full at 1920×1080; a 720p race still works.
- `logs\play.err` names textures and other reads from main memory that has no GPU mapping at that
  moment (`[io-unmapped]`), for tracking down wrong textures (Chamonix in the snow shows track
  textures on the wrong surfaces; being looked into).

🏷️ Released as **v0.1.11**

🩹 **Hotfix: 720p is the default again**
- In v0.1.10's 1080p mode the window showed only the top-left two-thirds of the picture: the game drew
  1920×1080, but the window's buffer stayed 1280×720 and took the corner of it. The tests had checked the
  game's own frames, not the window. `play.bat` is back to `PS3_VIDEO_MODE=720`; 1080p returns once the
  window follows the mode. Updated to v0.1.10? Run `update.ps1` again, or set `PS3_VIDEO_MODE=720` in
  `GT5\play.bat` yourself.

🏷️ Released as **v0.1.10**

🖥️ **1080p** (after a report from a 4K TV, [#14](https://github.com/MormonFTP-hub/gt5-recomp/issues/14))
- The port always told the game it was on a 720p TV, so everyone got GT5's 720p mode: races drawn at
  1152×648, inside the game's own black border. It now offers the 1080p mode, as a PS3 on a 1080p TV
  does, and the game switches to it by itself: races are drawn at 1728×972 (2.25 times the pixels), the
  HUD and menus at 1920×1080. `play.bat` sets `PS3_VIDEO_MODE=1080`; `720` brings back the 720p mode for a
  slow graphics chip.
- Tested on the tested rig in an Arcade race: 32 to 42 fps at 1080p against 32 to 43 fps at 720p in the
  same race, so on a desktop graphics card it costs nothing (the CPU is the limit). The intro, menus,
  car select and the race all ran at 1080p. In a 21:9 window (2560×1080) the game draws the wider view
  into 1920×1080 with the HUD a 16:9 block in the middle, and the window spreads it sideways.
- The black border around races is the game's own (its display margin, kept for TVs that cut off the
  edges), not the port's.

📝 **Logs survive a restart**
- `play.bat` now keeps the previous run's log as `GT5\logs\play.prev.err`, so the log of a frozen picture
  ([#10](https://github.com/MormonFTP-hub/gt5-recomp/issues/10)) can still be sent after restarting.

🏷️ Released as **v0.1.9**

🧰 **Installer fixes from the first reports**
- High-DPI screens: on a 4K monitor with Windows scaling the installer's window was squashed, with text
  over text and cut off ([#11](https://github.com/MormonFTP-hub/gt5-recomp/issues/11)). The layout now
  scales with the screen; checked at 100%, 150% and 200%.
- Windows 10: its built-in `tar` can't open RPCS3's `.7z` download ("LZMA codec is unsupported",
  [#8](https://github.com/MormonFTP-hub/gt5-recomp/issues/8)). The installer now falls back to 7-Zip if
  it's installed, or downloads 7-Zip's own small extractor (`7zr.exe`, from 7-zip.org). Checked with
  `tar` switched off.
- The installer writes everything it shows to `GT5-Installer.log` next to itself, and asks for that log
  when something stops it.

🏁 **US release confirmed**
- Players have raced on the US disc (BCUS98114), so it's listed as working, and setup recognises its
  executable (SHA-1 40126D2D14B0A95B9601BB11E3A6E778186067AC). Its release-specific addresses turned
  out the same as the European disc's.
- README FAQ: other disc versions (1.02) and game updates (2.xx, needed by the GT5 Master Mod).
- Known issue added: the picture can freeze on one screen at the first start while the game carries
  on ([#10](https://github.com/MormonFTP-hub/gt5-recomp/issues/10)). Being looked into.
- That freeze didn't happen in a test of a brand-new install on the tested rig (empty save, empty shader
  cache, through the first-start screens, the intro movie, the menu and driver creation; only 66
  pipelines were needed, so it isn't shader compiling). The renderer does stop for good when the
  graphics driver fails a present or a command list, logging `[d3d-fail]`, which fits both reports (an
  AMD card and a switchable-graphics laptop). README FAQ: how to send that log before restarting.

## 10 Nov 2026

🏷️ Released as **v0.1.8**

🧰 **Damaged compiles are found and redone**
- The same installer test then failed to link: two SPU job objects compiled during that crash were
  written damaged (the linker found calls to the compiler's internal `llvm.lifetime` markers; the same
  source compiles cleanly otherwise). Long, heavy parallel builds do this now and then, especially on
  some 13th/14th-gen Intel CPUs. The build's last step is now `scripts\build_run.ps1`: when the build
  stops, it deletes any object the linker reports as damaged and tries again (up to four times, halving
  the parallel jobs each time). The whole output also goes to `GT5\build\last_build.log`.
- Checked on that broken install: two passes each found and removed one damaged object, and the third
  linked `gt5.exe`.

🏷️ Released as **v0.1.7**

🧰 **A crashed compile no longer stops the build**
- In an installer test with other builds running at the same time, the compiler crashed on one of
  the biggest generated files (an SPU job), and setup stopped. `build.cmd` now tries again with half
  the parallel jobs, carrying on from where it stopped.
- README: an **Install** section at the top, for the one-click installer.

🏷️ Released as **v0.1.6**

- v0.1.5 left out the game's half of ultrawide (`GT5\src\gt5_widescreen.cpp`), so on an ultrawide
  monitor it still drew 16:9. This release adds it. Updated to v0.1.5? Run `update.ps1` again.

🏷️ Released as **v0.1.5**

🖥️ **Ultrawide monitors (21:9, 32:9)** (new)
- On a screen wider than 16:9 the game now draws a wider picture itself: race and replay cameras see
  more at the sides (nothing is stretched), the 3D scenes behind the menus widen too, and the HUD and
  menus stay a 16:9 block in the middle. It's GT5's own way of fitting a TV of another shape: it takes
  the shape of the picture from two constants it chooses by the PS3's TV setting, and the port now sets
  them to the shape of your window (`GT5\src\gt5_widescreen.cpp`, European disc 01.00).
- The game also renders every pixel of the wider picture: the port reports a wider 720p mode (about
  1700×720 for 21:9, at most 1920×720), the game sizes its frame from it, and the window shows that
  frame. Shapes wider than 8:3 (32:9) are drawn at 1920×720 and spread sideways to fill the window.
- `play.bat` sets `PS3_ASPECT=auto`, the shape of your monitor; on a 16:9 monitor nothing changes.
  `PS3_ASPECT=21:9` (or `32:9`, `3440x1440`) picks a shape, `PS3_ASPECT=16:9` keeps the PS3's
  picture, and `PS3_WINDOW_SIZE=2560x1080` opens the window at an exact size. On another release the
  picture stays 16:9 for now (`logs\play.err` says so in a `[widescreen]` line).
- Checked without an ultrawide monitor, in 2560×1080, 3440×1440 and 3840×1080 windows: an Arcade race
  with its HUD, the menus on the way there (car select, colour, options), and the attract demo.
- Runtime: the shape is decided in one place (`display_aspect.c`), cellVideoOut reports the wider
  mode, the window opens at the shape, a title's own code can change data before the game starts
  (`ps3_on_loaded`), and `PS3_POKE32=<address>=<value>` tries such a change without building anything.

🧰 **One-click installer** (after a player asked for one)
- `GT5-Installer.bat`, attached to every release (README, Install): double-click it, pick your game
  (a disc-dump folder or an `.iso`) and Sony's `PS3UPDAT.PUP`, press Install. It installs Git, Python
  and Microsoft's C++ build tools if they're missing (winget), downloads the code, downloads RPCS3 and
  uses it only to unlock the game's EBOOT.BIN and install the PS3 system software (RPCS3 holds keys
  that can't be published here; the game never runs in it), copies the game in, runs setup, and puts a
  **Gran Turismo 5 (PC)** shortcut with the game's own icon on the desktop. Running it again updates
  an install, or carries on after a stop, skipping what's done.
- Checked on the European disc image: the window recognises the game from the `.iso`, the system
  software installs (the same 1,075 files as a hand install), and the unlocked EBOOT.elf is identical
  to the hand-made one.
- `update.ps1` now only waits for this install's own game to close, not for any `gt5.exe` running.

🏷️ Released as **v0.1.4**

- v0.1.3 didn't build: it picked up one file of the unfinished ultrawide work without the rest of it.
  v0.1.4 is v0.1.3 without that file. Updated to v0.1.3? Run `update.ps1` again.

🏷️ Released as **v0.1.3**

🛠️ **Black screen on start fixed** (every build made from GitHub until now)
- The game stayed black with `draws: 0` in the window title. Setup never compiled the game's SPU code
  (the PS3's co-processors, which do the physics, sound and graphics set-up), and the port can't run a
  SPU job that wasn't compiled: it drops it, and the game waits for it forever. Only the developer's
  own build had that code, so the problem never showed there.
- `relift.ps1` now builds it too: the SPU programs and all 43 SPU jobs, found in your own EBOOT.elf
  (`scripts\spu_jobs_from_eboot.py` looks for each job by its hashes; no game data is in the repo). Its
  output says `SPU jobs found in EBOOT.elf: 15 of 15` for the European release.
- Checked with a fresh install straight from GitHub on the European release: it now boots and draws,
  and no SPU job is dropped. The US release gets every job whose code is the same as in the European
  one; the count above says how many.
- **Already installed?** Run `update.ps1` (or double-click `setup.bat`): it re-generates the code and
  rebuilds.
- `setup.bat`: double-click to run setup without typing commands; the window stays open at the end.

🏷️ Released as **v0.1.2**

🎮 **Steering wheels and force feedback** (new, not yet tried on a real wheel: owners wanted)
- Your PC wheel now appears to the game as a Logitech G27, the wheel GT5 drives itself over USB on a
  PS3: 900°, three pedals, paddles and an H-shifter. The port plays the USB side (the game's own wheel
  driver attaches to it, reads its reports and sends it force-feedback commands), and turns those
  commands into effects on your wheel through DirectInput: the centring spring in the menus, the
  steering forces in a race. Any DirectInput wheel should work; buttons and pedals are preset for
  Logitech G29 / G923 / G920, and `PS3_WHEEL_*` settings in `play.bat` remap them (README FAQ).
- Checked without a wheel: the game accepts the G27, a race steers from it (a simulated wheel held to
  one side turned the car), and the game's force-feedback commands are decoded. Not checked: the feel
  on a real wheel, including which way the forces push (`PS3_WHEEL_FFB_INVERT=1` flips them).
- Nothing changes without a wheel: the port looks for one every few seconds on a thread of its own
  and stays out of the way (`PS3_WHEEL=off` stops even that). `logs\play.err` lists the controllers
  it saw, the wheel's axes, and what the game asked of the wheel.
- Runtime: the USB library (`cellUsbd`) is now real for this case, custom controllers (`cellPadLdd*`)
  work, and `sys_mempool_*` exists; the game's wheel driver keeps its state in those pools and failed
  without them.

🏷️ Released as **v0.1.1**

🧰 **Setup made easier** (after a player got stuck)
- `setup.ps1` now does the whole job in one command, run as often as you like. It finds Python (the
  `py` launcher first, avoiding the Microsoft Store stub), makes the environment, fetches and patches
  ps3recomp, downloads FFmpeg, and checks Git and Visual Studio. It checks your game files and says
  exactly what's missing, catching the common mistakes: a still-encrypted EBOOT, `PS3_GAME` or
  `dev_flash` one folder too deep. Once everything is there it generates the code and builds the game.
- `relift.ps1` checks for the Python environment, ps3recomp and EBOOT.elf before starting, and says to
  run setup instead of printing a cascade of errors.
- `build.cmd` finds any Visual Studio edition with the Clang tools (not only 2022 Community), and
  picks the number of parallel compiles from the PC's memory, so 16 GB PCs don't run out.
- Setup works from a ZIP download again (updating still needs a git clone).
- README: Setup rewritten around `setup.ps1`. The FAQ moved to the top as questions and answers, with
  new entries: widescreen vs ultrawide, ready-made builds (there can't be any), and setup errors.

🏷️ Released as **v0.1.0**

🧰 **Tools and repo**
- Versions and updates: every change now comes out as a numbered version on the Releases page.
  `update.ps1` updates an install to the newest one or switches to any other (`-List`,
  `-Version v0.1.0`, `-Dev`). It swaps the ps3recomp patch, re-lifts only when the lift tools change,
  rebuilds only what changed, and keeps saves, game files, the shader cache and edits to files like
  `play.bat`. It also works on installs made before it existed. See "Updating" in the README.
- `setup.ps1` uses the same patch step as `update.ps1`, and the patch's ps3recomp base commit is now
  part of each version (`GT5/patches/ps3recomp-base.txt`).
- README FAQ: steering wheels and force feedback, ultrawide, resolution, US copies. STATUS.md lists
  what isn't supported yet. Wheels with force feedback and ultrawide are on the list after player
  requests.

## 9 Nov 2026

🎨 **Graphics**
- Distant track surfaces no longer turn into blocky noise or another texture. At Tsukuba the road went
  black-and-white or grass green a few metres ahead, and banners and buildings were speckled. Many track
  textures arrive with only their top two or three detail levels filled in; the rest held whatever an
  earlier scene had left in that memory. Each level is now checked against the one above it, and missing
  ones are rebuilt from the last good level (`LD_MIP_REBUILD=0` turns this off). Far-away track also
  looks smoother on other circuits, where those levels used to be cut off.
- Every frame is shown once. Each frame was being presented twice, the first time half drawn, which
  flickered and made textures look wrong. It also made the window's FPS counter read double.

🎮 **Controls**
- The mouse is no longer held inside the window. While the controller is in use with the game in
  front, only the mouse movement and clicks that Steam makes from the controller are ignored; the
  real mouse always works. `PAD_CURSOR_CLIP=1` brings back the old behaviour.

⚡ **Speed**
- Optional watch mode for B-Spec races, replays and anything you only watch: **F9** in the game, or
  `LD_WATCH=1` in `play.bat` to have it come on by itself after 10 seconds without input. It draws every
  other frame while the race keeps full speed, draws nothing while minimized, and lowers the game's
  priority so other programs come first.
- Measured on the tested rig: races at 45 to 58 fps (median 47) over a 10-minute session.

🧰 **Tools and repo**
- Other releases: the lift now finds the few addresses that differ between releases in each person's
  own executable (`version_addrs.py`). The US release (BCUS98114) should work but is untested.
- Game-code mods: switchable instruction patches in `GT5/mods`, checked against the executable
  ([MODDING.md](MODDING.md)), with an experimental frame-rate unlock as the example.
- The repository went public: feedback forms, Discussions, a current-state board, modding and
  contributing guides, the GT-style banner, and a Discord contact.

## 7 Nov 2026

⚡ **Speed** (all on the graphics thread, which sets the frame rate in busy races)
- Processing the game's graphics commands takes about half the time it did: whole runs of commands are
  handed over at once, and a second copy of the graphics state that nothing read is no longer built.
- Each draw costs about 17% less CPU time: texture units are read once instead of three times, facts
  about each shader are remembered, the pipeline lookup key is one fast hash, the 8 KB block of vertex
  constants is reused when it hasn't changed (about a third of draws), sampler tables are found through
  an index, and plain textures skip the search for render targets.

## 6 Nov 2026

⚡ **Speed**
- A vertex cache: converted vertices and triangle lists are kept and reused while the game hasn't
  rewritten their memory, so most race draws skip conversion. Races went from 41-49 to 48-60 fps.
- Texture change checks skip about 90% of texture hashing by watching which memory pages were written.
- Graphics commands are recorded on a second thread.
- The game's main processor spends far less time on SPU bookkeeping (86% to 62% busy).
- The SPU job scheduler wakes as soon as work arrives instead of on its next 1 ms poll.

🎮 **Controls**
- The controller keeps working when another window takes focus (`PAD_BACKGROUND=1`).

🏁 **Gameplay**
- Vertical-blank and flip notifications reach the game as often as on the PS3 (they were merged).

## 5 Nov 2026

🎮 **Controls**
- L2 and R2 are analog again (they were all-or-nothing, so throttle and brake were full or off).
- A Bluetooth DualSense works with Steam closed, and losing focus no longer leaves triggers held.
- Steam's desktop controller layout no longer types into the game through the keyboard.

⚡ **Speed and smoothness**
- The race-start freeze went from about 4 seconds to under half a second: compiled shaders load from
  one pack file instead of thousands of small files.
- GPU waits per race frame went from 7-8 ms to about 1 ms: reading results back from the GPU no longer
  stops the frame, and sampler tables persist.
- Vertex conversion uses SIMD, index de-duplication is about 3x faster, and the recompiled game code is
  built with AVX2/BMI/MOVBE. Heavy 12-car races reached 42-44 fps, lighter scenes 47-51.
- Repeated graphics state (pipelines, render targets, viewports) is no longer re-sent every draw.

## 4 Nov 2026

🎨 **Graphics**
- The white glow around cars' edges is gone (the reflection map was read in the wrong format).
- Half-float textures stay half-float: coloured rings in the dusk sky and multicoloured rain are fixed.

🏁 **Gameplay**
- The in-game clock shows real time (it showed time since boot, dated 1970).
- Photo Mode works end to end: preview, save, and real JPEG files.
- The on-screen keyboard works (a Windows text box), so naming things no longer hangs.
- Tested working: B-Spec races and rewards, Car Delivery, Special Events, Course Maker (themes,
  layouts, test drive, save), GT TV with sound, Music Library, Photo Album, Garage, Driver List,
  Parts Shop, Manual.

🔊 **Sound**
- Race sound no longer cuts out: SPU memory transfers stopped fighting over one lock, and the sound job
  was made faster. Silence in races went from 62% of the time to under 0.3%.

⚡ **Speed**
- The FPS counter was fixed to count only frames with something drawn; real race speed went from about
  18-20 to 25-26 fps that day after a render-target copy bug was fixed.
- Frames are presented without waiting for the GPU to finish the one before.
- Closing the window exits the game properly.

## 3 Nov 2026

🏁 **Gameplay**
- Movies play, with picture and sound: the opening movie, its skip, and GT TV.
- Three causes of freezes fixed: lost wake-ups, SPU jobs squeezed onto one core, and the game giving up
  on the graphics chip during slow scene loads.
- A track load that hung with a full progress bar is fixed (more game threads allowed).
- Tested working: buying a car and keeping it after a restart, licence tests, A-Spec races, pause,
  results, replays, Photo Mode, driver creation, B-Spec. Five long test runs, no freeze.

🎨 **Graphics**
- The rainbow car paint is fixed (bordered textures read with the wrong layout).
- Compressed 3D textures decode correctly.
- Photo Mode and auto-exposure read real pixels back from the GPU.

⚡ **Speed**
- Saving shaders happens in the background; unused texture slots no longer cause extra shader
  compiles. SPU work spreads over 8 threads.

## 2 Nov 2026

🏁 **Gameplay**
- A race runs: Arcade, High Speed Ring, Fiat 500, with HUD, timer, track map and opponents, and the car
  drives.
- Menu backgrounds, buttons and the cursor draw.

🎨 **Graphics**
- The race looks like GT5: sky, signage and car paint. 3D textures, shadow comparison, texture gamma,
  signed textures, sRGB output and render-target cube maps were added to the renderer.
- Track lighting: textures stopped going black in the distance.

🔊 **Sound**
- Music and effects play reliably (the sound graph was being torn down by a job-chain bug), and the
  mixer runs on the clock without bursts.
- In-game music decoding added.

⚡ **Speed**
- The race went from about 3 frames a second to around 30, mostly by compiling 28 SPU jobs instead of
  interpreting them, and half the frames were found to be dropped by the flip queue.

🎮 **Controls**
- DualSense and DualShock 4 read directly over USB and Bluetooth (input only).

## 1 Nov 2026

🏁 **Gameplay**
- Project started: static recompilation with ps3recomp, from the European disc.
- First picture: GT5's own "Accessing game data" dialog.
- The game's heap was placed where GT5 expects it, which got it through Select Language, screen
  setup, creating system files and the welcome text to the real top menu, with the 3D scene behind it.
- Render targets that share memory now alias, as on the PS3.
