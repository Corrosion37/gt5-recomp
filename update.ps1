# Update this GT5 Recomp install to the newest version, or switch to any other version (older too).
# Run it in PowerShell from the folder you cloned:
#   powershell -ExecutionPolicy Bypass -File update.ps1                     newest release (of your update channel)
#   powershell -ExecutionPolicy Bypass -File update.ps1 -List               list the versions
#   powershell -ExecutionPolicy Bypass -File update.ps1 -Version v0.1.0     switch to that version
#   powershell -ExecutionPolicy Bypass -File update.ps1 -Channel weekly     follow another update channel (stable,
#                                                                           weekly or test) and switch to its version
#   powershell -ExecutionPolicy Bypass -File update.ps1 -Back               back to the version this install had
#                                                                           before (in seconds while its build is kept)
#   powershell -ExecutionPolicy Bypass -File update.ps1 -Dev                newest changes not yet released
#   powershell -ExecutionPolicy Bypass -File update.ps1 -Test               the test build: changes still being
#                                                                           tried out, when there is one (plain
#                                                                           update.ps1 goes back to the release)
# -NoBuild switches without building (build later with GT5\scripts\build.cmd gt5); -Force re-lifts and
# rebuilds even when nothing changed. Easiest: the launcher's Update button, or double-click Update.bat.
# (-Relaunch <exe>: the launcher's Update button; this opens it again when done.)
# -Mods builds this version again for the game-code mods in GT5\mods (the launcher's Mods page does it after
# adding or removing one): re-lifted when they changed, then built, with no switch and nothing fetched.
#
# Update channels: test = every release as it comes out (an install that never chose one follows it, so a plain
# update gives the newest release, as it always did), weekly = a release players have tried for a few days,
# stable = the one tried longest. The published channels.json says which release each one gives; this install's
# choice is in .gt5\channel.txt. A plain update never takes a release install to an older version by itself.
#
# Kept: your saves (GT5\hdd0), your game files, the shader cache, and edits you made to files such as
# play.bat (set aside during the switch and put back). The previous gt5.exe is kept as
# GT5\build\gt5.previous.exe, and after a switch of versions the small files built with it too (.gt5\previous),
# so going back to that version takes seconds (-Back). The slow re-lift only runs when a version changes the lift
# tools; otherwise only the changed code is rebuilt. The game is built with both renderers (Vulkan's libraries are
# fetched once, also for an install made before that), and its add-ons are built again for the new version.
# (-AfterSwitch -PrevVersion -PrevCommit -NewLabel: used by update.ps1 itself. When the version it switched to has a
# different update.ps1, that one does the rest, so each update runs the new version's own steps.)
param([string]$Version, [switch]$List, [switch]$Dev, [switch]$Test, [switch]$NoBuild, [switch]$Force, [switch]$Here, [switch]$Mods, [string]$Relaunch,
      [string]$Channel, [switch]$Back,
      [switch]$AfterSwitch, [string]$PrevVersion, [string]$PrevCommit, [string]$NewLabel)
# -Mods: no switch (as -Here), but on to the re-lift and the build.
if ($Mods) { $Here = $true }
# This file as it was when it started: after the switch, a different one on disk is the new version's.
$selfHash = $null
try { $selfHash = (Get-FileHash -LiteralPath $PSCommandPath -Algorithm SHA256).Hash } catch {}
# Errors are checked through exit codes: with "Stop", Windows PowerShell turns git's progress messages
# on stderr into errors.
$ErrorActionPreference = "Continue"
# Another Python's settings (Anaconda, QGIS and others set these for everyone) would make the port's own Python load
# that one's libraries: not for this run or anything it starts.
Remove-Item Env:PYTHONHOME, Env:PYTHONPATH -ErrorAction SilentlyContinue
# On a drive that doesn't record who owns a file (exFAT, FAT32, many USB and network drives) git refuses
# to work in the install folder ("detected dubious ownership", #41). Trust it for git run from here and
# what this starts, through git's environment config; the player's own git settings stay as they are.
if ($env:GT5_GIT_SAFE -ne "1") {
    $gn = 0; if ("$env:GIT_CONFIG_COUNT" -match '^\d+$') { $gn = [int]$env:GIT_CONFIG_COUNT }
    Set-Item "env:GIT_CONFIG_KEY_$gn" "safe.directory"; Set-Item "env:GIT_CONFIG_VALUE_$gn" "*"
    $env:GIT_CONFIG_COUNT = "$($gn + 1)"; $env:GT5_GIT_SAFE = "1"
}
$base = $PSScriptRoot
# The temporary folder of everything this starts (Python, pip, the compiler): this folder's .gt5\tmp when the PC's own
# trips the tools up (missing, letters outside plain ASCII in its path, a short 8.3 name such as USERNA~1).
# GT5-Installer.bat and setup.ps1 do the same.
if ($base -notmatch '[^\x20-\x7E]' -and ((-not $env:TEMP) -or -not (Test-Path -LiteralPath $env:TEMP) -or $env:TEMP -match '[^\x20-\x7E]|~\d')) {
    $env:TEMP = Join-Path $base ".gt5\tmp"; $env:TMP = $env:TEMP
    New-Item -ItemType Directory -Force -Path $env:TEMP | Out-Null
}
# Git: the PC's own, else the port's own portable copy in tools\git (get-git.ps1; nothing installed in Windows).
$ownGit = Join-Path $base "tools\git\cmd"
if (-not (Get-Command git -ErrorAction SilentlyContinue) -and (Test-Path -LiteralPath (Join-Path $ownGit "git.exe"))) { $env:Path = "$ownGit;$env:Path" }
$gt5 = Join-Path $base "GT5"
$rc = Join-Path $base "ps3recomp"
$state = Join-Path $base ".gt5"
$backups = Join-Path $base "backups"
$py = Join-Path $base "venv\Scripts\python.exe"
$stamp = Get-Date -Format "yyyy-MM-dd_HHmm"
$fallbackBase = "4e8f3ca87a3e1d87bb83b8b7e9348fe2685cd514"   # versions from before ps3recomp-base.txt existed

