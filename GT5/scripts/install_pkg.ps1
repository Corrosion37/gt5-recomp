# Installs GT5 game updates and DLC from their .pkg files, for the port, by itself (no RPCS3):
#   powershell -ExecutionPolicy Bypass -File GT5\scripts\install_pkg.ps1 <file.pkg or folder> [more ...]
#                [-Gt5 <GT5 folder>]
# (The launcher's Help page has a button for it.)
#
# 1. Each package is unpacked straight into GT5\hdd0\game\<title ID> by ps3_unlock.py (the port's own
#    tool), the way a PS3 installs it. Its own checksum is checked before anything is written. Updates go
#    in version order (1.05, 1.06 ... 2.17): each one goes on top of the one before it; ones that are
#    installed already are skipped.
# 2. update_exe.ps1 unlocks the newest update's EBOOT.BIN into GT5\input\EBOOT.elf.
# Then setup.bat (or setup.ps1) generates and builds the game for that version once (about an hour).
#
# Until that build is done the version before is kept (version_change.ps1), and it comes back by itself when an update
# doesn't install or the game can't be built for it (12 Dec 2026, #144: a build that stopped left no game to play).
#
# A game with a mod installed (USRDIR\mod_installed.txt: the Master Mod) gets no newer update: the mod works only on
# the update it was made for (18 Dec 2026, #170). Remove the mod first, as for Help > Game version and DLC.
#
# DLC: a DLC package installs its voucher; the game still needs that licence's key in
# GT5\hdd0\home\00000001\exdata (README, DLC). Nothing here makes or holds keys.
#
# -Rpcs3 is still accepted and ignored (older launchers pass it). For testing: GT5_PKG_NOPAUSE=1 doesn't
# wait for Enter at the end. GT5_VERSION_CHANGE=1 (game_version.ps1 sets it): the caller keeps the version before.
param([Parameter(Position = 0, ValueFromRemainingArguments = $true)][string[]]$Paths,
      [string]$Gt5 = "", [string]$Rpcs3 = "", [int]$TimeoutMinutes = 30)
$ErrorActionPreference = "Continue"
if (-not $Gt5) { $Gt5 = Split-Path $PSScriptRoot -Parent }   # (empty in this param block's defaults)
$base = Split-Path $Gt5 -Parent

function Say([string]$s, [string]$c = "Gray") { Write-Host $s -ForegroundColor $c }
function Fail([string]$s) { Say $s Yellow; if ($env:GT5_PKG_NOPAUSE -ne "1") { Read-Host "Press Enter to close" | Out-Null }; exit 2 }

# ---- The packages: content ID from each header, updates sorted by version, DLC after ----------------------
$files = @()
foreach ($p in $Paths) {
    if (-not $p) { continue }
    $p = $p.Trim('"')
    if (Test-Path -LiteralPath $p -PathType Container) { $files += @(Get-ChildItem -LiteralPath $p -Filter *.pkg -File | ForEach-Object FullName) }
    elseif (Test-Path -LiteralPath $p) { $files += (Resolve-Path -LiteralPath $p).Path }
    else { Say "  not found: $p" Yellow }
}
if (-not $files) { Fail "No .pkg files given. Usage: install_pkg.ps1 <file.pkg or folder> [more ...]" }

$pkgs = @()
foreach ($f in ($files | Select-Object -Unique)) {
    $fs = $null
    try {
        $fs = [IO.File]::OpenRead($f); $h = New-Object byte[] 0x60; [void]$fs.Read($h, 0, $h.Length)
    } catch { Say "  can't read $f" Yellow; continue } finally { if ($fs) { $fs.Close() } }
    if ($h[0] -ne 0x7F -or $h[1] -ne 0x50 -or $h[2] -ne 0x4B -or $h[3] -ne 0x47) { Say "  not a PS3 package: $f" Yellow; continue }
    $cid = [Text.Encoding]::ASCII.GetString($h, 0x30, 0x24).TrimEnd([char]0)
    $title = if ($cid.Length -ge 16) { $cid.Substring(7, 9) } else { "" }
    # Game updates are named ...-A<version>-V<pkg version>-...; their content ID ends in zeros.
    $ver = ""
    if ([IO.Path]::GetFileName($f) -match '-A(\d\d)(\d\d)-V\d{4}') { $ver = "$($Matches[1]).$($Matches[2])" }
    $isUpdate = [bool]$ver -and $cid -match '-0{16}$'
    $pkgs += [pscustomobject]@{ File = $f; Cid = $cid; Title = $title; Ver = $ver; IsUpdate = $isUpdate
                                Order = $(if ($isUpdate) { [double]$ver } else { 1000 }) }
}
if (-not $pkgs) { Fail "None of those is a PS3 package (.pkg)." }
$pkgs = @($pkgs | Sort-Object Order, File)
$titles = @($pkgs | ForEach-Object Title | Select-Object -Unique)
Say "Packages ($($pkgs.Count)):" White
foreach ($k in $pkgs) { Say ("  {0}  {1}" -f $(if ($k.IsUpdate) { "update $($k.Ver)" } else { "DLC/other " }), [IO.Path]::GetFileName($k.File)) }

