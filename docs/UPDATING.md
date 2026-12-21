# Updating

Part of the [GT5 Recomp README](../README.md#contents).

<a id="updating"></a>

Releases are numbered (v0.1.0, v0.1.1, ...) and listed on the
[Releases page](https://github.com/MormonFTP-hub/gt5-recomp/releases). To be told about new ones, click
**Watch** > **Custom** > **Releases** at the top of the [project's page](https://github.com/MormonFTP-hub/gt5-recomp).

- **Launcher:** the **Updates** page shows a new version when there is one. **Update now** installs it and
  opens the launcher again. If it stops, the reason is in `GT5\logs\update.log`.
  **Show changes while updating** on the same page (off unless ticked) has the update window show a small
  card that goes through the new version's changes, one at a time; a click on it hides it.
- **Or** double-click `Update.bat`, or run in the install folder:

```
powershell -ExecutionPolicy Bypass -File update.ps1
```

An update downloads the new version, regenerates the game code only when needed, and rebuilds what
changed. Your saves (`GT5\gamedata`), game update data (`GT5\hdd0`), game files, shader cache and
settings are kept. The build you had before is kept (`GT5\build\gt5.previous.exe`, its plug-ins in
`.gt5\previous`), so [going back](#going-back) to it takes seconds. If a file you edited clashes with the
new version, your copy is saved in `backups\`. Several versions behind is fine: it goes straight to the
newest release of your [update channel](#update-channels).

| Command | What it does |
|---|---|
| `update.ps1 -List` | List every version; marks yours, the newest and each channel's. |
| `update.ps1 -Back` | Back to the version you had before the last update (also `Update.bat -Back`). |
| `update.ps1 -Channel weekly` | Follow the Weekly channel (or `stable`, `test`) and go to its release now. |
| `update.ps1 -Version v0.1.0` | Go back (or forward) to that version. |
| `update.ps1 -Test` | The current [test build](#test-builds). A plain update goes back. |
| `update.ps1 -Dev` | The newest changes, before they're released. |
| `update.ps1 -NoBuild` | Switch versions without building; build later with `GT5\scripts\build.cmd gt5`. |
| `update.ps1 -Force` | Regenerate and rebuild everything. |

No `update.ps1` in your folder (set up before v0.1.0)? Run `git pull` first (if it complains about local
changes, `git stash`, `git pull`, `git stash pop`). A ZIP download can't update: clone the repository as in
[Setup](SETUP.md#setup) and move `GT5\input`, `GT5\vfs`, `GT5\gamedata` and `GT5\hdd0` over from the old copy.

<a id="big-updates"></a>

## Big updates

Most updates build only what changed. Now and then one changes the part that turns your PS3 game into a PC
game; your PC then converts and builds the whole game again, which takes as long as the first install. The
launcher says so before it starts, with the time it takes on this PC, and asks: **Update now** or **Later**.
`update.ps1` and `setup.sh` print the same lines. Saves and settings stay.

<a id="update-channels"></a>

## Update channels

Each install follows one channel, chosen on the launcher's **Updates** page or with `update.ps1 -Channel`:

| Channel | What Update now gives |
|---|---|
| Newest (`test`) | Every release on the day it comes out. |
| Weekly (`weekly`) | A release players have had for a few days without a new freeze or crash; it moves about once a week. |
| Stable (`stable`) | A release that has been on Weekly for a week without new problems. |

Installs set up before the channels existed are on Newest, so they update as before. New installs start on
Weekly. A channel that is behind the version you have leaves you on it until the channel passes it;
choosing that channel on the Updates page asks whether to go to its release now. If a release is taken back,
the next update on any channel goes to the one before it. The choice is kept in `.gt5\channel.txt`. Which
release each channel gives is in [channels.json](../channels.json).

<a id="going-back"></a>

## Going back

**Back to vX** on the **Updates** page (or `update.ps1 -Back`) returns to the version you had before the
last update. While the build of that version still fits (the same game executable and the same game-code
mods) it is put back in a few seconds; otherwise it is built again, which takes as long as an update. Saves
and settings are not touched. **Update now** brings the newer version back at any time, just as quickly. To
go further back, use `update.ps1 -Version`.

<a id="test-builds"></a>

## Test builds

Changes that are still being tried go into a numbered **test build** first. Releases and **Update now**
never install one; you only get it if you ask.

- **Try:** launcher > **Updates** > **Try test build N** (greyed when there is none), or
  `update.ps1 -Test`.
- **Go back:** **Back to the release** on the same page, or a plain `update.ps1`. Saves and settings stay.
- **Notes:** the **Test build N** tab on the Updates page, the pre-release on the
  [Releases page](https://github.com/MormonFTP-hub/gt5-recomp/releases) (tag `test-build-N`), and the
  Discord's **#gt5-test-builds** channel. [Discussion #49](https://github.com/MormonFTP-hub/gt5-recomp/discussions/49)
  has the overview. Please say "test build N" when you report something.