# Started from the launcher: open it again at the end; after a failure, wait so the message can be read.
function Finish([int]$code) {
    if ($Relaunch) {
        if ($code -ne 0) { Write-Host ""; Read-Host "Press Enter to close this window" | Out-Null }
        if (Test-Path -LiteralPath $Relaunch) { Start-Process -FilePath $Relaunch }
    }
    exit $code
}
function Fail([string]$m) { Write-Host "update: $m" -ForegroundColor Red; Finish 1 }
# The game was changed to another version (a game update, the launcher's Help page) and isn't built for it yet: this run
# builds it, and GT5\scripts\version_change.ps1 keeps the version before until that is done (setup.ps1 does the same).
$verChange = Join-Path $gt5 "scripts\version_change.ps1"
$verMark = Join-Path $state "version-change.txt"
function Invoke-VersionChange([string]$what) {
    if (-not (Test-Path -LiteralPath $verMark) -or -not (Test-Path -LiteralPath $verChange)) { return 0 }
    & powershell -NoProfile -ExecutionPolicy Bypass -File $verChange "-$what" -Gt5 $gt5 -Owner $PID | Out-Host
    return $LASTEXITCODE
}
function Warn([string]$m) { Write-Host $m -ForegroundColor Yellow }
# This folder was moved or copied (to an SSD, another drive): its Python environment still names the Python it was
# made from at the old place, and doesn't start there any more (or would use the other copy's). GT5\scripts\own_folder.ps1
# puts that right, with the other files that name the old place. Where that isn't enough it is made again
# here from the port's own Python, which moved along in tools\python; the pip step further down fills it. The build
# folder is set up again by scripts\build.cmd. Game files, saves and settings move as they are.
function Repair-MovedVenv {
    $ownFolder = Join-Path $gt5 "scripts\own_folder.ps1"
    if (Test-Path -LiteralPath $ownFolder) { . $ownFolder; if (Repair-OwnFolder $base) { return } }
    $cfg = Join-Path $base "venv\pyvenv.cfg"
    if (-not (Test-Path -LiteralPath $cfg)) { return }
    # Python writes pyvenv.cfg in UTF-8 (in the PC's code page a folder name outside plain ASCII never matched).
    $vh = ((Get-Content -LiteralPath $cfg -Encoding UTF8 | Where-Object { $_ -match '^\s*home\s*=' } | Select-Object -First 1) -replace '^\s*home\s*=\s*', '').Trim().TrimEnd('\')
    $own = Join-Path $base "tools\python"
    $otherCopy = ($vh -match '\\tools\\python$') -and -not ($vh -ieq $own)
    if (-not $vh -or ((Test-Path -LiteralPath (Join-Path $vh "python.exe")) -and -not $otherCopy)) { return }
    Write-Host "Folder moved: setting up Python again..."
    Remove-Item -LiteralPath (Join-Path $base "venv") -Recurse -Force -ErrorAction SilentlyContinue
    if (Test-Path -LiteralPath (Join-Path $own "python.exe")) { & (Join-Path $own "python.exe") -m venv (Join-Path $base "venv") }
    if (-not (Test-Path -LiteralPath $py)) { Warn "Python couldn't be set up again. Run setup.bat in this folder." }
}
Repair-MovedVenv
function Describe {
    if (-not (Test-Path (Join-Path $base ".git"))) {
        # A copy without git's folder (Get-LostVersions) keeps the name it has.
        if (Get-LostVersions) { return (Get-FirstLine (Join-Path $state "version.txt")) }
        return "a downloaded copy (not a git clone)"
    }
    $t = git -C $base describe --tags --exact-match HEAD 2>$null
    if ($t) { return $t }
    $d = git -C $base describe --tags 2>$null
    if ($d) { return "development build $d" }
    return "development build $(git -C $base rev-parse --short HEAD)"
}
function Read-Base([string]$file) {
    if (Test-Path $file) { return (Get-Content $file -Raw).Trim() }
    return $fallbackBase
}
# The game's last start on this PC stopped because it was built for a processor with more than this one has (a copy
# moved here from another PC): GT5\logs\play.err newer than build\gt5.exe, with src\gt5_cpuguard.c's line at its top.
# Then an update builds the game again even when the version is the same (scripts\build.cmd picks this PC's level),
# which is what the game's message and the launcher ask for. Never true on a PC whose game starts.
function Test-OtherCpuBuild {
    try {
        $err = Join-Path $gt5 "logs\play.err"; $exe = Join-Path $gt5 "build\gt5.exe"
        if (-not (Test-Path -LiteralPath $err) -or -not (Test-Path -LiteralPath $exe)) { return $false }
        if ((Get-Item -LiteralPath $err).LastWriteTimeUtc -le (Get-Item -LiteralPath $exe).LastWriteTimeUtc) { return $false }
        return [bool](Get-Content -LiteralPath $err -TotalCount 20 | Where-Object { $_ -match '^\[cpu\] built for \S+; this processor lacks .*built again' })
    } catch { return $false }
}
# An update that was stopped while it converted or built the game (the window closed, the PC went off, a build
# error) has already switched this folder to the new version, so the next one said "Already on ..." and the old game
# stayed. From the moment the converting and building start until the build is done there is a note in
# .gt5\build-pending.txt; while it is there, an update finishes the job even on the same version (and the launcher
# shows Finish).
$pendingFile = Join-Path $state "build-pending.txt"
# As it was before this run (this run writes it before its build; the version handed over to reads it the same way).
$switchFile = Join-Path $state "switch-pending.txt"
$pendingAtStart = (Test-Path -LiteralPath $pendingFile) -or (-not $AfterSwitch -and (Test-Path -LiteralPath $switchFile))

# ---- Update channels ------------------------------------------------------------------------------------------
# channels.json at the top of the published repository names the release each channel gives (ship.ps1 moves test
# with each release; promote.ps1 moves weekly and stable). This install's choice: .gt5\channel.txt (-Channel, or
# the launcher up to 1.0.3); none = test, the newest release. A channel with no release named gives the next faster
# one's (stable -> weekly -> test); a file that can't be read gives the newest release, as before channels.
$channelFile = Join-Path $state "channel.txt"
$channelNames = @("stable", "weekly", "test")
function Get-MyChannel {
    try {
        if (Test-Path -LiteralPath $channelFile) {
            $c = "$(Get-Content -LiteralPath $channelFile -TotalCount 1)".Trim().ToLowerInvariant()
            if ($channelNames -contains $c) { return $c }
        }
    } catch { }
    return "test"
}
# GT5_UPDATE_CHANNELS_FILE: a channels.json on this PC instead of the published one (tests only).
function Read-Channels {
    $raw = ""
    if ($env:GT5_UPDATE_CHANNELS_FILE) {
        try { $raw = [IO.File]::ReadAllText($env:GT5_UPDATE_CHANNELS_FILE) } catch { }
    } else {
        $raw = (git -C $base show "origin/main:channels.json" 2>$null) -join "`n"
    }
    if (-not "$raw".Trim()) { return $null }
    try { return ($raw | ConvertFrom-Json) } catch { return $null }
}
function Get-ChannelTag($chans, [string]$name) {
    if (-not $chans -or -not $chans.channels) { return "" }
    $c = $chans.channels.$name
    $t = if ($c) { "$($c.tag)".Trim() } else { "" }
    if (-not $t -and $name -eq "stable") { return (Get-ChannelTag $chans "weekly") }
    if (-not $t -and $name -eq "weekly") { return (Get-ChannelTag $chans "test") }
    return $t
}
# A release taken back (channels.json "pulled"): an install on it may go to an older one.
function Test-Pulled($chans, [string]$tag) {
    if (-not $chans -or -not $tag) { return $false }
    return [bool](@($chans.pulled) | Where-Object { "$_" -eq $tag })
}
function ConvertTo-Ver([string]$t) {
    $m = [regex]::Match("$t", '^v(\d+)\.(\d+)\.(\d+)$')
    if (-not $m.Success) { return $null }
    return [version]("{0}.{1}.{2}" -f $m.Groups[1].Value, $m.Groups[2].Value, $m.Groups[3].Value)
}
function Test-TagHere([string]$tag) {
    if (-not $tag) { return $false }
    git -C $base rev-parse -q --verify "refs/tags/$tag" 2>$null | Out-Null
    return ($LASTEXITCODE -eq 0)
}
function Get-NewestTag { return (git -C $base tag --list "v*" --sort=-v:refname | Select-Object -First 1) }

# ---- The build kept for going back ----------------------------------------------------------------------------
# A switch of versions keeps the build it replaces: GT5\build\gt5.previous.exe (as before) and, in .gt5\previous, the
# small files made with it (SDL2.dll and the DLSS, FSR and XeSS plug-ins next to the game, the launcher's three programs).
# .gt5\previous.txt says which version that build is; .gt5\built.txt says which version the build in place is. Going
# back to the kept version (-Back, the launcher's "Back to" button, or any switch to it) swaps the two builds with
# renames, in seconds, instead of converting and building. Only while the kept build still fits this PC's game: the
# same game executable (GT5\input\EBOOT.elf) and the same game-code mods as when it was built; otherwise that version
# is built as any update builds it. The debugging symbols (gt5.pdb, about 1 GB) are not kept. Saves, settings and
# the shader cache are never touched.
$keptDir = Join-Path $state "previous"
$keptInfo = Join-Path $state "previous.txt"
$builtInfo = Join-Path $state "built.txt"
$keptFiles = @("GT5\build\SDL2.dll", "GT5\build\gt5_upscale_dlss.dll", "GT5\build\gt5_upscale_fsr.dll", "GT5\build\gt5_upscale_xess.dll", "GT5Launcher.exe", "GT5Link.exe", "GT5CourseMaker.exe")
function Get-ElfHash {
    $e = Join-Path $gt5 "input\EBOOT.elf"
    if (-not (Test-Path -LiteralPath $e)) { return "none" }
    try { return (Get-FileHash -LiteralPath $e -Algorithm SHA256).Hash } catch { return "unreadable" }
}
# The game-code mods (a mod.json that has "patches", as scripts\lift_stamp.py counts them) are built into the game.
function Get-ModsHash {
    $sb = New-Object Text.StringBuilder
    $md = Join-Path $gt5 "mods"
    if (Test-Path -LiteralPath $md) {
        foreach ($d in (Get-ChildItem -LiteralPath $md -Directory -ErrorAction SilentlyContinue | Sort-Object Name)) {
            $f = Join-Path $d.FullName "mod.json"
            if (-not (Test-Path -LiteralPath $f)) { continue }
            $t = ""
            try { $t = [IO.File]::ReadAllText($f) } catch { continue }
            if ($t -notmatch '"patches"') { continue }
            [void]$sb.Append($d.Name).Append("`n").Append($t).Append("`n")
        }
    }
    $sha = [Security.Cryptography.SHA256]::Create()
    return ([BitConverter]::ToString($sha.ComputeHash([Text.Encoding]::UTF8.GetBytes($sb.ToString())))) -replace '-', ''
}
function Get-ExeStamp([string]$f) {
    if (-not (Test-Path -LiteralPath $f)) { return "" }
    $i = Get-Item -LiteralPath $f
    return "$($i.Length) $($i.LastWriteTimeUtc.Ticks)"
}
function Read-Info([string]$f) {
    $h = @{}
    if (-not (Test-Path -LiteralPath $f)) { return $h }
    foreach ($l in @(Get-Content -LiteralPath $f -ErrorAction SilentlyContinue)) {
        if ($l -match '^(\w+)\s+(.*)$') { $h[$Matches[1]] = $Matches[2].Trim() }
    }
    return $h
}
function Write-Info([string]$f, [hashtable]$h) {
    $lines = foreach ($k in @("version", "commit", "exe", "elf", "mods", "how", "made")) { if ($h.ContainsKey($k)) { "$k $($h[$k])" } }
    try { Set-Content -LiteralPath $f -Value $lines -Encoding ascii } catch { }
}
# The build in place, when .gt5\built.txt still describes it as a build of $commit: its description, else $null.
function Get-LiveBuild([string]$commit) {
    $b = Read-Info $builtInfo
    if (-not $commit -or $b.commit -ne $commit) { return $null }
    if ($b.exe -ne (Get-ExeStamp (Join-Path $gt5 "build\gt5.exe"))) { return $null }
    return $b
}
# After a build was put back: it is this version's and still fits the game executable and mods (then an update with
# nothing new says "Already on", although the converted code on disk is the other version's).
function Test-KeptBuildCurrent {
    $b = Get-LiveBuild ("$(git -C $base rev-parse HEAD 2>$null)".Trim())
    return [bool]($b -and $b.how -eq "kept" -and $b.elf -eq (Get-ElfHash) -and $b.mods -eq (Get-ModsHash))
}
# An install updated from a version without built.txt: the build in place counts as one of the version being left
# when no update was left unfinished, it was built on this PC's processor, and it is newer than the game executable
# and the game-code mods it would have been made from.
function Test-LiveBuildLikely {
    if ($pendingAtStart -or (Test-OtherCpuBuild)) { return $false }
    $exe = Join-Path $gt5 "build\gt5.exe"; $elf = Join-Path $gt5 "input\EBOOT.elf"
    if (-not (Test-Path -LiteralPath $exe) -or -not (Test-Path -LiteralPath $elf)) { return $false }
    $t = (Get-Item -LiteralPath $exe).LastWriteTimeUtc
    if ((Get-Item -LiteralPath $elf).LastWriteTimeUtc -gt $t) { return $false }
    $md = Join-Path $gt5 "mods"
    if (Test-Path -LiteralPath $md) {
        foreach ($d in (Get-ChildItem -LiteralPath $md -Directory -ErrorAction SilentlyContinue)) {
            $f = Join-Path $d.FullName "mod.json"
            if ((Test-Path -LiteralPath $f) -and (Get-Item -LiteralPath $f).LastWriteTimeUtc -gt $t) { return $false }
        }
    }
    return $true
}
# The kept build as .gt5\previous.txt describes it, when gt5.previous.exe is still that file: its description, else $null.
function Get-KeptBuild {
    $k = Read-Info $keptInfo
    if (-not $k.commit -or $k.exe -ne (Get-ExeStamp (Join-Path $gt5 "build\gt5.previous.exe"))) { return $null }
    return $k
}
# Before the build: the build in place becomes the kept one. A switch of versions keeps it with its small files
# when it is known to be a build of the version being left; the same version built again (mods, -Force, a game update)
# leaves a kept build of another version as it is. Otherwise gt5.previous.exe is a plain copy, as before.
$script:keptNow = ""
function Save-KeptBuild {
    $exe = Join-Path $gt5 "build\gt5.exe"; $prevExe = Join-Path $gt5 "build\gt5.previous.exe"
    if (-not (Test-Path -LiteralPath $exe)) { return }
    $old = $null
    if ($switched -and $fromCommit) {
        $old = Get-LiveBuild $fromCommit
        if (-not $old -and -not (Test-Path -LiteralPath $builtInfo) -and (Test-LiveBuildLikely)) {
            $old = @{ version = $from; commit = $fromCommit; elf = (Get-ElfHash); mods = (Get-ModsHash) }
        }
    }
    if (-not $old) {
        $k = Get-KeptBuild
        if (-not $switched -and $k) { $script:keptNow = $k.version; return }
        Copy-Item -LiteralPath $exe -Destination $prevExe -Force
        Remove-Item -LiteralPath $keptInfo -Force -ErrorAction SilentlyContinue
        return
    }
    try {
        Copy-Item -LiteralPath $exe -Destination $prevExe -Force -ErrorAction Stop
        New-Item -ItemType Directory -Force $keptDir | Out-Null
        foreach ($rel in $keptFiles) {
            $live = Join-Path $base $rel; $k = Join-Path $keptDir (Split-Path $rel -Leaf)
            if (Test-Path -LiteralPath $live) { Copy-Item -LiteralPath $live -Destination $k -Force -ErrorAction Stop }
            else { Remove-Item -LiteralPath $k -Force -ErrorAction SilentlyContinue }
        }
        $old.exe = Get-ExeStamp $prevExe; $old.how = "kept"; $old.made = Get-Date -Format "yyyy-MM-dd HH:mm"
        Write-Info $keptInfo $old
        $script:keptNow = $old.version
        Write-Host "Kept $($old.version) for going back."
    } catch {
        Remove-Item -LiteralPath $keptInfo -Force -ErrorAction SilentlyContinue
        Write-Host "  $from couldn't be kept ($($_.Exception.Message)). Going back builds it again."
    }
}
# After a successful build: what the build in place is.
function Save-BuiltInfo {
    $exe = Join-Path $gt5 "build\gt5.exe"
    if (-not (Test-Path -LiteralPath $exe)) { return }
    Write-Info $builtInfo @{ version = (Describe); commit = "$(git -C $base rev-parse HEAD 2>$null)".Trim(); exe = (Get-ExeStamp $exe)
                             elf = (Get-ElfHash); mods = (Get-ModsHash); how = "built"; made = (Get-Date -Format "yyyy-MM-dd HH:mm") }
}
# Going to the version of the kept build, after the switch of this folder: the two builds change places (renames).
# $true when done; $false = build it as any update does (the reason is said).
function Restore-KeptBuild([string]$toCommit) {
    if ($Force -or $NoBuild -or $Mods -or $pendingAtStart) { return $false }
    $k = Read-Info $keptInfo
    if (-not $k.commit -or $k.commit -ne $toCommit) { return $false }
    $exe = Join-Path $gt5 "build\gt5.exe"; $prevExe = Join-Path $gt5 "build\gt5.previous.exe"
    $why = ""
    if ($k.exe -ne (Get-ExeStamp $prevExe)) { $why = "GT5\build\gt5.previous.exe has changed since" }
    elseif ($k.elf -ne (Get-ElfHash)) { $why = "the game's executable has changed since (a game update)" }
    elseif ($k.mods -ne (Get-ModsHash)) { $why = "the game-code mods have changed since" }
    elseif (Test-OtherCpuBuild) { $why = "the game was built on a PC with another processor" }
    if ($why) { Write-Host "The kept $($k.version) doesn't fit ($why). Building it."; return $false }
    Write-Host "Putting back the build of $($k.version)..."
    $out = Get-LiveBuild $fromCommit   # the build being left, when built.txt vouches for it
    $swap = Join-Path $gt5 "build\gt5.swap.exe"
    try {
        Remove-Item -LiteralPath $swap -Force -ErrorAction SilentlyContinue
        if (Test-Path -LiteralPath $exe) { Move-Item -LiteralPath $exe -Destination $swap -ErrorAction Stop }
        try { Move-Item -LiteralPath $prevExe -Destination $exe -ErrorAction Stop }
        catch { if (Test-Path -LiteralPath $swap) { Move-Item -LiteralPath $swap -Destination $exe -ErrorAction SilentlyContinue }; throw }
        if (Test-Path -LiteralPath $swap) { Move-Item -LiteralPath $swap -Destination $prevExe -ErrorAction Stop }
    } catch {
        Warn "The kept build couldn't be used ($($_.Exception.Message)). Building $($k.version)."
        return $false
    }
    New-Item -ItemType Directory -Force $keptDir | Out-Null
    foreach ($rel in $keptFiles) {
        $live = Join-Path $base $rel; $kf = Join-Path $keptDir (Split-Path $rel -Leaf); $tmp = "$kf.swap"
        $hasLive = Test-Path -LiteralPath $live; $hasKept = Test-Path -LiteralPath $kf
        try {
            Remove-Item -LiteralPath $tmp -Force -ErrorAction SilentlyContinue
            if ($hasLive) { Move-Item -LiteralPath $live -Destination $tmp -ErrorAction Stop }
            if ($hasKept) { Move-Item -LiteralPath $kf -Destination $live -ErrorAction Stop }
            if ($hasLive) { Move-Item -LiteralPath $tmp -Destination $kf -ErrorAction Stop }
        } catch {
            if ((Test-Path -LiteralPath $tmp) -and -not (Test-Path -LiteralPath $live)) { Move-Item -LiteralPath $tmp -Destination $live -ErrorAction SilentlyContinue }
            Warn "  $(Split-Path $rel -Leaf): unchanged ($($_.Exception.Message))"
        }
    }
    if ($out) {
        $out.exe = Get-ExeStamp $prevExe; $out.how = "kept"; $out.made = Get-Date -Format "yyyy-MM-dd HH:mm"
        Write-Info $keptInfo $out
    } else {
        Remove-Item -LiteralPath $keptInfo -Force -ErrorAction SilentlyContinue
    }
    $k.exe = Get-ExeStamp $exe; $k.how = "kept"
    Write-Info $builtInfo $k
    Set-Content -Path (Join-Path $state "version.txt") -Value (Describe) -Encoding ascii
    Write-Host ""
    Write-Host "Done: $from -> $($k.version). Saves and settings kept." -ForegroundColor Green
    if ($out) { Write-Host "$from is kept for going back." }
    return $true
}
# ---- Git's own folder in a copy that lacks it --------------------------------------------------------------------
# .git is hidden, and Explorer leaves hidden folders out of a copy ("select all, copy"). The files are all there, only git
# knows nothing of them any more. What this folder says it is (.gt5\version.txt, a switch that was cut short, the last build):
# the names git may know it by. None in a ZIP from GitHub, which never had a .git: it stays what it is.
function Get-FirstLine([string]$f) { try { return "$(Get-Content -LiteralPath $f -TotalCount 1 -ErrorAction Stop)".Trim() } catch { return "" } }
function Get-LostVersions {
    foreach ($n in (Get-FirstLine (Join-Path $state "version.txt")), (Get-FirstLine $switchFile), (Read-Info $builtInfo).commit) {
        if ($n -match '^(v\d\S*|test-build-\S+)$') { "refs/tags/$n" }
        elseif ($n -match '^test build (\S+)$') { "refs/tags/test-build-$($Matches[1])" }
        elseif ($n -match '^development build (?:(\S+)-\d+-g)?([0-9a-f]{7,40})$') { $Matches[2]; if ($Matches[1]) { "refs/tags/$($Matches[1])" } }
        elseif ($n -match '^[0-9a-f]{40}$') { $n }
    }
}
# Fetches git's data for the files in $dir, which stay as they are, and says which commit they are: of $names the one with the fewest
# files that differ (the player's own edits differ, and are treated as edits from then on). -Fill: files that are missing come back.
# Made in .gt5\git-again and put in place at the end, so one that breaks off leaves nothing half-done. "" when done, else why not.
function Restore-GitData([string]$dir, [string]$url, [string[]]$names, [switch]$Fill) {
    $new = Join-Path $state "git-again"
    Remove-Item -LiteralPath $new -Recurse -Force -ErrorAction SilentlyContinue
    New-Item -ItemType Directory -Force $new | Out-Null
    git init --quiet $new | Out-Null
    $g = "--git-dir=$(Join-Path $new '.git')"
    $git = @($g, "--work-tree=$dir", "-C", $dir)
    git $g remote add origin $url | Out-Null
    git $g config core.autocrlf false | Out-Null   # the files are stored byte for byte
    $ssl = if (Test-Path -LiteralPath (Join-Path $base ".git")) { "$(git -C $base config --local --get http.sslBackend 2>$null)".Trim() } else { "" }
    if ($ssl) { git $g config http.sslBackend $ssl | Out-Null }
    $why = ""
    $code = Invoke-Fetch @($g, "fetch", "--quiet", "--tags", "origin")
    if ($code -ne 0 -and -not $fetchDamaged -and $ssl -ne "schannel") {
        # A Git whose own certificate file is damaged (#46): Windows' certificates, as the installer does it.
        git $g config http.sslBackend schannel | Out-Null
        $code = Invoke-Fetch @($g, "fetch", "--quiet", "--tags", "origin")
    }
    if ($code -ne 0) { $why = "net" }
    else {
        $best = ""; $least = -1
        foreach ($n in $names) {
            $c = "$(git $g rev-parse -q --verify "$n^{commit}" 2>$null)".Trim()
            if (-not $c -and $n -match '^[0-9a-f]{40}$' -and (Invoke-Fetch @($g, "fetch", "--quiet", "origin", $n)) -eq 0) { $c = $n }
            if (-not $c -or $c -eq $best) { continue }
            git @git read-tree $c | Out-Null
            if ($LASTEXITCODE -ne 0) { continue }
            git @git update-index -q --refresh | Out-Null
            $k = @(git @git diff-files --name-only).Count
            if ($least -lt 0 -or $k -lt $least) { $best = $c; $least = $k }
        }
        if (-not $best) { $why = "version" }
        else {
            git $g update-ref --no-deref HEAD $best | Out-Null
            git $g branch --quiet --track main origin/main 2>$null | Out-Null
            git $g remote set-head origin main 2>$null | Out-Null
            git @git read-tree $best | Out-Null
            if ($Fill) { git @git checkout-index --all --quiet 2>$null | Out-Null }
            git @git update-index -q --refresh | Out-Null
            try { [IO.Directory]::Move((Join-Path $new ".git"), (Join-Path $dir ".git")) } catch { $why = $_.Exception.Message }
        }
    }
    Remove-Item -LiteralPath $new -Recurse -Force -ErrorAction SilentlyContinue
    return $why
}
# In sight, git's folders go along with the next copy.
function Show-GitFolders {
    foreach ($d in $base, $rc) {
        try {
            $i = Get-Item -LiteralPath (Join-Path $d ".git") -Force -ErrorAction Stop
            if ($i.Attributes -band [IO.FileAttributes]::Hidden) { $i.Attributes = $i.Attributes -bxor [IO.FileAttributes]::Hidden }
        } catch { }
    }
}
# Some updates convert and build the whole game again (channels.json "big", or what the code is converted with
# changed: GT5\scripts\update_estimate.py big). The minutes such an update takes on this PC, 0 for any other one.
function Get-BigMinutes([string]$fromRev, [string]$toRev) {
    $s = Join-Path $gt5 "scripts\update_estimate.py"
    if ($env:GT5_BIG -eq "ok" -or $NoBuild -or -not $fromRev -or $fromRev -eq $toRev) { return 0 }
    if (-not (Test-Path -LiteralPath $s) -or -not (Test-Path -LiteralPath $py)) { return 0 }
    if (-not $Force -and (Read-Info $keptInfo).commit -eq $toRev) { return 0 }   # put back, not built
    $bigTags = @((Read-Channels).big | Where-Object { $_ }) -join ","
    foreach ($l in @(& $py $s big --from $fromRev --to $toRev --tags $bigTags 2>$null)) {
        if ("$l" -match '^GT5_BIG (\d+)') { return [int]$Matches[1] }
    }
    return 0
}
function Show-BigNotice([int]$mins) {
    Write-Host ""
    Write-Host "This is a big update"
    Write-Host "The part that turns your PS3 game into a PC game has changed. Your PC converts and builds the whole game again, like the first install."
    Write-Host "Time: about $mins minutes on this PC"
    Write-Host "Saves and settings stay. Updates after this one are short again."
    Write-Host ""
    $env:GT5_BIG = "ok"   # said once: not again by the new version's update.ps1
}
# The commit of the version this update started from, handed over by update.ps1 itself (-PrevCommit), or found from its name.
function Resolve-PrevCommit {
    if ($PrevCommit) { return $PrevCommit }
    $ref = ""
    if ($PrevVersion -match '^(v\d|test-build-)') { $ref = $PrevVersion }
    elseif ($PrevVersion -match '-g([0-9a-f]{7,40})$') { $ref = $Matches[1] }
    elseif ($PrevVersion -match '^development build ([0-9a-f]{7,40})$') { $ref = $Matches[1] }
    if (-not $ref) { return "" }
    return "$(git -C $base rev-parse -q --verify "$ref^{commit}" 2>$null)".Trim()
}

# -Here (setup.ps1's step) also works in a ZIP download; switching versions needs a git clone.
$lost = @(if (-not (Test-Path (Join-Path $base ".git"))) { Get-LostVersions })
if (-not $Here -and -not $lost -and -not (Test-Path (Join-Path $base ".git"))) {
    Fail "this folder isn't an install (no .git). See README.md."
}
if (Test-Path (Join-Path $base ".git\gt5-publish-repo")) { Fail "this is the publishing copy of the repository, not an install" }
if (-not (Test-Path (Join-Path $gt5 "scripts\relift.ps1"))) { Fail "GT5\scripts is missing: this isn't a full checkout" }
# Only this install's game matters (another copy elsewhere can keep running).
$mine = Get-Process gt5 -ErrorAction SilentlyContinue | Where-Object { $_.Path -and $_.Path.StartsWith($base, [StringComparison]::OrdinalIgnoreCase) }
if ($mine) { Fail "close the game first" }
# Lock files a stopped git leaves behind ("index.lock exists": the update window closed, or the PC went off, during
# a switch), which make every later git here refuse to work. Only old ones: no git of this update holds one that
# long. The installer does the same for its own runs (Remove-GitLocks).
foreach ($repo in @($base, (Join-Path $base "ps3recomp"))) {
    $gdir = Join-Path $repo ".git"
    if (-not (Test-Path -LiteralPath $gdir -PathType Container)) { continue }
    Get-ChildItem -LiteralPath $gdir -Filter "*.lock" -File -Recurse -Depth 5 -Force -ErrorAction SilentlyContinue |
        Where-Object { $_.FullName -notmatch '\\objects\\' -and $_.LastWriteTime -lt (Get-Date).AddMinutes(-10) } |
        ForEach-Object { Remove-Item -LiteralPath $_.FullName -Force -ErrorAction SilentlyContinue; Write-Host "Removed a lock file a stopped git left: $($_.Name)" }
}

# Processors this PC's check found calculating wrongly are left out of every git, Python and compiler run from here
# on (pc-check.ps1 says why): the check runs now when it is due (none kept for this PC, older than 30 days, or made
# before git or the compiler could be checked), else the kept result is used. -List only uses the kept result.
$pcCheck = Join-Path $base "pc-check.ps1"
$pcPy = if (Test-Path -LiteralPath $py) { $py } else { Join-Path $base "tools\python\python.exe" }
$pcNote = ""
if (Test-Path -LiteralPath $pcCheck) {
    . $pcCheck
    $pcNote = if ($List) { Use-KnownGoodProcessors -Base $base } else { Use-GoodProcessors -Base $base -Py $pcPy }
    if ($pcNote -and -not $List) { Write-Host $pcNote -ForegroundColor Yellow }
}
# A git step that downloads (fetch, clone). Git unpacks and checks what arrives on this PC; when it finds it damaged
# ("inflate: data stream error", "bad object", not a lost connection) that is this PC calculating wrongly, so the
# processor check runs again at once, the processors that fail are left out, and the step is tried once more.
# Returns git's exit code; $fetchDamaged says whether its failure looked like that.
$fetchDamaged = $false
$damagedText = "the download came out damaged twice on this PC. See README.md: A processor that calculates wrongly."
function Invoke-Fetch([string[]]$GitArgs) {
    $script:fetchDamaged = $false
    $out = @(git @GitArgs 2>&1 | ForEach-Object { "$_" })
    $code = $LASTEXITCODE
    if ($code -eq 0) { return 0 }
    $out | ForEach-Object { Write-Host $_ }
    if (-not (Get-Command Test-WrongCalculation -ErrorAction SilentlyContinue) -or -not (Test-WrongCalculation -Lines $out)) { return $code }
    Warn "Download damaged. Checking the processors, then trying again (1 minute)."
    $n = Use-GoodProcessors -Base $base -Py $pcPy -Again
    if ($n) { Write-Host $n -ForegroundColor Yellow }
    $out = @(git @GitArgs 2>&1 | ForEach-Object { "$_" })
    $code = $LASTEXITCODE
    if ($code -eq 0) { Write-Host "Downloaded."; return 0 }
    $out | ForEach-Object { Write-Host $_ }
    $script:fetchDamaged = Test-WrongCalculation -Lines $out
    return $code
}

# A copy without git's folder (Get-LostVersions): fetched again first. -Here switches nothing and does without.
if ($lost -and -not $Here) {
    Write-Host "This copy lacks git's hidden folder. Fetching it again..."
    $why = Restore-GitData $base "https://github.com/MormonFTP-hub/gt5-recomp.git" $lost -Fill
    if ($why) {
        if ($fetchDamaged) { Fail $damagedText }
        Fail $(if ($why -eq "net") { "couldn't reach GitHub" } elseif ($why -eq "version") { "GitHub doesn't know this version" } else { $why })
    }
    Show-GitFolders
}

# ---- List the versions ------------------------------------------------------------------------------
if ($List) {
    git -C $base fetch --quiet --tags origin
    $cur = Describe
    $latest = git -C $base tag --list "v*" --sort=-v:refname | Select-Object -First 1
    $chans = Read-Channels
    $keptNow = Get-KeptBuild
    Write-Host "Installed: $cur"
    Write-Host "Update channel: $(Get-MyChannel) (-Channel stable, weekly or test)"
    if ($keptNow) { Write-Host "Kept for going back: $($keptNow.version) (-Back)" }
    Write-Host ""
    $rows = git -C $base for-each-ref "refs/tags/v*" --sort=-version:refname --format="%(refname:short)|%(creatordate:short)|%(subject)"
    if (-not $rows) { Write-Host "No releases yet." }
    foreach ($r in $rows) {
        $p = $r -split '\|', 3
        $mark = ""
        if ($p[0] -eq $latest) { $mark += "  [newest]" }
        foreach ($cn in $channelNames) {
            $ct = Get-ChannelTag $chans $cn
            if (-not $ct) { $ct = $latest }   # no release named: the newest
            if ($ct -eq $p[0]) { $mark += "  [$cn]" }
        }
        if (Test-Pulled $chans $p[0]) { $mark += "  [taken back]" }
        if ($p[0] -eq $cur) { $mark += "  <- installed" }
        Write-Host ("{0,-9} {1}  {2}{3}" -f $p[0], $p[1], $p[2], $mark)
    }
    exit 0
}

$from = if ($AfterSwitch -and $PrevVersion) { $PrevVersion } else { Describe }
# The commit of the version this run starts from, and whether this run switches this folder to another one.
$fromCommit = if ($AfterSwitch) { Resolve-PrevCommit } elseif (Test-Path (Join-Path $base ".git")) { "$(git -C $base rev-parse HEAD 2>$null)".Trim() } else { "" }
$switched = $AfterSwitch -and $fromCommit -and ($fromCommit -ne "$(git -C $base rev-parse HEAD 2>$null)".Trim())
New-Item -ItemType Directory -Force $state | Out-Null

# The patch now in ps3recomp, saved before the switch replaces GT5\patches with the new version's.
$patch = Join-Path $gt5 "patches\ps3recomp.patch"
$baseFile = Join-Path $gt5 "patches\ps3recomp-base.txt"
$oldPatch = Join-Path $state "applied.patch"
$oldBase = Read-Base (Join-Path $state "applied-base.txt")
if (-not (Test-Path $oldPatch) -and (Test-Path (Join-Path $rc ".git")) -and (git -C $rc status --porcelain)) {
    # Installed before update.ps1 existed (maybe followed by a `git pull`, so this folder's patch can
    # already be newer than ps3recomp's): find which version's patch ps3recomp carries.
    $cand = Join-Path $state "pre-update.patch"
    foreach ($c in (git -C $base log --format=%H -n 40 -- GT5/patches/ps3recomp.patch)) {
        cmd /c "git -C `"$base`" show ${c}:GT5/patches/ps3recomp.patch > `"$cand`""
        git -C $rc apply --whitespace=nowarn --reverse --check $cand 2>$null
        if ($LASTEXITCODE -eq 0) {
            $oldPatch = $cand
            $b = git -C $base show "${c}:GT5/patches/ps3recomp-base.txt" 2>$null
            if ($LASTEXITCODE -eq 0 -and $b) { $oldBase = "$b".Trim() } else { $oldBase = $fallbackBase }
            break
        }
    }
}

# ---- Switch this folder to the chosen version ---------------------------------------------------------
$label = if ($AfterSwitch -and $NewLabel) { $NewLabel } else { $from }
if (-not $Here -and -not $AfterSwitch) {
    if ((Invoke-Fetch @("-C", $base, "fetch", "--quiet", "--tags", "origin")) -ne 0) {
        if ($fetchDamaged) { Fail $damagedText } else { Fail "couldn't reach GitHub" }
    }
    if ($Test) {
        # The test build: a branch of its own that releases never point at.
        if ((Invoke-Fetch @("-C", $base, "fetch", "--quiet", "origin", "+refs/heads/test:refs/remotes/origin/test")) -ne 0) {
            if ($fetchDamaged) { Fail $damagedText } else { Fail "there is no test build at the moment" }
        }
        # Each test build is made from the newest release. One made before it (the branch left behind by a release)
        # would take this copy back to older code: say so and stay.
        $newest = git -C $base tag --list "v*" --sort=-v:refname | Select-Object -First 1
        if ($newest) {
            git -C $base merge-base --is-ancestor "$newest^{commit}" origin/test 2>$null
            if ($LASTEXITCODE -ne 0) { Fail "there is no test build newer than $newest at the moment: a plain update keeps you on $newest" }
        }
        $target = "origin/test"; $label = "the test build"
        $tt = git -C $base tag --points-at origin/test --list "test-build-*" | Select-Object -First 1
        if ($tt) { $label = "test build " + ($tt -replace '^test-build-', '') }
    } elseif ($Dev) {
        $target = "origin/main"; $label = "the newest development build"
    } elseif ($Version) {
        if ($Version -notmatch '^v') { $Version = "v$Version" }
        git -C $base rev-parse -q --verify "refs/tags/$Version" | Out-Null
        if ($LASTEXITCODE -ne 0) { Fail "there's no version $Version (see -List)" }
        $target = $Version; $label = $Version
    } elseif ($Channel) {
        # Follow another channel from now on, and go to its version now, older or newer (the launcher asks first).
        $Channel = $Channel.Trim().ToLowerInvariant()
        if ($channelNames -notcontains $Channel) { Fail "there's no update channel $Channel (stable, weekly or test)" }
        try { Set-Content -LiteralPath $channelFile -Value $Channel -Encoding ascii } catch { }
        $target = Get-ChannelTag (Read-Channels) $Channel
        if (-not $target) { $target = Get-NewestTag }
        elseif (-not (Test-TagHere $target)) { Fail "the $Channel channel's version $target isn't out yet: try again in a few minutes" }
        if (-not $target) { Fail "there are no releases yet" }
        Write-Host "Update channel: $Channel ($target)."
        $label = $target
    } elseif ($Back) {
        # The version this install had before: the kept build's, else the release before the installed one.
        $head = "$(git -C $base rev-parse HEAD)".Trim()
        $k = Read-Info $keptInfo
        $target = ""
        if ($k.commit -and $k.commit -ne $head) {
            git -C $base cat-file -e "$($k.commit)^{commit}" 2>$null
            if ($LASTEXITCODE -eq 0) { $target = $k.commit; $label = $k.version }
        }
        if (-not $target) {
            $exact = git -C $base describe --tags --exact-match --match "v*" HEAD 2>$null
            if ($exact) {
                $iv = ConvertTo-Ver $exact
                foreach ($t in (git -C $base tag --list "v*" --sort=-v:refname)) {
                    $tv = ConvertTo-Ver $t
                    if ($iv -and $tv -and $tv -lt $iv) { $target = $t; break }
                }
            } else {
                # A development or test build: back to the release it was made from.
                $target = git -C $base describe --tags --abbrev=0 --match "v*" HEAD 2>$null
            }
            if (-not $target) { Fail "there's no earlier version to go back to (see -List)" }
            $label = $target
            Write-Host "$target isn't kept on this PC. Building it."
        }
    } else {
        # The release of this install's update channel. A release install never goes to an older one by itself: a
        # channel behind it (stable or weekly, chosen while on a newer release) waits until it catches up, unless
        # the installed release was taken back.
        $newest = Get-NewestTag
        $chans = Read-Channels
        $myChannel = Get-MyChannel
        $target = Get-ChannelTag $chans $myChannel
        $installed = git -C $base describe --tags --exact-match --match "v*" HEAD 2>$null
        if (-not $target) { $target = $newest }
        elseif (-not (Test-TagHere $target)) {
            if ($myChannel -eq "test" -or -not $installed) { $target = $newest }
            else { Write-Host "$target ($myChannel) isn't out yet."; $target = $installed }
        }
        if ($target -and $installed -and $target -ne $installed) {
            $tv = ConvertTo-Ver $target; $iv = ConvertTo-Ver $installed
            if ($tv -and $iv -and $tv -lt $iv) {
                if (Test-Pulled $chans $installed) { Write-Host "$installed was withdrawn. Going to $target ($myChannel)." }
                else { Write-Host "$installed is newer than $myChannel ($target). Nothing to do."; $target = $installed }
            }
        }
        if ($target) { $label = $target } else { $target = "origin/main"; $label = "the newest development build" }
    }
    $targetCommit = git -C $base rev-parse "$target^{commit}"
    # Already on that version, but a game update was installed since the last build (the launcher's Help page, or
    # by hand): its executable is brought into GT5\input, and when the generated code no longer matches the
    # executable this run goes on to convert and build it instead of stopping at "Already on". Before, an
    # update here said "Already on ..." and the player had to know to run setup.bat.
    $staleLift = $false
    if ($targetCommit -eq (git -C $base rev-parse HEAD) -and -not $Force -and -not $NoBuild -and (Test-Path (Join-Path $state "applied.patch")) -and
        (Test-Path (Join-Path $gt5 "input\EBOOT.elf")) -and (Test-Path $py) -and (Test-Path (Join-Path $gt5 "scripts\lift_stamp.py"))) {
        if (Test-Path (Join-Path $gt5 "scripts\update_exe.ps1")) {
            & powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $gt5 "scripts\update_exe.ps1") -Gt5 $gt5 *> $null
        }
        # A build put back from the kept one (-Back) is this version's own, while the code converted on disk can be
        # the other version's: it counts as current while the game executable and the mods are the same.
        if (-not (Test-KeptBuildCurrent)) {
            Push-Location $gt5
            & $py "scripts\lift_stamp.py" --check *> $null
            $staleLift = ($LASTEXITCODE -ne 0)
            Pop-Location
        }
    }
    $otherCpu = -not $NoBuild -and (Test-OtherCpuBuild)
    $unfinished = -not $NoBuild -and ((Test-Path -LiteralPath $pendingFile) -or (Test-Path -LiteralPath $switchFile))
    # An update stopped by an updater from before that note (v0.1.270 and earlier): the folder is this version's, the patch
    # noted as applied is still an older one's. A build put back from the kept one leaves it like that on purpose.
    if (-not $NoBuild -and -not $unfinished -and $targetCommit -eq (git -C $base rev-parse HEAD)) {
        $np = Join-Path $gt5 "patches\ps3recomp.patch"; $ap = Join-Path $state "applied.patch"
        if ((Test-Path -LiteralPath $np) -and (Test-Path -LiteralPath $ap) -and
            (Get-FileHash -LiteralPath $np).Hash -ne (Get-FileHash -LiteralPath $ap).Hash -and -not (Test-KeptBuildCurrent)) { $unfinished = $true }
    }
    if ($targetCommit -eq (git -C $base rev-parse HEAD) -and -not $Force -and -not $staleLift -and -not $otherCpu -and -not $unfinished -and (Test-Path (Join-Path $state "applied.patch"))) {
        # Parts next to the game that an earlier updater did not know how to add (it brought this version in
        # with its own, older steps): added now, so nothing waits for the next version. Never a stop.
        $addCommonNow = Join-Path $gt5 "scripts\addon_common.ps1"
        if ((Test-Path -LiteralPath $addCommonNow) -and (Test-Path -LiteralPath (Join-Path $gt5 "build\gt5.exe")) -and -not $Here -and -not $NoBuild) {
            . $addCommonNow
            $logsNow = Join-Path $gt5 "logs"
            if (-not (Test-Path -LiteralPath (Join-Path $gt5 "build\gt5_upscale_fsr.dll"))) {
                Write-Host "Finishing..."
                $r = Invoke-AddOn (Join-Path $gt5 "scripts\add_fsr.ps1") @() "add_fsr" $logsNow
                if ($r -eq 1) { Write-Host "  AMD FSR 3: not added (GT5\logs\add_fsr.log). The next update tries again." }
            }
            $licNow = Join-Path $state "installer-licences.txt"
            $dlssShownNow = (Test-Path -LiteralPath $licNow) -and [bool](Select-String -LiteralPath $licNow -Pattern '^dlss\b' -Quiet)
            if ($dlssShownNow -and -not (Test-Path -LiteralPath (Join-Path $gt5 "build\gt5_upscale_dlss.dll")) -and (Test-RtxCard)) {
                $r = Invoke-AddOn (Join-Path $gt5 "scripts\add_dlss.ps1") @("-Accept") "add_dlss" $logsNow
                if ($r -eq 1) { Write-Host "  NVIDIA DLSS: not added (GT5\logs\add_dlss.log). The next update tries again." }
            }
        }
        Write-Host "Already on $label."
        Finish 0
    }
    # Before anything changes. The update window (GT5_BIG=ask) stops here, asks, and starts this again with GT5_BIG=ok.
    $bigMins = Get-BigMinutes $fromCommit ("$targetCommit".Trim())
    if ($bigMins -gt 0) {
        if ($env:GT5_BIG -eq "ask") { Write-Host "GT5_BIG $bigMins"; exit 12 }
        Show-BigNotice $bigMins
    }
    if ($unfinished) { Write-Host "Finishing the last update." }
    if ($otherCpu) { Write-Host "New processor: building the game again." }
    if ($staleLift) { Write-Host "Game version changed: converting and building the game again." }
    elseif ($targetCommit -eq (git -C $base rev-parse HEAD)) { Write-Host "Reinstalling $label" }
    else { Write-Host "Switching from $from to $label" }

    # The version this folder is on now: what the update changes is the difference (update_estimate.py).
    $oldHead = git -C $base rev-parse -q --verify HEAD 2>$null
    # Edits the player made to tracked files (play.bat, say) are set aside and put back after.
    $dirty = git -C $base status --porcelain --untracked-files=no
    $stashed = $false
    if ($dirty) {
        git -C $base stash push --quiet -m "update.ps1 $stamp"
        if ($LASTEXITCODE -eq 0) { $stashed = $true }
    }
    if (-not $NoBuild -and "$targetCommit".Trim() -ne "$oldHead".Trim()) { try { Set-Content -LiteralPath $switchFile -Value "$label" -Encoding ascii } catch { } }
    if ($Dev) {
        git -C $base checkout --quiet main
        if ($LASTEXITCODE -eq 0) { git -C $base merge --quiet --ff-only origin/main }
    } else {
        git -C $base checkout --quiet --detach $targetCommit
    }
    if ($LASTEXITCODE -ne 0) {
        if ($stashed) { git -C $base stash pop --quiet }
        if (-not $unfinished) { Remove-Item -LiteralPath $switchFile -Force -ErrorAction SilentlyContinue }
        Fail "couldn't switch to $label"
    }
    if ($stashed) {
        $files = ($dirty | ForEach-Object { $_.Substring(3) }) -join ", "
        $null = git -C $base stash pop --quiet 2>&1
        if ($LASTEXITCODE -eq 0) {
            Write-Host "Your edits to $files are kept."
        } else {
            # The edits clash with this version's changes to the same lines: this version's files win,
            # and the edits are saved so nothing is lost.
            New-Item -ItemType Directory -Force $backups | Out-Null
            $mine = Join-Path $backups "my-edits-$stamp.patch"
            git -C $base reset --quiet --hard HEAD
            cmd /c "git -C `"$base`" stash show -p stash@{0} > `"$mine`""
            if ((Test-Path -LiteralPath $mine) -and (Get-Item -LiteralPath $mine).Length -gt 0) {
                git -C $base stash drop --quiet
                Warn "Your edits to $files don't fit this version. Saved in backups\$(Split-Path $mine -Leaf)."
            } else { Warn "Your edits to $files don't fit this version. They are in git's stash of this folder." }
        }
    }
    $switched = $fromCommit -and ($targetCommit -ne $fromCommit)
    # The version switched to is the one whose build is kept on this PC: the two builds change places, nothing is
    # converted or built (this runs before handing over, since an older version's update.ps1 may not know how).
    if ($switched -and (Restore-KeptBuild $targetCommit)) { Remove-Item -LiteralPath $switchFile -Force -ErrorAction SilentlyContinue; Finish 0 }
    # The version switched to has its own update.ps1: when it differs from this one, it does the rest (patching
    # ps3recomp, the build, the add-ons), so a new step of an update already runs on the update that brings it.
    # Only a copy that knows -AfterSwitch: an older version's (a switch back with -Version) is left to this one.
    $now = $null
    try { $now = (Get-FileHash -LiteralPath $PSCommandPath -Algorithm SHA256).Hash } catch {}
    if ($selfHash -and $now -and $now -ne $selfHash -and (Select-String -LiteralPath $PSCommandPath -Pattern '\[switch\]\$AfterSwitch' -Quiet)) {
        $a = @("-NoProfile", "-ExecutionPolicy", "Bypass", "-File", $PSCommandPath, "-AfterSwitch", "-PrevVersion", $from, "-NewLabel", $label)
        # The commit left, for the kept build (only to a copy that knows it: an older one would stop at the unknown name).
        if ($fromCommit -and (Select-String -LiteralPath $PSCommandPath -Pattern '\[string\]\$PrevCommit' -Quiet)) { $a += @("-PrevCommit", $fromCommit) }
        if ($NoBuild) { $a += "-NoBuild" }
        if ($Force) { $a += "-Force" }
        if ($Relaunch) { $a += @("-Relaunch", $Relaunch) }
        & powershell @a
        $code = $LASTEXITCODE
        if ($code -eq 0) { Remove-Item -LiteralPath $switchFile -Force -ErrorAction SilentlyContinue }
        exit $code
    }
}
# Handed over by an update.ps1 that knew nothing of kept builds (it names no -PrevCommit): the same as above, here.
if ($AfterSwitch -and $switched -and -not $PrevCommit -and (Restore-KeptBuild ("$(git -C $base rev-parse HEAD)".Trim()))) { Remove-Item -LiteralPath $switchFile -Force -ErrorAction SilentlyContinue; Finish 0 }
# Handed over by an update.ps1 that didn't say it.
if ($AfterSwitch -and $switched) {
    $bigMins = Get-BigMinutes $fromCommit ("$(git -C $base rev-parse HEAD)".Trim())
    if ($bigMins -gt 0) { Show-BigNotice $bigMins }
}