# ---- The port's own tool and Python ------------------------------------------------------------------------
$tool = Join-Path $PSScriptRoot "ps3_unlock.py"
$py = @((Join-Path $base "tools\python\python.exe"), (Join-Path $base "venv\Scripts\python.exe")) | Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
if (-not $py) { $c = Get-Command python.exe -ErrorAction SilentlyContinue; if ($c) { $py = $c.Source } }
if (-not (Test-Path -LiteralPath $tool) -or -not $py) { Fail "This install is missing a part it needs to unpack packages (GT5\scripts\ps3_unlock.py, or its Python). Run Update.bat, then try again." }
$keys = Join-Path $base "tools\ps3_keys"
$hddGame = Join-Path $Gt5 "hdd0\game"
New-Item -ItemType Directory -Force $hddGame | Out-Null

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
function Installed-Ver([string]$title) {
    $s = Read-Sfo (Join-Path $hddGame "$title\PARAM.SFO")
    if ($s -and $s["APP_VER"]) { return ([string]$s["APP_VER"]).Trim() }
    return ""
}

# ---- No newer update under a game mod -----------------------------------------------------------------------
# A mod's file list (PDIPFS\K\4D) takes the place of the game's, so the game runs the mod's scripts for the update it
# was made for (the Master Mod: 2.11). A newer update brings an executable those scripts don't fit: 2.12-2.17 put on
# top of the Master Mod from the launcher's Install game updates, then the GT5 Sound mod over that, and the game closed
# 20 seconds after it started, every time (18 Dec 2026, #170: the mod's 2.11 scripts call the online service's
# isOutOfService() without the argument 2.17's takes, a TypeError at h_object.cpp line 833). Help > Game
# version and DLC (game_version.ps1) refuses this already; this does the same for packages picked by hand. DLC alone,
# an update that is installed already and another game's updates go on as before.
foreach ($t in $titles) {
    $modList = Join-Path $hddGame "$t\USRDIR\mod_installed.txt"
    if (-not (Test-Path -LiteralPath $modList)) { continue }
    $have = Installed-Ver $t
    $newer = @($pkgs | Where-Object { $_.IsUpdate -and $_.Title -eq $t -and (-not $have -or [double]$_.Ver -gt [double]$have) })
    if (-not $newer) { continue }
    $modName = ""
    try { $modName = ([IO.File]::ReadAllLines($modList) | Where-Object { $_ -like "mod: *" } | Select-Object -First 1) -replace '^mod: ', '' } catch { }
    Say ("A game mod is installed in $t$(if ($modName) { " ($modName)" }): it works only on the game update it was made for " +
         "(the Master Mod: 2.11), and update $($newer[-1].Ver -replace '^0', '') would go over part of it. The game would close soon after it starts.") Yellow
    Say "Remove the mod first (Help > GT5 Master Mod > Remove it). DLC needs 2.17, which the Master Mod doesn't work on: Help > Game version and DLC gets it." Yellow
    Fail "Nothing was installed."
}

