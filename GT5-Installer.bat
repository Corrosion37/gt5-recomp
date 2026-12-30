<# : GT5-Installer.bat
@echo off
rem GT5 Recomp - installer. Double-click it. A window asks for your own copy of GT5, then installs
rem everything else and builds the game.
rem Run it again any time to update, or to carry on if something stopped it: it skips what's already done.
setlocal
set "GT5_INSTALLER=%~f0"
set "GT5_INSTALLER_ROLE="
if not defined GT5_INSTALL_NOGUI (
    powershell -NoProfile -ExecutionPolicy Bypass -Command "iex ([IO.File]::ReadAllText($env:GT5_INSTALLER))"
    if not errorlevel 1 goto :eof
)
rem No window: GT5_INSTALL_NOGUI=1 (testing), or this PC can't show one. Everything runs in this console.
title GT5 Recomp - installer
set "GT5_INSTALLER_ROLE=console"
powershell -NoProfile -ExecutionPolicy Bypass -Command "iex ([IO.File]::ReadAllText($env:GT5_INSTALLER))"
echo.
pause
goto :eof
: The rest is PowerShell. #>

# =====================================================================================================
# Gran Turismo 5 for PC installer
#
# What it does, in the install folder you choose (each step skips what is already done, so running it
# again carries on after a stop, and on an existing install it updates and rebuilds):
#   1. checks the PC: the compiler (a Visual Studio with the Clang tools is used as it is; otherwise the
#      compiler tools are fetched in step 3) and Git (the PC's own, else Git for Windows' portable MinGit in
#      the install folder's tools\git). Parts that come under another company's licence (Microsoft's C++
#      libraries in the compiler tools; NVIDIA DLSS on a PC with an NVIDIA RTX card) are named, with links to
#      their licences, in one line by the Install button: pressing Install is the player's acceptance, and
#      only the parts that line named are fetched under it (.gt5\installer-licences.txt records them).
#   2. downloads the port's code from GitHub (code only: nothing from the game), or updates it
#   3. fetches the port's own Python (python.org's 3.11.9, 17 MB) into tools\python and, without Visual
#      Studio, the compiler tools (about 1.5 GB) into tools\toolchain. Nothing is installed in Windows, and
#      Visual Studio is never installed or changed.
#   4. copies your game (a disc folder or an .iso) into GT5\vfs
#   5. unlocks (decrypts) the game's EBOOT.BIN into GT5\input\EBOOT.elf
#   6. and 7. runs setup.ps1, which generates the game code and builds gt5.exe with both renderers
#      (DirectX 12 and Vulkan) and GT5Launcher.exe, then adds AMD FSR 3 and, when the line named it, NVIDIA DLSS
# Step 5 needs Sony's keys, which this project never publishes: GT5\scripts\ps3_unlock.py reads them out of
# a public text file (RPCS3's source on GitHub, at a pinned commit). No other program is used for it.
#
# How this file is put together. The batch lines above run this PowerShell code (Windows PowerShell 5.1)
# in one of four roles, from GT5_INSTALLER_ROLE:
#   ""        just double-clicked: starts the "ui" role in a PowerShell with no console window
#             (CREATE_NO_WINDOW), so the command prompt closes at once; exit code 2 when no window can
#             be shown, and the batch part then runs the "console" role.
#   "ui"      the window (Show-Window). It starts the work as a child "engine" and reads its report.
#   "engine"  the work (Invoke-Install), reporting as lines on its standard output (Send).
#   "console" the same work, reporting to the console (GT5_INSTALL_NOGUI=1).
# The engine only reports through the Report functions (Step-Start, Step-End, Set-Now, Set-Pct, Say,
# Note, Stop-Install); the window never does the work itself. What the player accepted with the Install
# button reaches the engine as GT5_INSTALL_ACCEPTED (the ids of the parts the line named, "dlss,msvc").
#
# Test switches (environment variables):
#   GT5_INSTALL_NOGUI=1        no window: the whole install in the console
#   GT5_INSTALL_GAME / _DEST   the two choices (with the window: the fields' first values)
#   GT5_INSTALL_NOBUILD=1      stop before the game code and the build (setup.ps1 -NoBuild)
#   GT5_INSTALL_LNKDIR=<dir>   where the desktop shortcut goes
#   GT5_INSTALL_NOVS=1         act as if there were no Visual Studio (the compiler tools and their licence)
#   GT5_INSTALL_NORTX=1        act as if there were no NVIDIA RTX card (no DLSS, no NVIDIA in the licence line)
#   GT5_INSTALL_NOAVX2=1       act as if the processor had no AVX2 (the game code is built for AVX)
#   GT5_INSTALL_NOSSE42=1      act as if the processor had no SSE4.2 (the first page says the PC can't run the game)
#   GT5_INSTALL_RAMGB=<n>      act as if the PC had n GB of memory
#   GT5_INSTALL_ACCEPTED=<ids> console: what was accepted, without the question ("none", or "dlss,msvc")
#   GT5_INSTALL_NOGIT=1        act as if there were no Git (the portable MinGit in tools\git)
#   GT5_INSTALL_FREEGB=<n>     act as if the install folder's drive had n GB free
#   GT5_INSTALL_FS=<name>      act as if the install folder's drive had that file system (FAT32, exFAT, NTFS)
#   GT5_INSTALL_NETDRIVE=1     act as if the install folder were on a network drive
#   GT5_INSTALL_WINVER=<x.y.z> act as if Windows were that version (6.1.7601 is Windows 7)
#   GT5_INSTALL_CFA=1          act as if Windows' Controlled folder access were on
#   GT5_INSTALL_NOWRITE=1      act as if the install folder couldn't be written to
#   GT5_INSTALL_NOTOOL=<names> act as if those Windows programs were missing (robocopy, cmd)
#   GT5_INSTALL_UISCALE=<k>    draw the window at that scale (1.5 = 150 %)
#   GT5_INSTALL_AUTOGO=1       the window fills in the two choices and presses Install itself
#   GT5_INSTALL_SNAP=<dir>     the window saves a picture of itself at each stage (and stays off screen)
#   GT5_INSTALL_TESTCANCEL=<s> the window cancels <s> seconds into the work, without asking
#   GT5_INSTALL_AUTOCLOSE=1    the window closes itself on the last page
# =====================================================================================================
$ErrorActionPreference = "Continue"
$ProgressPreference = "SilentlyContinue"
$Role = "$env:GT5_INSTALLER_ROLE"
if ($env:GT5_INSTALL_NOGUI -and $Role -ne "engine") { $Role = "console" }

# ---- Just double-clicked: the window, without a console ------------------------------------------------
if ($Role -eq "") {
    try {
        Add-Type -AssemblyName System.Windows.Forms -ErrorAction Stop
        $psi = New-Object Diagnostics.ProcessStartInfo (Join-Path $PSHOME "powershell.exe")
        $psi.Arguments = '-NoProfile -ExecutionPolicy Bypass -STA -Command "iex ([IO.File]::ReadAllText($env:GT5_INSTALLER))"'
        $psi.UseShellExecute = $false
        $psi.CreateNoWindow = $true
        $psi.EnvironmentVariables["GT5_INSTALLER_ROLE"] = "ui"
        [void][Diagnostics.Process]::Start($psi)
        exit 0
    } catch { exit 2 }
}

# ---- Shared: settings, the log, the game / folder checks --------------------------------------
# GitHub and the other download sites need TLS 1.2, which Windows PowerShell 5.1 doesn't always offer.
[Net.ServicePointManager]::SecurityProtocol = [Net.ServicePointManager]::SecurityProtocol -bor [Net.SecurityProtocolType]::Tls12
$RepoUrl   = "https://github.com/MormonFTP-hub/gt5-recomp.git"
$HelpPage  = "https://github.com/MormonFTP-hub/gt5-recomp/issues/new?template=2-problem.yml"
$Supported = @{ "BCES00569" = "Europe"; "BCUS98114" = "North America" }
# Other GT5 releases, by their title in any language: "Gran Turismo 5" / "GT5", GT + "racing car" + 5
# (Hong Kong and China, traditional and simplified), "Gran Turismo" in katakana + 5 (Japan), the
# Taiwanese name + 5, the Korean name + 5. Never a Prologue (English, katakana, Chinese, Korean).
# The \u escapes keep this file plain ASCII.
$Gt5Title  = '(?i)((?<![a-z])gran\s*turismo|(?<![a-z])GT|\u30B0\u30E9\u30F3\u30C4\u30FC\u30EA\u30B9\u30E2|\u8DD1[\u8ECA\u8F66]\u6D6A\u6F2B\u65C5|\uADF8\uB780\s*\uD22C\uB9AC\uC2A4\uBAA8)[\s\u00AE\u2122:\-]*([\u8CFD\u8D5B][\u8ECA\u8F66])?[\s\u00AE\u2122]*[5\uFF15](?!\d)'
$Prologue  = '(?i)prologue|\u30D7\u30ED\u30ED\u30FC\u30B0|\u5E8F\u7AE0|\uD504\uB864\uB85C\uADF8'
$OtherIds  = @("BCAS20108", "BCAS20218")   # Asian releases players have tried to install
$RegKey    = "HKCU:\Software\GT5-PC-installer"
$NeedGB    = 25
$NeedUpdateGB = 5   # an existing install: the build's changed files and the code generated again
$NeedRamGB = 8
# The space a new install takes, in GB, measured on a finished one (10 Dec 2026): the game's files (GT5\vfs, the
# disc's PS3_GAME) about 16.5, used as measured when the game is picked; GT5\build 4.2, the generated code, the
# SPU code and the shader scratch 0.8, GT5\deps 0.4, GT5\dev_flash 0.2, the code, Python, venv, FFmpeg and Git 0.5,
# and 1 to spare ("Rest"); the compiler tools when there is no Visual Studio 1.5 (3 while they download, before the
# game is copied).
$SpaceGB   = @{ Game = 17; Rest = 7; Toolchain = 2 }
# The longest path a finished install holds, past the install folder: 118 characters (GT5\build's SPU objects),
# about 140 with the compiler tools (the Windows SDK's headers). Windows' own limit is 259, and cmd.exe and the
# compiler keep to it even where long paths are switched on.
$MaxBaseLen = 110
$StepTitles = @("Checking", "Downloading", "Downloading tools", "Copying the game", "Unlocking", "Converting", "Building")
$Total = $StepTitles.Count
$Utf8 = New-Object Text.UTF8Encoding($false)
# Git for Windows' portable MinGit, used when the PC has no Git. The same pin is in get-git.ps1.
$GitPin = @{ Version = "2.56.1"; Size = 39849768; File = "MinGit-2.56.1-64-bit.zip"
             Url = "https://github.com/git-for-windows/git/releases/download/v2.56.1.windows.1/MinGit-2.56.1-64-bit.zip"
             Sha256 = "4A92850B6E917DA4FD010669B614B55DCCF5B0EC333A534CC4BE4700DFEFDAFD"; Signer = "CN=Johannes Schindelin" }

# Everything the install shows also goes to GT5-Installer.log next to the installer (else in %TEMP%), for
# reports. With the window, the window writes it; in the console, the engine does.
$LogPath = Join-Path $env:TEMP "GT5-Installer.log"
if ($env:GT5_INSTALLER) {
    $p = Join-Path (Split-Path $env:GT5_INSTALLER) "GT5-Installer.log"
    try { [IO.File]::AppendAllText($p, ""); $LogPath = $p } catch {}
}
function Open-LogWriter {
    try {
        $fs = New-Object IO.FileStream($LogPath, [IO.FileMode]::Append, [IO.FileAccess]::Write, [IO.FileShare]::ReadWrite)
        $w = New-Object IO.StreamWriter($fs, $Utf8)
        $w.AutoFlush = $true
        return $w
    } catch { return $null }
}

# PARAM.SFO: the game's ID card (title and ID like BCES00569).
function Read-Sfo([string]$path) {
    try { $b = [IO.File]::ReadAllBytes($path) } catch { return $null }
    if ($b.Length -lt 20 -or $b[1] -ne 0x50 -or $b[2] -ne 0x53 -or $b[3] -ne 0x46) { return $null }
    $keyT = [BitConverter]::ToUInt32($b, 8); $dataT = [BitConverter]::ToUInt32($b, 12)
    $n = [BitConverter]::ToUInt32($b, 16); $r = @{}
    for ($i = 0; $i -lt $n; $i++) {
        $e = 20 + $i * 16
        if ($e + 16 -gt $b.Length) { break }
        $ko = [BitConverter]::ToUInt16($b, $e); $fmt = [BitConverter]::ToUInt16($b, $e + 2)
        $len = [BitConverter]::ToUInt32($b, $e + 4); $do = [BitConverter]::ToUInt32($b, $e + 12)
        $k = ""; $p = $keyT + $ko
        while ($p -lt $b.Length -and $b[$p] -ne 0) { $k += [char]$b[$p]; $p++ }
        if ($dataT + $do + $len -gt $b.Length) { continue }
        if ($fmt -eq 0x0404) { $r[$k] = [BitConverter]::ToUInt32($b, $dataT + $do) }
        else { $r[$k] = [Text.Encoding]::UTF8.GetString($b, $dataT + $do, $len).TrimEnd([char]0) }
    }
    return $r
}

# The PS3_GAME folder inside whatever was picked: the disc folder, PS3_GAME itself, or a folder a
# level or two above it.
function Find-Ps3Game([string]$root) {
    if (-not $root -or -not (Test-Path -LiteralPath $root -PathType Container)) { return $null }
    foreach ($x in @($root, (Join-Path $root "PS3_GAME"))) {
        if ((Test-Path -LiteralPath (Join-Path $x "PARAM.SFO")) -and (Test-Path -LiteralPath (Join-Path $x "USRDIR"))) { return $x }
    }
    $hit = Get-ChildItem -LiteralPath $root -Directory -Recurse -Depth 3 -Filter "PS3_GAME" -ErrorAction SilentlyContinue |
        Where-Object { Test-Path -LiteralPath (Join-Path $_.FullName "PARAM.SFO") } | Select-Object -First 1
    if ($hit) { return $hit.FullName }
    return $null
}

