# Will it run on my PC?

Part of the [GT5 Recomp README](../README.md#contents).

<a id="will-it-run"></a>

Short answer: almost any Windows PC from the last ten years with a DirectX 12 graphics card can build and start
the game. Races are another matter. In a race the **processor** sets the pace, not the graphics card, and a full grid of 16 cars
is the hardest case. The game aims for 60 frames a second, as on the PS3.

- On an older 6-core processor a full 16-car race runs at **about 30 to 38** frames a second with the game's
  own settings, and about 55 with the lighter settings below. With those and 8 or fewer opponents it holds 60
  most of the time.
- On a recent 8-core or fast 6-core processor, races run at 45 to 60 and full grids dip at the start.
- On a 4-core processor or a laptop, expect well under 30 in races today.
- A **Steam Deck** with its [own settings](LINUX.md#steam-deck) drew a full starting grid at 59.5 and drove at about
  59; with the game's own settings 33.5.

The figures below come from players' reports and logs, of different versions of the port. They are ranges,
not promises: the same processor can do better or worse with other settings, tracks and game versions.

<a id="reports"></a>

## What players got

"Full race" means 16 cars on track; "fewer cars" means a smaller field, a time trial or driving ahead of the
others. Frames a second, as the game's log or a counter showed them.

| Processor | Graphics | Picture | Menus | Full race | Fewer cars | Settings |
|---|---|---|---|---|---|---|
| Laptop, 4 cores and 8 threads (Intel 11th generation U, such as i5-1135G7) | Intel Iris Xe (built in) | 720p | not reported | not reported | 25 to 30 in an A-Spec race; 5 to 14 in early versions | 720p. See the [built-in graphics note](#intel-graphics). |
| Older desktop, 4 cores (Intel 4th generation Core i7, Xeon E3 v3) | Radeon RX 550, GeForce RTX 3060 | 1080p | not reported | 22 to 30; under 10 at the Le Mans finish | not reported | Detail tips; an earlier version gave 8 to 10. |
| 6 cores, 6 threads (Intel 9th generation, i5-9400F) | GeForce GTX 1650 | 1080p | not reported | 34, later 38, with the game's settings; 55 with the speed settings | 60 most of the time with 8 or fewer opponents and the speed settings | Car detail, no car interiors, cars cast no shadows, shorter shadows, roof camera. Measured from the game's own log, three runs each. |
| 6 cores, 12 threads (Ryzen 5 3600) | GeForce GTX 1650 Super | 1080p | not reported | the slowest corner went from 15 to 30 with Car detail at 50 % | not reported | Car detail |
| 6 cores, 12 threads (Ryzen 5 5600X) | GeForce RTX 3070 | 4K | not reported | 50 to 60 | 60 when well ahead | not said |
| 6 cores, 12 threads (Ryzen 5 5600 class) | GeForce RTX 2070 Super to RTX 3070 | not said | not reported | 30 to 45; dips to about 15 at the start | 60 in time trials | not said |
| 8 cores, 3D cache (Ryzen 7 5700X3D, 5800X3D) | GeForce RTX 4070 class | not said | not reported | 30 at the start, 45 to 50 later; 60 once in the lead | 60 | not said |
| 6 cores, 3D cache (Ryzen 5 7600X3D) | Radeon RX 9060 XT | 1440p | "very responsive" | 20 to 60 at first; later "solid 60"; IC-10 at Rome 35, later 50 | 45 to 60 in GT mode races; 60 in time trials | Car detail |
| Intel 14th generation (Core i5-14600KF, i9-14900KF) | GeForce RTX 4070 Ti Super, RTX 5070 Ti | 1440p to 4K | 60 | 45 to 60 | 60; 120 on screen with frame generation | Original detail. The i9-14900KF is the development PC. |
| Steam Deck (Zen 2, 4 cores) | Steam Deck (built in) | 800p | the car list at about 60 | 59.5 on a full starting grid, about 59 while driving | not reported | Linux build with the [Steam Deck settings](LINUX.md#steam-deck); 33.5 on the grid without them. |

Not in the table, because nobody has sent a log yet: Intel Arc and AMD's built-in Radeon graphics in races,
any processor with only 2 cores, and Windows on ARM (the game is built for x64 processors; not tried).

<a id="what-sets-the-pace"></a>

## What sets the pace

- **The processor, in races.** The game runs many threads at once, like the PS3's eight processors, and the
  busiest of them decides the frame rate. A processor with more fast cores helps; a bigger graphics card
  does not help a slow processor.
- **The graphics card, for the picture.** Resolution, anti-aliasing and DLSS or FSR cost only graphics-card
  time. A GeForce GTX 1650 or Radeon RX 570 is enough for 1080p.
- **Starts of races** are the hardest moment: all the cars are in view at once. Most players see the frame rate
  rise once the field spreads out.
- **The first visit** of a track or car can stutter for a few seconds while its shaders are made; the second
  visit is smooth ([shaders](FAQ.md#shaders)).

<a id="settings"></a>

## Where to start with the settings

The launcher's **Performance** page has the settings that take work off the processor, and a **Detail preset** row that sets
them in one step: Original, Lighter, Light, Very light and 1999. The F1 menu in the game has the same rows. What
each one does: [It's slow on my PC](FAQ.md#slow-pc).

| Your processor | Start with |
|---|---|
| 4 cores, or a laptop | **Very light** (720p and the game's own 30 frames a second), Cars in a race 8 |
| 6 cores without extra threads (such as i5-9400F, i5-8400) | **Light**, or Car detail at 50 % and No car shadows |
| 6 cores with 12 threads, older (Ryzen 5 3600, Intel 10th and 11th generation) | **Lighter**, Car detail at 50 % |
| Recent 6 or 8 cores (Ryzen 5000 and later, Intel 12th generation and later) | **Original**; Car detail at 50 % if full grids dip |

**Automatic detail** (Performance page) lowers the least visible detail only while the PC can't keep up, and gives
it back when it can. **Frame rate: 30 fps** runs the game at its own half rate at full speed: a steady 30
instead of a rate that swings between 30 and 60.

The launcher's **Suggest settings** button (Performance page, since v0.1.248) suggests a step from your
processor, graphics card and screen, and later from the numbers of your last drive. It is new and has been
tried on few PCs: check what it suggests before you press **Apply**.

<a id="check-my-pc"></a>

## Check my PC

`check-my-pc.ps1` reads your processor, graphics card and its driver date, memory, free disk space and Windows
version, and says in plain words what to expect and where to start with the settings. It installs nothing,
changes nothing, needs no administrator rights and does not use the internet.

1. Download [check-my-pc.ps1](https://github.com/MormonFTP-hub/gt5-recomp/raw/main/check-my-pc.ps1) (it is
   also in your install folder after an install).
2. Right-click it and choose **Run with PowerShell**. Or open PowerShell in its folder and run:

```
powershell -ExecutionPolicy Bypass -File check-my-pc.ps1
```

It compares your PC with the table above, using the same rules as the launcher's **Suggest settings**. A
processor it doesn't know is judged by its clock speed, which is only a rough guess.

This is not the same as `pc-check.ps1`, which tests whether a processor calculates correctly under load
([processor check](FAQ.md#processor-check)).

<a id="intel-graphics"></a>

## Built-in graphics and other notes

- **Intel built-in graphics** (UHD, Iris Xe): the game runs at 720p, but several players have had the game stop
  or freeze on them, and it has not been found why yet ([known problems](../STATUS.md#known-problems)).
- **Intel Arc**: one player's Arc A380 stops when the car lists are scrolled fast (issue #143, open).
- **AMD Radeon**: an AMD-only graphics stop was fixed in v0.1.230. FSR 4 is offered on the RX 6000, 7000 and
  9000 cards (it has been seen working on an RX 9060 XT only); older Radeon cards get FSR 3.1.
- **Laptops**: plug it in and pick Windows' **Best performance** power mode. One tester's laptop processor was
  held at 2.9 GHz instead of 4.2 by its power limit. Several players report a hot processor in races; that is
  the same work as on a desktop, on a smaller cooler.
- **Processors without AVX2** (Intel before 2013, AMD FX): the installer builds a slower version of the game
  for them. It runs, more slowly ([older processors](SETUP.md#older-processors)).
- **Vulkan** is slower than DirectX 12 on Windows today ([Vulkan](FAQ.md#vulkan)).

<a id="send-numbers"></a>

## Send your numbers

The table grows from players' reports. To add your PC: set `GT5_BENCH=1` ([how](SETTINGS.md)), drive a race,
and post the `[benchmark]` line from `GT5\logs\play.err` with your processor, graphics card, resolution, the
number of cars and your detail preset, on the [Discord](https://discord.gg/9cVPS7r5Ha) or with the
[tried-it form](https://github.com/MormonFTP-hub/gt5-recomp/issues/new?template=1-tried-it.yml). Leave out
anything personal; the line itself holds only frame counts and times.
