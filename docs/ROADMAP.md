# Where it is going

Part of the [GT5 Recomp README](../README.md#contents).

<a id="roadmap"></a>

The aims below are in the order players have asked for them, most wanted first, from what was said on GitHub and in
the [Workshop Discord](https://discord.gg/xvhGcuD7Kk). There are no dates: work goes where the reports point, and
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
    and are untried; nobody has made a pack to share yet.

<a id="one-point-oh"></a>

## v1.0.0, and what it doesn't reach yet

v1.0.0 came before all five conditions for a 1.0 were met. Where they stand:

| Condition | Today |
|---|---|
| Every mode playable to the end of the career on the European, North American and Asian copies, with no known freeze | Open. A few freezes have [no known cause](../STATUS.md#known-problems). |
| A full 16-car race at 60 on a common 6-core processor with one of the Detail steps | Open. An i5-9400F reached about 55 with the lighter settings before v1.0.0; not measured again yet. |
| The installer works the first time on a fresh Windows 10 or 11 PC | For most players. Single reports are open. |
| Everything on by default has been played in a race | Open for the newest parts ([what waits for a player's word](../STATUS.md#confirmed)). |
| Linux set up and played without editing files | Yes: `setup.sh` and the settings program. |

The open ones come first in the list above.

<a id="in-the-works"></a>

## In the works

None of this is in a release yet, and none of it has a date.

| | |
|---|---|
| **Your own cars** | One folder per car, and the car gets its own place in the dealership. Started. |
| **Saving in the middle of a race** | Built, not tried in the game yet. |
| **Three screens** | Built, not tried in the game yet. |
| **Time of day on any track** | Built, not tried in the game yet. |
| **A career of your own**, with seasons and licence tests | Built, not tried in the game yet. |
| **VR** | Only the drawing part exists. It needs a player with a headset to try it. |
| **Your own 3D tracks** | After the cars. |
| **Ray tracing, Android, macOS** | Later. |

Cars and tracks that you share must be your own work, or shared with their maker's permission.

<a id="not-planned"></a>

## Not planned

- **Sony's online services** (PlayStation Network, rankings, the game's own online lobbies). LAN play and online
  parties take their place.
- **A ready-made download.** A built game contains Sony's code, so it is never shared ([why](FAQ.md#download)).
- **The Spec 2.0 opening movie on every version**: it is not on the disc.
- **Consoles.**