# Mounts an .iso: @{ Root = "F:\"; Ours } (Ours: this mounted it, so this dismounts it). An image that is
# already mounted (by the player, or a run that was cut short) is used where it is: Windows mounts the same
# image again under another drive letter, and one dismount takes away only one of them.
function Mount-Iso([string]$iso) {
    try {
        $img = Get-DiskImage -ImagePath $iso -ErrorAction Stop
        if ($img.Attached) {
            $v = @($img | Get-Volume -ErrorAction SilentlyContinue | Where-Object { $_.DriveLetter }) | Select-Object -First 1
            if ($v) { return @{ Root = "$($v.DriveLetter):\"; Ours = $false } }
        }
        $img = Mount-DiskImage -ImagePath $iso -PassThru -ErrorAction Stop
        $letter = $null
        for ($i = 0; $i -lt 20 -and -not $letter; $i++) {
            Start-Sleep -Milliseconds 300
            try { $letter = ($img | Get-Volume -ErrorAction Stop).DriveLetter } catch {}
        }
        if ($letter) { return @{ Root = "${letter}:\"; Ours = $true } }
        Dismount-Iso $iso
    } catch {}
    return $null
}
# A dismount right after the mount can be refused while Windows still looks at the new drive (it was, here,
# and left the image mounted): try for a few seconds, until the image is no longer mounted.
function Dismount-Iso([string]$iso) {
    for ($i = 0; $i -lt 12; $i++) {
        try { Dismount-DiskImage -ImagePath $iso -ErrorAction Stop | Out-Null } catch {}
        $att = $false
        try { $att = [bool](Get-DiskImage -ImagePath $iso -ErrorAction Stop).Attached } catch {}
        if (-not $att) { return }
        Start-Sleep -Milliseconds 400
    }
}
# What the picked game is: @{ Ok; Text; Say; Ps3Game; TitleId; Iso }. Say: the window shows the text though all is well.
function Get-GameInfo([string]$pick) {
    if (-not $pick) { return @{ Ok = $false; Text = "" } }
    $iso = $null; $folder = $pick
    if ($pick -match '\.iso$') {
        if (-not (Test-Path -LiteralPath $pick)) { return @{ Ok = $false; Text = "File not found." } }
        $iso = $pick; $m = Mount-Iso $pick
        if ($m) { $folder = $m.Root }
        if (-not $m) { return @{ Ok = $false; Text = "Can't open this .iso. Choose a folder instead." } }
    }
    $g = Find-Ps3Game $folder
    $info = @{ Ok = $false; Iso = $iso; Ps3Game = $g }
    if (-not $g) {
        $info.Text = "No PS3_GAME folder here."
    } else {
        $sfo = Read-Sfo (Join-Path $g "PARAM.SFO")
        $id = if ($sfo) { [string]$sfo["TITLE_ID"] } else { "" }
        $title = if ($sfo) { [string]$sfo["TITLE"] } else { "" }
        $appVer = if ($sfo) { [string]$sfo["APP_VER"] } else { "" }
        $info.TitleId = $id
        $eboot = Join-Path $g "USRDIR\EBOOT.BIN"
        if (-not (Test-Path -LiteralPath $eboot)) {
            $info.Text = "EBOOT.BIN is missing."
        } elseif (-not (Test-ExeHeader $eboot)) {
            # An encrypted disc image (a "Redump" .iso) shows its folders and PARAM.SFO, but its files read as noise
            # (#92: it used to be found only in step 5, after the 17 GB copy).
            $info.Text = "This copy is encrypted. Decrypt it first."
        } elseif ($Supported.ContainsKey($id) -and -not (Test-Path -LiteralPath (Join-Path $g "USRDIR\GT.VOL"))) {
            $info.Text = "GT.VOL is missing."
        } elseif ($Supported.ContainsKey($id)) {
            $info.Ok = $true; $info.Text = "Found: $title, $($Supported[$id]) ($id)"
        } elseif ($title -notmatch $Prologue -and ($title -match $Gt5Title -or $OtherIds -contains $id)) {
            # Other releases: the Asian BCAS20108 runs (v0.1.18); the rest are let through with a warning.
            $info.Ok = $true
            if ($id -eq "BCAS20108") { $info.Text = "Found: $title, Hong Kong / Asia ($id)" }
            else { $info.Text = "Found: $title ($id). This release is untested." }
        } else {
            $info.Text = $(if ($title) { "This is $title." } else { "PARAM.SFO can't be read." })
        }
        # A copy with a game update built in (APP_VER 02.xx, the disc says 01.00): its EBOOT.BIN is the
        # update's. 2.01 runs (v0.1.22) but also needs the update's data, which the installer doesn't copy.
        $v = 0.0
        if ($info.Ok -and [double]::TryParse($appVer, [Globalization.NumberStyles]::Float, [Globalization.CultureInfo]::InvariantCulture, [ref]$v) -and $v -ge 2) {
            $info.Text = "Version $appVer also needs its update in GT5\hdd0."; $info.Say = $true
        }
        # Its size, for the space check (a disc's PS3_GAME is a few dozen files).
        if ($info.Ok) {
            $info.GB = 0.0
            try { $info.GB = [math]::Round([double](Get-ChildItem -LiteralPath $g -Recurse -File -Force -ErrorAction SilentlyContinue | Measure-Object Length -Sum).Sum / 1GB, 1) } catch {}
        }
    }
    if ($iso -and $m.Ours) { Dismount-Iso $iso }
    return $info
}
# A PS3 program's first bytes: "SCE\0" (locked, as on the disc) or an ELF (already unlocked).
function Test-ExeHeader([string]$f) {
    try { $s = [IO.File]::OpenRead($f); $b = New-Object byte[] 4; $n = $s.Read($b, 0, 4); $s.Close() } catch { return $false }
    if ($n -lt 4) { return $false }
    return (($b[0] -eq 0x53 -and $b[1] -eq 0x43 -and $b[2] -eq 0x45 -and $b[3] -eq 0x00) -or
            ($b[0] -eq 0x7F -and $b[1] -eq 0x45 -and $b[2] -eq 0x4C -and $b[3] -eq 0x46))
}

# Markers in the install folder's .gt5 (git ignores it): an install was started here (so a stopped one can
# carry on in a folder that is no longer empty), and a copy that was started but hasn't finished.
function Get-Mark([string]$base, [string]$name) { return (Join-Path $base ".gt5\installer-$name.txt") }
function Set-Mark([string]$base, [string]$name) {
    $f = Get-Mark $base $name
    New-Item -ItemType Directory -Force (Split-Path $f) | Out-Null
    [IO.File]::WriteAllText($f, (Get-Date -Format "yyyy-MM-dd HH:mm:ss"))
}
function Clear-Mark([string]$base, [string]$name) { Remove-Item -LiteralPath (Get-Mark $base $name) -Force -ErrorAction SilentlyContinue }
function Test-Mark([string]$base, [string]$name) { return (Test-Path -LiteralPath (Get-Mark $base $name)) }

# The install folder: @{ Ok; Text; Full; Existing; Resume; Free; Need; HasGame }. $gameGB: the picked game's size when
# known; $needTc: no Visual Studio, so the compiler tools are fetched unless this folder has them. Quick (the window
# asks on every change): nothing is written. Get-Preflight does the rest of the checks.
function Get-DestState([string]$d, [double]$gameGB = 0, [bool]$needTc = $false) {
    if (-not $d) { return @{ Ok = $false; Text = "Choose a folder." } }
    # A network folder (\\server\share) before anything looks at it: looking can wait a long time on a server that
    # isn't there, and cmd.exe, which runs the build, can't work in one at all.
    if ($d -match '^[\\/]{2}') { return @{ Ok = $false; Text = "Network folders don't work." } }
    try { $full = [IO.Path]::GetFullPath($d) } catch { return @{ Ok = $false; Text = "Not a folder." } }
    # A name Windows keeps for a device (CON, NUL, COM1...) turns into \\.\CON.
    if ($full -notmatch '^[A-Za-z]:\\') { return @{ Ok = $false; Text = "Not a folder on a drive." } }
    $root = [IO.Path]::GetPathRoot($full)
    if (-not (Test-Path -LiteralPath $root)) { return @{ Ok = $false; Text = "Drive $root not found." } }
    $drive = New-Object IO.DriveInfo($root)
    $free = [math]::Round($drive.AvailableFreeSpace / 1GB)
    if ("$env:GT5_INSTALL_FREEGB" -match '^\d+$') { $free = [int]$env:GT5_INSTALL_FREEGB }
    $fs = ""; try { $fs = "$($drive.DriveFormat)" } catch {}
    if ($env:GT5_INSTALL_FS) { $fs = "$env:GT5_INSTALL_FS" }
    $net = ("$($drive.DriveType)" -eq "Network") -or [bool]$env:GT5_INSTALL_NETDRIVE
    $existing = (Test-Path -LiteralPath (Join-Path $full "setup.ps1")) -and (Test-Path -LiteralPath (Join-Path $full "GT5"))
    $resume = (-not $existing) -and (Test-Mark $full "started")
    $st = @{ Ok = $true; Full = $full; Existing = $existing; Resume = $resume; Free = $free
             HasGame = (Test-Path -LiteralPath (Join-Path $full "GT5\vfs\PS3_GAME\USRDIR")) -and -not (Test-Mark $full "game-partial") }
    # The space still needed: an update rebuilds what changed; otherwise the game's files (unless they are here),
    # the rest of a finished install, and the compiler tools when they have to be fetched (the figures: $SpaceGB).
    $need = if ($existing -and -not (Test-Mark $full "started")) { $NeedUpdateGB }
            else {
                $g = if (Test-Path -LiteralPath (Join-Path $full "GT5\vfs\PS3_GAME\USRDIR\GT.VOL")) { 0 }
                     elseif ($gameGB -gt 0) { [int][math]::Ceiling($gameGB) } else { $SpaceGB.Game }
                $g + $SpaceGB.Rest + $(if ($needTc -and -not (Find-Toolchain $full)) { $SpaceGB.Toolchain } else { 0 })
            }
    $st.Need = $need
    $new = -not $existing -and -not $resume
    $pathBad = if ($new) { Get-PathTrouble $full } else { "" }
    if ($new -and (Test-Path -LiteralPath $full) -and (Get-ChildItem -LiteralPath $full -Force | Select-Object -First 1)) {
        $st.Ok = $false; $st.Text = "This folder isn't empty."
    } elseif ($new -and $net) {
        $st.Ok = $false; $st.Text = "Network drives don't work."
    } elseif ($new -and $fs -match '^FAT') {
        # FAT32 holds no file over 4 GB, and the game's data is one 12 GB file.
        $st.Ok = $false; $st.Text = "$fs drives don't work. Use an NTFS drive."
    } elseif ($new -and $full -match '[^\x20-\x7E]') {
        # The tools and the game read folder names in the PC's code page: letters outside it break them.
        $st.Ok = $false; $st.Text = "Only English letters and numbers work in the path."
    } elseif ($pathBad) {
        $st.Ok = $false; $st.Text = $pathBad
    } elseif ($free -lt $need) {
        $st.Ok = $false; $st.Text = "$free GB free, $need GB needed."
    }
    return $st
}
# A new install folder's path, as text: "" when the build's tools can use it, else what is wrong and what to do.
# Characters that cmd.exe's batch files, PowerShell's -Path and the PATH setting treat as their own are left out
# (the build's batch files and scripts are many; a plain path is what they are tested with), and so is a path too
# long for the longest file an install holds ($MaxBaseLen).
function Get-PathTrouble([string]$full) {
    $rest = $full.Substring(3)
    $bad = [regex]::Match($rest, "[^A-Za-z0-9 _.\-\\+@~]")
    if ($bad.Success -and $bad.Value -match '[\x21-\x7E]') {
        return "$($bad.Value) doesn't work in the path."
    }
    foreach ($part in $rest.Split('\')) {
        if ($part -match '^(?i)(CON|PRN|AUX|NUL|COM\d|LPT\d)(\..*)?$') { return "$part doesn't work in the path." }
    }
    if ($full.TrimEnd('\').Length -gt $MaxBaseLen) {
        return "The path is too long."
    }
    return ""
}

# Where a stopped install got to. .gt5\installer-steps.txt gets a step's number when the step ends (only while the
# "started" mark is there, so not on updates); a re-run says how far it got and carries on.
function Get-StepsDone([string]$base) {
    $f = Get-Mark $base "steps"
    if (-not (Test-Mark $base "started") -or -not (Test-Path -LiteralPath $f)) { return 0 }
    $done = @{}
    try { foreach ($l in [IO.File]::ReadAllLines($f)) { if ($l.Trim() -match '^\d+$') { $done[[int]$l.Trim()] = $true } } } catch {}
    $k = 0
    while ($done.ContainsKey($k + 1)) { $k++ }
    return [math]::Min($k, $Total - 1)
}
# "Steps 1-4 are done; continuing with step 5 (Preparing the game)." or "".
function Get-ResumeText([string]$base) {
    $k = Get-StepsDone $base
    if ($k -lt 1) { return "" }
    $span = if ($k -eq 1) { "Step 1 is" } else { "Steps 1-$k are" }
    return "$span done; continuing with step $($k + 1) ($($StepTitles[$k]))."
}
function Write-StepDone([int]$n) {
    if (-not $script:Base -or $n -lt 1 -or -not (Test-Mark $script:Base "started")) { return }
    try { [IO.File]::AppendAllText((Get-Mark $script:Base "steps"), "$n`r`n") } catch {}
}

# ---- The checks before anything is downloaded or changed ------------------------------------------------
# After Get-DestState's: "" when all is well, else one plain sentence saying what is wrong and what to do. Windows
# itself is checked for every install; the folder only for a new one (an install that works where it is keeps
# working there). The window asks on every change of the folder, so this is quick: one folder made and removed
# again (the write test), and a few settings read. $script:PfFacts: what it found, for the log.
function Get-Preflight($st) {
    $script:PfFacts = @()
    # Windows 10 or 11, 64-bit: Python 3.11, the compiler tools, curl.exe and the disc-image commands need it.
    $ver = [Environment]::OSVersion.Version
    if ($env:GT5_INSTALL_WINVER) { try { $ver = [version]"$env:GT5_INSTALL_WINVER" } catch {} }
    $script:PfFacts += "Windows $ver$(if ([Environment]::Is64BitOperatingSystem) { ' 64-bit' } else { ' 32-bit' })"
    try { $script:PfFacts += "code pages ANSI $([Text.Encoding]::Default.CodePage), OEM $([Globalization.CultureInfo]::CurrentCulture.TextInfo.OEMCodePage)" } catch {}
    if ($ver.Major -lt 10) { return "You need 64-bit Windows 10 or 11." }
    if (-not [Environment]::Is64BitOperatingSystem) { return "You need 64-bit Windows 10 or 11." }
    # Windows' own programs the install runs: robocopy copies the game, cmd.exe runs the build.
    $gone = @("$env:GT5_INSTALL_NOTOOL" -split '[,;\s]+' | Where-Object { $_ })
    # They are in System32, which a PATH somebody edited may have lost.
    $sys = Join-Path $env:windir "System32"
    if (-not (Get-Command "robocopy.exe" -CommandType Application -ErrorAction SilentlyContinue) -and (Test-Path -LiteralPath (Join-Path $sys "robocopy.exe"))) { $env:Path = "$sys;$env:Path" }
    foreach ($t in @(@{ N = "robocopy"; F = "robocopy.exe" }, @{ N = "cmd"; F = "cmd.exe" })) {
        if (($gone -contains $t.N) -or -not (Get-Command $t.F -CommandType Application -ErrorAction SilentlyContinue)) {
            return "Windows has no $($t.F)."
        }
    }
    if (-not $st -or -not $st.Ok -or $st.Existing -or $st.Resume) { return "" }
    $full = $st.Full
    # A folder a sync service keeps: OneDrive by its own settings, the others (Dropbox, Google Drive, iCloud) by the
    # marks Windows puts on their folders. Syncing would upload the 25 GB install and hold its files while the build
    # writes them.
    foreach ($c in @($env:OneDrive, $env:OneDriveConsumer, $env:OneDriveCommercial)) {
        if ($c -and (Test-Under $full $c)) { return "OneDrive folders don't work." }
    }
    $anc = Get-ExistingAncestor $full
    if ($anc -and (Test-CloudFolder $anc)) { return "Synced folders don't work." }
    foreach ($s in @($env:ProgramFiles, ${env:ProgramFiles(x86)}, $env:ProgramW6432, $env:windir)) {
        if ($s -and (Test-Under $full $s)) { return "Windows protects this folder." }
    }
    # Controlled folder access (Windows Security, Ransomware protection) stops programs it doesn't know (the compiler,
    # Python, the game) from writing in Documents, Pictures, Videos, Music, Desktop and Favorites.
    if (Test-ControlledFolderAccess) {
        $script:PfFacts += "Controlled folder access on"
        foreach ($k in "MyDocuments", "MyPictures", "MyVideos", "MyMusic", "Desktop", "DesktopDirectory", "Favorites") {
            $p = ""; try { $p = [Environment]::GetFolderPath($k) } catch {}
            if ($p -and (Test-Under $full $p)) { return "Windows protects this folder." }
        }
    }
    if (-not $anc -or -not (Test-Writable $anc)) { return "No permission to write here." }
    return ""
}
function Test-Under([string]$path, [string]$dir) {
    $a = $path.TrimEnd('\') + '\'; $b = $dir.TrimEnd('\') + '\'
    return $a.StartsWith($b, [StringComparison]::OrdinalIgnoreCase)
}
# The folder itself, or the nearest folder above it that is there.
function Get-ExistingAncestor([string]$full) {
    $p = $full
    while ($p) {
        if (Test-Path -LiteralPath $p -PathType Container) { return $p }
        $up = Split-Path $p -Parent
        if (-not $up -or $up -eq $p) { return $null }
        $p = $up
    }
    return $null
}
# A folder (or one above it) that a cloud service keeps: Windows marks those pinned (0x80000), unpinned (0x100000) or
# fetched when opened (0x400000).
function Test-CloudFolder([string]$dir) {
    $p = $dir
    while ($p) {
        try { if (([int][IO.File]::GetAttributes($p) -band 0x580000) -ne 0) { $script:PfFacts += "cloud folder: $p"; return $true } } catch {}
        $up = Split-Path $p -Parent
        if (-not $up -or $up -eq $p) { break }
        $p = $up
    }
    return $false
}
function Test-ControlledFolderAccess {
    if ($env:GT5_INSTALL_CFA) { return $true }
    foreach ($k in 'HKLM:\SOFTWARE\Microsoft\Windows Defender\Windows Defender Exploit Guard\Controlled Folder Access',
                   'HKLM:\SOFTWARE\Policies\Microsoft\Windows Defender\Windows Defender Exploit Guard\Controlled Folder Access') {
        try { if ((Get-ItemProperty -LiteralPath $k -Name EnableControlledFolderAccess -ErrorAction Stop).EnableControlledFolderAccess -eq 1) { return $true } } catch {}
    }
    return $false
}
# Can files be made in $dir? A folder with a file in it, made and removed again.
function Test-Writable([string]$dir) {
    if ($env:GT5_INSTALL_NOWRITE) { return $false }
    $t = Join-Path $dir (".gt5-write-test-" + [Guid]::NewGuid().ToString("N").Substring(0, 8))
    try {
        [void][IO.Directory]::CreateDirectory($t)
        [IO.File]::WriteAllText((Join-Path $t "test.txt"), "test")
        return $true
    } catch { return $false }
    finally { try { [IO.Directory]::Delete($t, $true) } catch {} }
}
# The temporary folder of everything started from here (Python, pip, the compiler, the scripts). Moved into the
# install folder's .gt5\tmp when the PC's own trips the tools up: missing, a path with letters outside plain ASCII
# (a Windows user name in Japanese, Chinese, Cyrillic...), a short 8.3 name (USERNA~1: some tools expand it and some
# don't), or on a drive with under 2 GB free. Returns why ("" when the PC's own is kept).
function Use-InstallTemp([string]$base) {
    $t = "$env:TEMP"
    $why = ""
    if (-not $t -or -not (Test-Path -LiteralPath $t -PathType Container)) { $why = "it isn't there" }
    elseif ($t -match '[^\x20-\x7E]') { $why = "its path has letters outside plain ASCII" }
    elseif ($t -match '~\d') { $why = "its path is a short 8.3 name" }
    else {
        try {
            $fr = (New-Object IO.DriveInfo([IO.Path]::GetPathRoot([IO.Path]::GetFullPath($t)))).AvailableFreeSpace / 1GB
            if ($fr -lt 2) { $why = "its drive has {0:N1} GB free" -f $fr }
        } catch {}
    }
    if (-not $why -or -not $base -or $base -match '[^\x20-\x7E]') { return "" }
    $nt = Join-Path $base ".gt5\tmp"
    try { [void][IO.Directory]::CreateDirectory($nt) } catch { return "" }
    $env:TEMP = $nt; $env:TMP = $nt
    return $why
}

# Can this PC run the game at all? Asked before anything long. "" when it can, else a few plain words. The game code is
# built for this PC's processor (GT5\scripts\build.cmd, GT5_CPU): any with SSE4.2 (Intel 2008, AMD 2011 and later), the
# fastest with AVX2. One without AVX2 is not a stop and gets no line of its own (nothing to do about it): only the log
# says it ($script:PcFacts). The first build needs memory. Test switches: GT5_INSTALL_NOAVX2=1 (as if the processor had
# no AVX2: the game code built for AVX), GT5_INSTALL_NOSSE42=1 (as if it had no SSE4.2: the PC can't run the game),
# GT5_INSTALL_RAMGB=<n>.
function Get-PcProblem {
    if (-not ("Gt5Pc.Cpu" -as [type])) {
        try {
            Add-Type -Namespace Gt5Pc -Name Cpu -MemberDefinition @'
[DllImport("kernel32.dll")] public static extern bool IsProcessorFeaturePresent(uint feature);
[DllImport("kernel32.dll")] public static extern ulong GetEnabledXStateFeatures();
[DllImport("kernel32.dll")] public static extern bool GetPhysicallyInstalledSystemMemory(out ulong kb);
'@
        } catch { return "" }
    }
    $avx2 = $true; $sse42 = $true; $how = "unknown"
    try {
        # AVX state in use: AVX, so SSE4.2 too; where this Windows knows the AVX entries (39 = AVX), AVX2 (40) is asked
        # directly. No AVX state: no AVX2, and SSE4.2 (38) is asked where Windows knows the entries 36-38 (SSSE3,
        # SSE4.1, SSE4.2). An older Windows answers no to all of them, and the processor is given the benefit of the doubt.
        if (([Gt5Pc.Cpu]::GetEnabledXStateFeatures() -band 4) -eq 0) {
            $avx2 = $false; $how = "no AVX"
            if ([Gt5Pc.Cpu]::IsProcessorFeaturePresent(36) -or [Gt5Pc.Cpu]::IsProcessorFeaturePresent(37) -or [Gt5Pc.Cpu]::IsProcessorFeaturePresent(38)) {
                $sse42 = [Gt5Pc.Cpu]::IsProcessorFeaturePresent(38); $how = "no AVX, SSE4.2 $sse42"
            }
        }
        elseif ([Gt5Pc.Cpu]::IsProcessorFeaturePresent(39)) { $avx2 = [Gt5Pc.Cpu]::IsProcessorFeaturePresent(40); $how = "AVX2 $avx2" }
    } catch {}
    if ($env:GT5_INSTALL_NOAVX2) {
        $avx2 = $false; $how = "GT5_INSTALL_NOAVX2"
        if (-not $env:GT5_CPU) { $env:GT5_CPU = "avx" }
    }
    if ($env:GT5_INSTALL_NOSSE42) { $sse42 = $false; $how = "GT5_INSTALL_NOSSE42" }
    $script:PcFacts = "processor: $how"
    if (-not $sse42) { return "This processor is too old." }
    $gb = 0
    try { $kb = [uint64]0; if ([Gt5Pc.Cpu]::GetPhysicallyInstalledSystemMemory([ref]$kb)) { $gb = [int][math]::Round($kb / 1MB) } } catch {}
    if ($env:GT5_INSTALL_RAMGB) { $gb = [int]$env:GT5_INSTALL_RAMGB }
    $script:PcFacts += ", memory: $gb GB"
    if ($gb -gt 0 -and $gb -lt $NeedRamGB) { return "$gb GB of memory, $NeedRamGB GB needed." }
    return ""
}

# How long the install's own work takes on this PC (converting and building the game, copying it, the launcher and
# its parts), in minutes rounded to 5; 0 when it can't tell. The downloads come on top. The same model as
# GT5\scripts\update_estimate.py, which takes over once Python is here (setup.ps1's GT5_ESTIMATE line): the
# development PC's times (an i9-14900KF: the full build about 4,200 compile-seconds, linking 80 s, converting about
# 4 minutes), scaled by a short single-thread loop timed here (0.142 s there, in a function as here) and shared among this PC's cores, with
# the build's jobs as scripts\build.cmd sets them (one per thread, at most one per 2 GB of memory). A guess.
function Get-InstallMinutes {
    try {
        $best = 1e9
        for ($r = 0; $r -lt 3; $r++) {
            $sw = [Diagnostics.Stopwatch]::StartNew(); $x = 0
            for ($i = 0; $i -lt 1000000; $i++) { $x = ($x * 31 + $i) % 1000003 }
            $best = [math]::Min($best, $sw.Elapsed.TotalSeconds)
        }
        $speed = 0.142 / [math]::Max(0.001, $best)
        $cpu = @(Get-CimInstance Win32_Processor -ErrorAction Stop)
        $cores = [int](($cpu | Measure-Object NumberOfCores -Sum).Sum)
        $threads = [int](($cpu | Measure-Object NumberOfLogicalProcessors -Sum).Sum)
        if ($threads -lt 1) { $threads = [Environment]::ProcessorCount }
        if ($cores -lt 1) { $cores = [math]::Max(1, [int]($threads / 2)) }
        $ram = [double](Get-CimInstance Win32_ComputerSystem -ErrorAction Stop).TotalPhysicalMemory
        $jobs = if ("$env:GT5_JOBS" -match '^\d+$' -and [int]$env:GT5_JOBS -gt 0) { [int]$env:GT5_JOBS } else { [math]::Min($threads, [math]::Max(1, [math]::Floor($ram / 2GB))) }
        $par = [math]::Min($jobs, $cores + 0.3 * [math]::Max(0, $threads - $cores))
        $build = 4200 / $speed / [math]::Max(1, $par * 0.7) + 80 / $speed + 20
        $lpar = [math]::Min(16, $cores + 0.3 * [math]::Max(0, $threads - $cores))
        $lift = (80 + 170 * 16 / [math]::Max(1, $lpar)) / $speed
        $other = 240 + 90 / $speed
        $m = [int]([math]::Ceiling(($build + $lift + $other) / 60 / 5) * 5)
        $script:EstSecs = @{ Build = $build; Lift = $lift }
        $script:PcFacts += ", estimate: $m min (loop $([math]::Round($best, 3)) s, $cores cores, $threads threads, $jobs jobs)"
        return $m
    } catch { return 0 }
}
# A step's hint from an estimate in seconds: "About N minutes on this PC." (to 5 minutes above 20), else $otherwise.
function Get-AboutHint([int]$secs, [string]$otherwise) {
    if ($secs -lt 60) { return $otherwise }
    $m = [int][math]::Round($secs / 60)
    if ($m -gt 20) { $m = [int]([math]::Round($m / 5) * 5) }
    return "About $m minutes on this PC."
}

# Lock files a stopped git leaves in .git ("index.lock exists"), which make the next git refuse to work.
# The window removes them right after it stopped the work; the engine removes only old ones.
function Remove-GitLocks([string]$base, [int]$olderThanMin = 0) {
    if (-not $base) { return }
    $cut = (Get-Date).AddMinutes(-$olderThanMin)
    foreach ($repo in @($base, (Join-Path $base "ps3recomp"))) {
        $g = Join-Path $repo ".git"
        if (-not (Test-Path -LiteralPath $g -PathType Container)) { continue }
        Get-ChildItem -LiteralPath $g -Filter "*.lock" -File -Recurse -Depth 5 -Force -ErrorAction SilentlyContinue |
            Where-Object { $_.FullName -notmatch '\\objects\\' -and $_.LastWriteTime -lt $cut } |
            ForEach-Object { Remove-Item -LiteralPath $_.FullName -Force -ErrorAction SilentlyContinue }
    }
}

# Desktop shortcut, with the game's own icon from your disc. To the launcher (settings, play, updates).
function New-Shortcut([string]$base) {
    $icon = Join-Path $base "tools\gt5.ico"
    $png = Join-Path $base "GT5\vfs\PS3_GAME\ICON0.PNG"
    if ((Test-Path -LiteralPath $png) -and -not (Test-Path -LiteralPath $icon)) {
        try {
            Add-Type -AssemblyName System.Drawing
            New-Item -ItemType Directory -Force (Split-Path $icon) | Out-Null
            $src = [Drawing.Image]::FromFile($png); $bmp = New-Object Drawing.Bitmap 256, 256
            $g = [Drawing.Graphics]::FromImage($bmp); $g.InterpolationMode = "HighQualityBicubic"; $g.Clear([Drawing.Color]::Transparent)
            $h = [int](256 * $src.Height / $src.Width); $g.DrawImage($src, 0, [int]((256 - $h) / 2), 256, $h)
            $ms = New-Object IO.MemoryStream; $bmp.Save($ms, [Drawing.Imaging.ImageFormat]::Png); $data = $ms.ToArray(); $src.Dispose()
            $o = New-Object IO.MemoryStream; $w = New-Object IO.BinaryWriter($o)
            $w.Write([uint16]0); $w.Write([uint16]1); $w.Write([uint16]1)
            $w.Write([byte]0); $w.Write([byte]0); $w.Write([byte]0); $w.Write([byte]0)
            $w.Write([uint16]1); $w.Write([uint16]32); $w.Write([uint32]$data.Length); $w.Write([uint32]22); $w.Write($data)
            [IO.File]::WriteAllBytes($icon, $o.ToArray())
        } catch {}
    }
    $where = if ($env:GT5_INSTALL_LNKDIR) { $env:GT5_INSTALL_LNKDIR } else { [Environment]::GetFolderPath("Desktop") }
    $lnkPath = Join-Path $where "Gran Turismo 5 (PC).lnk"
    $ws = New-Object -ComObject WScript.Shell
    $l = $ws.CreateShortcut($lnkPath)
    $launcher = Join-Path $base "GT5Launcher.exe"   # settings, play and updates (built with the game)
    if (Test-Path -LiteralPath $launcher) { $l.TargetPath = $launcher; $l.WorkingDirectory = $base; $l.WindowStyle = 1 }
    else { $l.TargetPath = Join-Path $base "GT5\play.bat"; $l.WorkingDirectory = Join-Path $base "GT5"; $l.WindowStyle = 7 }
    $l.Description = "Gran Turismo 5 for PC"
    if (Test-Path -LiteralPath $icon) { $l.IconLocation = "$icon,0" }
    $l.Save()
    return $lnkPath
}

# =====================================================================================================
# The engine: the work, as steps that report only through the functions in this first part.
# =====================================================================================================
$script:Pipe = ($Role -eq "engine")
$script:LogW = $null
$script:CurStep = 0
$script:LastNow = $null; $script:LastHint = $null
$script:LastPct = -2.0; $script:LastPctT = 0; $script:LastDecile = -1
$script:Mounted = $null

# One report line for the window: "@@gt5<TAB>kind<TAB>field...". Anything else it reads is a detail line.
function Send([string]$kind, [string[]]$fields) {
    $clean = @($fields | ForEach-Object { ("$_" -replace "[\t\r\n]+", " ") })
    [Console]::Out.WriteLine("@@gt5`t$kind`t" + ($clean -join "`t"))
}
function Write-LogLine([string]$t) { if ($script:LogW) { try { $script:LogW.WriteLine($t) } catch {} } }
# The running step's detail lines (the last 600), where a stop finds the line that says what went wrong.
$script:Recent = New-Object Collections.Generic.List[string]
function Add-Recent([string]$t) {
    $script:Recent.Add($t)
    if ($script:Recent.Count -gt 600) { $script:Recent.RemoveRange(0, 200) }
}
# A line of detail (the full text: the console, the log, a report).
function Say([string]$t, [string]$c = "Gray") {
    Add-Recent $t
    if ($script:Pipe) {
        if ($t.StartsWith("@@gt5")) { $t = " " + $t }
        [Console]::Out.WriteLine($t)
        return
    }
    if ($c -eq "Gray") {
        if ($t -match '\[ok\]') { $c = "Green" } elseif ($t -match '\[missing\]|Trying (once more|again)') { $c = "Yellow" }
        elseif ($t -match '^(setup|update|get-\w+) stopped|^update: ') { $c = "Red" }
    }
    Write-Host $t -ForegroundColor $c
    Write-LogLine $t
}
# A step starts; $hint says roughly how long it takes.
function Step-Start([int]$n, [string]$hint) {
    $script:CurStep = $n; $script:LastNow = $null; $script:LastPct = -2.0; $script:LastDecile = -1; $script:LastWhat = ""
    $script:Recent.Clear()
    if ($script:Pipe) { Send "step" @("$n", $hint); return }
    Write-Host ""
    Write-Host "[$n/$Total] $($StepTitles[$n - 1])" -ForegroundColor Cyan
    Write-LogLine ""; Write-LogLine "[$n/$Total] $($StepTitles[$n - 1])  ($(Get-Date -Format HH:mm:ss))"
}
# The step ended: "done", or "skip" (nothing to do), with a few words for the list.
function Step-End([string]$state, [string]$text) {
    if ($state -eq "done" -or $state -eq "skip") { Write-StepDone $script:CurStep }
    if ($script:Pipe) { Send "end" @("$script:CurStep", $state, $text); return }
    Say "  $text"
}
# What is happening now, in plain words (and, optionally, how long it takes).
function Set-Now([string]$t, [string]$hint = "") {
    if ($t -eq $script:LastNow -and $hint -eq $script:LastHint) { return }
    $script:LastNow = $t; $script:LastHint = $hint; $script:LastPct = -2.0; $script:LastDecile = -1
    if ($script:Pipe) { Send "now" @($t, $hint); return }
    Say "  $t..."
}
# The line under the bar: what the running part of the step is ("Linking"). The window counts its time beside it.
function Set-What([string]$t) {
    if ($t -eq $script:LastWhat) { return }
    $script:LastWhat = $t; $script:LastPct = -2.0
    if ($script:Pipe) { Send "what" @($t) }
}
# The figure for the bar: 0 to 100, or -1 for none (the bar only moves to show it's alive). $sub: the
# figure in words ("3.1 of 17.2 GB"). $to, $sec: until the next figure the bar goes on towards $to, which should
# take $sec seconds.
function Set-Pct([double]$p, [string]$sub = "", [double]$to = -1, [double]$sec = 0) {
    if ($p -gt 100) { $p = 100 }
    if ($script:Pipe) {
        $p = [math]::Round($p, 1)
        $tick = [Environment]::TickCount
        if ($p -eq $script:LastPct -and $sub -eq $script:LastSub) { return }
        if ($p -ge 0 -and $script:LastPct -ge 0 -and [int]$p -eq [int]$script:LastPct -and ($tick - $script:LastPctT) -lt 250) { return }
        $script:LastPct = $p; $script:LastPctT = $tick; $script:LastSub = $sub
        $inv = [Globalization.CultureInfo]::InvariantCulture
        Send "pct" @($p.ToString($inv), $sub, [math]::Round($to, 1).ToString($inv), [math]::Round($sec).ToString($inv))
        return
    }
    if ($p -lt 0) { return }
    $dec = [int][math]::Floor($p / 10)
    if ($dec -ne $script:LastDecile) { $script:LastDecile = $dec; Say ("  {0,3}%  {1}" -f [int]$p, $sub) "DarkGray" }
}
# A step made of parts, each with a share of the bar as long as it takes: this one goes from $a to $b (0 to 100 of the
# step), should take $sec seconds and is called $what. Set-InPart: how far it is (0 to 1), and the count in words.
$script:PartOf = @{ A = 0.0; B = 100.0; Sec = 60.0 }
function Set-Part([double]$a, [double]$b, [double]$sec, [string]$what) {
    $script:PartOf = @{ A = $a; B = $b; Sec = [math]::Max(1.0, $sec) }
    Set-What $what
    Set-Pct $a "" $b $sec
}
function Set-InPart([double]$q, [string]$sub = "") {
    $o = $script:PartOf; $w = $o.B - $o.A
    if ($w -le 0) { return }
    $p = $o.A + $w * [math]::Max(0.0, [math]::Min(1.0, $q))
    # Only a little ahead of what was counted: the next count may take a while. ($o.Ahead: a long step is due, that much of this part)
    $to = [math]::Min($o.B, $p + [math]::Max(4, $w * [double]$o.Ahead))
    Set-Pct $p $sub $to ($o.Sec * ($to - $p) / $w)
}
# Worth knowing, but not a stop: a retry, a fallback, a warning (with the window: the log only).
function Note([string]$t) {
    if ($script:Pipe) { Send "note" @($t); return }
    Say "  $t" "Yellow"
}
function Exit-Engine([int]$code) {
    if ($script:Mounted) { Dismount-Iso $script:Mounted; $script:Mounted = $null }
    if ($script:LogW) { try { $script:LogW.Dispose() } catch {} }
    exit $code
}
# The install stops: $t says what didn't work, in a few plain words. With it go the step it stopped in, the one line
# of the tools' output that says what went wrong (Get-KeyLine), and what to do about it when that line is a known one
# (Get-FixFor; not when $t already says what to do).
function Stop-Install([string]$t) {
    $lines = $script:Recent.ToArray()
    $key = Get-KeyLine $lines
    $fix = if ($t -match '(?i)\bcheck the\b|\bchoose\b|\bclose\b|\bdecrypt') { "" } else { Get-FixFor $key $lines }
    $step = $script:CurStep
    if ($script:Pipe) { Send "stop" @($t, "$step", $key, $fix) }
    else {
        $where = if ($step -ge 1) { " in step $step of $Total ($($StepTitles[$step - 1]))" } else { "" }
        Write-Host ""
        Write-Host "Stopped$($where): $t" -ForegroundColor Red
        if ($fix) { Write-Host $fix -ForegroundColor Yellow }
        if ($key) { Write-Host $key }
        Write-Host "Log: $LogPath"
        Write-Host "Report: $HelpPage"
        Write-LogLine ""; Write-LogLine "Stopped: $t"
        if ($where) { Write-LogLine "  Step:$where" }
        if ($fix) { Write-LogLine "  What to do: $fix" }
        if ($key) { Write-LogLine "  From the log: $key" }
        Save-InstallLog $script:Base
    }
    Exit-Engine 1
}
# The one line of the step's output that says what went wrong: the last line in a tool's error form (git's "fatal:",
# a compiler's "error C2065:" or "error:", Python's "SomethingError: ..."), else the last line that reads like a
# failure, skipping the lines that only say that something stopped. "" when there is none.
function Get-KeyLine([string[]]$lines) {
    $noise = '(?i)^\s*$|^(setup|update|get-[\w-]+|add_\w+) stopped|^update: |^Stopped|FullyQualifiedErrorId|CategoryInfo|^\s*\+ |^At line|^At [A-Z]:\\|^ninja: build stopped|^FAILED: |^The build stopped|please report|Trying (once more|again)|^\s*[~^]+\s*$|^\s*\|'
    $strong = '(?i)^\s*(fatal|error)\b[^:]{0,40}:|:\s*(fatal )?error\b|\berror [A-Z]{1,3}\d{3,5}\b|\bLNK\d{4}\b|^\s*[\w.]*(Error|Exception)\b: |PS3_UNLOCK_FAIL'
    $weak = '(?i)access is denied|permission denied|no space left|not enough (space|memory)|disk is full|out of memory|cannot find|could not find|not found|not recognized|\bfailed\b|\bcan''t\b|\bcouldn''t\b|\bcannot\b|\bunable to\b'
    foreach ($re in @($strong, $weak)) {
        for ($i = $lines.Count - 1; $i -ge 0; $i--) {
            $l = "$($lines[$i])".Trim()
            if ($l -match $noise) { continue }
            if ($l -match $re) {
                if ($l.Length -gt 220) { $l = $l.Substring(0, 90) + " ... " + $l.Substring($l.Length - 125) }
                return $l
            }
        }
    }
    return ""
}
# Known failures and what to do about them, in plain words: the first entry that matches the key line, else the
# first that matches any line of the step.
$FixTable = @(
    @{ Re = 'no space left|not enough space|disk is full|ERROR_DISK_FULL|WinError 112|0x80070070|There is not enough space'
       Fix = "The drive is full. Free some space." }
    @{ Re = 'inflate: data stream error|inflate returned|pack has bad object|invalid distance too far back|incorrect data check|delta replay|serious inflate inconsistency|came out damaged|isn''t the expected file'
       Fix = "The downloaded files are damaged." }
    @{ Re = 'not a SELF|encrypted disc image'
       Fix = "This copy of the game is encrypted. Decrypt it first." }
    @{ Re = 'dubious ownership'
       Fix = "This folder can't be used. Choose one on an NTFS drive." }
    @{ Re = 'Connection (was )?reset|Recv failure|early EOF|unexpected disconnect|IncompleteRead|the download broke off|closed abruptly'
       Fix = "Connection lost." }
    @{ Re = 'trust anchors|SSL certificate|certificate verify|CRYPT_E_|SEC_E_|unable to get local issuer|schannel'
       Fix = "Can't connect securely to github.com." }
    @{ Re = 'Could not resolve host|Failed to connect|Connection (timed out|refused)|Operation timed out|getaddrinfo|No such host|remote name could not be resolved|Unable to connect|unable to access|couldn''t reach GitHub'
       Fix = "github.com can't be reached." }
    @{ Re = 'contains a virus|potentially unwanted|WinError 225|0x800700E1'
       Fix = "The antivirus blocked a file. Allow the install folder." }
    @{ Re = 'Access is denied|Permission denied|PermissionError|WinError 5\b|being used by another process|WinError 32\b|EBUSY|EACCES|Unlink of file|LNK1104: cannot open file ''[^'']*\.(exe|pdb|dll)'''
       Fix = "Couldn't write a file. Close the game and the launcher." }
    @{ Re = 'MemoryError|out of memory|bad_alloc|not enough memory|\bC1060\b|\bC1076\b|\bC3859\b|paging file|0xC0000017'
       Fix = "Not enough memory. Close other programs." }
    @{ Re = 'filename or extension is too long|path too long|WinError 206|ENAMETOOLONG|exceeds the maximum path'
       Fix = "The path is too long. Use a shorter one." }
    @{ Re = 'kernel32\.lib|user32\.lib|has no Windows SDK|windows\.h.{0,20}not found'
       Fix = "Visual Studio has no Windows SDK. Add it in the Visual Studio Installer." }
    @{ Re = 'portable tools .* missing or unfinished'
       Fix = "The build tools are incomplete. Delete the folder tools\toolchain." }
    @{ Re = 'vcvars64|Visual Studio with .Desktop development with C\+\+. and .C\+\+ Clang tools'
       Fix = "Visual Studio's C++ tools don't start. Repair Visual Studio." }
    @{ Re = 'UnicodeEncodeError|UnicodeDecodeError|codec can''t (en|de)code'
       Fix = "A build tool couldn't read a text." }
    @{ Re = 'too old for the game'
       Fix = "This processor is too old." }
    @{ Re = 'Illegal instruction|0xC000001D'
       Fix = "This processor can't run one of the build tools." }
)
function Get-FixFor([string]$key, [string[]]$lines) {
    if ($key) { foreach ($e in $FixTable) { if ($key -match "(?i)$($e.Re)") { return $e.Fix } } }
    $all = ($lines | Where-Object { $_ }) -join "`n"
    if ($all) { foreach ($e in $FixTable) { if ($all -match "(?i)$($e.Re)") { return $e.Fix } } }
    return ""
}
# A copy of the log in the install's GT5\logs\install.log, where the launcher's "Save report" picks it up: the last
# 2 MB of it (the log next to the installer keeps every run).
function Save-InstallLog([string]$base) {
    if (-not $base -or -not (Test-Path -LiteralPath (Join-Path $base "GT5"))) { return }
    try {
        $dir = Join-Path $base "GT5\logs"
        [void][IO.Directory]::CreateDirectory($dir)
        $in = New-Object IO.FileStream($LogPath, [IO.FileMode]::Open, [IO.FileAccess]::Read, [IO.FileShare]::ReadWrite)
        try {
            $keep = [int][math]::Min($in.Length, 2MB)
            [void]$in.Seek(-$keep, [IO.SeekOrigin]::End)
            $buf = New-Object byte[] $keep; $n = 0
            while ($n -lt $keep) { $r = $in.Read($buf, $n, $keep - $n); if ($r -le 0) { break }; $n += $r }
        } finally { $in.Dispose() }
        $out = [IO.File]::Create((Join-Path $dir "install.log"))
        try { $out.Write($buf, 0, $n) } finally { $out.Dispose() }
    } catch {}
}
function Set-Mounted([string]$iso) {
    $script:Mounted = $iso
    if ($script:Pipe) { if ($iso) { Send "mount" @($iso) } else { Send "unmount" @() } }
}
# The console has no Install button: the same line, and Enter is the acceptance. True when accepted.
function Ask-Licences($parts) {
    Write-Host ""
    Write-Host "  $(Get-LicenceLine $parts)"
    foreach ($p in $parts) { Write-Host "    $($p.Name): $($p.Url)" -ForegroundColor Cyan }
    Write-Host ""
    $a = Read-Host "  Enter: accept and install, no: stop"
    Write-LogLine "$(Get-LicenceLine $parts) Answered '$a'."
    return ("$a".Trim() -notmatch '^(?i)n')
}

# ---- Running programs: their output read line by line, nothing left waiting for an answer ----------------
function Join-Args([string[]]$list) {
    $out = foreach ($s in $list) {
        $s = "$s"
        if ($s -eq "") { '""' }
        elseif ($s -notmatch '[\s"]') { $s }
        else { '"' + (($s -replace '(\\*)"', '$1$1\"') -replace '(\\+)$', '$1$1') + '"' }
    }
    return ($out -join " ")
}
# Runs a program with standard output and errors read as lines (both reach Say unless $OnLine returns
# $true for a line it has turned into progress) and standard input closed, so a question nobody can see
# gets an empty answer instead of waiting forever. $OnTick runs about twice a second. Returns the exit code.
function Invoke-Tool {
    param([string]$Exe, [string[]]$ArgList = @(), [string]$Dir = "", [scriptblock]$OnLine = $null,
          [scriptblock]$OnTick = $null, [switch]$Quiet)
    $itPsi = New-Object Diagnostics.ProcessStartInfo $Exe
    $itPsi.Arguments = Join-Args $ArgList
    if ($Dir) { $itPsi.WorkingDirectory = $Dir }
    $itPsi.UseShellExecute = $false
    $itPsi.RedirectStandardInput = $true; $itPsi.RedirectStandardOutput = $true; $itPsi.RedirectStandardError = $true
    $itPsi.StandardOutputEncoding = $Utf8; $itPsi.StandardErrorEncoding = $Utf8
    try { $itProc = [Diagnostics.Process]::Start($itPsi) }
    catch { Say "  couldn't start $Exe ($($_.Exception.Message))" "Red"; return -1 }
    try { $itProc.StandardInput.Close() } catch {}
    $itReaders = @($itProc.StandardOutput, $itProc.StandardError)
    $itTasks = @($itReaders[0].ReadLineAsync(), $itReaders[1].ReadLineAsync())
    $itOpen = 2; $itTick = [Environment]::TickCount; $itExitT = 0
    while ($itOpen -gt 0) {
        $itGot = $false
        for ($itI = 0; $itI -lt 2; $itI++) {
            $itT = $itTasks[$itI]
            if ($null -eq $itT -or -not $itT.IsCompleted) { continue }
            $itGot = $true
            $itLine = $null
            try { $itLine = $itT.Result } catch {}
            if ($null -eq $itLine) { $itTasks[$itI] = $null; $itOpen--; continue }
            $itTasks[$itI] = $itReaders[$itI].ReadLineAsync()
            $itUsed = $false
            if ($OnLine) { $itUsed = [bool](& $OnLine $itLine | Select-Object -Last 1) }
            if (-not $itUsed -and -not $Quiet -and $itLine.Trim()) { Say $itLine }
        }
        if ($OnTick -and ([Environment]::TickCount - $itTick) -ge 500) { $itTick = [Environment]::TickCount; & $OnTick | Out-Null }
        if (-not $itGot) {
            # A program it started may keep the pipes open after it ended: stop reading 5 s after the exit.
            if ($itProc.HasExited) {
                if ($itExitT -eq 0) { $itExitT = [Environment]::TickCount }
                elseif (([Environment]::TickCount - $itExitT) -gt 5000) { break }
            }
            Start-Sleep -Milliseconds 40
        }
    }
    $itProc.WaitForExit()
    $itCode = $itProc.ExitCode
    $itProc.Dispose()
    return $itCode
}
function Invoke-Ps([string]$script, [string[]]$a = @(), [string]$Dir = "", [scriptblock]$OnLine = $null, [scriptblock]$OnTick = $null) {
    return (Invoke-Tool (Join-Path $PSHOME "powershell.exe") (@("-NoProfile", "-ExecutionPolicy", "Bypass", "-File", $script) + $a) -Dir $Dir -OnLine $OnLine -OnTick $OnTick)
}
# How Get-File below runs curl and says something here (GT5\scripts\fetch_file.ps1 has its own three).
$script:FetchTick = $null
function Invoke-Curl([string[]]$a) {
    $icHttp = @{ V = "" }
    $code = Invoke-Tool "curl.exe" (@("-sS") + $a) -OnTick $script:FetchTick -OnLine { param($l) if ($l -match '^\d{3}$') { $icHttp.V = $l; return $true }; $false }
    return @{ Code = $code; Http = $icHttp.V }
}
function Invoke-WebFile([string]$url, [string]$file) {
    Set-Pct -1
    $ProgressPreference = "SilentlyContinue"
    Invoke-WebRequest -Uri $url -OutFile $file -UseBasicParsing -ErrorAction Stop
}
function Write-Fetch([string]$t) { Say "  $t" }

# ==== Get-File: the same lines in GT5\scripts\fetch_file.ps1 and GT5-Installer.bat (GT5\scripts\tests\test_fetch_file.py compares them)
# $url into $file, which must have the SHA-256 $sha. Returns "ok", "lost" (it didn't come) or the SHA-256 of the wrong
# file that came instead (deleted). What has come stays on disk, also for the next start, and curl goes on from there
# as often as it takes while the file grows. A whole file that is wrong is deleted and fetched once more from the start.
$FetchWaits = @(2, 5, 10, 20, 30, 30, 30)   # seconds before the next try; the later ones after tries that brought nothing
$FetchStall = 20                            # seconds with (nearly) nothing until a connection counts as dropped
function Get-FileSize([string]$f) { try { return [long](New-Object IO.FileInfo($f)).Length } catch { return [long]0 } }
function Get-File([string]$url, [string]$file, [string]$sha) {
    if ((Test-Path -LiteralPath $file) -and (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash -eq $sha) { return "ok" }
    foreach ($round in 1, 2) {
        if (-not (Get-Rest $url $file)) { return "lost" }
        $h = "$((Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash)"
        if ($h -eq $sha) { return "ok" }
        Remove-Item -LiteralPath $file -Force -ErrorAction SilentlyContinue
        if ($round -eq 1) { Write-Fetch "the download is damaged; trying again from the start..." }
    }
    return $h
}
# The rest of $file, or all of it. True when curl or Windows says it is whole.
function Get-Rest([string]$url, [string]$file) {
    $first = Get-FileSize $file; $best = $first; $none = 0; $slow = 0; $from = @("-C", "-"); $ssl = @()
    while (Get-Command curl.exe -ErrorAction SilentlyContinue) {
        # Under 50 KB a second it takes a new connection, which is often quick; after three of those the line itself is slow.
        $least = if ($slow -lt 3) { "50000" } else { "1000" }
        $r = Invoke-Curl (@("-L", "--fail", "--connect-timeout", "30", "--speed-limit", $least, "--speed-time", "$FetchStall", "-w", "%{http_code}") + $from + $ssl + @("-o", $file, $url))
        if ($r.Code -eq 0 -or $r.Http -eq "416") { return (Test-Path -LiteralPath $file) }   # 416: nothing is left to send
        if ($r.Code -eq 33 -and $from) { $from = @(); continue }                             # this server only sends whole files
        if ($r.Code -eq 35 -and -not $ssl) {
            # curl couldn't reach the certificate's revocation server ("CRYPT_E_REVOCATION_OFFLINE", #76: some networks
            # block it). The file is checked against its SHA-256 either way.
            Write-Fetch "trying again without the certificate revocation check (still checked by its SHA-256)..."
            $ssl = @("--ssl-no-revoke"); continue
        }
        # It can't start, can't write the file, or the server says no (not "too busy"): another try changes nothing.
        if ($r.Code -lt 0 -or $r.Code -eq 23 -or ($r.Code -eq 22 -and $r.Http -match '^4' -and $r.Http -notmatch '^4(08|29)$')) { break }
        if ($r.Code -eq 28) { $slow++ }
        $have = Get-FileSize $file
        if ($have -gt $best) { $best = $have; $none = 0 } else { $none++ }
        if ($none -ge $(if ($best -gt $first) { $FetchWaits.Count + 1 } else { 4 })) { break }   # 4: no connection at all
        if ($best -eq $first) { Write-Fetch "the download didn't start; trying again..." }
        elseif ($from) { Write-Fetch "the download broke off at $([math]::Floor($have / 1MB)) MB; trying again, what's done is kept..." }
        else { Write-Fetch "the download broke off at $([math]::Floor($have / 1MB)) MB; trying again from the start..." }
        Start-Sleep -Seconds $FetchWaits[[math]::Max(0, $none - 1)]
    }
    if ($best -gt $first) { return $false }
    # No curl, or nothing came through it: Windows' own download, which also goes through the PC's proxy settings.
    try {
        Invoke-WebFile $url "$file.web"
        Move-Item -LiteralPath "$file.web" -Destination $file -Force -ErrorAction Stop
        return $true
    } catch { Write-Fetch $_.Exception.Message }
    Remove-Item -LiteralPath "$file.web" -Force -ErrorAction SilentlyContinue
    return $false
}
# ==== end of Get-File

# A download with its size shown as it grows. Returns what Get-File does.
function Get-Download([string]$url, [string]$file, [long]$size, [string]$what, [string]$sha) {
    $mb = [math]::Round($size / 1MB)
    Set-Now "Downloading $what$(if ($size -gt 0) { " ($mb MB)" })"
    $gdl = @{ File = $file; Size = $size; Mb = $mb }
    $script:FetchTick = {
        if ($gdl.Size -gt 0) {
            $have = Get-FileSize $gdl.File
            Set-Pct (100.0 * $have / $gdl.Size) ("{0:N0} of {1:N0} MB" -f ($have / 1MB), $gdl.Mb)
        }
    }
    $got = Get-File $url $file $sha
    if ($got -ne "lost") { $script:Recent.Clear() }   # it came: its broken-off tries say nothing about a later stop
    return $got
}
function Get-Text([string]$url) {
    try { return [string](Invoke-WebRequest -Uri $url -UseBasicParsing -TimeoutSec 60 -ErrorAction Stop).Content } catch { return "" }
}

# ---- Tools on the PC -----------------------------------------------------------------------------------
function Update-Path {
    $env:Path = [Environment]::GetEnvironmentVariable("Path", "Machine") + ";" + [Environment]::GetEnvironmentVariable("Path", "User")
    $p = "$env:ProgramFiles\Git\cmd"
    if ((Test-Path $p) -and ($env:Path -notlike "*$p*")) { $env:Path += ";$p" }
}
$VsWhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
function Find-VsClang {
    # Both clang-cl and vcvars64.bat (the build calls it): a copy an uninstall left behind can keep
    # clang-cl alone, and the build then stopped with "The system cannot find the path specified" (#35).
    if (-not (Test-Path $VsWhere)) { return $null }
    foreach ($p in @(& $VsWhere -sort -products * -requires Microsoft.VisualStudio.Component.VC.Llvm.Clang -property installationPath)) {
        if ($p -and (Test-Path (Join-Path $p "VC\Tools\Llvm\x64\bin\clang-cl.exe")) -and
            (Test-Path (Join-Path $p "VC\Auxiliary\Build\vcvars64.bat"))) { return $p }
    }
    return $null
}
function Test-WinSdk {
    # The Windows SDK (kernel32.lib and the other Windows libraries the build links with), shared by every
    # Visual Studio on the PC: one installed without it stopped with "could not open 'kernel32.lib'" (#35).
    foreach ($r in @("${env:ProgramFiles(x86)}\Windows Kits\10\Lib", "$env:ProgramFiles\Windows Kits\10\Lib")) {
        foreach ($d in @(Get-ChildItem -LiteralPath $r -Directory -ErrorAction SilentlyContinue)) {
            if (Test-Path (Join-Path $d.FullName "um\x64\kernel32.lib")) { return $true }
        }
    }
    return $false
}
# The compiler tools without Visual Studio, where GT5\scripts\build.cmd looks for them: the folder
# get-toolchain.ps1 recorded in .gt5\toolchain-path.txt, else "toolchain" next to the install folder.
function Find-Toolchain([string]$base) {
    $cands = @()
    $rec = Join-Path $base ".gt5\toolchain-path.txt"
    if (Test-Path -LiteralPath $rec) { $cands += Read-PathFile $rec }
    $cands += Join-Path $base "tools\toolchain"
    $cands += Join-Path (Split-Path $base -Parent) "toolchain"
    foreach ($c in $cands) { if ($c -and (Test-Path -LiteralPath (Join-Path $c "gt5-toolchain.txt"))) { return $c } }
    return $null
}
# A one-line file get-toolchain.ps1 wrote in its console's code page: UTF-8 when the installer ran it, the PC's own
# console code page when it was run by hand. Read as UTF-8 when it is that, else in that code page.
function Read-PathFile([string]$f) {
    try { $b = [IO.File]::ReadAllBytes($f) } catch { return "" }
    try { return (New-Object Text.UTF8Encoding($false, $true)).GetString($b).Trim([char]0xFEFF, ' ', "`r", "`n", "`t") } catch {}
    try { return [Text.Encoding]::GetEncoding([Globalization.CultureInfo]::CurrentCulture.TextInfo.OEMCodePage).GetString($b).Trim() } catch {}
    return [Console]::OutputEncoding.GetString($b).Trim()
}
# ---- The licence line by the Install button -------------------------------------------------------------
# Parts this install downloads that come under another company's licence, named in one line by the Install
# button with links to their licences: pressing Install accepts them (the console asks once instead).
#   msvc  Microsoft's C++ libraries (and the Windows SDK) in the compiler tools, when those are fetched: no
#         Visual Studio with the Clang tools and a Windows SDK, and no tools fetched before. The link is
#         get-toolchain.ps1's own (Microsoft's link to the Visual Studio 2022 Build Tools licence).
#   dlss  NVIDIA DLSS, which setup.ps1 adds after the build on a PC with an NVIDIA RTX card (the install
#         doesn't have it yet). The tag is the one of $Pin in GT5\scripts\add_dlss.ps1.
$MsLicence   = "https://go.microsoft.com/fwlink/?LinkId=2179911"
$DlssLicence = "https://github.com/NVIDIA/DLSS/blob/v310.9.16/LICENSE.txt"
# An NVIDIA RTX card (DLSS runs on no other): the test add_dlss.ps1 and the launcher make too.
function Test-RtxCard {
    if ($env:GT5_INSTALL_NORTX) { return $false }
    return [bool](@(Get-CimInstance Win32_VideoController -ErrorAction SilentlyContinue) | Where-Object { "$($_.Name)" -match 'NVIDIA' -and "$($_.Name)" -match '\bRTX\b' })
}
# $vsOk: a Visual Studio with the Clang tools and the Windows SDK is on this PC (Find-VsClang + Test-WinSdk);
# $rtx: Test-RtxCard. Both are asked by the caller, once (they take a moment).
function Get-LicenceParts([string]$base, [bool]$vsOk, [bool]$rtx) {
    $parts = @()
    $haveDlss = $base -and (Test-Path -LiteralPath (Join-Path $base "GT5\build\gt5_upscale_dlss.dll"))
    if ($rtx -and -not $haveDlss) { $parts += @{ Id = "dlss"; Name = "NVIDIA DLSS"; Url = $DlssLicence } }
    $haveTc = $base -and (Find-Toolchain $base)
    if (-not $vsOk -and -not $haveTc) { $parts += @{ Id = "msvc"; Name = "Microsoft's C++ libraries"; Url = $MsLicence } }
    return , $parts
}
function Get-LicenceLine($parts) {
    if (-not $parts -or $parts.Count -eq 0) { return "" }
    return "By installing you accept these licences: " + (($parts | ForEach-Object { $_.Name }) -join ", ")
}
# .gt5\installer-licences.txt: one line per part whose licence the player accepted ("dlss <link> <date>").
# setup.ps1 and update.ps1 add NVIDIA DLSS (add_dlss.ps1 -Accept) only when it names dlss.
function Write-LicenceMark([string]$base, $parts) {
    if (-not $parts -or $parts.Count -eq 0) { return }
    $f = Join-Path $base ".gt5\installer-licences.txt"
    New-Item -ItemType Directory -Force (Split-Path $f) | Out-Null
    $keep = @(Get-Content -LiteralPath $f -ErrorAction SilentlyContinue | Where-Object { $l = $_; -not ($parts | Where-Object { $l -match "^$($_.Id)\b" }) })
    $new = @($parts | ForEach-Object { "$($_.Id) $($_.Url) accepted with the installer's Install button $(Get-Date -Format 'yyyy-MM-dd HH:mm')" })
    [IO.File]::WriteAllLines($f, [string[]]($keep + $new))
}
# Git for Windows' MinGit (the official portable build, checked by SHA-256 and signature) into $dir.
# Nothing is installed in Windows; setup.ps1, update.ps1 and the launcher's updates use it from there.
function Install-PortableGit([string]$dir) {
    $work = "$dir.tmp"   # an earlier start's half download stays in it
    Remove-Item -LiteralPath (Join-Path $work "x") -Recurse -Force -ErrorAction SilentlyContinue
    New-Item -ItemType Directory -Force $work | Out-Null
    $zip = Join-Path $work $GitPin.File
    $h = Get-Download $GitPin.Url $zip $GitPin.Size "Git $($GitPin.Version) (MinGit, Git for Windows' portable build)" $GitPin.Sha256
    if ($h -eq "lost") { Stop-Install "Git couldn't be downloaded." }
    if ($h -ne "ok") {
        Remove-Item -LiteralPath $work -Recurse -Force -ErrorAction SilentlyContinue
        Stop-Install "the Git download is damaged (SHA-256 $h)."
    }
    Set-Now "Setting up"; Set-Pct -1
    try {
        Add-Type -AssemblyName System.IO.Compression.FileSystem
        [IO.Compression.ZipFile]::ExtractToDirectory($zip, (Join-Path $work "x"))
    } catch { Remove-Item -LiteralPath $work -Recurse -Force -ErrorAction SilentlyContinue; Stop-Install "Git couldn't be unpacked ($($_.Exception.Message))." }
    $exe = Join-Path $work "x\cmd\git.exe"
    $sig = if (Test-Path -LiteralPath $exe) { Get-AuthenticodeSignature -LiteralPath $exe } else { $null }
    if (-not $sig -or $sig.Status -ne "Valid" -or "$($sig.SignerCertificate.Subject)" -notmatch [regex]::Escape($GitPin.Signer)) {
        Remove-Item -LiteralPath $work -Recurse -Force -ErrorAction SilentlyContinue
        Stop-Install "the Git download isn't signed by its maker."
    }
    Remove-Item -LiteralPath $dir -Recurse -Force -ErrorAction SilentlyContinue
    Move-Item -LiteralPath (Join-Path $work "x") -Destination $dir
    Remove-Item -LiteralPath $work -Recurse -Force -ErrorAction SilentlyContinue
}

# ---- Git progress ("Receiving objects:  45% (...)") into the bar -------------------------------------------
function Read-GitProgress([string]$l) {
    $final = $l -match 'done\.?\s*$'
    if ($l -match '^(remote: )?(Enumerating|Counting|Compressing) objects:') { Set-Pct -1 "GitHub is preparing it"; return (-not $final) }
    if ($l -match '^Receiving objects:\s+(\d+)%(?:.*?,\s*([\d.]+ [KMG]iB))?') {
        $sub = if ($Matches[2]) { "$($Matches[2])" } else { "" }
        Set-Pct (0.9 * [int]$Matches[1]) $sub; return (-not $final)
    }
    if ($l -match '^Resolving deltas:\s+(\d+)%') { Set-Pct (90 + 0.1 * [int]$Matches[1]) "checking it"; return (-not $final) }
    if ($l -match '^Updating files:\s+(\d+)%') { Set-Pct ([int]$Matches[1]) "unpacking"; return (-not $final) }
    if ($l -match '^ \* \[new (tag|branch)\]') { return $true }   # one line per version: only noise here
    return $false
}
# Git checks what it downloads as it unpacks it. These are its words for data that arrived whole but came out wrong
# on this PC (a processor calculating wrongly, pc-check.ps1), as against a lost connection.
function Test-DamagedDownload([string[]]$lines) {
    $t = ($lines | Where-Object { $_ }) -join "`n"
    if ($t -match '(?i)inflate: data stream error|inflate returned|invalid distance too far back|incorrect data check|incorrect header check|pack has bad object|is corrupt|hash mismatch|delta replay|serious inflate inconsistency|unknown object type') { return $true }
    return ($t -match '(?i)index-pack failed|invalid index-pack output' -and $t -notmatch '(?i)early EOF|unexpected disconnect|Could not resolve host|Failed to connect|timed out|Connection (was )?(reset|refused)|SSL|schannel|RPC failed|remote end hung up|unable to access|HTTP [45][0-9][0-9]')
}
# Started from a test build's download (GitHub's "Source code (zip)" of it unpacks to gt5-recomp-test-build-<N>): the
# player wants that, not the release this installs otherwise. The newest test build then, as update.ps1 -Test gives it.
$script:FromTest = "$env:GT5_INSTALLER" -match '[\\/][^\\/]*test-build-\d+[^\\/]*[\\/]'
# A new install's folder goes to the test build, when there is one made from the newest release; else it stays as it is.
function Use-TestBuild([string]$base) {
    $git = $script:GitExe
    $n = "$(& $git -C $base tag --points-at refs/remotes/origin/test --list 'test-build-*' 2>$null | Select-Object -First 1)".Trim()
    $new = "$(& $git -C $base tag --list 'v*' --sort=-v:refname 2>$null | Select-Object -First 1)".Trim()
    if (-not $n -or -not $new) { return }
    if ((Invoke-Tool $git @("-C", $base, "merge-base", "--is-ancestor", "$new^{commit}", "refs/remotes/origin/test") -Quiet) -ne 0) {
        Say "  No test build is newer than $new, so this is the release."; return
    }
    if ((Invoke-Tool $git @("-C", $base, "checkout", "--quiet", "-f", "--detach", "refs/tags/$n") -Quiet) -eq 0) {
        Say "  $($n -replace '^test-build-', 'Test build '), as this download is a test build's. The launcher's Update button goes to the release."
    }
}
# A new install: the code from GitHub into the folder. Not "git clone", which wants an empty folder: the
# folder can already hold tools\git (the Git this uses) or a download a stop cut short, and these steps
# carry on from either.
function Get-Code([string]$base) {
    $git = $script:GitExe
    Remove-GitLocks $base
    if (-not (Test-Path -LiteralPath (Join-Path $base ".git"))) {
        if ((Invoke-Tool $git @("-C", $base, "init", "--quiet")) -ne 0) { Stop-Install "Git doesn't work in $base." }
    }
    Get-History @("-C", $base)
    Set-Now "Unpacking the code"; Set-Pct -1
    $code = Invoke-Tool $git @("-C", $base, "checkout", "--progress", "-f", "-B", "main", "--track", "origin/main") -OnLine { param($l) Read-GitProgress $l }
    [void](Invoke-Tool $git @("-C", $base, "remote", "set-head", "origin", "main") -Quiet)
    if ($code -ne 0 -or -not (Test-Path -LiteralPath (Join-Path $base "setup.ps1"))) { Stop-Install "the download couldn't be unpacked." }
    Use-UpdateChannel $base
    if ($script:FromTest) { Use-TestBuild $base }
}
# The versions and their code from GitHub into the git folder that $at names (-C <folder>, or --git-dir=<folder>).
function Get-History([string[]]$at) {
    $git = $script:GitExe
    if ((Invoke-Tool $git ($at + @("remote", "add", "origin", $RepoUrl)) -Quiet) -ne 0) {
        [void](Invoke-Tool $git ($at + @("remote", "set-url", "origin", $RepoUrl)) -Quiet)
    }
    Set-Now "Downloading the code"
    $seen = New-Object Collections.Generic.List[string]
    $code = Invoke-Tool $git ($at + @("fetch", "--progress", "--tags", "origin")) -OnLine { param($l) $seen.Add($l); Read-GitProgress $l }
    if ($code -ne 0 -and (Test-DamagedDownload $seen.ToArray())) {
        # Git found what arrived damaged: this PC calculating wrongly, not the connection. The processor check needs
        # the Python that comes with this code (step 3), so here only a second try.
        Note "Download damaged. Trying again."
        $seen.Clear()
        $code = Invoke-Tool $git ($at + @("fetch", "--progress", "--tags", "origin")) -OnLine { param($l) $seen.Add($l); Read-GitProgress $l }
        if ($code -ne 0 -and (Test-DamagedDownload $seen.ToArray())) {
            Stop-Install "the download was damaged twice."
        }
    }
    if ($code -ne 0) {
        # A Git whose own certificate file is damaged or missing ("error adding trust anchors from file",
        # #46) still reaches GitHub through Windows' certificate store. The setting stays in this install's
        # repository, so updates use it too; it is taken out again if that doesn't help either.
        Say "  Trying again with Windows' certificate store (http.sslBackend=schannel)."
        [void](Invoke-Tool $git ($at + @("config", "http.sslBackend", "schannel")) -Quiet)
        $code = Invoke-Tool $git ($at + @("fetch", "--progress", "--tags", "origin")) -OnLine { param($l) Read-GitProgress $l }
        if ($code -ne 0) { [void](Invoke-Tool $git ($at + @("config", "--unset", "http.sslBackend")) -Quiet) }
    }
    if ($code -ne 0) { Stop-Install "the download failed. Try again when the internet connection works." }
}
# An install copied in Explorer lacks git's folder (.git): it is hidden, and a copy leaves hidden folders out. It is fetched again
# for the files that are here, which stay as they are: the commit of the version the folder says it is, the one with the fewest files
# that differ. The folder is then updated like any other. A ZIP from GitHub names no version and stays what it is. The same as
# Restore-GitData in update.ps1, for a folder whose update.ps1 is older than that.
function Restore-Code([string]$base) {
    $git = $script:GitExe; $state = Join-Path $base ".gt5"; $names = @()
    foreach ($f in "version.txt", "switch-pending.txt", "built.txt") {
        try { $l = @([IO.File]::ReadAllLines((Join-Path $state $f))) } catch { continue }
        $n = if ($f -eq "built.txt") { "$($l | Where-Object { $_ -match '^commit ' } | Select-Object -First 1)" -replace '^commit\s+', '' } elseif ($l) { $l[0].Trim() } else { "" }
        if ($n -match '^(v\d\S*|test-build-\S+)$') { $names += "refs/tags/$n" }
        elseif ($n -match '^test build (\S+)$') { $names += "refs/tags/test-build-$($Matches[1])" }
        elseif ($n -match '^development build (?:(\S+)-\d+-g)?([0-9a-f]{7,40})$') { $names += $Matches[2]; if ($Matches[1]) { $names += "refs/tags/$($Matches[1])" } }
        elseif ($n -match '^[0-9a-f]{40}$') { $names += $n }
    }
    if (-not $names) { return }
    $new = Join-Path $state "git-again"; $g = "--git-dir=$(Join-Path $new '.git')"; $at = @($g, "--work-tree=$base", "-C", $base)
    Remove-Item -LiteralPath $new -Recurse -Force -ErrorAction SilentlyContinue
    if ((Invoke-Tool $git @("init", "--quiet", $new)) -ne 0) { Stop-Install "Git doesn't work in $base." }
    [void](Invoke-Tool $git @($g, "config", "core.autocrlf", "false") -Quiet)
    Get-History @($g)
    $best = ""; $least = -1
    foreach ($n in $names) {
        $c = "$(& $git $g rev-parse -q --verify "$n^{commit}" 2>$null)".Trim()
        if (-not $c -and $n -match '^[0-9a-f]{40}$' -and (Invoke-Tool $git @($g, "fetch", "--quiet", "origin", $n) -Quiet) -eq 0) { $c = $n }
        if (-not $c -or $c -eq $best -or (Invoke-Tool $git ($at + @("read-tree", $c)) -Quiet) -ne 0) { continue }
        [void](Invoke-Tool $git ($at + @("update-index", "-q", "--refresh")) -Quiet)
        $k = @(& $git @at diff-files --name-only 2>$null).Count
        if ($least -lt 0 -or $k -lt $least) { $best = $c; $least = $k }
    }
    if ($best) {
        foreach ($a in @("update-ref", "--no-deref", "HEAD", $best), @("branch", "--quiet", "--track", "main", "origin/main"), @("remote", "set-head", "origin", "main"),
                       @("read-tree", $best), @("checkout-index", "--all", "--quiet"), @("update-index", "-q", "--refresh")) { [void](Invoke-Tool $git ($at + $a) -Quiet) }
        try { [IO.Directory]::Move((Join-Path $new ".git"), (Join-Path $base ".git")); Say "  Git's hidden folder was missing (a copied install) and is here again." } catch { Say "  $($_.Exception.Message)" }
    }
    Remove-Item -LiteralPath $new -Recurse -Force -ErrorAction SilentlyContinue
}
# The update channel of a new install: channels.json in the code just fetched names the release each channel gives
# and, as "fresh", the one a new install follows (GitHub's Latest release is that one too). The folder goes to that
# release and .gt5\channel.txt keeps the choice, so updates stay on it; update.ps1 -Channel changes it. A
# folder that already has a choice (an install that stopped part way) keeps it. Without the file, or when the
# channel names no release, the newest code, as before.
function Use-UpdateChannel([string]$base) {
    $names = @("stable", "weekly", "test")
    $chFile = Join-Path $base ".gt5\channel.txt"
    $cj = Join-Path $base "channels.json"
    if (-not (Test-Path -LiteralPath $cj)) { return }
    $ch = $null
    try { $ch = [IO.File]::ReadAllText($cj) | ConvertFrom-Json } catch { return }
    if (-not $ch -or -not $ch.channels) { return }
    $want = ""
    if (Test-Path -LiteralPath $chFile) { $want = "$(Get-Content -LiteralPath $chFile -TotalCount 1)".Trim().ToLowerInvariant() }
    $had = $names -contains $want
    if (-not $had) { $want = "$($ch.fresh)".Trim().ToLowerInvariant() }
    if ($names -notcontains $want) { return }
    $tag = ""
    foreach ($n in $names[$names.IndexOf($want)..2]) { $tag = "$($ch.channels.$n.tag)".Trim(); if ($tag) { break } }
    if ($tag) {
        $code = Invoke-Tool $script:GitExe @("-C", $base, "checkout", "--quiet", "-f", "--detach", "refs/tags/$tag") -Quiet
        if ($code -ne 0) { Say "  Update channel: $tag isn't there, so this is the newest code instead."; return }
    }
    if (-not $had) {
        try {
            New-Item -ItemType Directory -Force (Join-Path $base ".gt5") | Out-Null
            Set-Content -LiteralPath $chFile -Value $want -Encoding ascii
        } catch { }
    }
    Say "  Update channel: $want$(if ($tag) { " ($tag)" })"
}

# =====================================================================================================
# Unlocking the game's executable. EBOOT.BIN is locked with Sony's keys, which this project never
# publishes: GT5\scripts\ps3_unlock.py (on the port's own Python) reads them out of a public text file
# (RPCS3's source on GitHub, at a pinned commit, checked by SHA-256). No other program is used.
#   Unlock-Eboot <EBOOT.BIN> <EBOOT.elf>   writes the unlocked executable; $true when it is there and
#   checked. It stops the install (Stop-Install) with the reason when the file or the download is the
#   problem. It reports through Set-Now / Set-Pct / Say / Note only.
# =====================================================================================================
$script:Base = $null; $script:Tools = $null

# ps3_unlock.py: @{ Code; Line } (Code 99: not in this copy)
function Invoke-Ps3Unlock([string[]]$a, [string]$now, [string]$hint, [scriptblock]$tick = $null) {
    $u = @{ Code = 0; Line = "" }
    $py = Join-Path $script:Tools "python\python.exe"
    $tool = Join-Path $script:Base "GT5\scripts\ps3_unlock.py"
    if (-not (Test-Path -LiteralPath $py) -or -not (Test-Path -LiteralPath $tool)) { $u.Code = 99; return $u }
    Set-Now $now $hint
    # -X utf8: its output in UTF-8, as this reads it (-I leaves out PYTHONIOENCODING; without it a name outside the
    # PC's code page in a path it prints would stop it).
    $u.Code = Invoke-Tool $py (@("-I", "-X", "utf8", $tool) + $a + @("--keys-dir", (Join-Path $script:Tools "ps3_keys"))) -OnLine {
        param($l)
        if ($l -match '^PS3_UNLOCK_FAIL\s+\d+\s+\w+:\s*(.*)$') { $u.Line = $Matches[1].Trim() }
        $false
    } -OnTick $tick
    return $u
}

function Unlock-Eboot([string]$bin, [string]$elf) {
    $u = Invoke-Ps3Unlock @("eboot", $bin, $elf) "Unlocking EBOOT.BIN" "A few seconds."
    if ($u.Code -eq 0 -and (Test-ElfFile $elf)) { return $true }
    if ($u.Code -eq 3) { Stop-Install "the game couldn't be unlocked ($($u.Line))." }
    if ($u.Code -eq 2) { Stop-Install "a download failed ($($u.Line)). Try again." }
    if ($u.Code -eq 99) { Stop-Install "the unlock tool is missing." }
    Say "  Unlocking EBOOT.BIN didn't work ($(if ($u.Line) { $u.Line } else { "code $($u.Code)" }))."
    return $false
}
function Test-ElfFile([string]$f) {
    if (-not (Test-Path -LiteralPath $f)) { return $false }
    try { $s = [IO.File]::OpenRead($f); $b = New-Object byte[] 4; [void]$s.Read($b, 0, 4); $s.Close() } catch { return $false }
    return ($b[0] -eq 0x7F -and $b[1] -eq 0x45 -and $b[2] -eq 0x4C -and $b[3] -eq 0x46)
}

# ---- What setup.ps1 prints, as progress ------------------------------------------------------------------
# The parts of steps 6 and 7 and how long each takes, in seconds on the PC they were measured on (8 fast cores): their
# shares of the bar. A count of files or functions alone says little: most files take a second to compile, the game's
# own code up to a minute each, and those come last.
function New-SetupState {
    $W = @{ version_addrs = 1; ppu_loader = 8; find_functions = 36; filter = 1; mods = 1; ppu_lifter = 120; setjmp_patch = 13
            spu_programs = 13; spu_jobs_find = 4; spu_jobs = 30; gen_hle_nids = 2; lift_stamp = 1 }
    $sum = 0.0; foreach ($v in $W.Values) { $sum += $v }
    return @{ Msg = ""; Missing = @(); Phase = ""; Gen = $false; End7 = $false; Lost = @(); W = $W; Sum = $sum; Gen0 = 8.0
              GenHint = "About 10 minutes."; BuildHint = "20 to 50 minutes the first time."
              Lift = 600.0; Build = 1800.0; Finish = 120.0; Ahead = 0.0; Part = ""; Adding = $false; Built = $false; InBuild = $false
              Order = @("version_addrs", "ppu_loader", "find_functions", "filter", "mods", "ppu_lifter", "setjmp_patch", "spu_programs", "spu_jobs_find", "spu_jobs", "gen_hle_nids", "lift_stamp") }
}
# Where the parts of the build step begin, 0 to 100: Vulkan, preparing, compiling, linking (inside GT5_BUILD's figure),
# the launcher, FSR, DLSS (or XeSS), the shaders.
function Get-BuildMarks($sp) {
    $v = 0.8 * $sp.Finish; $c = [math]::Min(20.0, 0.1 * $sp.Build); $all = ($v + $sp.Build + $sp.Finish) / 100
    $e = ($v + $sp.Build) / $all; $f = 100 - $e
    return @{ V = $v / $all; C = ($v + $c) / $all; E = $e; L = $e + 0.15 * $f; F = $e + 0.55 * $f; D = $e + 0.92 * $f; VSec = $v; CSec = $c }
}
function Format-Count($n, $m) { return [string]::Format([Globalization.CultureInfo]::InvariantCulture, "{0:N0} of {1:N0}", [double]$n, [double]$m) }
# One line of it. True: it doesn't go to the log.
function Read-SetupLine($sp, [string]$l) {
    $t = $l.Trim()
    if ($t -match '^\[missing\]\s+(.*)$') { $sp.Missing += $Matches[1] }
    elseif ($t -match '^setup stopped: (.*)$') { $sp.Msg = $Matches[1] }
    elseif ($t -match '^downloading FFmpeg') { $sp.FfAt = $script:Recent.Count; Set-Now "Downloading the video player (75 MB)"; Set-Part 3 $sp.Gen0 40 "Downloading the video player" }
    # An optional part that didn't come: the install goes on, the log says what is missing, and the next update gets it.
    elseif ($t -match '^\[(ok|note)\]\s+FFmpeg') {
        if ($Matches[1] -eq "note") { $sp.Lost += "The game's movies need the next update." }
        # What its download said has nothing to do with a later stop.
        if ($null -ne $sp.FfAt -and $script:Recent.Count -gt $sp.FfAt) { $script:Recent.RemoveRange($sp.FfAt, $script:Recent.Count - $sp.FfAt) }
    }
    # setup.ps1's estimate for this PC (GT5\scripts\update_estimate.py): "GT5_ESTIMATE total convert build finish",
    # seconds. The two steps' hints say it instead of the general figures.
    elseif ($t -match '^GT5_ESTIMATE \d+ (\d+) (\d+) (\d+)$') {
        $x = [int]$Matches[1]; $y = [int]$Matches[2]; $z = [int]$Matches[3]
        if ($x -gt 0) { $sp.Lift = [double]$x }
        if ($y -gt 0) { $sp.Build = [double]$y }
        $sp.Finish = [math]::Max(20.0, [double]$z)
        $sp.GenHint = Get-AboutHint $x "About 10 minutes."
        $sp.BuildHint = Get-AboutHint ($y + $z) "20 to 50 minutes the first time."
        # The bar's shares by it from here on, not only when a step begins (nothing to convert: this step is its checks).
        if ($script:Pipe) { Send "share" @("6", "$([math]::Max(60, $x))"); Send "share" @("7", "$([math]::Max(20, $y + $z))") }
        return $true
    }
    elseif ($t -match '^Generating the game code \(') { $sp.Gen = $true; Set-Now "Converting the game" $sp.GenHint; Set-Part $sp.Gen0 $sp.Gen0 1 "Reading the game's code" }
    elseif ($t -match '^Generating the game code stopped') {
        Say "  The code generation stopped; it is being run once more from the start."
        Set-Now "Converting the game" $sp.GenHint; Set-Part $sp.Gen0 $sp.Gen0 1 "Reading the game's code"
    }
    elseif ($sp.Gen -and $t -match '^== (\w+)$' -and $sp.W.ContainsKey($Matches[1])) {
        $sp.Phase = $Matches[1]; $done = 0.0
        foreach ($k in $sp.Order) { if ($k -eq $sp.Phase) { break }; $done += $sp.W[$k] }
        $u = (100 - $sp.Gen0) / $sp.Sum; $sp.At = $sp.Gen0 + $u * $done; $sp.Wide = $u * $sp.W[$sp.Phase]; $sp.Secs = $sp.Lift * $sp.W[$sp.Phase] / $sp.Sum
        # The lifter: it reads for a third of its time before its first count.
        if ($sp.Phase -eq "ppu_lifter") { Set-Part $sp.At ($sp.At + 0.36 * $sp.Wide) (0.36 * $sp.Secs) "Reading the game's code" }
        else { Set-Part $sp.At ($sp.At + $sp.Wide) $sp.Secs $(if ($sp.Phase -like "spu_*") { "Physics and sound" } elseif ($sp.Phase -eq "setjmp_patch") { "Writing the code" } elseif ($done -gt 100) { "Checking" } else { "Reading the game's code" }) }
    }
    elseif ($sp.Phase -eq "ppu_lifter" -and $t -match 'lifted (\d+)/(\d+) functions') {
        $n = [double]$Matches[1]; $m = [double]$Matches[2]
        if ($sp.Count -ne "lift") { $sp.Count = "lift"; Set-Part ($sp.At + 0.36 * $sp.Wide) ($sp.At + 0.51 * $sp.Wide) (0.15 * $sp.Secs) "Functions" }
        Set-InPart ($n / $m) (Format-Count $n $m)
        # All of them: now it follows the jumps between them, which it doesn't count.
        if ($n -ge $m) { Set-Part ($sp.At + 0.51 * $sp.Wide) ($sp.At + 0.9 * $sp.Wide) (0.39 * $sp.Secs) "Joining the functions" }
        return $true
    }
    elseif ($sp.Phase -eq "ppu_lifter" -and $t -match 'emitting (\d+)/(\d+) functions') {
        $n = [double]$Matches[1]; $m = [double]$Matches[2]
        if ($sp.Count -ne "emit") { $sp.Count = "emit"; Set-Part ($sp.At + 0.9 * $sp.Wide) ($sp.At + $sp.Wide) (0.1 * $sp.Secs) "Writing the code" }
        Set-InPart ($n / $m)
    }
    elseif ($t -match '^The game code is already generated and current') { $sp.End7 = $true; Step-End "skip" "Done" }
    elseif ($t -match '^Building gt5\.exe') {
        if (-not $sp.End7) { $sp.End7 = $true; Step-End "done" "Done" }
        Step-Start 7 $sp.BuildHint
        Set-Now "Building the game" $sp.BuildHint
        $sp.InBuild = $true; $sp.Mk = Get-BuildMarks $sp
        Set-Part 0 0 1 "Preparing"
    }
    # build.cmd: first CMake looks at the PC and the files.
    elseif ($sp.InBuild -and -not $sp.Built -and $t -match '^Building with the (Visual Studio|portable)') { Set-Part $sp.Mk.V $sp.Mk.C $sp.Mk.CSec "Preparing" }
    # One long step of the build, which says nothing until it is done: how much of it that is, in percent.
    elseif ($t -match '^GT5_BUILD_AHEAD (\d+(?:\.\d+)?)$') { $sp.Ahead = [double]::Parse($Matches[1], [Globalization.CultureInfo]::InvariantCulture) / 100; return $true }
    # The build by the time its files take (GT5\scripts\build_run.ps1): "GT5_BUILD <percent> compile|link".
    elseif ($t -match '^GT5_BUILD (\d+(?:\.\d+)?) (\w+)$') {
        $q = [double]::Parse($Matches[1], [Globalization.CultureInfo]::InvariantCulture) / 100; $sp.Timed = $true
        if (-not $sp.InBuild) { return $true }
        if ($Matches[2] -eq "link") { $at = $sp.Mk.C + ($sp.Mk.E - $sp.Mk.C) * $q; Set-Part $at $sp.Mk.E ($sp.Build * (1 - $q)) "Linking" }
        else {
            if ($script:LastWhat -ne "Compiling") { Set-Part $sp.Mk.C $sp.Mk.E $sp.Build "Compiling" }
            $script:PartOf.Ahead = $sp.Ahead
            Set-InPart $q $sp.Files
        }
        return $true
    }
    elseif ($sp.InBuild -and $t -match '^\[(\d+)/(\d+)\] (.*)$') {
        $n = [int]$Matches[1]; $m = [int]$Matches[2]
        if ($Matches[3] -like "Re-*") { return $false }
        $sp.Files = Format-Count $n $m
        if ($Matches[3] -like "Preparing the game code*") { $sp.Ahead = 0.0 }
        # (Linking is the last step whatever its count: ninja's total can have a few that never come, "[260/263]".)
        if ($Matches[3] -like "Linking *gt5.exe") { $sp.Built = $true; Set-Part $sp.Mk.E $sp.Mk.L (0.15 * $sp.Finish) "Launcher" }
        elseif (-not $sp.Timed) {      # scripts of an older version: the count of files is all there is
            if ($script:LastWhat -ne "Compiling") { Set-Part $sp.Mk.C $sp.Mk.E $sp.Build "Compiling" }
            Set-InPart (0.9 * $n / [math]::Max(1, $m)) $sp.Files
        }
    }
    elseif ($t -match '^The build stopped\. Trying again with (\d+)') {
        Say "  The compiler stopped on a file (it happens on busy PCs): carrying on with $($Matches[1]) jobs at a time."
        Set-Now "Building the game"; $sp.Files = ""; $sp.Ahead = 0.0
    }
    elseif ($sp.InBuild -and $t -match 'checking the processors first') { Set-What "Checking this PC" }
    elseif ($t -match '^The build stopped\. Building once more') { $sp.Built = $false; Set-Now "Building the game" }
    elseif ($t -match '^launcher: built') { Set-Now "Finishing up"; if ($sp.InBuild) { Set-Part $sp.Mk.L $sp.Mk.F (0.4 * $sp.Finish) "Finishing" } }
    elseif ($sp.InBuild -and $t -match '^GT5_SHADERS (\d+) (\d+)$') {
        if ($script:LastWhat -ne "Preparing shaders") { Set-Now "Finishing up"; Set-Part $sp.Mk.D 100 (0.08 * $sp.Finish) "Preparing shaders" }
        Set-InPart ([double]$Matches[1] / [math]::Max(1, [double]$Matches[2])) (Format-Count $Matches[1] $Matches[2])
        return $true
    }
    elseif ($t -match '^GT5_ADD (\w+) (\S+) ?(.*)$') {
        # The parts setup.ps1 adds (Vulkan before the build, AMD FSR 3 and NVIDIA DLSS after it): their
        # progress lines (GT5\scripts\addon_common.ps1), each inside its own share of the step.
        $ph = $Matches[1]; $pc = $Matches[2]; $wd = $Matches[3]
        if ($ph -eq "start") {
            $sp.Part = $wd; Set-Now "Adding $wd" $script:LastHint
            if ($sp.InBuild) {
                if ($wd -match 'Vulkan') { Set-Part 0 $sp.Mk.V $sp.Mk.VSec "Adding $wd" }
                elseif ($wd -match 'FSR') { Set-Part $sp.Mk.L $sp.Mk.F (0.4 * $sp.Finish) "Adding $wd" }
                else { Set-Part $sp.Mk.F $sp.Mk.D (0.37 * $sp.Finish) "Adding $wd" }
            }
        }
        elseif ($ph -eq "done" -or $ph -eq "skip" -or $ph -eq "fail") {
            Say "  $($sp.Part): $(if ($ph -eq 'done') { 'ready' } else { "not added ($wd)" })"
        }
        elseif ($sp.InBuild -and $pc -match '^\d+$') { Set-InPart ([double]$pc / 100) }
        return $true
    }
    return $false
}

# =====================================================================================================
# The install itself
# =====================================================================================================
function Invoke-Install {
    $pickGame = "$env:GT5_INSTALL_GAME".Trim('"', ' ')
    # Before anything long: a PC that can't run the game is told so (the window has already said it and offered no
    # Install; this is the console's way, and a safety net).
    $pcProblem = Get-PcProblem
    $vsClang = if ($env:GT5_INSTALL_NOVS) { $null } else { Find-VsClang }
    $useVs = [bool]($vsClang -and (Test-WinSdk))
    $game = Get-GameInfo $pickGame
    # The checks before anything is downloaded or changed (the window has made them too, and offered no Install
    # while one failed: this is the console's way, and a safety net).
    $dest = Get-DestState "$env:GT5_INSTALL_DEST".Trim('"', ' ') $(if ($game.Ok -and $game.GB) { [double]$game.GB } else { 0 }) (-not $useVs)
    $pf = Get-Preflight $dest
    Say "This PC: $(@(@($script:PcFacts) + @($script:PfFacts) | Where-Object { $_ }) -join ', ')"
    if ($pcProblem) { Stop-Install $pcProblem }
    if (-not $dest.Ok) { Stop-Install $dest.Text }
    if ($pf) { Stop-Install $pf }
    Say "  Space: $($dest.Free) GB free on the install folder's drive, about $($dest.Need) GB needed."
    $base = $dest.Full; $gt5 = Join-Path $base "GT5"; $tools = Join-Path $base "tools"
    $script:Base = $base; $script:Tools = $tools
    try {
        New-Item -Path $RegKey -Force | Out-Null
        Set-ItemProperty -Path $RegKey -Name Dest -Value $base
        if ($pickGame) { Set-ItemProperty -Path $RegKey -Name Game -Value $pickGame }
    } catch {}
    Say "Installing to $base"
    if ($game.Text) { Say "Game: $($game.Text)" }
    # The parts the Install button's line named (the window passes them), else, in the console, the same line
    # and one question.
    $accepted = @()
    if ($env:GT5_INSTALL_ACCEPTED) { $accepted = @("$env:GT5_INSTALL_ACCEPTED" -split '[,\s]+' | Where-Object { $_ -and $_ -ne "none" }) }
    elseif (-not $script:Pipe) {
        $parts = Get-LicenceParts $base $useVs (Test-RtxCard)
        if ($parts.Count -gt 0) {
            if (-not (Ask-Licences $parts)) { Stop-Install "licences not accepted. Nothing was installed." }
            $accepted = @($parts | ForEach-Object { $_.Id })
        }
    }
    if (-not $dest.Existing) {
        New-Item -ItemType Directory -Force $base | Out-Null
        if (-not $dest.Resume) { Clear-Mark $base "steps" }
        Set-Mark $base "started"
    }
    # A re-run of an install that stopped: how far it got.
    $resumeText = Get-ResumeText $base
    if ($resumeText) {
        if ($script:Pipe) { Send "resume" @($resumeText) }
        Say $resumeText "Cyan"
    }
    $tmpWhy = Use-InstallTemp $base
    if ($tmpWhy) { Say "  Temporary files go in the install folder's .gt5\tmp this time: the PC's own temporary folder won't do ($tmpWhy)." }
    $acceptedParts = @(@(@{ Id = "dlss"; Url = $DlssLicence }, @{ Id = "msvc"; Url = $MsLicence }) | Where-Object { $accepted -contains $_.Id })
    Write-LicenceMark $base $acceptedParts
    foreach ($p in $acceptedParts) { Say "  Licence accepted with the Install button: $($p.Id) ($($p.Url))" }
    # On a drive that doesn't record who owns a file (exFAT, FAT32, many USB and network drives) git refuses
    # to work in the install folder ("detected dubious ownership", #41). Trust it for the git this installer
    # and the scripts it starts run, through git's environment config; the player's git settings stay as they are.
    if ($env:GT5_GIT_SAFE -ne "1") {
        $gn = 0; if ("$env:GIT_CONFIG_COUNT" -match '^\d+$') { $gn = [int]$env:GIT_CONFIG_COUNT }
        Set-Item "env:GIT_CONFIG_KEY_$gn" "safe.directory"; Set-Item "env:GIT_CONFIG_VALUE_$gn" "*"
        $env:GIT_CONFIG_COUNT = "$($gn + 1)"; $env:GT5_GIT_SAFE = "1"
    }
    # Nothing may wait for an answer nobody can see: git never asks for a password, opens a sign-in window, or
    # asks "Unlink of file ... failed. Should I try again? (y/n)" (Git for Windows does, when a virus scanner
    # holds a file; GIT_ASK_YESNO names a program that answers no). Its automatic upkeep after a download
    # (maintenance, gc) waits for the next update instead: it ran on in the background, holding the output.
    $env:GIT_TERMINAL_PROMPT = "0"; $env:GCM_INTERACTIVE = "never"; $env:GIT_ASK_YESNO = "false"
    if ($env:GT5_GIT_QUIET -ne "1") {
        $gn = 0; if ("$env:GIT_CONFIG_COUNT" -match '^\d+$') { $gn = [int]$env:GIT_CONFIG_COUNT }
        Set-Item "env:GIT_CONFIG_KEY_$gn" "maintenance.auto"; Set-Item "env:GIT_CONFIG_VALUE_$gn" "false"
        Set-Item "env:GIT_CONFIG_KEY_$($gn + 1)" "gc.auto"; Set-Item "env:GIT_CONFIG_VALUE_$($gn + 1)" "0"
        $env:GIT_CONFIG_COUNT = "$($gn + 2)"; $env:GT5_GIT_QUIET = "1"
    }
    # Python's progress lines (the code generation) arrive as they are printed, not in blocks, and in UTF-8, as this
    # and the PowerShell scripts it starts read them (this console's code page is UTF-8: Invoke-Engine). In the PC's
    # own code page, a character outside it (a folder name in Japanese on a Western Windows, the dash of #66 on a
    # Japanese one) stopped the tool that printed it.
    $env:PYTHONUNBUFFERED = "1"
    $env:PYTHONIOENCODING = "utf-8"
    # Another Python's settings (Anaconda, QGIS and others set these for everyone) would make the port's own Python
    # load that one's libraries.
    Remove-Item Env:PYTHONHOME, Env:PYTHONPATH -ErrorAction SilentlyContinue

    # ---- 1. This PC ----------------------------------------------------------------------------------
    Step-Start 1 "A few seconds."
    Update-Path
    # For reports: the virus scanner that may hold or take files (the log only; nothing to do unless something fails).
    try {
        $av = @(Get-CimInstance -Namespace root/SecurityCenter2 -ClassName AntiVirusProduct -OperationTimeoutSec 10 -ErrorAction Stop |
                ForEach-Object { "$($_.displayName)" } | Where-Object { $_ }) -join ", "
        if ($av) { Say "  Antivirus: $av" }
    } catch {}
    # The compiler first. A Visual Studio with the Clang tools and the Windows SDK that is already here is used
    # as it is; this installer never installs or changes Visual Studio. GT5_INSTALL_NOVS=1 looks past one.
    # Otherwise the compiler tools are fetched in step 3, under the licence the Install button's line named.
    $needTc = $false; $tc = $null
    if ($useVs) { Say "  Compiler: the Visual Studio already on this PC ($vsClang)" }
    else {
        $tc = Find-Toolchain $base
        if ($tc) { Say "  Compiler: the compiler tools already in $tc" }
        else {
            $needTc = $true
            Say "  Compiler: no Visual Studio with the Clang tools here, so the compiler tools are fetched into $tools\toolchain in step 3 (about 1.5 GB; nothing is installed in Windows)"
            if ($accepted -notcontains "msvc") {
                # The line by the Install button didn't name them (this PC changed since the window looked):
                # back to the first page, where it now does.
                Stop-Install "choose Install again."
            }
        }
    }
    $ownGit = Join-Path $tools "git\cmd"
    $pcGit = if ($env:GT5_INSTALL_NOGIT) { $null } else { Get-Command git -CommandType Application -ErrorAction SilentlyContinue | Select-Object -First 1 }
    if ($pcGit) { $script:GitExe = $pcGit.Source; $gitText = "the PC's own" }
    else {
        if (-not (Test-Path -LiteralPath (Join-Path $ownGit "git.exe"))) { Install-PortableGit (Join-Path $tools "git") }
        $env:Path = "$ownGit;$env:Path"
        $script:GitExe = Join-Path $ownGit "git.exe"; $gitText = "the port's own (tools\git)"
    }
    $gv = "$(& $script:GitExe --version 2>$null)".Trim()
    if (-not $gv) { Stop-Install "Git doesn't run ($script:GitExe)." }
    Say "  Git: $gv, $gitText"
    Step-End "done" "Ready"

    # ---- 2. The port's code ----------------------------------------------------------------------------
    Step-Start 2 $(if ($dest.Existing) { "Up to a few minutes." } else { "About a minute." })
    if ($dest.Existing) {
        if (-not (Test-Path -LiteralPath (Join-Path $base ".git"))) { Restore-Code $base }
        if (Test-Path -LiteralPath (Join-Path $base ".git")) {
            # Rerun = update: the newest version first, so every script used below is the newest.
            Set-Now "Checking for a newer version"; Set-Pct -1
            Remove-GitLocks $base 10
            $up = @{ Fail = ""; Label = "" }
            $onLine = {
                param($l)
                if ($l -match '^update: (.*)$') { $up.Fail = $Matches[1] }
                elseif ($l -match '^Switching from .+ to (.+)$|^Reinstalling (.+)$|^Already on (.+?)\.?$') {
                    $up.Label = "$($Matches[1])$($Matches[2])$($Matches[3])"
                    if ($l -notmatch '^Already') { Set-Now "Updating to $($up.Label)" }
                }
                elseif ($l -match '^ps3recomp:') { Set-Now "Updating" }
                $false
            }
            $code = 1
            if ($script:FromTest) {
                $code = Invoke-Ps (Join-Path $base "update.ps1") @("-NoBuild", "-Test") -Dir $base -OnLine $onLine
                if ($code -ne 0 -and $up.Fail -match '^there is no test build') { Say "  $($up.Fail)"; $up.Fail = "" } else { $script:TestDone = $true }
            }
            if (-not $script:TestDone) { $code = Invoke-Ps (Join-Path $base "update.ps1") @("-NoBuild") -Dir $base -OnLine $onLine }
            if ($code -ne 0) {
                if ($up.Fail -match 'close the game') { Stop-Install "The game is running. Close it." }
                # The code is switched already then, so "the one here" would be a mix.
                if ($up.Fail -match 'GitHub for ps3recomp') { Stop-Install "The download was interrupted. Run the installer again." }
                # Only a newer version that couldn't be fetched lets the install carry on with the one already here: an
                # update that stopped part way could leave a mix of two versions to build.
                # (a download git found damaged on this PC leaves the version here as it was: update.ps1 says so)
                if ($up.Fail -notmatch "couldn't reach GitHub|isn't out yet|no releases yet|came out damaged") {
                    Stop-Install "the update didn't finish ($(if ($up.Fail) { $up.Fail } else { "code $code" }))."
                }
                Note "Couldn't download a newer version. Using this one."; Say "  Updating the code didn't work ($(if ($up.Fail) { $up.Fail } else { "code $code" })): carrying on with the version already here."
                Step-End "done" "Not updated"
            } else { Step-End "done" $(if ($up.Label) { "$($up.Label)" } else { "Up to date" }) }
        } else { Step-End "skip" "Already here" }
    } else {
        Get-Code $base
        Step-End "done" "Downloaded"
    }

    # ---- 3. Python and the compiler tools -------------------------------------------------------------------
    Step-Start 3 $(if ($needTc) { "10 to 30 minutes, once (about 1.5 GB to download)." } else { "A few seconds." })
    New-Item -ItemType Directory -Force $tools | Out-Null
    # The port's own Python (python.org's build, checked by hash and signature), for every tool from here on.
    # setup.ps1 makes its environment from it; GT5_OWN_PYTHON=1 also replaces an environment an earlier
    # install made from the PC's Python.
    $getPy = Join-Path $base "get-python.ps1"
    if (Test-Path -LiteralPath $getPy) {
        Set-Now "Downloading build tools"
        if ($needTc) { Set-Part 0 3 30 "Python" } else { Set-Part 0 50 20 "Python" }
        # get-python.ps1 unpacks into tools\python.tmp: its file count shows it isn't stuck (minutes on a slow USB drive).
        $pyw = @{ Dir = (Join-Path $tools "python.tmp"); T = 0 }
        [void](Invoke-Ps $getPy @() -Dir $base -OnTick {
            if (([Environment]::TickCount - $pyw.T) -lt 1500) { return }
            $pyw.T = [Environment]::TickCount
            $n = 0; try { $n = @([IO.Directory]::EnumerateFiles($pyw.Dir, "*", [IO.SearchOption]::AllDirectories)).Count } catch {}
            if ($n -gt 1) { Set-InPart ([math]::Min(0.95, $n / 1200.0)) "$n files" }
        })
        if (-not (Test-Path -LiteralPath (Join-Path $tools "python\python.exe"))) { Stop-Install "Python couldn't be downloaded." }
    } else { Say "  This copy of the code has no get-python.ps1 yet: setup.ps1 fetches Python." }
    $env:GT5_OWN_PYTHON = "1"
    # Processors that calculate wrongly are left out of everything this installer starts from here on
    # (pc-check.ps1 says why): the unlock tool, the code generation, the compiler.
    $pcCheck = Join-Path $base "pc-check.ps1"
    $ownPy = Join-Path $tools "python\python.exe"
    if ((Test-Path -LiteralPath $pcCheck) -and (Test-Path -LiteralPath $ownPy)) {
        Set-Now "Checking this PC"
        if ($needTc) { Set-Part 3 6 40 "Checking this PC" } else { Set-Part 50 100 40 "Checking this PC" }
        . $pcCheck
        $pcNote = Use-GoodProcessors -Base $base -Py $ownPy
        if ($pcNote) { Say "  $pcNote" }
    }
    if ($needTc) {
        $tc = Find-Toolchain $base
        if (-not $tc) {
            $getTc = Join-Path $base "get-toolchain.ps1"
            if (-not (Test-Path -LiteralPath $getTc) -or ([IO.File]::ReadAllText($getTc) -notmatch '\[switch\]\$AcceptLicence')) {
                Stop-Install "this copy is too old. Run Update.bat in $base."
            }
            Set-Now "Downloading build tools (1.5 GB)" "10 to 30 minutes"
            # -AcceptLicence: the player accepted Microsoft's licence with the Install button, whose line named it
            # (or, in the console, by answering its one question).
            # Its downloads' shares, by their size: LLVM 806 MB, CMake 44, Ninja 1, Microsoft's about 460. Microsoft's come
            # without a count of all of them, so their time is taken from LLVM's.
            $tcT = @{ T = Get-Date; Llvm = 400.0 }
            Set-Part 6 7 10 ""
            $code = Invoke-Ps $getTc @("-Path", (Join-Path $tools "toolchain"), "-AcceptLicence") -Dir $base -OnLine {
                param($l)
                # The next part begins: the broken-off tries of the one before say nothing about a later stop.
                if ($l -match '^\s*\[ok\]|^\s*downloading |^\s*unpacking the parts of LLVM|^\s*running portable-msvc') { $script:Recent.Clear() }
                if ($l -match '^\s*#*\s*(\d{1,3}(?:\.\d)?)%\s*$') { Set-InPart ([double]::Parse($Matches[1], [Globalization.CultureInfo]::InvariantCulture) / 100); return $true }
                if ($l -match '^\s*#[#\s]*$|^\s*$') { return $true }
                if ($l -match 'downloading ((\w[\w-]*).*?)\.\.\.$') {
                    $dn = $Matches[1]; $dk = $Matches[2]
                    Set-Now "Downloading build tools"
                    if ($dk -eq "LLVM") { $tcT.T = Get-Date; Set-Part 7 48 400 $dn }
                    elseif ($dk -eq "CMake") { Set-Part 55 57 20 $dn }
                    elseif ($dk -eq "Ninja") { Set-Part 57 58 5 $dn }
                    else { Set-Part 58 59 5 "Microsoft C++, Windows SDK" }
                }
                elseif ($l -match 'unpacking the parts of LLVM') {
                    $tcT.Llvm = [math]::Max(20.0, ((Get-Date) - $tcT.T).TotalSeconds)
                    Set-Now "Setting up build tools"; Set-Part 48 55 60 "Unpacking LLVM"
                }
                elseif ($l -match 'running portable-msvc\.py') { Set-Now "Downloading build tools" "5 to 15 minutes"; Set-Part 59 92 ($tcT.Llvm * 0.8 + 30) "Microsoft C++, Windows SDK" }
                elseif ($l -match '^(.+?) \.\.\. (\d+)%$') { return $true }
                elseif ($l -match '^Unpacking msi files') { Set-Now "Setting up build tools"; Set-Part 92 100 60 "Unpacking" }
                $false
            }
            $tc = Find-Toolchain $base
            if (-not $tc) {
                Stop-Install "the build tools couldn't be downloaded."
            }
        }
        Say "  Compiler tools: ready in $tc"
    }
    # setup.ps1 and build.cmd pick Visual Studio first; tell them to use these tools in this run (the test
    # switch, or a Visual Studio that has no Windows SDK).
    if (-not $useVs) { $env:GT5_TOOLCHAIN = $tc }
    # The check once more now that the compiler tools are here: pc-check.ps1 runs it again only when it can now run a
    # job it couldn't before (the compiler's, on a PC that had none).
    if ((Get-Command Use-GoodProcessors -ErrorAction SilentlyContinue) -and (Test-Path -LiteralPath $ownPy)) {
        $pcNow = Use-GoodProcessors -Base $base -Py $ownPy
        if ($pcNow -and $pcNow -ne $pcNote) { Say "  $pcNow" }
    }
    Step-End "done" "Ready"

    # ---- 4. The game files ------------------------------------------------------------------------------
    Step-Start 4 "A few minutes, once (about 17 GB)."
    $vfsGame = Join-Path $gt5 "vfs\PS3_GAME"
    if ($game.Ok) {
        $src = $null
        if ($game.Iso) {
            Set-Now "Opening your game"
            $m = Mount-Iso $game.Iso
            if (-not $m) { Stop-Install "the .iso doesn't open." }
            if ($m.Ours) { Set-Mounted $game.Iso }
            $src = Find-Ps3Game $m.Root
        } else { $src = $game.Ps3Game }
        $same = $false
        try { $same = ((Resolve-Path -LiteralPath $src).Path.TrimEnd('\') -eq [IO.Path]::GetFullPath($vfsGame).TrimEnd('\')) } catch {}
        if ($same) { Step-End "skip" "Done" } else {
            $bytes = [double](Get-ChildItem -LiteralPath $src -Recurse -File -ErrorAction SilentlyContinue | Measure-Object Length -Sum).Sum
            $gb = [math]::Round($bytes / 1GB, 1)
            Set-Now "Copying your game ($gb GB)"
            Set-Mark $base "game-partial"
            # The bar follows what robocopy has read, so it doesn't matter how it writes the files.
            $cp = @{ Bytes = $bytes; Gb = $gb; Pid = 0 }
            # With these switches robocopy prints only its errors ("ERROR 112 ... There is not enough space on the disk."):
            # they go to Details and the log, where a stop finds them.
            $code = Invoke-Tool "robocopy.exe" @($src, $vfsGame, "/E", "/MT:8", "/R:1", "/W:1", "/NFL", "/NDL", "/NJH", "/NJS", "/NP") -OnTick {
                if (-not $cp.Pid) { $cp.Pid = (Get-CimInstance Win32_Process -Filter "Name='robocopy.exe'" -ErrorAction SilentlyContinue | Where-Object { $_.ParentProcessId -eq $PID } | Select-Object -First 1).ProcessId }
                if ($cp.Pid -and $cp.Bytes -gt 0) {
                    $r = (Get-CimInstance Win32_Process -Filter "ProcessId=$($cp.Pid)" -ErrorAction SilentlyContinue).ReadTransferCount
                    if ($r) { Set-Pct ([math]::Min(99.5, 100.0 * $r / $cp.Bytes)) ("{0:N1} of {1:N1} GB" -f ($r / 1GB), $cp.Gb) }
                }
            }
            if ($script:Mounted) { Dismount-Iso $script:Mounted; Set-Mounted $null }
            if ($code -ge 8 -or $code -lt 0) { Say "  robocopy ended with code $code"; Stop-Install "the game couldn't be copied." }
            Clear-Mark $base "game-partial"
            Step-End "done" "Done"
        }
        if ($script:Mounted) { Dismount-Iso $script:Mounted; Set-Mounted $null }
    } elseif ((Test-Path -LiteralPath (Join-Path $vfsGame "USRDIR")) -and -not (Test-Mark $base "game-partial")) { Step-End "skip" "Done" }
    elseif (Test-Mark $base "game-partial") { Stop-Install "choose the game." }
    else { Stop-Install "choose the game." }

    # ---- 5. Unlock EBOOT.BIN ------------------------------------------------------------------------------
    $elf = Join-Path $gt5 "input\EBOOT.elf"
    $needElf = -not (Test-Path -LiteralPath $elf) -or [bool]$game.Ok
    Step-Start 5 "Under a minute."
    if (-not $needElf) { Step-End "skip" "Done" } else {
        $bin = Join-Path $vfsGame "USRDIR\EBOOT.BIN"
        New-Item -ItemType Directory -Force (Split-Path $elf) | Out-Null
        if (Test-ElfFile $bin) {
            # Already a plain ELF.
            try { Copy-Item -LiteralPath $bin -Destination $elf -Force -ErrorAction Stop } catch { Say "  $($_.Exception.Message)" }
            if (-not (Test-ElfFile $elf)) { Stop-Install "EBOOT.BIN couldn't be copied to GT5\input." }
        } elseif (-not (Unlock-Eboot $bin $elf)) {
            Stop-Install "the game couldn't be unlocked."
        }
        $sha = (Get-FileHash -LiteralPath $elf -Algorithm SHA1).Hash
        Say "  EBOOT.elf SHA-1 $sha"
        Step-End "done" "Done"
    }

    # ---- 6 and 7. Game code and build: setup.ps1 ----------------------------------------------------------
    Step-Start 6 "About 10 minutes."
    Set-Now "Checking" "About 10 minutes"
    Remove-GitLocks $base 10
    $sp = New-SetupState
    # Before the game's code: the tools' own source, the Python packages, FFmpeg.
    Set-Part 0 $sp.Gen0 60 "Checking"
    $setupArgs = @(); if ($env:GT5_INSTALL_NOBUILD) { $setupArgs += "-NoBuild" }
    $code = Invoke-Ps (Join-Path $base "setup.ps1") $setupArgs -Dir $base -OnLine { param($l) Read-SetupLine $sp $l }
    if ($code -ne 0) {
        # setup.ps1's stop is a few plain words already; what led to it is in the log.
        $why = if ($sp.Msg) { $sp.Msg } elseif ($sp.Missing.Count) { "these are still missing: $($sp.Missing -join '; ')." } else { "the setup didn't finish." }
        Stop-Install $why
    }
    foreach ($l in $sp.Lost) { if ($script:Pipe) { Send "lost" @($l) } else { Say "  $l" "Yellow" } }
    if ($env:GT5_INSTALL_NOBUILD) {
        if (-not $sp.End7) { Step-End "skip" "Not run (GT5_INSTALL_NOBUILD)" }
        Say "Stopped before building (GT5_INSTALL_NOBUILD)." "Yellow"
        Clear-Mark $base "started"; Clear-Mark $base "steps"
        if (-not $script:Pipe) { Save-InstallLog $base }
        if ($script:Pipe) { Send "done" @($base, "nobuild") }
        Exit-Engine 0
    }
    if (-not (Test-Path -LiteralPath (Join-Path $gt5 "build\gt5.exe"))) { Stop-Install "the build made no gt5.exe." }
    if ($script:CurStep -eq 8) { Step-End "done" "Done" }
    Clear-Mark $base "started"; Clear-Mark $base "steps"
    if ($tmpWhy) { Remove-Item -LiteralPath (Join-Path $base ".gt5\tmp") -Recurse -Force -ErrorAction SilentlyContinue }

    if ($script:Pipe) { Send "done" @($base, "built"); Exit-Engine 0 }
    $lnk = New-Shortcut $base
    Write-Host ""
    Write-Host "  Installed" -ForegroundColor Green
    Write-Host "  Start: Gran Turismo 5 (PC) on the desktop"
    Write-LogLine "Done: installed in $base (shortcut $lnk)"
    Save-InstallLog $base
    Exit-Engine 0
}

function Invoke-Engine {
    # UTF-8 on this process's console: its report lines, and the PowerShell scripts it starts (they share
    # the console and write in its code page).
    try { [Console]::OutputEncoding = $Utf8 } catch {}
    # Below normal priority, and so is everything started from here (git, Python, the compiler: a child takes a below
    # normal parent's class): the PC stays usable while the hour-long build runs.
    try { [Diagnostics.Process]::GetCurrentProcess().PriorityClass = [Diagnostics.ProcessPriorityClass]::BelowNormal } catch {}
    if (-not $script:Pipe) {
        $script:LogW = Open-LogWriter
        Write-LogLine ""; Write-LogLine "==== GT5-Installer $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss'), console ===="
        Write-Host ""
        Write-Host "  GT5 Recomp - installer" -ForegroundColor White
        Write-Host "  (log: $LogPath)" -ForegroundColor DarkGray
    }
    try { Invoke-Install }
    catch { Stop-Install "installer error: $($_.Exception.Message) (line $($_.InvocationInfo.ScriptLineNumber))." }
}

# =====================================================================================================
# The window, in the launcher's look: the two choices, then one bar for the whole install, then Play. The work runs
# in the engine process; the window reads its report lines on a timer and never blocks.
# =====================================================================================================
$script:U = @{}
function S([double]$v) { return [int][math]::Round($v * $script:U.K) }
function Write-UiLog([string]$t) { if ($script:U.Log) { try { $script:U.Log.WriteLine($t) } catch {} } }
function New-Ctl([string]$type, $parent, [double]$x, [double]$y, [double]$w, [double]$h, [string]$text = "") {
    $c = New-Object "Windows.Forms.$type"
    $c.SetBounds((S $x), (S $y), (S $w), (S $h))
    if ($text) { $c.Text = $text }
    $parent.Controls.Add($c)
    return $c
}
function Set-DoubleBuffered($c) {
    try { [Windows.Forms.Control].GetProperty("DoubleBuffered", [Reflection.BindingFlags]"NonPublic,Instance").SetValue($c, $true, $null) } catch {}
}
function Get-Round([double]$x, [double]$y, [double]$w, [double]$h, [double]$r) {
    $p = New-Object Drawing.Drawing2D.GraphicsPath
    $d = [float](2 * $r); $x = [float]$x; $y = [float]$y; $w = [float]$w; $h = [float]$h
    $p.AddArc($x, $y, $d, $d, 180, 90); $p.AddArc(($x + $w - $d), $y, $d, $d, 270, 90)
    $p.AddArc(($x + $w - $d), ($y + $h - $d), $d, $d, 0, 90); $p.AddArc($x, ($y + $h - $d), $d, $d, 90, 90)
    $p.CloseFigure()
    return $p
}
function Test-Hover($c) { return $c.ClientRectangle.Contains($c.PointToClient([Windows.Forms.Cursor]::Position)) }
# A button, drawn here. $kind: "red" (the page's one main button), "plain", "bare" (a sign in the title line).
function New-Btn($parent, [string]$text, [double]$x, [double]$y, [double]$w, [double]$h, [string]$kind = "plain") {
    $b = New-Ctl "Button" $parent $x $y $w $h $text
    $b.FlatStyle = "Flat"; $b.FlatAppearance.BorderSize = 0; $b.BackColor = $script:U.Bg; $b.Tag = $kind
    $b.Add_Paint({ param($s, $e) try { Draw-Btn $s $e.Graphics } catch { Write-UiLog "button: $($_.Exception.Message) (line $($_.InvocationInfo.ScriptLineNumber))" } })
    return $b
}
function Draw-Btn($b, [Drawing.Graphics]$g) {
    $U = $script:U
    $g.SmoothingMode = "AntiAlias"; $g.Clear($U.Bg)
    $hot = $b.Enabled -and -not $U.SnapDir -and (Test-Hover $b)
    $w = $b.ClientSize.Width; $h = $b.ClientSize.Height
    if ($b.Tag -eq "bare") {
        $pen = New-Object Drawing.Pen($(if ($hot) { $U.Text } else { $U.Dim }), [float][math]::Max(1.0, 1.2 * $U.K))
        $c = [float](S 5); $mx = [float]($w / 2); $my = [float]($h / 2)
        if ($b.Text -eq "x") { $g.DrawLine($pen, ($mx - $c), ($my - $c), ($mx + $c), ($my + $c)); $g.DrawLine($pen, ($mx + $c), ($my - $c), ($mx - $c), ($my + $c)) }
        else { $g.DrawLine($pen, ($mx - $c), $my, ($mx + $c), $my) }
        $pen.Dispose()
        return
    }
    $red = $b.Tag -eq "red"
    $fill = if ($red -and $b.Enabled) { if ($hot) { $U.RedHot } else { $U.Red } } elseif ($hot) { $U.Hot } elseif ($red) { $U.Hot } else { $U.Card }
    $col = if ($b.Enabled) { if ($red) { [Drawing.Color]::White } else { $U.Text } } else { $U.Off }
    $p = Get-Round 1 1 ($w - 3) ($h - 3) (S 5)
    $br = New-Object Drawing.SolidBrush($fill); $g.FillPath($br, $p); $br.Dispose()
    if ($b.Focused -and $U.Keys) { $pen = New-Object Drawing.Pen($U.Text, [float](1.5 * $U.K)); $g.DrawPath($pen, $p); $pen.Dispose() }
    $p.Dispose()
    [Windows.Forms.TextRenderer]::DrawText($g, $b.Text, $b.Font, (New-Object Drawing.Rectangle(0, 0, $w, $h)), $col, [Windows.Forms.TextFormatFlags]"HorizontalCenter, VerticalCenter, SingleLine, NoPrefix")
}
# A line to type in: the box sits in a panel that is drawn round.
function New-Field($parent, [double]$x, [double]$y, [double]$w) {
    $U = $script:U
    $pn = New-Ctl "Panel" $parent $x $y $w 36; $pn.BackColor = $U.Bg; $pn.Cursor = "IBeam"
    $tb = New-Object Windows.Forms.TextBox
    $tb.BorderStyle = "None"; $tb.BackColor = $U.Card; $tb.ForeColor = $U.Text; $tb.Font = $U.Font
    $pn.Controls.Add($tb)
    $tb.SetBounds((S 12), [int](((S 36) - $tb.Height) / 2), ((S $w) - (S 24)), $tb.Height)
    $pn.Add_Paint({ param($s, $e) try {
        $e.Graphics.SmoothingMode = "AntiAlias"
        $p = Get-Round 1 1 ($s.ClientSize.Width - 3) ($s.ClientSize.Height - 3) (S 5)
        $br = New-Object Drawing.SolidBrush($script:U.Card); $e.Graphics.FillPath($br, $p); $br.Dispose()
        if ($s.Controls[0].Focused -and $script:U.Keys) { $pen = New-Object Drawing.Pen($script:U.Text, [float](1.5 * $script:U.K)); $e.Graphics.DrawPath($pen, $p); $pen.Dispose() }
        $p.Dispose() } catch {} })
    $pn.Add_Click({ param($s, $e) [void]$s.Controls[0].Focus() })
    $tb.Add_Enter({ param($s, $e) $s.Parent.Invalidate() }); $tb.Add_Leave({ param($s, $e) $s.Parent.Invalidate() })
    $tb.Add_TextChanged({ $script:U.CheckAt = [Environment]::TickCount + 600 })
    return $tb
}
function Format-Span([double]$sec) {
    $s = [int]$sec
    if ($s -ge 3600) { return ("{0}:{1:D2}:{2:D2}" -f [int][math]::Floor($s / 3600), [int]([math]::Floor($s / 60) % 60), ($s % 60)) }
    return ("{0}:{1:D2}" -f [int][math]::Floor($s / 60), ($s % 60))
}
function Format-Minutes([double]$sec) {
    $m = [math]::Max(1.0, [math]::Ceiling($sec / 60))
    if ($m -gt 20) { $m = [math]::Ceiling($m / 5) * 5 }
    return "$([int]$m) min"
}

function Show-Window {
    $U = $script:U
    Add-Type -AssemblyName System.Windows.Forms, System.Drawing
    try {
        Add-Type -Namespace Gt5Ui -Name Native -MemberDefinition @'
[DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
[DllImport("user32.dll")] public static extern bool ReleaseCapture();
[DllImport("user32.dll")] public static extern IntPtr SendMessage(IntPtr hwnd, int msg, IntPtr w, IntPtr l);
[DllImport("dwmapi.dll")] public static extern int DwmSetWindowAttribute(IntPtr hwnd, int what, ref int value, int size);
[DllImport("kernel32.dll")] public static extern uint SetThreadExecutionState(uint flags);
'@
        [void][Gt5Ui.Native]::SetProcessDPIAware()
    } catch {}
    [Windows.Forms.Application]::EnableVisualStyles()
    # The layout is in 100%-scaling pixels; S() scales it to the screen (fonts in points scale by themselves).
    $dpi = 96.0; try { $gr = [Drawing.Graphics]::FromHwnd([IntPtr]::Zero); $dpi = $gr.DpiX; $gr.Dispose() } catch {}
    $U.K = $dpi / 96.0; $fk = 1.0
    if ($env:GT5_INSTALL_UISCALE) { $want = [double]$env:GT5_INSTALL_UISCALE; $fk = $want / $U.K; $U.K = $want }   # testing
    $U.Log = Open-LogWriter
    Write-UiLog ""; Write-UiLog "==== GT5-Installer $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss'), window ===="
    # The launcher's colours (share_docs\launcher\app\Ui.cs).
    $rgb = { param($v) [Drawing.Color]::FromArgb((($v -shr 16) -band 255), (($v -shr 8) -band 255), ($v -band 255)) }
    $U.Bg = & $rgb 0x0F1013; $U.Card = & $rgb 0x1A1D24; $U.Hot = & $rgb 0x242831; $U.Text = & $rgb 0xF3F4F6; $U.Dim = & $rgb 0x9197A3
    $U.Red = & $rgb 0xE1222B; $U.RedHot = & $rgb 0xF0353E; $U.Off = & $rgb 0x5C6270
    $U.Font = New-Object Drawing.Font("Segoe UI", (10.5 * $fk)); $U.Small = New-Object Drawing.Font("Segoe UI", (9 * $fk))
    $U.Bold = New-Object Drawing.Font("Segoe UI Semibold", (10.5 * $fk)); $U.Big = New-Object Drawing.Font("Segoe UI Semibold", (17 * $fk))
    $U.Main = New-Object Drawing.Font("Segoe UI Semibold", (13 * $fk)); $U.Mono = New-Object Drawing.Font("Consolas", (8.5 * $fk))
    $U.St = @(); for ($i = 0; $i -lt $Total; $i++) { $U.St += "wait" }
    $U.Lines = New-Object Collections.Generic.List[string]
    $U.SnapDir = $env:GT5_INSTALL_SNAP; $U.SnapN = 0; $U.SnapDue = 0; $U.SnapName = ""
    if ($U.SnapDir) { New-Item -ItemType Directory -Force $U.SnapDir | Out-Null }

    $f = New-Object Windows.Forms.Form
    $U.Form = $f
    $f.AutoScaleMode = "None"
    $f.Text = "Gran Turismo 5"; $f.FormBorderStyle = "None"; $f.ClientSize = New-Object Drawing.Size((S 720), (S 400))
    $f.Font = $U.Font; $f.BackColor = $U.Bg; $f.ForeColor = $U.Text; $f.KeyPreview = $true; $f.AllowDrop = $true
    try {
        $ib = New-Object Drawing.Bitmap 32, 32; $ig = [Drawing.Graphics]::FromImage($ib); $ig.Clear($U.Bg)
        $ig.TextRenderingHint = "AntiAlias"; $ig.DrawString("GT", (New-Object Drawing.Font("Segoe UI", 13, [Drawing.FontStyle]::Bold, [Drawing.GraphicsUnit]::Pixel)), [Drawing.Brushes]::White, 3, 7)
        $f.Icon = [Drawing.Icon]::FromHandle($ib.GetHicon())
    } catch {}
    if ($U.SnapDir) { $f.StartPosition = "Manual"; $f.Location = New-Object Drawing.Point(-10000, -10000); $f.ShowInTaskbar = $false }
    else { $f.StartPosition = "CenterScreen" }

    # The title line: the name, minimise, close. The window is moved by it.
    $top = New-Ctl "Panel" $f 0 0 720 52; $top.BackColor = $U.Bg
    $top.Add_Paint({ param($s, $e) try {
        $U = $script:U; $fl = [Windows.Forms.TextFormatFlags]"Left, VerticalCenter, SingleLine, NoPrefix, NoPadding"
        $w = [Windows.Forms.TextRenderer]::MeasureText($e.Graphics, "GRAN TURISMO ", $U.Bold, (New-Object Drawing.Size(9999, 99)), $fl).Width
        [Windows.Forms.TextRenderer]::DrawText($e.Graphics, "GRAN TURISMO", $U.Bold, (New-Object Drawing.Rectangle((S 24), 0, (S 300), (S 52))), $U.Text, $fl)
        [Windows.Forms.TextRenderer]::DrawText($e.Graphics, "5", $U.Bold, (New-Object Drawing.Rectangle(((S 24) + $w), 0, (S 40), (S 52))), $U.Red, $fl) } catch {} })
    $top.Add_MouseDown({ param($s, $e) if ($e.Button -eq "Left") { [void][Gt5Ui.Native]::ReleaseCapture(); [void][Gt5Ui.Native]::SendMessage($script:U.Form.Handle, 0xA1, [IntPtr]2, [IntPtr]::Zero) } })
    $x = New-Btn $top "x" 676 12 30 28 "bare"; $x.TabStop = $false; $x.AccessibleName = "Close"; $x.Add_Click({ $script:U.Form.Close() })
    $m = New-Btn $top "-" 642 12 30 28 "bare"; $m.TabStop = $false; $m.AccessibleName = "Minimise"; $m.Add_Click({ $script:U.Form.WindowState = "Minimized" })
    $U.Pages = @{}
    foreach ($n in "pick", "work") {
        $pg = New-Ctl "Panel" $f 0 52 720 348; $pg.Visible = $false; $U.Pages[$n] = $pg
    }
    Build-WorkPage $U.Pages.work
    Build-PickPage $U.Pages.pick

    $U.Timer = New-Object Windows.Forms.Timer
    $U.Timer.Interval = 50
    $U.Timer.Add_Tick({ try { On-Tick } catch { Write-UiLog "window: $($_.Exception.Message) (line $($_.InvocationInfo.ScriptLineNumber))" } })
    $f.Add_KeyDown({ param($s, $e) if ("Tab", "Up", "Down", "Left", "Right" -contains "$($e.KeyCode)" -and -not $script:U.Keys) { $script:U.Keys = $true; $script:U.Form.Invalidate($true) }
                     if ($e.KeyCode -eq "Escape" -and -not $script:U.Proc) { $script:U.Form.Close() } })
    # A folder or an .iso dropped on the window is the game.
    $f.Add_DragEnter({ param($s, $e) if ($script:U.Page -eq "pick" -and $e.Data.GetDataPresent([Windows.Forms.DataFormats]::FileDrop)) { $e.Effect = "Copy" } })
    $f.Add_DragDrop({ param($s, $e) try { $script:U.Rg.Box.Text = @($e.Data.GetData([Windows.Forms.DataFormats]::FileDrop))[0]; & $script:U.Check } catch {} })
    $f.Add_Shown({
        try {
            try { $two = 2; [void][Gt5Ui.Native]::DwmSetWindowAttribute($f.Handle, 33, [ref]$two, 4) } catch {}   # round corners (Windows 11)
            if ($U.PcProblem) { Show-Blocked $U.PcProblem } else { Show-Page "pick"; & $U.Check }
            if (-not $U.SnapDir) { $f.Activate() }
            $U.Timer.Start()
        } catch { Write-UiLog "window: $($_.Exception.Message)" }
    })
    $f.Add_FormClosing({
        try {
            if ($U.Proc -and -not (Request-Cancel -Ask:("$($_.CloseReason)" -eq "UserClosing"))) { $_.Cancel = $true; return }
            if ($U.Mode -eq "done") { Set-ShortcutChoice }
            $U.Timer.Stop()
        } catch { Write-UiLog "window: $($_.Exception.Message)" }
    })
    [void]$f.ShowDialog()
    if ($U.Proc) { Stop-Engine }
    if ($U.Log) { try { $U.Log.Dispose() } catch {} }
}

function Show-Page([string]$name) {
    $U = $script:U
    foreach ($k in @($U.Pages.Keys)) { $U.Pages[$k].Visible = ($k -eq $name) }
    $U.Page = $name
    if ($name -eq "pick") { $U.Form.AcceptButton = $U.Go }
    Request-Snap $name
}
function Request-Snap([string]$name) {
    if ($script:U.SnapDir) { $script:U.SnapDue = [Environment]::TickCount + 700; $script:U.SnapName = $name }
}
function Save-Snap([string]$name) {
    $U = $script:U
    if (-not $U.SnapDir) { return }
    try {
        $w = $U.Form.Width; $h = $U.Form.Height
        $bmp = New-Object Drawing.Bitmap($w, $h)
        $U.Form.DrawToBitmap($bmp, (New-Object Drawing.Rectangle(0, 0, $w, $h)))
        $U.SnapN++
        $bmp.Save((Join-Path $U.SnapDir ("{0:D2}-{1}.png" -f $U.SnapN, $name)), [Drawing.Imaging.ImageFormat]::Png)
        $bmp.Dispose()
    } catch { Write-UiLog "snap: $($_.Exception.Message)" }
}

# ---- Page: the two choices ------------------------------------------------------------------------------
# Where to install when nothing says so: C:\Games\GT5-PC, or the same folder on the drive with the most room when C:
# hasn't got enough.
function Get-DefaultDest([double]$needGB) {
    $best = $null
    try {
        foreach ($d in [IO.DriveInfo]::GetDrives()) {
            if ("$($d.DriveType)" -ne "Fixed" -or -not $d.IsReady -or "$($d.DriveFormat)" -match '^(ex)?FAT') { continue }
            if ($d.Name -eq "C:\" -and $d.AvailableFreeSpace -ge $needGB * 1GB) { $best = $d; break }
            if (-not $best -or $d.AvailableFreeSpace -gt $best.AvailableFreeSpace) { $best = $d }
        }
    } catch {}
    return "$(if ($best) { $best.Name } else { 'C:\' })Games\GT5-PC"
}
function Build-PickPage($pg) {
    $U = $script:U
    # A row: its name, the box, its buttons, and under them what is wrong with it (nothing when all is well).
    function New-Row([string]$title) {
        $row = New-Ctl "Panel" $pg 0 0 720 88; $row.BackColor = $U.Bg
        $l = New-Ctl "Label" $row 40 0 110 36 $title; $l.TextAlign = "MiddleLeft"
        $tb = New-Field $row 150 0 380; $tb.AccessibleName = $title
        $st = New-Ctl "Label" $row 162 41 518 42; $st.ForeColor = $U.Dim; $st.Font = $U.Small
        return @{ Row = $row; Box = $tb; Status = $st }
    }
    $rg = New-Row "Game"; $rd = New-Row "Install to"
    $U.Rg = $rg; $U.Rd = $rd
    $bgF = New-Btn $rg.Row "Folder" 538 0 76 36; $bgI = New-Btn $rg.Row "ISO" 620 0 60 36
    $bdB = New-Btn $rd.Row "Browse" 538 0 142 36
    # Can this PC run the game (SSE4.2, memory)? Asked once; when not, the window says so and nothing else.
    $U.PcProblem = Get-PcProblem
    $U.Mins = if (-not $U.PcProblem) { Get-InstallMinutes } else { 0 }
    Write-UiLog "PC: $script:PcFacts$(if ($U.PcProblem) { " -> $($U.PcProblem)" })"
    $U.PfLast = $null
    # The licences of the parts it downloads, when there are any: one line, the names are links. Pressing
    # Install is the acceptance (Get-LicenceParts; set again by $U.Check, as it depends on the folder).
    $U.Lic = New-Ctl "LinkLabel" $pg 40 234 640 20; $U.Lic.ForeColor = $U.Dim; $U.Lic.Font = $U.Small
    $U.Lic.LinkBehavior = "HoverUnderline"; $U.Lic.LinkColor = $U.Text; $U.Lic.ActiveLinkColor = $U.Text; $U.Lic.VisitedLinkColor = $U.Text
    $U.Lic.Add_LinkClicked({ param($s, $e) try { Start-Process ([string]$e.Link.LinkData) } catch {} })
    $U.LicParts = @()
    $U.VsOk = [bool]((-not $env:GT5_INSTALL_NOVS) -and (Find-VsClang) -and (Test-WinSdk))
    $U.Rtx = Test-RtxCard
    $U.Size = New-Ctl "Label" $pg 40 268 400 48; $U.Size.ForeColor = $U.Dim; $U.Size.TextAlign = "MiddleLeft"
    $U.Go = New-Btn $pg "Install" 500 268 180 48 "red"; $U.Go.Font = $U.Main

    # Saved choices from the last run, and the usual folder.
    $saved = @{}
    try { $k = Get-ItemProperty -Path $RegKey -ErrorAction Stop; foreach ($n in "Game", "Dest") { $saved[$n] = $k.$n } } catch {}
    # A remembered game that isn't there any more (deleted, or on a drive not plugged in) isn't filled in.
    if ($saved.Game -and -not (Test-Path -LiteralPath $saved.Game)) { Write-UiLog "The game remembered from last time isn't there now: $($saved.Game)"; $saved.Game = $null }
    $rg.Box.Text = if ($env:GT5_INSTALL_GAME) { $env:GT5_INSTALL_GAME } else { $saved.Game }
    $rd.Box.Text = if ($env:GT5_INSTALL_DEST) { $env:GT5_INSTALL_DEST } elseif ($saved.Dest) { $saved.Dest } else { Get-DefaultDest $NeedGB }

    $U.Check = {
        $U = $script:U
        $U.CheckAt = 0
        $dp = $U.Rd.Box.Text.Trim('"', ' ')
        $d = Get-DestState $dp 0 (-not $U.VsOk)
        $gp = $U.Rg.Box.Text.Trim('"', ' ')
        # Already in the install folder: a path that isn't there now (the .iso was deleted after the first install)
        # counts as nothing chosen. The game is only needed when the folder lacks it, and only then asked for.
        if ($gp -and -not (Test-Path -LiteralPath $gp) -and $d.Ok -and $d.HasGame) { $gp = "" }
        if ($gp -ne $U.GamePick) { $U.GamePick = $gp; $U.Form.Cursor = "WaitCursor"; $U.Game = Get-GameInfo $gp; $U.Form.Cursor = "Default"; Write-UiLog "Game: '$gp' $($U.Game.Text)" }
        $g = $U.Game
        # The space needed, with the picked game's own size.
        if ($g -and $g.Ok -and $g.GB) { $d = Get-DestState $dp ([double]$g.GB) (-not $U.VsOk) }
        $U.Dest = $d
        $pf = Get-Preflight $d
        if ($pf -ne $U.PfLast) { $U.PfLast = $pf; Write-UiLog "Checks: $(if ($pf) { $pf } else { 'all fine' }) ($($script:PfFacts -join ', '))" }
        $U.Rd.Status.Text = $(if (-not $d.Ok) { $d.Text } else { $pf })
        $U.Rg.Status.Text = $(if ($g -and (-not $g.Ok -or $g.Say)) { $g.Text } else { "" })
        $here = [bool]($d.Ok -and $d.HasGame)
        $U.Rg.Row.Visible = -not $here
        $y = 32; if (-not $here) { $U.Rg.Row.Top = (S $y); $y += 92 }
        $U.Rd.Row.Top = (S $y)
        $U.Go.Text = $(if (-not $d.Ok) { "Install" } elseif ($d.Resume -or ($d.Existing -and (Test-Mark $d.Full "started"))) { "Continue" } elseif ($d.Existing) { "Update" } else { "Install" })
        $U.Go.Enabled = [bool]($d.Ok -and (($g -and $g.Ok) -or $here) -and -not $pf)
        $U.Go.Invalidate()
        $U.GameArg = $gp   # what Install passes on (a path that's gone and not needed: nothing)
        # The licence line: only the parts this install will download.
        $U.LicParts = Get-LicenceParts $(if ($d.Ok) { $d.Full } else { "" }) $U.VsOk $U.Rtx
        $line = Get-LicenceLine $U.LicParts
        if ($U.Lic.Text -ne $line) {
            $U.Lic.Text = $line; $U.Lic.Links.Clear()
            foreach ($p in $U.LicParts) { [void]$U.Lic.Links.Add($line.LastIndexOf($p.Name), $p.Name.Length, $p.Url) }
        }
        $U.Lic.Visible = [bool]$line
        # Space and time, the time as the bar will count it.
        Set-Shares
        $U.Size.Text = $(if (-not $d.Ok -or $U.Go.Text -ne "Install") { "" } elseif ($U.Mins -gt 0) { "$($d.Need) GB,  $(Format-Minutes ($U.Share | Measure-Object -Sum).Sum)" } else { "$($d.Need) GB" })
    }
    foreach ($r in @($rg, $rd)) { $r.Box.Add_Leave({ try { if ($script:U.CheckAt) { & $script:U.Check } } catch {} }) }
    $bgF.Add_Click({ $dlg = New-Object Windows.Forms.FolderBrowserDialog; $dlg.Description = "PS3_GAME"; $dlg.ShowNewFolderButton = $false
                     if ($dlg.ShowDialog($script:U.Form) -eq "OK") { $script:U.Rg.Box.Text = $dlg.SelectedPath; & $script:U.Check } })
    $bgI.Add_Click({ $dlg = New-Object Windows.Forms.OpenFileDialog; $dlg.Filter = "ISO|*.iso"
                     if ($dlg.ShowDialog($script:U.Form) -eq "OK") { $script:U.Rg.Box.Text = $dlg.FileName; & $script:U.Check } })
    # A folder that isn't empty gets a new one inside it.
    $bdB.Add_Click({ $dlg = New-Object Windows.Forms.FolderBrowserDialog
                     if ($dlg.ShowDialog($script:U.Form) -eq "OK") {
                         $p = $dlg.SelectedPath
                         if ((Get-ChildItem -LiteralPath $p -Force -ErrorAction SilentlyContinue | Select-Object -First 1) -and -not (Test-Path -LiteralPath (Join-Path $p "setup.ps1")) -and -not (Test-Mark $p "started")) { $p = Join-Path $p "GT5-PC" }
                         $script:U.Rd.Box.Text = $p; & $script:U.Check } })
    $U.Go.Add_Click({ try { Start-Install } catch { Write-UiLog "window: $($_.Exception.Message)" } })
}

function Start-Install {
    $U = $script:U
    & $U.Check
    if (-not $U.Go.Enabled) { return }
    $U.Choice = @{ Game = $U.GameArg; Dest = $U.Rd.Box.Text.Trim('"', ' ') }
    # Pressing Install with the licence line shown accepts the parts it names.
    $U.Accepted = if ($U.LicParts.Count -gt 0) { (@($U.LicParts | ForEach-Object { $_.Id }) -join ",") } else { "none" }
    Write-UiLog "$($U.Go.Text) pressed. $(if ($U.LicParts.Count -gt 0) { "Licence line shown: $($U.Lic.Text) ($((@($U.LicParts | ForEach-Object { $_.Url })) -join ', '))" } else { 'No licence line (nothing it downloads needs one).' })"
    $U.Base = $U.Dest.Full
    Show-Page "work"
    Start-Engine
}

# ---- Page: the work, a stop, the end --------------------------------------------------------------------------
function Build-WorkPage($pg) {
    $U = $script:U
    $U.NowL = New-Ctl "Label" $pg 38 96 480 40; $U.NowL.Font = $U.Big; $U.NowL.TextAlign = "BottomLeft"
    $U.PctL = New-Ctl "Label" $pg 520 96 162 40; $U.PctL.Font = $U.Big; $U.PctL.TextAlign = "BottomRight"
    $U.Bar = New-Ctl "Panel" $pg 40 150 640 6
    Set-DoubleBuffered $U.Bar
    $U.Bar.Add_Paint({ param($s, $e) try {
        $U = $script:U; $e.Graphics.Clear($U.Hot)
        $w = [int]($s.ClientSize.Width * [math]::Max(0.0, [math]::Min(1.0, $U.Shown)))
        if ($w -gt 0) { $br = New-Object Drawing.SolidBrush($U.Red); $e.Graphics.FillRectangle($br, 0, 0, $w, $s.ClientSize.Height); $br.Dispose() } } catch {} })
    # Under the bar: what runs now and for how long, and at the right the time left.
    $U.DoL = New-Ctl "Label" $pg 38 164 500 24; $U.DoL.ForeColor = $U.Dim; $U.DoL.AutoEllipsis = $true; $U.DoL.UseMnemonic = $false
    $U.TimeL = New-Ctl "Label" $pg 540 164 142 24; $U.TimeL.ForeColor = $U.Dim; $U.TimeL.TextAlign = "TopRight"
    $U.NoteL = New-Ctl "Label" $pg 40 150 640 80
    # The last lines of what the tools print, behind a button.
    $U.List = New-Ctl "Panel" $pg 40 118 640 138; $U.List.Visible = $false; $U.List.AccessibleName = "Details"
    Set-DoubleBuffered $U.List
    $U.List.Add_Paint({ param($s, $e) try { Draw-List $s $e.Graphics } catch {} })
    $U.MoreBtn = New-Btn $pg "Details" 40 274 100 36
    $U.MoreBtn.Add_Click({ try { Show-Details (-not $script:U.List.Visible) } catch { Write-UiLog "window: $($_.Exception.Message)" } })
    $U.CancelBtn = New-Btn $pg "Cancel" 580 274 100 36
    $U.CancelBtn.Add_Click({ try { [void](Request-Cancel -Ask) } catch {} })
    $U.Report = New-Btn $pg "Report" 390 274 100 36
    $U.Report.Add_Click({ try { Copy-Details; Start-Process $HelpPage } catch {} })
    $U.RetryBtn = New-Btn $pg "Try again" 500 268 180 48 "red"; $U.RetryBtn.Font = $U.Main
    $U.RetryBtn.Add_Click({ try { Restart-Install } catch { Write-UiLog "window: $($_.Exception.Message)" } })
    $U.LnkTick = New-Ctl "CheckBox" $pg 40 268 300 48 "Desktop shortcut"; $U.LnkTick.Checked = $true; $U.LnkTick.BackColor = $U.Bg
    $U.LnkTick.Add_Paint({ param($s, $e) try { Draw-Switch $s $e.Graphics } catch {} })
    $U.PlayBtn = New-Btn $pg "PLAY" 500 268 180 48 "red"; $U.PlayBtn.Font = $U.Main
    $U.PlayBtn.Add_Click({ try { Start-Game } catch { Write-UiLog "window: $($_.Exception.Message)" } })
    $U.Shown = 0.0
    Set-WorkMode "run"
}
# With the lines shown, everything over them moves up.
function Show-Details([bool]$on) {
    $U = $script:U
    $up = $(if ($on) { 82 } else { 0 })
    $U.NowL.Top = S (96 - $up); $U.PctL.Top = S (96 - $up); $U.Bar.Top = S (150 - $up); $U.DoL.Top = S (164 - $up); $U.TimeL.Top = S (164 - $up)
    $U.NoteL.Top = S (150 - $(if ($on) { 130 } else { 0 }))
    $U.List.Visible = $on
    $U.List.Invalidate()
}
function Draw-List($c, [Drawing.Graphics]$g) {
    $U = $script:U
    $g.SmoothingMode = "AntiAlias"; $g.Clear($U.Bg)
    $p = Get-Round 0 0 ($c.ClientSize.Width - 1) ($c.ClientSize.Height - 1) (S 5)
    $br = New-Object Drawing.SolidBrush($U.Card); $g.FillPath($br, $p); $br.Dispose(); $p.Dispose()
    $h = $U.Mono.Height + (S 1); $n = [int][math]::Floor(($c.ClientSize.Height - (S 14)) / $h); $y = S 7
    $from = [math]::Max(0, $U.Lines.Count - $n)
    for ($i = $from; $i -lt $U.Lines.Count; $i++) {
        [Windows.Forms.TextRenderer]::DrawText($g, $U.Lines[$i].Replace("`t", "  ").TrimEnd(), $U.Mono, (New-Object Drawing.Rectangle((S 10), $y, ($c.ClientSize.Width - (S 20)), $h)), $U.Dim, [Windows.Forms.TextFormatFlags]"Left, SingleLine, NoPrefix, EndEllipsis, NoPadding")
        $y += $h
    }
}
function Draw-Switch($c, [Drawing.Graphics]$g) {
    $U = $script:U
    $g.SmoothingMode = "AntiAlias"; $g.Clear($U.Bg)
    $w = S 40; $h = S 22; $y = [int](($c.ClientSize.Height - $h) / 2)
    $p = Get-Round 1 $y ($w - 2) ($h - 1) (($h - 1) / 2.0)
    $br = New-Object Drawing.SolidBrush($(if ($c.Checked) { $U.Red } else { $U.Hot })); $g.FillPath($br, $p); $br.Dispose()
    if ($c.Focused -and $U.Keys) { $pen = New-Object Drawing.Pen($U.Text, [float](1.5 * $U.K)); $g.DrawPath($pen, $p); $pen.Dispose() }
    $p.Dispose()
    $k = S 14; $kx = if ($c.Checked) { $w - $k - (S 5) } else { S 5 }
    $br = New-Object Drawing.SolidBrush($(if ($c.Checked) { [Drawing.Color]::White } else { $U.Dim })); $g.FillEllipse($br, $kx, ($y + ($h - $k) / 2), $k, $k); $br.Dispose()
    [Windows.Forms.TextRenderer]::DrawText($g, $c.Text, $c.Font, (New-Object Drawing.Rectangle(($w + (S 12)), 0, ($c.ClientSize.Width - $w - (S 12)), $c.ClientSize.Height)), $U.Text, [Windows.Forms.TextFormatFlags]"Left, VerticalCenter, SingleLine, NoPrefix")
}
# "run" (working), "fail" (stopped by a problem), "stop" (stopped by the player), "done", "no" (this PC can't run the game).
function Set-WorkMode([string]$mode) {
    $U = $script:U
    $U.Mode = $mode
    $bad = $mode -eq "fail" -or $mode -eq "no"
    $U.NowL.Visible = -not $bad; $U.Bar.Visible = -not $bad; $U.NoteL.Visible = $bad
    $U.PctL.Visible = ($mode -eq "run"); $U.TimeL.Visible = ($mode -eq "run"); $U.DoL.Visible = ($mode -eq "run"); $U.CancelBtn.Visible = ($mode -eq "run")
    $U.MoreBtn.Visible = ($mode -eq "run" -or $mode -eq "fail" -or $mode -eq "stop")
    if (-not $U.MoreBtn.Visible -and $U.List.Visible) { Show-Details $false }
    $U.Report.Visible = ($mode -eq "fail"); $U.RetryBtn.Visible = ($mode -eq "fail" -or $mode -eq "stop")
    $U.RetryBtn.Text = $(if ($mode -eq "stop") { "Continue" } else { "Try again" })
    $U.PlayBtn.Visible = ($mode -eq "done"); $U.LnkTick.Visible = ($mode -eq "done")
    $U.Form.AcceptButton = $(if ($mode -eq "done") { $U.PlayBtn } elseif ($U.RetryBtn.Visible) { $U.RetryBtn } else { $null })
    # The PC stays awake while the install works.
    try { [void][Gt5Ui.Native]::SetThreadExecutionState($(if ($mode -eq "run" -and $U.Page -eq "work") { [uint32]2147483649 } else { [uint32]2147483648 })) } catch {}
}
function Show-Blocked([string]$text) {
    $script:U.NoteL.Text = $text
    Set-WorkMode "no"
    Show-Page "work"
}
# What the tools print: for a report.
function Add-Detail([string]$l) {
    $U = $script:U
    $U.Lines.Add($l); $U.ListNew = $true
    if ($U.Lines.Count -gt 3000) { $U.Lines.RemoveRange(0, 500) }
}
function Copy-Details {
    $U = $script:U
    $n = [math]::Min(300, $U.Lines.Count)
    $tail = if ($n -gt 0) { $U.Lines.GetRange($U.Lines.Count - $n, $n).ToArray() } else { @() }
    $head = "GT5-Installer, $(Get-Date -Format 'yyyy-MM-dd HH:mm')`r`nStopped: $($U.StopText)`r`n"
    if ([int]$U.StopStep -ge 1) { $head += "Step: $($U.StopStep) of $Total ($($StepTitles[[int]$U.StopStep - 1]))`r`n" }
    if ($U.StopFix) { $head += "What to do: $($U.StopFix)`r`n" }
    if ($U.StopKey) { $head += "From the log: $($U.StopKey)`r`n" }
    [Windows.Forms.Clipboard]::SetText($head + "The whole log: $LogPath`r`n`r`n" + [string]::Join("`r`n", $tail))
}

# ---- One bar for the whole install ------------------------------------------------------------------------
# Each step's share is the time it should take on this PC, in seconds: the first page's estimate, then what the step
# itself says when it starts ("About N minutes on this PC").
function Set-Shares {
    $U = $script:U
    $upd = $U.Dest -and $U.Dest.Existing -and -not (Test-Mark $U.Dest.Full "started")
    $e = if ($script:EstSecs) { $script:EstSecs } else { @{ Lift = 600; Build = 1800 } }
    $tc = @($U.LicParts | Where-Object { $_.Id -eq "msvc" }).Count -gt 0
    $U.Share = @(5, $(if ($upd) { 30 } else { 60 }), $(if ($tc) { 900 } elseif ($upd) { 5 } else { 40 }), $(if ($U.Dest -and $U.Dest.HasGame) { 2 } else { 200 }), 10, [double]$e.Lift, [double]$e.Build)
    $U.Part = 0.0; $U.Shown = 0.0; $U.TimeT = 0
    $U.Guess = $upd   # what an update has to build again is known with setup.ps1's estimate: no time before that
}
# How far the running step is (0 to 1). It never goes back: a step has several parts, each with its own figure.
function Get-Part {
    $U = $script:U
    if ($U.Cur -lt 1) { return 0.0 }
    $q = $U.Pct
    # Between two figures it goes on, by the time this part should take, towards what the engine named.
    if ($q -ge 0 -and $U.PctTo -gt $q) { $q += ($U.PctTo - $q) * 0.95 * (1 - [math]::Exp(-((Get-Date) - $U.PctT).TotalSeconds / [math]::Max(1.0, $U.PctSec))) }
    $p = if ($q -ge 0) { 0.98 * $q / 100 } else { 0.9 * (1 - [math]::Exp(-((Get-Date) - $U.StepT0).TotalSeconds / [math]::Max(3.0, $U.Share[$U.Cur - 1]))) }
    if ($p -gt $U.Part) { $U.Part = $p }
    return $U.Part
}
function Update-Bar {
    $U = $script:U
    $all = 0.0; $have = 0.0; $later = 0.0; $part = Get-Part
    for ($i = 0; $i -lt $Total; $i++) {
        $s = [double]$U.Share[$i]; $all += $s
        if ($i -lt $U.Cur - 1) { $have += $s } elseif ($i -eq $U.Cur - 1) { $have += $s * $part } else { $later += $s }
    }
    $to = [math]::Min(0.99, $have / $all)
    if ($to -gt $U.Shown) { $U.Shown += ($to - $U.Shown) * 0.2; $U.Bar.Invalidate() }
    $t = "$([int][math]::Floor(100 * $U.Shown)) %"
    if ($U.PctL.Text -ne $t) { $U.PctL.Text = $t }
    # What runs, its count, and its time.
    $d = $U.What; if ($U.Count) { $d = "$d $($U.Count)".Trim() }
    if ($d) { $el = ((Get-Date) - $U.WhatT).TotalSeconds; if ($el -ge 1) { $d += "   " + (Format-Span $el) } }
    if ($U.DoL.Text -ne $d) { $U.DoL.Text = $d }
    # The time left, now and then: this step by its own figure once it has one, the later ones by their share.
    if ([Environment]::TickCount - $U.TimeT -gt 5000 -or $U.TimeT -eq 0) {
        $U.TimeT = [Environment]::TickCount
        $left = if ($U.Cur -ge 1) { $U.Share[$U.Cur - 1] * (1 - $part) } else { 0 }
        if ($U.EtaBase -and $U.Pct -gt $U.EtaBase.P + 1) {
            $el = ((Get-Date) - $U.EtaBase.T).TotalSeconds
            # (the first few points say little: they count for more as they become more)
            if ($el -gt 15) { $k = [math]::Min(1.0, ($U.Pct - $U.EtaBase.P) / 25); $left = (1 - $k) * $left + $k * $el * (100 - $U.Pct) / ($U.Pct - $U.EtaBase.P)
                # A slow drive or connection: the step gets as much of the bar as it takes, once that doesn't hold the bar up.
                $takes = ((Get-Date) - $U.StepT0).TotalSeconds + $left
                if ($U.Cur -le 4 -and $part -gt $U.Shown -and $takes -gt $U.Share[$U.Cur - 1]) { $U.Share[$U.Cur - 1] = $takes }
            }
        }
        $U.TimeL.Text = $(if ($U.Guess -and $U.Cur -lt 7) { "" } else { Format-Minutes ($left + $later) })
    }
}

# ---- Finished ---------------------------------------------------------------------------------------------
function Show-Finish([string]$base, [string]$kind) {
    $U = $script:U
    $U.Base = $base
    $U.NowL.Text = "Installed"; $U.Shown = 1.0; $U.Bar.Invalidate()
    if ($kind -eq "nobuild") { $U.LnkTick.Checked = $false }
    $U.PlayBtn.Enabled = (Test-Path -LiteralPath (Join-Path $base "GT5Launcher.exe")) -or (Test-Path -LiteralPath (Join-Path $base "GT5\build\gt5.exe"))
    Set-WorkMode "done"
    Request-Snap "fin"
    if (-not $U.SnapDir) { $U.Form.Activate() }
}
function Set-ShortcutChoice {
    $U = $script:U
    if ($U.LnkDone -or -not $U.Base) { return }
    $U.LnkDone = $true
    if ($U.LnkTick.Checked) { try { $l = New-Shortcut $U.Base; Write-UiLog "Shortcut: $l" } catch { Write-UiLog "Shortcut failed: $($_.Exception.Message)" } }
}
function Start-Game {
    $U = $script:U
    Set-ShortcutChoice
    $launcher = Join-Path $U.Base "GT5Launcher.exe"
    if (Test-Path -LiteralPath $launcher) { Start-Process -FilePath $launcher -WorkingDirectory $U.Base }
    else { Start-Process -FilePath (Join-Path $U.Base "GT5\play.bat") -WorkingDirectory (Join-Path $U.Base "GT5") }
    $U.Form.Close()
}

# ---- The engine, from the window --------------------------------------------------------------------------
function Start-Engine {
    $U = $script:U
    for ($i = 0; $i -lt $Total; $i++) { $U.St[$i] = "wait" }
    $U.Cur = 0; $U.Pct = -1; $U.PctTo = -1; $U.What = ""; $U.Count = ""; $U.WhatT = Get-Date
    $U.StopText = ""; $U.StopStep = 0; $U.StopKey = ""; $U.StopFix = ""; $U.Done = $null; $U.Mounted = $null; $U.EtaBase = $null
    $U.StepT0 = Get-Date; $U.RunT0 = Get-Date; $U.ExitSeen = 0; $U.LastSnapT = [Environment]::TickCount
    $U.NowL.Text = $StepTitles[0]
    Set-Shares
    Set-WorkMode "run"
    $psi = New-Object Diagnostics.ProcessStartInfo (Join-Path $PSHOME "powershell.exe")
    $psi.Arguments = '-NoProfile -ExecutionPolicy Bypass -Command "iex ([IO.File]::ReadAllText($env:GT5_INSTALLER))"'
    $psi.UseShellExecute = $false; $psi.CreateNoWindow = $true
    $psi.RedirectStandardInput = $true; $psi.RedirectStandardOutput = $true; $psi.RedirectStandardError = $true
    $psi.StandardOutputEncoding = $Utf8; $psi.StandardErrorEncoding = $Utf8
    $psi.EnvironmentVariables["GT5_INSTALLER_ROLE"] = "engine"
    foreach ($kv in @(@("GT5_INSTALL_GAME", $U.Choice.Game), @("GT5_INSTALL_DEST", $U.Choice.Dest), @("GT5_INSTALL_ACCEPTED", $U.Accepted))) {
        if ($kv[1]) { $psi.EnvironmentVariables[$kv[0]] = $kv[1] } elseif ($psi.EnvironmentVariables.ContainsKey($kv[0])) { $psi.EnvironmentVariables.Remove($kv[0]) }
    }
    Write-UiLog ""; Write-UiLog "---- Install started $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss'): game '$($U.Choice.Game)', folder '$($U.Choice.Dest)'"
    Add-Detail "Installing to $($U.Choice.Dest)"
    try { $U.Proc = [Diagnostics.Process]::Start($psi) }
    catch { $U.Proc = $null; $U.StopText = "The installer couldn't start its work ($($_.Exception.Message))."; Show-Failed $U.StopText; return }
    $U.Streams = @($U.Proc.StandardOutput, $U.Proc.StandardError)
    $U.Reads = @($U.Streams[0].ReadLineAsync(), $U.Streams[1].ReadLineAsync())
}
function Restart-Install {
    $U = $script:U
    # A stop about one of the choices goes back to them; anything else carries on at once.
    if ($U.Mode -eq "fail" -and ([int]$U.StopStep -lt 1 -or $U.StopText -match '(?i)\bchoose\b')) { $U.GamePick = $null; Show-Page "pick"; & $U.Check; return }
    Add-Detail ""; Add-Detail "---- Trying again"
    & $U.Check
    if ($U.Dest -and $U.Dest.Ok) { $U.Base = $U.Dest.Full }
    elseif ($U.Dest) { Show-Page "pick"; return }
    Start-Engine
}
# Stops the engine and everything it started (git, Python, the compiler), then tidies what a cut
# could leave behind: a mounted .iso, git's lock files.
function Stop-Engine {
    $U = $script:U
    $p = $U.Proc
    if ($p -and -not $p.HasExited) {
        try {
            $k = New-Object Diagnostics.ProcessStartInfo "taskkill.exe", "/T /F /PID $($p.Id)"
            $k.UseShellExecute = $false; $k.CreateNoWindow = $true
            $kp = [Diagnostics.Process]::Start($k); [void]$kp.WaitForExit(15000)
        } catch {}
        try { [void]$p.WaitForExit(5000) } catch {}
    }
    $U.Proc = $null
    if ($U.Mounted) { Dismount-Iso $U.Mounted; $U.Mounted = $null }
    Remove-GitLocks $U.Base 0
}
# Continue, or the installer started again, goes on from there. -Ask: one question while it converts or builds, which is the long part.
# True when nothing works any more.
function Request-Cancel([switch]$Ask) {
    $U = $script:U
    if (-not $U.Proc) { return $true }
    if ($Ask -and $U.Cur -ge 6 -and -not $U.SnapDir) {
        if ([Windows.Forms.MessageBox]::Show($U.Form, "Stop? The next start goes on from here.", "Gran Turismo 5", "YesNo", "None", "Button2") -ne "Yes") { return $false }
        if (-not $U.Proc) { return $true }
    }
    Write-UiLog "Stopped from the window ($(Get-Date -Format HH:mm:ss))."
    $U.Form.Cursor = "WaitCursor"
    Stop-Engine
    $U.Form.Cursor = "Default"
    if ($U.Cur -ge 1) { $U.St[$U.Cur - 1] = "stop" }
    $U.NowL.Text = "Stopped"
    Set-WorkMode "stop"
    Request-Snap "stopped"
    return $true
}
# A stop: one line. A known failure says what to do about it, any other what didn't work; the rest (the step, the line
# of the tools' output that matters, the log) goes with Report.
function Show-Failed([string]$msg) {
    $U = $script:U
    if ($U.Cur -ge 1 -and $U.St[$U.Cur - 1] -eq "run") { $U.St[$U.Cur - 1] = "fail" }
    $m = $(if ($U.StopFix) { $U.StopFix } else { $msg.Trim() })
    if ($m.Length -gt 0) { $m = $m.Substring(0, 1).ToUpper() + $m.Substring(1) }
    $U.NoteL.Text = $m
    Set-WorkMode "fail"
    if ($U.Page -ne "work") { Show-Page "work" }
    Request-Snap "failed"
    if (-not $U.SnapDir) { $U.Form.Activate() }
}

function On-EngineLine([string]$l) {
    $U = $script:U
    if ($l.Length -gt 0 -and $l[0] -eq [char]0xFEFF) { $l = $l.Substring(1) }
    if (-not $l.StartsWith("@@gt5`t")) { Add-Detail $l; Write-UiLog $l; return }
    $f = $l.Split("`t")
    $now = Get-Date
    switch ($f[1]) {
        "step" {
            $n = [int]$f[2]
            if ($U.Cur -ge 1 -and $U.St[$U.Cur - 1] -eq "run") { $U.St[$U.Cur - 1] = "done"; Write-UiLog "  ($(Format-Span ($now - $U.StepT0).TotalSeconds))" }
            $U.Cur = $n; $U.St[$n - 1] = "run"; $U.StepT0 = $now; $U.Pct = -1; $U.PctTo = -1; $U.What = ""; $U.Count = ""; $U.WhatT = $now; $U.EtaBase = $null; $U.Part = 0.0; $U.TimeT = 0
            if ($f[3] -match '^About (\d+) minutes on this PC') { $U.Share[$n - 1] = 60.0 * [int]$Matches[1] }
            $U.NowL.Text = $StepTitles[$n - 1]
            $h = "[$n/$Total] $($StepTitles[$n - 1])"
            Add-Detail ""; Add-Detail $h; Write-UiLog ""; Write-UiLog "$h  ($(Get-Date -Format HH:mm:ss))"
            Request-Snap "step$n"
        }
        "end" { $U.St[[int]$f[2] - 1] = $f[3]; Add-Detail "  $($f[4])"; Write-UiLog "  $($f[4])" }
        "now" {
            if ($f.Count -gt 3 -and $U.Cur -ge 1 -and $f[3] -match '^About (\d+) minutes on this PC') { $U.Share[$U.Cur - 1] = 60.0 * [int]$Matches[1] }
            $U.EtaBase = $null
            Add-Detail "  $($f[2])..."; Write-UiLog "  $($f[2])..."
        }
        "pct" {
            $p = [double]::Parse($f[2], [Globalization.CultureInfo]::InvariantCulture)
            if ($p -ge 0 -and ($null -eq $U.EtaBase -or $p -lt $U.Pct)) { $U.EtaBase = @{ P = $p; T = $now } }
            $U.Pct = $p; $U.PctT = $now; $U.PctTo = -1; $U.PctSec = 1
            if ($f.Count -gt 5) { $U.PctTo = [double]::Parse($f[4], [Globalization.CultureInfo]::InvariantCulture); $U.PctSec = [double]::Parse($f[5], [Globalization.CultureInfo]::InvariantCulture) }
            $U.Count = $(if ($f.Count -gt 3) { $f[3] } else { "" })
        }
        "what" { $U.What = $f[2]; $U.Count = ""; $U.WhatT = $now }
        "share" { $U.Share[[int]$f[2] - 1] = [double]$f[3]; $U.TimeT = 0; $U.Guess = $false }
        "note" { Add-Detail "  $($f[2])"; Write-UiLog "  Note: $($f[2])" }
        "stop" {
            $U.StopText = $f[2]; Add-Detail "Stopped: $($f[2])"; Write-UiLog ""; Write-UiLog "Stopped: $($f[2])"
            if ($f.Count -gt 3 -and $f[3] -match '^\d+$') { $U.StopStep = [int]$f[3] }
            if ($f.Count -gt 4) { $U.StopKey = $f[4] }
            if ($f.Count -gt 5) { $U.StopFix = $f[5] }
            if ([int]$U.StopStep -ge 1) { Write-UiLog "  Step: $($U.StopStep) of $Total ($($StepTitles[[int]$U.StopStep - 1]))" }
            if ($U.StopFix) { Add-Detail "  What to do: $($U.StopFix)"; Write-UiLog "  What to do: $($U.StopFix)" }
            if ($U.StopKey) { Add-Detail "  From the log: $($U.StopKey)"; Write-UiLog "  From the log: $($U.StopKey)" }
        }
        "resume" { Write-UiLog "  $($f[2])" }
        "done" { $U.Done = @{ Base = $f[2]; Kind = $f[3] }; Write-UiLog "Done ($($f[3])): $($f[2])" }
        "lost" { Add-Detail "  $($f[2])"; Write-UiLog "  Left out: $($f[2])" }
        "mount" { $U.Mounted = $f[2] }
        "unmount" { $U.Mounted = $null }
    }
}
function On-EngineExit {
    $U = $script:U
    $code = 0; try { $code = $U.Proc.ExitCode } catch {}
    try { $U.Proc.Dispose() } catch {}
    $U.Proc = $null
    $U.Mounted = $null   # the engine dismounts it itself when it ends normally
    Write-UiLog "(the work ended with code $code, $(Get-Date -Format HH:mm:ss))"
    # The log into the install's GT5\logs, for the launcher's report.
    Save-InstallLog $U.Base
    if ($U.Done) { Show-Finish $U.Done.Base $U.Done.Kind; return }
    if (-not $U.StopText) { $U.StopText = "The install stopped (code $code)."; $U.StopStep = $U.Cur }
    Show-Failed $U.StopText
}

function On-Tick {
    $U = $script:U
    $p = $U.Proc
    if ($p) {
        $n = 0
        for ($k = 0; $k -lt 2; $k++) {
            while ($n -lt 400) {
                $t = $U.Reads[$k]
                if ($null -eq $t -or -not $t.IsCompleted) { break }
                $line = $null; try { $line = $t.Result } catch {}
                if ($null -eq $line) { $U.Reads[$k] = $null; break }
                $U.Reads[$k] = $U.Streams[$k].ReadLineAsync()
                On-EngineLine $line
                $n++
            }
        }
        if ($U.Proc -and $U.Proc.HasExited) {
            if ($null -eq $U.Reads[0] -and $null -eq $U.Reads[1]) { On-EngineExit }
            elseif ($U.ExitSeen -eq 0) { $U.ExitSeen = [Environment]::TickCount }
            elseif (([Environment]::TickCount - $U.ExitSeen) -gt 3000) { On-EngineExit }
        }
    }
    if ($U.Page -eq "work" -and $U.Mode -eq "run" -and $U.Proc) { Update-Bar }
    if ($U.ListNew -and $U.List.Visible) { $U.ListNew = $false; $U.List.Invalidate() }
    if ($U.Page -eq "pick" -and $U.CheckAt -and [Environment]::TickCount -ge $U.CheckAt) { & $U.Check }
    # Test hooks.
    if ($U.SnapDue -and [Environment]::TickCount -ge $U.SnapDue) {
        $name = $U.SnapName; $U.SnapDue = 0
        Save-Snap $name
        if ($name -eq "pick" -and $env:GT5_INSTALL_AUTOGO -and -not $U.AutoWent) { $U.AutoWent = $true; Start-Install }
        if ($name -eq "pick" -and $U.Page -eq "pick" -and $env:GT5_INSTALL_AUTOCLOSE) { $U.Form.Close() }
        elseif ($env:GT5_INSTALL_AUTOCLOSE -and -not $U.Proc -and $U.Page -eq "work" -and $U.Mode -ne "run") { $U.Form.Close() }
    }
    if ($U.SnapDir -and $U.Proc -and $U.Page -eq "work" -and ([Environment]::TickCount - $U.LastSnapT) -gt 20000) { $U.LastSnapT = [Environment]::TickCount; Save-Snap "work-step$($U.Cur)" }
    if ($env:GT5_INSTALL_TESTCANCEL -and $U.Proc -and -not $U.TestCancelled -and ((Get-Date) - $U.RunT0).TotalSeconds -ge [double]$env:GT5_INSTALL_TESTCANCEL) {
        $U.TestCancelled = $true; [void](Request-Cancel)
    }
}

# =====================================================================================================
if ($Role -eq "lib") { return }   # testing: only the functions above, nothing runs
if ($Role -eq "ui") {
    try { Show-Window }
    catch {
        $m = "The installer's window hit an error: $($_.Exception.Message) (line $($_.InvocationInfo.ScriptLineNumber))."
        try { [IO.File]::AppendAllText($LogPath, "`r`n$m`r`n") } catch {}
        try { [void][Windows.Forms.MessageBox]::Show("The installer stopped.`r`n$LogPath", "Gran Turismo 5") } catch {}
        if ($script:U.Proc) { Stop-Engine }
    }
    exit 0
}
Invoke-Engine
