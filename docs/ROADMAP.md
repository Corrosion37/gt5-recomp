# Where it is going

Part of the [GT5 Recomp README](../README.md#contents).

<a id="roadmap"></a>

The aims below are in the order players have asked for them, most wanted first, from what was said on GitHub and in
the [Workshop Discord](https://discord.gg/9cVPS7r5Ha). There are no dates: work goes where the reports point, and
each release says what it changed in the [changelog](../CHANGELOG.md). What works today is in
[STATUS.md](../STATUS.md).

<a id="aims"></a>

## Aims, most wanted first

1. **Races at a steady 60 on ordinary processors.** A full 16-car race on a common 6-core processor (such as an
   i5-9400F or Ryzen 5 3600) with a GeForce GTX 1650-class card, and the heavy places (Rome, Le Mans, Madrid)
   without drops. Today that PC gets about 38 with the game's own settings and about 55 with lighter ones
   ([Will it run?](WILL-IT-RUN.md)). Less processor load also means a cooler, quieter PC, which several players
   asked for. The work: more of the game's helper-processor code as hand-written native code, less waiting
   between the game's threads, and lighter detail settings that are hard to see.
2. **No freezes or crashes.** The freezes that came without a log, Intel built-in graphics and Intel Arc, and
   confirming the AMD fix ([known problems](../STATUS.md#known-problems)). Reporting a problem should take one
   click.
3. **An install that works the first time**, on slow or filtered networks too, with fewer downloads and less
   waiting, and knowing before you start whether your PC will do ([check-my-pc.ps1](WILL-IT-RUN.md#check-my-pc)).
4. **Updates that don't break what worked.** A Stable channel whose releases have been played, and every
   "to be confirmed" line answered.
5. **A clean picture at 1440p and 4K**: DLSS, DLAA, FSR and frame generation without smears or uneven frames,
   on high-refresh and G-Sync screens too; a Resolution setting whose effect you can see; the black walls at
   Madrid and Fuji; ultrawide right on every screen.
6. **Steering wheels set up in one place, the first time**, with a reset, and the reported wheels working
   ([wheels](COMPATIBILITY.md#wheels-and-pads)).
7. **Linux and the Steam Deck closer to Windows**: wheels and ultrawide on Linux, and 60 in every race on the
   Deck.
8. **More people racing together**: online parties and time trials that are easy to join, and Course Maker tracks
   in online rooms.
9. **Help in your language**: translations checked by people who speak them, and Traditional Chinese and Japanese.
10. **Tools for content**, made by players: HD texture packs, liveries, cockpits for standard cars. The tools exist
    since v0.1.248 and are untried; nobody has made a pack to share yet.

<a id="one-point-oh"></a>

## v1.0.0, and what it doesn't reach yet

Until v0.1.272 this page listed five conditions for a 1.0. v1.0.0 came before all of them were met, because it is the
largest change so far: the game's own code, its helper programs and the drawing were reworked. Where the five stand:

| Condition | Today |
|---|---|
| Every mode playable to the end of the career on the European, North American and Asian copies, with no known freeze | Open. A few freezes have [no known cause](../STATUS.md#known-problems). |
| A full 16-car race at 60 on a common 6-core processor with one of the Detail steps | Open. An i5-9400F reached about 55 with the lighter settings before v1.0.0; not measured again yet. |
| The installer works the first time on a fresh Windows 10 or 11 PC | For most players. Single reports are open. |
| Everything on by default has been played in a race | Open for the newest parts ([what waits for a player's word](../STATUS.md#confirmed)). |
| Linux set up and played without editing files | Yes: `setup.sh` and the settings program. |

The open ones come first in the list above.

<a id="not-planned"></a>

## Not planned

These come up often. They are not being worked on, and here is why:

- **VR.** It would need a second picture for each eye and a new camera for every view; one player offered to help,
  but it is not being taken on now.
- **New cars and tracks, or a new career such as Spec II.** New models need artists and must not contain anyone
  else's work. The port has tools for player-made textures, liveries and cockpits instead.
- **Sony's online services** (PlayStation Network, rankings, the game's own online lobbies). LAN play and online
  parties take their place.
- **Ray tracing or new lighting.** The port draws what the game draws; it adds upscaling, anti-aliasing and
  picture options, not a new renderer.
- **Save states** (stop in the middle of an endurance race and carry on later). The autopilot can drive for you
  instead.
- **A ready-made download.** A built game contains Sony's code, so it is never shared ([why](FAQ.md#download)).
- **The Spec 2.0 opening movie on every version**: it is not on the disc.
- **Builds for other systems** (macOS, Android, consoles): none exists for players.