# ---- Updates go in order: a gap is said plainly before anything is written ----------------------------------
# An update goes on top of the one before it (a player picked 2.01 to 2.11 without 1.05 to 2.00, 23 Nov 2026).
# gt5_updates.txt lists every official update in order.
$chainFile = Join-Path $PSScriptRoot "gt5_updates.txt"
if (Test-Path $chainFile) {
    $csv = @(Get-Content -LiteralPath $chainFile | Where-Object { $_ -and -not $_.StartsWith("#") } | ForEach-Object { ,($_.Split(",")) })
    foreach ($t in $titles) {
        $chain = @($csv | Where-Object { $_[0] -eq $t } | ForEach-Object { $_[1] } | Sort-Object { [double]$_ })
        if (-not $chain) { continue }
        $have = Installed-Ver $t
        $given = @($pkgs | Where-Object { $_.IsUpdate -and $_.Title -eq $t -and (-not $have -or [double]$_.Ver -gt [double]$have) } | ForEach-Object Ver)
        if (-not $given) { continue }
        $missing = @($chain | Where-Object { (-not $have -or [double]$_ -gt [double]$have) -and [double]$_ -lt [double]$given[-1] -and $given -notcontains $_ })
        if ($missing) {
            $from = if ($have) { "$t $have is installed, so" } else { "Nothing of $t is installed yet, so" }
            Say "Updates install only in order, one after the other. $from these are missing before $($given[-1]): $($missing -join ', ')." Yellow
            Say "Pick those packages too (all of them from $($missing[0]) up to $($given[-1])), or use the launcher's Help > Game version and DLC, which downloads every update it needs from Sony." Yellow
            Fail "Nothing was installed."
        }
    }
}

# The versions people have played on this port (version_addrs.py's KNOWN, README). Another one is said in one line, not
# refused: its updates are Sony's own, but its game code may need something nobody has met yet.
$tried = @("01.00", "02.01", "02.11", "02.17")
function Show-Untried([string]$v) {
    Say "Version $($v -replace '^0', '') hasn't been tried with this port yet: 1.00, 2.01, 2.11 and 2.17 are known to work. For 2.17, which DLC needs, use the launcher's Help > Game version and DLC." Yellow
}
$untried = ""
foreach ($t in $titles) {
    $have = Installed-Ver $t
    $top = @($pkgs | Where-Object { $_.IsUpdate -and $_.Title -eq $t -and (-not $have -or [double]$_.Ver -gt [double]$have) } | ForEach-Object Ver) | Select-Object -Last 1
    if ($top -and $tried -notcontains $top) { $untried = $top; Show-Untried $top; Say "GT5_VERSION_UNTRIED $($top -replace '^0', '')" }
}

# What the game is before this run: each title's version in GT5\hdd0 and the executable in GT5\input. An update
# isn't always named as one: a disc's own PS3_GAME\INSDIR\DATA000.PKG holds 2.01 (with DLC) under that plain name,
# was taken for DLC, and the game was never built for 2.01 (2 Dec 2026, #69). What changed decides it instead.
$elf = Join-Path $Gt5 "input\EBOOT.elf"
function Elf-Sha { if (Test-Path -LiteralPath $elf) { return (Get-FileHash -LiteralPath $elf -Algorithm SHA1).Hash } return "" }
$verBefore = @{}
foreach ($t in $titles) { $verBefore[$t] = Installed-Ver $t }
$elfBefore = Elf-Sha

# ---- The version before, kept until the game is built for the new one -----------------------------------------
$change = Join-Path $PSScriptRoot "version_change.ps1"
$ownChange = $env:GT5_VERSION_CHANGE -ne "1"
function Invoke-Change([string]$what) {
    & powershell -NoProfile -ExecutionPolicy Bypass -File $change "-$what" -Gt5 $Gt5 -Owner $PID | Out-Host
    return $LASTEXITCODE
}
if ($ownChange) {
    $r = Invoke-Change "Begin"
    if ($r -eq 4) { Fail "Wait until that is finished, then try again. Nothing was installed." }
    if ($r -ne 0) { Fail "Nothing was installed." }
}
$undo = Join-Path $Gt5 "hdd0\version-change"

