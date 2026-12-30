# Is it safe?

Part of the [GT5 Recomp README](../README.md#contents).

<a id="is-it-safe"></a>

Short answer: the installer is a text file you can read before you run it. It downloads this project's code and
open-source build tools from the places listed below, checks every download against a checksum written in the
scripts, and builds the game from your own disc on your PC. Everything goes into one folder you choose. Nothing is
installed into Windows, and it asks for no administrator rights.

The only official places to get GT5 Recomp are this project's
[GitHub page](https://github.com/MormonFTP-hub/gt5-recomp) and its listing on
[RecompLauncher](https://recomplauncher.com/game/gt5-recomp), which starts the same installer.

<a id="repacks"></a>

## Downloads that come with the game are not from this project

The project never hands out the game, a built `gt5.exe` or a ready-to-play folder: a built game contains Sony's code.
Copies with the game already in them are passed around on Telegram, Bilibili, Baidu, Quark, Yandex Disk and in
torrents. They are not made or checked by this project, they can contain anything, and they can't be updated. If you
have one, delete it and install from the official places above.

<a id="commands"></a>

## Commands in comments

Never run a command that somebody posts in a comment here, however well it seems to fit your problem. In December 2026
throwaway accounts answered problem reports with "I had the same, paste this into PowerShell". The command downloaded
and started malware. Fixes only come through **Updates** in the launcher or from this repository's releases page.

A check on GitHub (`.github/workflows/comment-guard.yml`) takes such commands out of comments, hides the comment and
posts a warning below it. The e-mail GitHub sends about a comment can be faster, so the rule holds there too.

If you ran one: disconnect the PC from the internet, scan it with Windows Security (**Microsoft Defender Offline
scan**), and change your important passwords from another device. Restoring a backup doesn't make copied passwords safe.

<a id="what-it-does"></a>

## What the installer does to your PC

- **One folder.** Code, tools, your copy of the game, the built game, saves and logs all go into the install folder.
  Python, Git (only on a PC without it) and the compiler tools (only on a PC without Visual Studio) go in there too.
  Visual Studio, if you have it, is used and not changed.
- **No administrator rights, no service, no driver.** Nothing runs in the background after you close the game and
  the launcher, except the small program that carries an online party, while you are in one.
- **Outside the folder** it makes only a desktop shortcut to the launcher, and one registry entry under your own
  user (`HKEY_CURRENT_USER\Software\GT5-PC-installer`) that remembers the folders you picked, for the next run.
- **To remove it**, delete the install folder and the shortcut. The registry entry can stay or go.
- **Your game disc dump** is only read: the installer copies the files it needs.
- **Your game's executable** (`EBOOT.BIN`) is unlocked with the port's own tool (`GT5/scripts/ps3_unlock.py`). The
  keys it needs come from two public files of RPCS3's source code (in the table below). This repository holds no
  keys and no part of the game.

<a id="downloads"></a>

## What it downloads, and from where

Every row below is pinned in a script: a file must match the SHA-256 checksum written there, and a git release
must be the commit written there. A download that doesn't match is deleted and the install stops with a message.
The checksums themselves are not copied onto this page: each row links to the script line that holds it, so what
you read here is what the scripts check. The table is made from the scripts by `GT5/scripts/downloads_table.py`.

What is fetched when:

- **At install**: the port's code, Git (only without one), Python and its packages, the compiler tools (only without
  Visual Studio; you accept Microsoft's licence first), FFmpeg, the Vulkan parts, AMD FSR, and NVIDIA DLSS on a PC
  with an NVIDIA RTX card (its licence is named by the **Install** button). Updates fetch only what changed.
- **Only when you ask for it**: game updates (launcher > ? > **Game version**), the GT5 Master Mod (launcher >
  Mods > **Downloads**), Real-ESRGAN (the HD pack maker), Intel XeSS (Settings > **Upscaling**), RPCS3's patches (Mods > **Downloads**).

<!-- downloads table: made by GT5/scripts/downloads_table.py --write; do not edit by hand -->

| Part | What for | From | Size | Checked by | Pinned in |
|---|---|---|---|---|---|
| GT5 Recomp (this repository) | The port's own code | github.com/MormonFTP-hub/gt5-recomp |  | git, at the release you install | [GT5-Installer.bat line 103](../GT5-Installer.bat#L103) |
| Git 2.56.1 | Git, only on a PC without it (install or update) | github.com/git-for-windows/git | 38 MB | SHA-256 of the download, and the program's signature (Johannes Schindelin) | [get-git.ps1 line 16](../get-git.ps1#L16) |
| Python 3.11.9 | Python, for the build scripts | www.nuget.org | 17 MB | SHA-256 of the download, and python.exe's signature (Python Software Foundation) | [get-python.ps1 line 19](../get-python.ps1#L19) |
| LLVM 19.1.5 | Compiler tools, only on a PC without Visual Studio | github.com/llvm/llvm-project | 806 MB | SHA-256 of the download | [get-toolchain.ps1 line 32](../get-toolchain.ps1#L32) |
| CMake 3.31.6 | Compiler tools, only on a PC without Visual Studio | github.com/Kitware/CMake | 44 MB | SHA-256 of the download | [get-toolchain.ps1 line 35](../get-toolchain.ps1#L35) |
| Ninja 1.12.1 | Compiler tools, only on a PC without Visual Studio | github.com/ninja-build/ninja | 1 MB | SHA-256 of the download | [get-toolchain.ps1 line 38](../get-toolchain.ps1#L38) |
| portable-msvc.py | Compiler tools, only on a PC without Visual Studio | gist.githubusercontent.com | 1 MB | SHA-256 of the download | [get-toolchain.ps1 line 42](../get-toolchain.ps1#L42) |
| Microsoft C++ libraries 14.44 and Windows SDK 10.0.26100 | Compiler tools, only on a PC without Visual Studio; after you accept Microsoft's licence | Microsoft's servers, through portable-msvc.py |  | SHA-256 of each file, from Microsoft's own catalog | [get-toolchain.ps1 line 48](../get-toolchain.ps1#L48) |
| FFmpeg 9.0.2 | FFmpeg, for the game's movies | github.com/BtbN/FFmpeg-Builds | 75 MB | SHA-256 of the download | [get-ffmpeg.ps1 line 19](../get-ffmpeg.ps1#L19) |
| SDL2 2.32.10 | The Vulkan renderer's parts | github.com/libsdl-org/SDL | 85 MB | git: the release tag release-2.32.10 must be the commit written in the script | [GT5/scripts/add_vulkan.ps1 line 48](../GT5/scripts/add_vulkan.ps1#L48) |
| glslang 15.4.0 | The Vulkan renderer's parts | github.com/KhronosGroup/glslang | 9 MB | git: the release tag 15.4.0 must be the commit written in the script | [GT5/scripts/add_vulkan.ps1 line 50](../GT5/scripts/add_vulkan.ps1#L50) |
| AMD FSR SDK 2.4.0 | AMD FSR (anti-aliasing, upscaling) | github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK |  | git: the release tag v2.4.0 must be the commit written in the script | [GT5/scripts/add_fsr.ps1 line 48](../GT5/scripts/add_fsr.ps1#L48) |
| AMD FSR SDK 2.4.0: amd_fidelityfx_loader_dx12.dll | AMD FSR (anti-aliasing, upscaling) | github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK |  | SHA-256 of the file | [GT5/scripts/add_fsr.ps1 line 50](../GT5/scripts/add_fsr.ps1#L50) |
| AMD FSR SDK 2.4.0: amd_fidelityfx_framegeneration_dx12.dll | AMD FSR (anti-aliasing, upscaling) | github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK |  | SHA-256 of the file | [GT5/scripts/add_fsr.ps1 line 51](../GT5/scripts/add_fsr.ps1#L51) |
| AMD FSR SDK 2.4.0: amd_fidelityfx_upscaler_dx12.dll | AMD FSR (anti-aliasing, upscaling) | github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK |  | SHA-256 of the file | [GT5/scripts/add_fsr.ps1 line 52](../GT5/scripts/add_fsr.ps1#L52) |
| AMD FSR SDK 2.4.0: amd_fidelityfx_loader_vk.dll | AMD FSR (anti-aliasing, upscaling) | github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK |  | SHA-256 of the file | [GT5/scripts/add_fsr.ps1 line 53](../GT5/scripts/add_fsr.ps1#L53) |
| AMD FSR SDK 2.4.0: amd_fidelityfx_framegeneration_vk.dll | AMD FSR (anti-aliasing, upscaling) | github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK |  | SHA-256 of the file | [GT5/scripts/add_fsr.ps1 line 54](../GT5/scripts/add_fsr.ps1#L54) |
| NVIDIA DLSS SDK 310.9.16 | NVIDIA DLSS, only on an NVIDIA RTX card | github.com/NVIDIA/DLSS |  | git: the release tag v310.9.16 must be the commit written in the script | [GT5/scripts/add_dlss.ps1 line 49](../GT5/scripts/add_dlss.ps1#L49) |
| Intel XeSS SDK 3.0.2 | Intel XeSS (upscaling) (when you use it) | github.com/intel/xess |  | git: the release tag v3.0.2 must be the commit written in the script | [GT5/scripts/add_xess.ps1 line 40](../GT5/scripts/add_xess.ps1#L40) |
| Intel XeSS SDK 3.0.2: libxess.dll | Intel XeSS (upscaling) (when you use it) | github.com/intel/xess |  | SHA-256 of the file | [GT5/scripts/add_xess.ps1 line 42](../GT5/scripts/add_xess.ps1#L42) |
| Real-ESRGAN ncnn Vulkan v0.2.5.0 (20220424) | Real-ESRGAN, for the HD pack maker (when you use it) | github.com/xinntao/Real-ESRGAN | 45 MB | SHA-256 of the download | [GT5/scripts/add_esrgan.ps1 line 37](../GT5/scripts/add_esrgan.ps1#L37) |
| RPCS3's rpcs3/Crypto/key_vault.cpp | Sony's key tables, read to unlock your EBOOT.BIN at install (RPCS3 v0.0.37-18154) | raw.githubusercontent.com/RPCS3/rpcs3 |  | SHA-256 of the file, at one fixed commit ([GT5/scripts/ps3_unlock.py line 61](../GT5/scripts/ps3_unlock.py#L61)) | [GT5/scripts/ps3_unlock.py line 64](../GT5/scripts/ps3_unlock.py#L64) |
| RPCS3's rpcs3/Crypto/key_vault.h | Sony's key tables, read to unlock your EBOOT.BIN at install (RPCS3 v0.0.37-18154) | raw.githubusercontent.com/RPCS3/rpcs3 |  | SHA-256 of the file, at one fixed commit ([GT5/scripts/ps3_unlock.py line 61](../GT5/scripts/ps3_unlock.py#L61)) | [GT5/scripts/ps3_unlock.py line 65](../GT5/scripts/ps3_unlock.py#L65) |
| Python packages: capstone==5.0.9, construct==2.10.70, pycryptodome==4.2.0, tabulate==0.10.0, tqdm==4.70.1 | Python, for the build scripts | pypi.org |  | pinned by version only | [setup.ps1 line 272](../setup.ps1#L272) |
| ps3recomp (the runtime the port builds on), with this version's patch | The port's own code | github.com/sp00nznet/ps3recomp |  | git, at the commit GT5/patches/ps3recomp-base.txt names | [update.ps1 line 863](../update.ps1#L863) |
| GT5's official game updates (108 packages) | Game updates, only when you pick a game version | b0.ww.np.dl.playstation.net (Sony's update server) |  | size and SHA-1 of each package | [GT5/scripts/gt5_updates.txt line 1](../GT5/scripts/gt5_updates.txt#L1) |

<!-- end of downloads table -->

Not pinned by a checksum, because they change by design:

- **The GT5 Master Mod** by Nenkai and ddm, from its own site (`gt5mm.gt-mod.site`), only when you install it. The
  newest version is taken; the installer checks that it fits your game before it changes anything, and nothing in
  the mod's zip is run.
- **RPCS3's list of community patches** (`rpcs3.net`), only when you open it on the Mods page. Patches change only
  the game's own code, as they do in RPCS3.

<a id="network"></a>

## What the launcher and the game contact

- **GitHub** (`api.github.com`, `raw.githubusercontent.com`): the list of releases, the
  update channels and the list of mods. Nothing about you is sent beyond what any web request carries.
- **Only when you use them**: online parties (a small lobby run for this project on Cloudflare), shared ghost laps
  and car codes (the same), posting a lap to the Workshop Discord, Discord Rich Presence (your own Discord app on
  your own PC). What each of these sends is in [LAN play, online parties and ghost laps](LAN.md): the player name you chose
  and, in rooms, your country's flag (you can pick another). None of them sends your Windows user name, your files or anything about your PC.
- **The game itself** is told it has no internet connection, as a PS3 without one, so it takes its offline path and
  doesn't look for Sony's or Polyphony's servers (they are shut down anyway). LAN play and online parties talk only
  to the PCs in your race.
- **Log reports**: launcher > ? > **Save report** makes a `.zip` on your desktop. Your Windows user
  name, PC name and folders are taken out of it first. It is never sent by itself: you choose where to post it.

<a id="antivirus"></a>

## Why Windows or an antivirus may warn

- **"Windows protected your PC"** appears for most files downloaded from the internet that aren't signed by a
  company. The installer is a `.bat` file, not signed. Choose **More info**, then **Run anyway**. You can open it in
  Notepad first and read it: it is plain text, mostly PowerShell with comments.
- **An antivirus may flag the installer**, because a script that downloads programs and starts a compiler looks,
  to a scanner, like what harmful scripts do. One player's antivirus has flagged it. The file is the same plain
  text you can read in this repository.
- **An antivirus may stop the build or the game**, because `gt5.exe` is built on your PC: no other PC has that exact
  file, so the antivirus has never seen it. The installer then says that the antivirus blocked a file. Allow the
  install folder in your antivirus (not the whole drive), then press **Try again**. Don't turn your antivirus off.
- **Windows' ransomware protection** (Controlled folder access) blocks unknown programs from Documents, Pictures,
  Desktop and the like, so the installer asks for a folder outside those, such as `C:\Games\GT5-PC`.

If a warning names something not on this page, ask on the [Discord](https://discord.gg/xvhGcuD7Kk) or open an
[issue](https://github.com/MormonFTP-hub/gt5-recomp/issues) before you allow it.