# ---- ps3recomp: this version's base commit plus this version's patch -----------------------------------
$newBase = Read-Base $baseFile
$samePatch = (Test-Path $oldPatch) -and (Test-Path $patch) -and
             ((Get-FileHash $oldPatch).Hash -eq (Get-FileHash $patch).Hash) -and ($oldBase -eq $newBase)
# Its files without git's folder (a copy, as above).
$rcLost = -not (Test-Path (Join-Path $rc ".git")) -and [bool](Get-ChildItem -LiteralPath $rc -Force -ErrorAction SilentlyContinue | Select-Object -First 1)
$rcAsIs = $rcLost -and $Here -and $samePatch   # nothing to do to them now, so nothing to fetch
if ($rcLost -and -not $rcAsIs) {
    # The patch they carry is .gt5\applied.patch, taken out below as ever.
    $why = Restore-GitData $rc "https://github.com/sp00nznet/ps3recomp.git" @($oldBase, $newBase)
    if ($why) { if ($fetchDamaged) { Fail "ps3recomp: $damagedText" } else { Fail "couldn't reach GitHub for ps3recomp" } }
}
if (-not $rcAsIs -and -not (Test-Path (Join-Path $rc ".git"))) {
    # No line-ending conversion: the patch matches the files as stored upstream.
    # A Git whose own certificate file is damaged or missing ("error adding trust anchors from file", #46)
    # still reaches GitHub through Windows' certificate store. The installer then sets http.sslBackend in this
    # folder's repository; ps3recomp is a repository of its own, so its clone is given the same, and tries
    # Windows' store by itself when the plain clone fails. The setting stays in ps3recomp for later fetches.
    $ssl = "$(git -C $base config --local --get http.sslBackend 2>$null)".Trim()
    $cfg = @("--config", "core.autocrlf=false")
    if ($ssl) { $cfg += @("--config", "http.sslBackend=$ssl") }
    $cc = Invoke-Fetch (@("clone", "--quiet") + $cfg + @("https://github.com/sp00nznet/ps3recomp.git", $rc))
    if ($cc -ne 0 -and -not $fetchDamaged -and $ssl -ne "schannel" -and -not (Test-Path (Join-Path $rc ".git"))) {
        Write-Host "ps3recomp: trying again with Windows' certificates"
        $cc = Invoke-Fetch @("clone", "--quiet", "--config", "core.autocrlf=false", "--config", "http.sslBackend=schannel", "https://github.com/sp00nznet/ps3recomp.git", $rc)
    }
    if ($cc -ne 0) { if ($fetchDamaged) { Fail "ps3recomp: $damagedText" } else { Fail "couldn't clone ps3recomp" } }
}
$same = $samePatch -and ($rcAsIs -or ((git -C $rc rev-parse HEAD) -eq $newBase))
if ($same) {
    Write-Host "ps3recomp: this version's patch is already in place"
} else {
    # 0. Every file either patch touches, with its content hash and timestamp now. Taking the old patch out
    #    and putting the new one in rewrites all of them, shared headers included, so the build saw them
    #    all as changed and recompiled every file of the game's generated code (20 to 50 minutes) even
    #    when an update changed a few runtime files. Below, the ones whose content comes out the same get
    #    their old timestamps back.
    $kept = @{}
    foreach ($pf in @($oldPatch, $patch)) {
        if (-not (Test-Path $pf)) { continue }
        foreach ($m in (Select-String -LiteralPath $pf -Pattern '^diff --git a/(\S+) b/')) {
            $rel = $m.Matches[0].Groups[1].Value
            $full = Join-Path $rc $rel
            if ($kept.ContainsKey($rel) -or -not (Test-Path -LiteralPath $full -PathType Leaf)) { continue }
            $kept[$rel] = @((Get-FileHash -LiteralPath $full -Algorithm SHA1).Hash, (Get-Item -LiteralPath $full).LastWriteTimeUtc)
        }
    }
    # 1. Take the old patch out, keeping anything else changed in ps3recomp.
    $changes = git -C $rc status --porcelain
    if ($changes -and (Test-Path $oldPatch)) {
        git -C $rc apply --whitespace=nowarn --reverse --check $oldPatch 2>$null
        if ($LASTEXITCODE -eq 0) {
            git -C $rc apply --whitespace=nowarn --reverse $oldPatch
            $changes = git -C $rc status --porcelain
        }
    }
    if ($changes -and (Test-Path $patch) -and ((git -C $rc rev-parse HEAD) -eq $newBase)) {
        # An update stopped between applying this version's patch and noting it: the patch is in already. Taken out
        # here like the old one (and put in again below), rather than kept aside as the player's own edits.
        git -C $rc apply --whitespace=nowarn --reverse --check $patch 2>$null
        if ($LASTEXITCODE -eq 0) {
            git -C $rc apply --whitespace=nowarn --reverse $patch
            $changes = git -C $rc status --porcelain
        }
    }
    if ($changes) {
        New-Item -ItemType Directory -Force $backups | Out-Null
        $own = Join-Path $backups "ps3recomp-changes-$stamp.patch"
        git -C $rc add -A
        cmd /c "git -C `"$rc`" diff --cached --binary > `"$own`""
        git -C $rc reset --quiet
        Warn "Your edits to ps3recomp are saved in backups\$(Split-Path $own -Leaf)."
    }
    # 2. The ps3recomp commit this version's patch was made against.
    # All of it, not only the commit itself: a download that broke off can leave the commit without its files, and an
    # update that found the commit then never fetched the rest. (allow-promisor: a clone made without its files on
    # purpose, --filter, gets them all at once from the checkout below instead of one by one here.)
    git -C $rc cat-file -e "$newBase^{commit}" 2>$null
    $allThere = $LASTEXITCODE -eq 0
    if ($allThere) {
        git -C $rc rev-list --objects --quiet --missing=allow-promisor $newBase --not HEAD 2>$null
        $allThere = $LASTEXITCODE -eq 0
    }
    if (-not $allThere) {
        if ((Invoke-Fetch @("-C", $rc, "fetch", "--quiet", "origin", $newBase)) -ne 0) {
            if ($fetchDamaged) { Fail "ps3recomp: $damagedText" } else { Fail "couldn't reach GitHub for ps3recomp $newBase" }
        }
    }
    git -C $rc checkout --quiet --force $newBase
    if ($LASTEXITCODE -ne 0) { Fail "couldn't check out ps3recomp $newBase" }
    git -C $rc clean -fdq
    # 3. This version's patch.
    git -C $rc apply --whitespace=nowarn --check $patch
    if ($LASTEXITCODE -ne 0) { Fail "this version's patch doesn't apply to ps3recomp $newBase. Please report it." }
    git -C $rc apply --whitespace=nowarn $patch
    if ($LASTEXITCODE -ne 0) { Fail "applying the patch failed" }
    # 4. Files whose content is what it was before get their timestamps back (step 0), so only what this
    #    version really changed is recompiled.
    $unchanged = 0
    foreach ($rel in $kept.Keys) {
        $full = Join-Path $rc $rel
        if ((Test-Path -LiteralPath $full -PathType Leaf) -and
            (Get-FileHash -LiteralPath $full -Algorithm SHA1).Hash -eq $kept[$rel][0]) {
            try { (Get-Item -LiteralPath $full).LastWriteTimeUtc = $kept[$rel][1]; $unchanged++ } catch { }
        }
    }
    Write-Host "ps3recomp: $($kept.Count - $unchanged) patched file(s) changed in this version, $unchanged unchanged"
    Copy-Item $patch (Join-Path $state "applied.patch") -Force
    Set-Content -Path (Join-Path $state "applied-base.txt") -Value $newBase -Encoding ascii
    Remove-Item (Join-Path $state "pre-update.patch") -ErrorAction SilentlyContinue
    Write-Host "ps3recomp: patched for $label"
}
Set-Content -Path (Join-Path $state "version.txt") -Value (Describe) -Encoding ascii
Show-GitFolders
if (Test-Path $py) {
    # The versions the tools are tested with, as setup.ps1 pins them (nothing is fetched when they are in place).
    $pins = @("capstone==5.0.9", "construct==2.10.70", "pycryptodome==4.2.0", "tabulate==0.10.0", "tqdm==4.70.1")
    & $py -m pip install --quiet --disable-pip-version-check -r (Join-Path $rc "requirements.txt") @pins
    if ($LASTEXITCODE -ne 0) { Warn "The Python packages weren't updated. Using the ones here." }
}