# ---- Unpack each package into GT5\hdd0\game\<title ID> -----------------------------------------------------
$failed = @(); $updFailed = $false
$updOk = 0   # updates that are in place now (installed in this run, or there already)
foreach ($k in $pkgs) {
    $name = [IO.Path]::GetFileName($k.File)
    if ($k.IsUpdate) {
        $have = Installed-Ver $k.Title
        if ($have -and [double]$have -ge [double]$k.Ver) { Say "  update $($k.Ver): $have is installed already, skipped"; $updOk++; continue }
    }
    Say "Installing $name ..." White
    $why = ""; $skipped = $false; $lastPct = -1
    # (an update data folder that was set aside as a whole needs no list of what changes in the new one)
    $keepArgs = if ($k.Title -and (Test-Path -LiteralPath (Join-Path $undo "whole\$($k.Title)"))) { @() } else { @("--undo", $undo) }
    & $py -I -X utf8 $tool pkg $k.File $hddGame --keys-dir $keys @keepArgs 2>&1 | ForEach-Object {
        $l = "$_"
        if ($l -match '^PKG_PROGRESS\s+(\d+)\s+(\d+)') {
            $pct = if ([double]$Matches[2] -gt 0) { [int]([math]::Floor(100.0 * [double]$Matches[1] / [double]$Matches[2] / 10) * 10) } else { 100 }
            if ($pct -gt $lastPct -and $pct -lt 100) { $lastPct = $pct; Say "  $pct %" }
        }
        elseif ($l -match '^PS3_UNLOCK_FAIL\s+\d+\s+\w+:\s*(.*)$') { $why = $Matches[1].Trim() }
        elseif ($l -match '^PKG_SKIP') { $skipped = $true }
    }
    $code = $LASTEXITCODE
    if ($code -eq 0) {
        if ($skipped) { Say "  it is installed already, skipped" }
        else { Say "  installed$(if ($k.IsUpdate) { ": $($k.Title) is now at $($k.Ver)" })" Green }
        if ($k.IsUpdate) { $updOk++ }
    } else {
        Say "  not installed: $(if ($why) { $why } else { "the unpacker stopped (code $code)" })" Yellow
        $failed += $name
        if ($k.IsUpdate) { $updFailed = $true; Say "  The updates after it need it, so stopping here." Yellow; break }
    }
}
foreach ($t in $titles) {
    $v = Read-Sfo (Join-Path $hddGame "$t\PARAM.SFO")
    if ($v -and $v['APP_VER']) { Say "GT5\hdd0 now holds $t version $($v['APP_VER'])." Green }
}

# ---- The update's executable --------------------------------------------------------------------------------
# A newer version than before: update_exe.ps1 -Newer replaces an older update's executable too (without it,
# only the disc's is replaced). 2.01's stayed when 2.02-2.17 went on top of it, and the game was built from 2.01
# for 2.17's data: it stopped after 4 seconds (2 Dec 2026, #69).
$verChanged = $false
foreach ($t in $titles) { if ((Installed-Ver $t) -ne $verBefore[$t]) { $verChanged = $true } }
$ue = @("-ExecutionPolicy", "Bypass", "-File", (Join-Path $PSScriptRoot "update_exe.ps1"), "-Gt5", $Gt5)
if ($verChanged) { $ue += "-Newer" }
& powershell @ue
$code = $LASTEXITCODE
$exeChanged = (Elf-Sha) -ne $elfBefore

Say ""
if ($failed) { Say "Not installed: $($failed -join ', ')" Yellow }
$changed = $verChanged -or $exeChanged
if ($ownChange) {
    # An update that stopped half way, or whose executable can't be unlocked, can't be played: back to what there was.
    if ($updFailed -or ($code -eq 2 -and $changed)) {
        if ($code -eq 2) { Say "The update's executable couldn't be unlocked (see above)." Yellow }
        $null = Invoke-Change "Back"
        if ($env:GT5_PKG_NOPAUSE -ne "1") { Read-Host "Press Enter to close" | Out-Null }
        exit 1
    }
    # DLC alone changes nothing the game is built from: there is nothing to go back to.
    $null = Invoke-Change $(if ($changed) { "Ready" } else { "Commit" })
}
if ($changed) {
    foreach ($t in $titles) {
        $v = Installed-Ver $t
        if ($v -and $v -ne $verBefore[$t] -and $tried -notcontains $v) { if ($v -ne $untried) { Show-Untried $v }; Say "GT5_VERSION_UNTRIED $($v -replace '^0', '')" }
    }
}
# Only when an update is in place now: with none installed nothing changed, and there is nothing to build. The
# version or the executable changing says so too, whatever the packages are named.
if ($code -eq 2) { Say "The update's data is in place, but its executable couldn't be unlocked (see above)." Yellow }
elseif ($updOk -gt 0 -or $verChanged -or $exeChanged) { Say "Next: run setup.bat (or setup.ps1) once. It generates and builds the game for this version (about an hour)." Green }
if ($pkgs | Where-Object { -not $_.IsUpdate }) { Say "DLC: the vouchers are in place; each still needs its licence key in GT5\hdd0\home\00000001\exdata (README, DLC)." }
if ($env:GT5_PKG_NOPAUSE -ne "1") { Read-Host "Press Enter to close" | Out-Null }
exit $(if ($failed) { 1 } else { 0 })