if (($Here -and -not $Mods) -or $NoBuild) {
    if (-not $Here) { Write-Host "Switched to $label, not built. To build: update.ps1 -Force" }
    exit 0
}
if (-not (Test-Path (Join-Path $gt5 "input\EBOOT.elf")) -or -not (Test-Path $py)) {
    Write-Host "Switched to $label, not built. Run setup.bat first."
    Remove-Item -LiteralPath $switchFile -Force -ErrorAction SilentlyContinue
    exit 0
}

# ---- A game update installed in GT5\hdd0 needs its executable in GT5\input (scripts\update_exe.ps1) -------
# A change of the game's version that was cut short while its files were being put in place goes back first.
if ((Invoke-VersionChange "Settle") -eq 4) { Fail "the game's version is being changed in another window" }
if (Test-Path (Join-Path $gt5 "scripts\update_exe.ps1")) {
    & powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $gt5 "scripts\update_exe.ps1") -Gt5 $gt5
    if ($LASTEXITCODE -eq 2) { Warn "The game update in GT5\hdd0 isn't complete (see above). The game won't start until it is." }
}

# ---- Re-lift only when this version changes what the generated code is made from, then build --------------
# Processors that calculate wrongly are left out of everything from here on (pc-check.ps1 says why). Already done at
# the start; this version's pc-check.ps1 now, for an update.ps1 that didn't hand over to this version's own.
if (Test-Path -LiteralPath $pcCheck) {
    . $pcCheck
    $pcNow = Use-GoodProcessors -Base $base -Py $py
    if ($pcNow -and $pcNow -ne $pcNote) { Write-Host $pcNow -ForegroundColor Yellow }
}
try { Set-Content -LiteralPath $pendingFile -Value "$label" -Encoding ascii } catch { }   # until the build below is done
Push-Location $gt5
& $py "scripts\lift_stamp.py" --check
$relift = ($LASTEXITCODE -ne 0 -or $Force)
# How long this takes on this PC (GT5\scripts\update_estimate.py): from what the update changes and this PC's
# processor, or its own earlier times. "GT5_ESTIMATE total relift build finish" (seconds) is for the update
# window; the line after it is for the log. Never a stop.
$estRelift = 0
$estScript = Join-Path $gt5 "scripts\update_estimate.py"
if (Test-Path -LiteralPath $estScript) {
    # The version before: this run's own switch, else (a newer update.ps1 started by the old one) the switch
    # git's log of HEAD moves recorded last.
    $fromRev = $oldHead
    if (-not $fromRev -and $AfterSwitch) {
        $moves = @(git -C $base reflog -n 8 --format=%gs 2>$null)
        for ($i = 0; $i -lt $moves.Count; $i++) {
            if ("$($moves[$i])" -like "checkout: moving from *") { $fromRev = git -C $base rev-parse -q --verify "HEAD@{$($i + 1)}" 2>$null; break }
        }
    }
    $estArgs = @($estScript, "estimate", "--relift", $(if ($relift) { "1" } else { "0" }))
    if ($fromRev) { $estArgs += @("--from", "$fromRev".Trim(), "--to", "HEAD") }
    foreach ($l in @(& $py @estArgs 2>$null)) {
        Write-Host $l
        if ("$l" -match '^GT5_ESTIMATE \d+ (\d+) ') { $estRelift = [int]$Matches[1] }
    }
}
$sw = [Diagnostics.Stopwatch]::StartNew()
if ($relift) {
    $about = if ($estRelift -ge 60) { "about $([int][math]::Round($estRelift / 60)) minutes on this PC" } else { "about 10 minutes" }
    Write-Host "Re-lifting ($about)..."
    # What the re-lift writes again with the same text keeps its old time (scripts\keep_times.py), so the build
    # compiles only what really changed.
    $keepTimes = Test-Path -LiteralPath "scripts\keep_times.py"
    if ($keepTimes) { & $py "scripts\keep_times.py" save }
    if ((Invoke-VersionChange "Keep") -ne 0) { Pop-Location; $null = Invoke-VersionChange "Back"; Fail "the game's files are in use (is the game running?)" }
    # No record while it runs: one that is stopped half-way must not count as done, whichever version comes next.
    Remove-Item -LiteralPath "analysis\lift_stamp.txt" -Force -ErrorAction SilentlyContinue
    & powershell -NoProfile -ExecutionPolicy Bypass -File "scripts\relift.ps1"
    if ($LASTEXITCODE -ne 0) {
        # A step that stops inside Python itself: the processors are checked again with one of the lift's
        # own jobs, any that calculates wrongly is left out, and the lift starts again.
        if (Get-Command Use-GoodProcessors -ErrorAction SilentlyContinue) {
            $pcNote = Use-GoodProcessors -Base $base -Py $py -Again
            if ($pcNote) { Write-Host $pcNote -ForegroundColor Yellow }
        }
        Write-Host "The re-lift stopped. Trying once more..." -ForegroundColor Yellow
        & powershell -NoProfile -ExecutionPolicy Bypass -File "scripts\relift.ps1"
    }
    if ($LASTEXITCODE -ne 0) { Pop-Location; $null = Invoke-VersionChange "Back"; Fail "the re-lift failed twice (see above)" }
    if ($keepTimes) { & $py "scripts\keep_times.py" restore }
    if (Test-Path -LiteralPath $estScript) { & $py $estScript record relift ([int]$sw.Elapsed.TotalSeconds) }
} else {
    # The runtime's HLE function list can change with any version. Written again with the same text, it keeps its
    # old time, so the build doesn't compile it again for nothing.
    $nids = "src\gen\ppu_hle_nids.cpp"
    $nidsWas = $null
    if (Test-Path -LiteralPath $nids) { $nidsWas = @((Get-FileHash -LiteralPath $nids -Algorithm SHA1).Hash, (Get-Item -LiteralPath $nids).LastWriteTimeUtc) }
    & $py "..\ps3recomp\tools\gen_hle_nids.py" --all --out $nids
    if ($LASTEXITCODE -ne 0) { Pop-Location; Fail "gen_hle_nids.py failed" }
    if ($nidsWas -and (Get-FileHash -LiteralPath $nids -Algorithm SHA1).Hash -eq $nidsWas[0]) {
        try { (Get-Item -LiteralPath $nids).LastWriteTimeUtc = $nidsWas[1] } catch { }
    }
}
Save-KeptBuild   # gt5.exe -> gt5.previous.exe (and, after a switch of versions, its small files: see the top)
# The parts the game is built with or gets next to it (GT5\scripts\add_*.ps1, through addon_common.ps1: their
# whole text goes to GT5\logs, their progress lines GT5_ADD ... are passed on). None of them can fail the update.
$addCommon = Join-Path $gt5 "scripts\addon_common.ps1"
$addOns = Test-Path -LiteralPath $addCommon
if ($addOns) { . $addCommon }
$logs = Join-Path $gt5 "logs"
$cacheFile = Join-Path $gt5 "build\CMakeCache.txt"
function Test-VulkanInBuild { return (Test-Path -LiteralPath $cacheFile) -and [bool](Select-String -LiteralPath $cacheFile -Pattern '^PS3RECOMP_RSX_VULKAN:BOOL=ON' -Quiet) }
# FFmpeg (the game's movies) when an earlier setup or update couldn't get it: optional, never a stop. When it arrives,
# get-ffmpeg.ps1 has the build folder configure again so the runtime is built with it.
$getFf = Join-Path $base "get-ffmpeg.ps1"
if ((Test-Path -LiteralPath $getFf) -and -not (Test-Path -LiteralPath (Join-Path $base "ffmpeg\ffmpeg-n9.0-latest-win64-lgpl-shared-9.0\bin\avcodec-63.dll"))) {
    & powershell -NoProfile -ExecutionPolicy Bypass -File $getFf
    if ($LASTEXITCODE -ne 0) { Write-Host "  FFmpeg: not added, no movies. The next update tries again." }
}
# Vulkan, the second renderer, in this build: an install made before it was built in gets its two libraries
# now (once, a few minutes), and this build adds it to the runtime.
if ($addOns) {
    $r = Invoke-AddOn (Join-Path $gt5 "scripts\add_vulkan.ps1") @("-Prepare") "add_vulkan" $logs
    if ($r -eq 1) { Write-Host "  Vulkan: not added (GT5\logs\add_vulkan.log). The next update tries again." }
}
Write-Host "Building (only what changed)..."
$sw = [Diagnostics.Stopwatch]::StartNew()
cmd /c "scripts\build.cmd gt5"
$built = $LASTEXITCODE
# This PC's own build speed, for the next estimate (what the build ran, from GT5\build\.ninja_log).
if ($built -eq 0 -and (Test-Path -LiteralPath $estScript)) { & $py $estScript record-build (Join-Path $gt5 "build") ([int]$sw.Elapsed.TotalSeconds) }
if ($built -ne 0 -and $addOns -and (Test-VulkanInBuild)) {
    # The game must build even when Vulkan doesn't: once more without it (only the runtime is rebuilt).
    Write-Host "The build stopped. Building once more without Vulkan..."
    $null = Invoke-AddOn (Join-Path $gt5 "scripts\add_vulkan.ps1") @("-Remove", "-Prepare") "add_vulkan-off" $logs
    cmd /c "scripts\build.cmd gt5"
    $built = $LASTEXITCODE
    if ($built -eq 0) { Write-Host "  Vulkan: not added (build stopped, see GT5\logs). The next update tries again." }
}
Pop-Location
if ($built -ne 0) { $null = Invoke-VersionChange "Back"; Fail "the build failed (see above). The previous game: GT5\build\gt5.previous.exe" }
$null = Invoke-VersionChange "Commit"
Remove-Item -LiteralPath $pendingFile, $switchFile -Force -ErrorAction SilentlyContinue
Save-BuiltInfo
# The add-ons follow the game: their small plug-ins are built for one version of it, so they are built again
# now. AMD FSR 3, which needs no agreement, always (added when it is missing); NVIDIA DLSS on an NVIDIA RTX card
# when it is there or the installer showed its licence by the Install button (.gt5\installer-licences.txt);
# Intel XeSS where the player has picked it.
$sw = [Diagnostics.Stopwatch]::StartNew()
if ($addOns -and -not $Mods) {
    Write-Host "Finishing..."
    $r = Invoke-AddOn (Join-Path $gt5 "scripts\add_fsr.ps1") @() "add_fsr" $logs
    if ($r -eq 1) { Write-Host "  AMD FSR 3: not added (GT5\logs\add_fsr.log). The next update tries again." }
    $licFile = Join-Path $state "installer-licences.txt"
    $dlssShown = (Test-Path -LiteralPath $licFile) -and [bool](Select-String -LiteralPath $licFile -Pattern '^dlss\b' -Quiet)
    $dlssThere = Test-Path -LiteralPath (Join-Path $gt5 "build\gt5_upscale_dlss.dll")
    if (($dlssShown -or $dlssThere) -and (Test-RtxCard)) {
        $r = Invoke-AddOn (Join-Path $gt5 "scripts\add_dlss.ps1") @("-Accept") "add_dlss" $logs
        if ($r -eq 1) { Write-Host "  NVIDIA DLSS: not added (GT5\logs\add_dlss.log). The next update tries again." }
    }
    if (Test-Path -LiteralPath (Join-Path $gt5 "build\gt5_upscale_xess.dll")) {
        $r = Invoke-AddOn (Join-Path $gt5 "scripts\add_xess.ps1") @() "add_xess" $logs
        if ($r -eq 1) { Write-Host "  Intel XeSS: not added (GT5\logs\add_xess.log). The next update tries again." }
    }
    if (Test-Path -LiteralPath $estScript) { & $py $estScript record finish ([int]$sw.Elapsed.TotalSeconds) }
}
# The shaders: everything this PC's game has drawn is made again with the new version, on every processor, before
# the game starts (gt5.exe --prepare-shaders; its "GT5_SHADERS done total" lines are the progress, its words go to
# GT5\logs\prepare.log). Never a stop: a shader not made here is made when first drawn, as before.
$gt5exe = Join-Path $gt5 "build\gt5.exe"
if ((Test-Path -LiteralPath $gt5exe) -and -not $Mods) {
    Write-Host "Preparing shaders..."
    $sw = [Diagnostics.Stopwatch]::StartNew()
    $p = Start-Process -FilePath $gt5exe -ArgumentList "--prepare-shaders" -WorkingDirectory $gt5 -NoNewWindow -Wait -PassThru -RedirectStandardError (Join-Path $logs "prepare.log")
    if ($p.ExitCode -ne 0) { Write-Host "  Shaders: not all prepared (GT5\logs\prepare.log)." }
    if (Test-Path -LiteralPath $estScript) { & $py $estScript record shaders ([int]$sw.Elapsed.TotalSeconds) }
}
Write-Host ""
if ($Mods) {
    Write-Host "Done: built with your mods." -ForegroundColor Green
    if ($script:keptNow) { Write-Host "$($script:keptNow) is kept for going back." }
    else { Write-Host "Previous build: GT5\build\gt5.previous.exe" }
    if ($Relaunch) { Write-Host "Opening the launcher..."; Start-Sleep -Seconds 2 }
    Finish 0
}
Write-Host "Done: $from -> $label. Saves and settings kept." -ForegroundColor Green
if ($switched -and $script:keptNow) { Write-Host "$($script:keptNow) is kept. To go back: update.ps1 -Back" }
else { Write-Host "To go back: update.ps1 -Version <version> (-List shows them)" }
if ($Relaunch) { Write-Host "Opening the launcher..."; Start-Sleep -Seconds 2 }
Finish 0
