# Installs (or removes) a GT5 game mod that comes as a zip of PDIPFS files, such as the GT5 Master Mod:
#   powershell -ExecutionPolicy Bypass -File GT5\scripts\install_mod.ps1 <mod.zip> [-Gt5 <GT5 folder>]
#   powershell -ExecutionPolicy Bypass -File GT5\scripts\install_mod.ps1 -Remove   [-Gt5 <GT5 folder>]
#   powershell -ExecutionPolicy Bypass -File GT5\scripts\install_mod.ps1 -Addon <name> [-Zip <mod.zip>] [-Off]
# (The launcher's Help page has a button for it; the Mods page has the add-on's tick.)
#
# Such a mod is a PDIPFS folder whose files go over the game's own update data, here
# GT5\hdd0\game\<title ID>\USRDIR\PDIPFS (on a PS3 or in RPCS3: dev_hdd0\game\<title ID>\USRDIR\PDIPFS).
# This copies them there straight from the zip. Nothing in the zip is run, and nothing else in it is used.
#
# - The mod has to fit the game: the Master Mod needs game update 2.11 exactly, and its zip for the same
#   release (Europe BCES00569, North America BCUS98114 ...), as the game's files are locked per release.
#   A zip that brings the game's original files (the Master Mod's PDIPFS_ORIGINAL folder) is checked against
#   the installed game before anything is copied; one that doesn't fit is refused.
# - Every game file the mod replaces is kept in USRDIR\PDIPFS_before_mod, and USRDIR\mod_installed.txt lists
#   what was added and replaced, so -Remove puts the game back exactly. Installing another mod (or a newer
#   version of the same one) into a game first removes the one that is there.
# - A Master Mod copied into the game by hand (its own guide's way) is replaced too: the same version is still
#   recognised by its files, an older one by the zip's name (the game's ID and update in it, as the mod's own
#   downloads are named); the zip's originals are what Remove puts back. master_mod.ps1 downloads the newest
#   Master Mod for the game and runs this.
# - A save made with a mod may not load without it (cars and tracks the game doesn't have).
# - Add-ons: a folder beside the mod's PDIPFS with a PDIPFS of its own (the Master Mod's Debug_Cam_Addon) goes over
#   the installed mod when asked for, as the mod's own guide says. Installing the mod keeps the zip's add-ons in
#   USRDIR\mod_addons\<name> (for a mod installed before that, -Zip names the mod's zip to take them from).
#   -Addon <name> puts one on: the mod's files it replaces are kept in USRDIR\PDIPFS_before_addon, and
#   USRDIR\addon_installed.txt lists what it added and replaced; -Addon <name> -Off puts the mod's own files back.
#   Removing or replacing the mod takes its add-on off first.
# - The game's update stays the mod's: mod_installed.txt says which it went on ("game: 2.11"; before that, the update in
#   the mod's name), and an add-on (or the Sound mod's zip) doesn't go on once a game update went over the mod; a zip
#   named for another update than the game's is refused too (#170, 18 Dec 2026: 2.17 under the Master Mod's 2.11 files
#   closed the game 20 seconds after it started). install_pkg.ps1 and game_version.ps1 refuse a newer update under a mod.
# - Lunard's GT5 Sound mod goes over the Master Mod too, from a zip of its own (as downloaded: a folder for each release
#   of the game, with the mod's zip and the Master Mod it was made over inside). Given that zip, this takes the part for
#   the game here, checks that the installed Master Mod is the version it was made over, keeps that part in
#   USRDIR\mod_addons\GT5_Sound_mod\files.zip and turns it on like any add-on (one add-on at a time). It stays a zip
#   there: it is nearly 5,000 files, and writing them twice takes a hard disk many minutes.
# - Stopped at any moment (Cancel, a crash, a power cut) the game still starts: PDIPFS\K\4D is the game's list of its
#   files, so it goes in last, once every file it names is there, and comes out first, before any of them goes (#193,
#   21 Dec 2026: Cancel while the Sound mod's files were going, its list still in place: the game closed itself after 13
#   seconds). "unfinished: on" or "unfinished: off" in addon_installed.txt or mod_installed.txt says that a change is
#   going on: the first thing written and the last to go. The same command run again finishes it, and the launcher's Play
#   does (a half-done add-on is turned off, a half-installed mod taken out).
param([Parameter(Position = 0)][string]$Zip = "", [switch]$Remove, [string]$Gt5 = "", [string]$Addon = "", [switch]$Off)
$ErrorActionPreference = "Stop"
if (-not $Gt5) { $Gt5 = Split-Path $PSScriptRoot -Parent }

function Say([string]$s, [string]$c = "Gray") { Write-Host $s -ForegroundColor $c }
function Fail([string]$s) { Say $s Yellow; exit 2 }
function Same([byte[]]$a, [byte[]]$b) {
    if ($null -eq $a -or $null -eq $b -or $a.Length -ne $b.Length) { return $false }
    for ($i = 0; $i -lt $a.Length; $i++) { if ($a[$i] -ne $b[$i]) { return $false } }
    return $true
}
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
        if ($fmt -ne 0x0404) { $r[$k] = [Text.Encoding]::UTF8.GetString($b, $dataT + $do, $len).TrimEnd([char]0) }
    }
    return $r
}
function Game-Ver([string]$dir) {
    $s = Read-Sfo (Join-Path $dir "PARAM.SFO")
    if ($s -and $s["APP_VER"]) { return ([string]$s["APP_VER"]).Trim().TrimStart("0") }
    return ""
}
# The game update the installed mod was made for: its list's "game:" line (written since #170), else the update in the
# mod's name (the Master Mod's zips: GT5_2.11_Master_Mod_...). "" when neither says.
function Mod-GameVer([string]$usr) {
    try { $l = [IO.File]::ReadAllLines((Join-Path $usr "mod_installed.txt")) } catch { return "" }
    $g = $l | Where-Object { $_ -like "game: *" } | Select-Object -First 1
    if ($g) { return ($g -replace '^game: ', '').Trim() }
    $m = $l | Where-Object { $_ -like "mod: *" } | Select-Object -First 1
    if ($m -match '^mod: GT5_(\d\.\d\d)_') { return $Matches[1] }
    return ""
}
# An add-on goes on only while the game is still at the update its mod was made for. A newer update over the Master
# Mod, then the GT5 Sound mod on top, ran the 2.17 executable with the mod's 2.11 file list: the game closed 20 seconds
# after it started (18 Dec 2026, #170). The line starts as RunMod's "mod.nofit" mapping in the launcher reads it.
function Check-ModFits($g, [string]$usr, [string]$modLine) {
    $need = Mod-GameVer $usr
    $gv = Game-Ver $g.FullName
    if (-not $need -or -not $gv -or $gv -eq $need) { return }
    Fail ("This mod doesn't fit the game that is installed here any more: the game is at update $gv, and the installed mod " +
          "($($modLine -replace '^mod: ', '')) was made for $need, so a game update went over it. Remove the mod (Help > GT5 Master Mod > " +
          "Remove it), set the game back to $need (Help > Game version and DLC), then install the mod again. Nothing was changed.")
}
# The save as it is now, kept as a zip in GT5\save_backups before a mod goes on or comes off (a save made with a mod
# may not load without it). save_backup.py does it and keeps the newest 10 of these. When it can't, the mod isn't touched
# either: before, that was left unsaid and the mod went on with no way back. (version_change.ps1 has the same.)
function Backup-Save([string]$why) {
    # no save yet: nothing to keep
    $sd = Join-Path $Gt5 "gamedata\dev_hdd0\home\00000001\savedata"
    if (-not (Test-Path -LiteralPath $sd) -or -not (Get-ChildItem -LiteralPath $sd -Directory -Force -ErrorAction SilentlyContinue)) { return @{ ok = $true; text = "" } }
    $tool = Join-Path $PSScriptRoot "save_backup.py"
    $py = Join-Path (Split-Path $Gt5 -Parent) "venv\Scripts\python.exe"
    if (-not (Test-Path -LiteralPath $tool) -or -not (Test-Path -LiteralPath $py)) { return @{ ok = $false; text = "a part of the port is missing: run an update" } }
    $ErrorActionPreference = "Continue"                 # (a line the tool writes to stderr is no failure)
    $said = $null
    try { $said = (@(& $py -X utf8 $tool backup --auto --json --reason $why --gt5 $Gt5 2>$null)[-1]) | ConvertFrom-Json } catch { }
    if ($said -and $said.ok) { return @{ ok = $true; text = "Saved: $($said.name) ($($said.files) files) in GT5\save_backups" } }
    if ($said -and $said.why -eq "nosave") { return @{ ok = $true; text = "" } }
    return @{ ok = $false; text = $(if ($said -and $said.text) { "$($said.text)" } else { "the backup tool stopped" }) }
}
# $anyway: a mod that was cut short comes out all the same, as the game doesn't start with half a mod.
function Keep-Save([string]$why, [bool]$anyway = $false) {
    $r = Backup-Save $why
    if (-not $r.ok -and $anyway) { Say "  The save couldn't be backed up first ($($r.text))." Yellow; return }
    if (-not $r.ok) { Fail "The save couldn't be backed up first ($($r.text)), so the mod wasn't touched. Nothing was changed." }
    if ($r.text) { Say "  $($r.text)" }
}

# ---- The game folders in GT5\hdd0(one per release that was installed or updated here) ----------------------
$gameRoot = Join-Path $Gt5 "hdd0\game"
$games = @()
if (Test-Path -LiteralPath $gameRoot) {
    $games = @(Get-ChildItem -LiteralPath $gameRoot -Directory | Where-Object {
        $_.Name -match '^[A-Z]{4}\d{5}$' -and (Test-Path -LiteralPath (Join-Path $_.FullName "USRDIR\PDIPFS")) })
}

# ---- Files in and out (see "Stopped at any moment" at the top) -------------------------------------------------
$toc = "K/4D"                                       # the game's list of its files
function At([string]$dir, [string]$rel) { return [IO.Path]::Combine($dir, $rel.Replace('/', '\')) }
# Thousands of files at a time: [IO.File], as a cmdlet for each takes many times longer. Gone already is as good.
function Drop-File([string]$p) {
    try { [IO.File]::Delete($p) }
    catch [IO.DirectoryNotFoundException] { }
    catch [UnauthorizedAccessException] { [IO.File]::SetAttributes($p, [IO.FileAttributes]::Normal); [IO.File]::Delete($p) }   # read-only
}
function Drop-Files([string]$pd, $rels) {
    $n = 0; $tick = [Environment]::TickCount
    foreach ($rel in $rels) {
        Drop-File (At $pd $rel)
        $n++
        if ([Environment]::TickCount - $tick -ge 2000) { $tick = [Environment]::TickCount; Say "  $n of $($rels.Count) files" }
    }
}
# One file put in place ($from: a path, a zip's entry or the lines of a list): written beside PDIPFS, on the disk, then
# swapped in, so the file there is the old one or the new one and never a part of it.
function Swap-File($from, [string]$dst, [string]$usr) {
    $tmp = Join-Path $usr "mod_switch.tmp"
    $when = $null
    $out = [IO.File]::Create($tmp)
    try {
        if ($from -is [Collections.Generic.List[string]]) {
            $b = (New-Object Text.UTF8Encoding $false).GetBytes([string]::Join("`r`n", $from) + "`r`n")
            $out.Write($b, 0, $b.Length)
        } else {
            if ($from -is [string]) { $in = [IO.File]::OpenRead($from); $when = [IO.File]::GetLastWriteTime($from) }
            else { $in = $from.Open(); $when = $from.LastWriteTime.DateTime }
            try { $in.CopyTo($out) } finally { $in.Close() }
        }
        $out.Flush($true)
    } finally { $out.Close() }
    if ($when) { [IO.File]::SetLastWriteTime($tmp, $when) }
    $null = [IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($dst))
    if (-not [IO.File]::Exists($dst)) { [IO.File]::Move($tmp, $dst); return }
    [IO.File]::SetAttributes($dst, [IO.FileAttributes]::Normal)
    try { [IO.File]::Replace($tmp, $dst, [NullString]::Value) }
    catch { [IO.File]::Copy($tmp, $dst, $true); [IO.File]::Delete($tmp) }      # a disk that can't swap
}
# The files a mod or an add-on adds, written ($src: { rel = path or zip entry }). Those of the last seconds may not be on
# the disk yet: made sure of, so a power cut can't leave the list of files with an empty file behind it.
function Add-Files([string]$pd, $rels, $src, [int]$total) {
    $n = 0; $tick = [Environment]::TickCount
    $late = New-Object Collections.Generic.Queue[object]
    foreach ($rel in $rels) {
        $dst = At $pd $rel
        $null = [IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($dst))
        if ($src[$rel] -is [string]) { [IO.File]::Copy($src[$rel], $dst, $true) }
        else { [IO.Compression.ZipFileExtensions]::ExtractToFile($src[$rel], $dst, $true) }
        $n++
        $now = [Environment]::TickCount
        $late.Enqueue(@($now, $dst))
        while ($now - $late.Peek()[0] -gt 10000) { $null = $late.Dequeue() }
        if ($now - $tick -ge 2000) { $tick = $now; Say "  $n of $total files" }
    }
    foreach ($f in $late) {
        try { $h = [IO.File]::Open($f[1], [IO.FileMode]::Open, [IO.FileAccess]::ReadWrite); try { $h.Flush($true) } finally { $h.Close() } } catch { }
    }
}
# mod_installed.txt or addon_installed.txt: the files it added and those it replaced, the game's list of files first.
function Read-List([string]$list) {
    $r = @{ Added = New-Object Collections.Generic.List[string]; Replaced = New-Object Collections.Generic.List[string]; Unfinished = $false }
    foreach ($l in [IO.File]::ReadAllLines($list)) {
        if ($l.StartsWith("unfinished: ")) { $r.Unfinished = $true; continue }
        if ($l.Length -lt 3 -or ($l[0] -ne '+' -and $l[0] -ne '*')) { continue }
        $rel = $l.Substring(2).Trim()
        if (-not $rel -or $rel.Contains("..") -or [IO.Path]::IsPathRooted($rel)) { continue }
        if ($l[0] -eq '+') { $r.Added.Add($rel) } elseif ($rel -eq $toc) { $r.Replaced.Insert(0, $rel) } else { $r.Replaced.Add($rel) }
    }
    return $r
}
# The list's "unfinished:" line ("on", "off", or "" when the change is done).
function Mark-List([string]$list, [string]$what, [string]$usr) {
    $new = New-Object Collections.Generic.List[string]
    foreach ($l in [IO.File]::ReadAllLines($list)) { if (-not $l.StartsWith("unfinished: ")) { $new.Add($l) } }
    if ($what) {
        $i = 0
        while ($i -lt $new.Count -and -not ($new[$i].StartsWith("+ ") -or $new[$i].StartsWith("* "))) { $i++ }
        $new.Insert($i, "unfinished: $what")
    }
    Swap-File $new $list $usr
}
function Put-Back([string]$rel, [string]$keep, [string]$pd, [string]$usr) {
    $old = At $keep $rel; $dst = At $pd $rel
    # The same already (a change that never got to it, or a second try): nothing to write, so a full disk is no trouble.
    if ([IO.File]::Exists($dst) -and [Linq.Enumerable]::SequenceEqual([IO.File]::ReadAllBytes($old), [IO.File]::ReadAllBytes($dst))) { return }
    Swap-File $old $dst $usr
}
function First-Lost($rels, [string]$keep) {
    foreach ($rel in $rels) { if (-not [IO.File]::Exists((At $keep $rel))) { return $rel } }
    return ""
}
# An add-on that is only half on: its list says so, or (a version before that line was there: both copied and deleted
# from the top of the list) the first or the last file it added is missing.
function Half-On([string]$usr) {
    $l = Read-List (Join-Path $usr "addon_installed.txt")
    if ($l.Unfinished) { return $true }
    if (-not $l.Added.Count) { return $false }
    $pd = Join-Path $usr "PDIPFS"
    return -not ([IO.File]::Exists((At $pd $l.Added[0])) -and [IO.File]::Exists((At $pd $l.Added[$l.Added.Count - 1])))
}

# Puts back the mod's own files an add-on replaced and deletes what it added, from its list. Returns the number of
# files handled, -1 when no add-on is on.
function Remove-Addon([string]$usr) {
    $list = Join-Path $usr "addon_installed.txt"
    if (-not (Test-Path -LiteralPath $list)) { return -1 }
    $keep = Join-Path $usr "PDIPFS_before_addon"
    $pd = Join-Path $usr "PDIPFS"
    $l = Read-List $list
    # Without the mod's own copy (the folder deleted by hand, say) the add-on's stays, and then so does all it added.
    $lost = First-Lost $l.Replaced $keep
    if ($lost) { Fail "The mod's own copy of PDIPFS\$lost is missing from PDIPFS_before_addon, so the add-on's files were left as they are. Installing the mod again puts its own files back." }
    # (a full disk can't take the line: the rest frees space, and the launcher knows a half-done one without it)
    try { Mark-List $list "off" $usr } catch { }
    foreach ($rel in $l.Replaced) { Put-Back $rel $keep $pd $usr }
    Drop-Files $pd $l.Added
    # The list first: without it nothing points at the folder, so a stop between the two leaves no add-on "on".
    Drop-File $list
    Remove-Item -LiteralPath $keep -Recurse -Force -ErrorAction SilentlyContinue
    Drop-File (Join-Path $usr "mod_switch.tmp")
    return $l.Replaced.Count + $l.Added.Count
}

# Puts back what a mod replaced and deletes what it added, from its list, with the add-on that is over it. Returns the
# number of files handled.
function Remove-Mod([string]$usr) {
    $list = Join-Path $usr "mod_installed.txt"
    $keep = Join-Path $usr "PDIPFS_before_mod"
    $pd = Join-Path $usr "PDIPFS"
    $m = Read-List $list
    $lost = First-Lost $m.Replaced $keep
    if ($lost) { Fail "The game's own copy of PDIPFS\$lost is missing from PDIPFS_before_mod: nothing was changed. Install the game update again to put the game back." }
    try { Mark-List $list "off" $usr } catch { }
    # The game's own list of files first: from there on the mod's and the add-on's are files nothing asks for.
    foreach ($rel in $m.Replaced) { Put-Back $rel $keep $pd $usr }
    $onList = Join-Path $usr "addon_installed.txt"
    if (Test-Path -LiteralPath $onList) {
        $a = Read-List $onList
        $keepA = Join-Path $usr "PDIPFS_before_addon"
        $mods = New-Object 'Collections.Generic.HashSet[string]'
        foreach ($rel in $m.Added) { $null = $mods.Add($rel) }
        foreach ($rel in $m.Replaced) { $null = $mods.Add($rel) }
        # A file of the game that only the add-on replaced (the mod's own are back already, or go below).
        foreach ($rel in $a.Replaced) {
            if ($mods.Contains($rel)) { continue }
            if ([IO.File]::Exists((At $keepA $rel))) { Put-Back $rel $keepA $pd $usr }
            else { Say "  note: the game's own PDIPFS\$rel wasn't in PDIPFS_before_addon: the add-on's copy stays there. Installing the game update again puts it back." Yellow }
        }
        Drop-Files $pd @($a.Added | Where-Object { -not $m.Replaced.Contains($_) })
        Drop-File $onList
        Remove-Item -LiteralPath $keepA -Recurse -Force -ErrorAction SilentlyContinue
    }
    Drop-Files $pd $m.Added
    Remove-Item -LiteralPath (Join-Path $usr "mod_addons") -Recurse -Force -ErrorAction SilentlyContinue
    # The list first, as for an add-on: stopped between the two, nothing says "installed" with the kept files gone.
    Drop-File $list
    Remove-Item -LiteralPath $keep -Recurse -Force -ErrorAction SilentlyContinue
    Drop-File (Join-Path $usr "mod_switch.tmp")
    return $m.Replaced.Count + $m.Added.Count
}

# The add-ons in a mod's zip: { name = { rel = entry } }, from the folders beside the mod's PDIPFS ($parent: the path
# above it in the zip, "" at the top) that have a PDIPFS of their own.
function Zip-Addons($entries, [string]$parent) {
    $r = @{}; $bad = @{}
    foreach ($e in $entries) {
        $n = $e.FullName.Replace('\', '/')
        if (-not $e.Name -or -not $n.StartsWith($parent)) { continue }
        $parts = $n.Substring($parent.Length).Split('/')
        if ($parts.Length -lt 3 -or $parts[1] -ne "PDIPFS" -or $parts[0] -eq "PDIPFS" -or $parts[0] -eq "PDIPFS_ORIGINAL") { continue }
        if ($parts[0] -notmatch '^[A-Za-z0-9_.\-]+$') { continue }
        $rel = ($parts[2..($parts.Length - 1)]) -join '/'
        # a file name this won't write: the whole add-on is left out
        if ($rel -notmatch '^[A-Za-z0-9_.\-]+(/[A-Za-z0-9_.\-]+)*$' -or $rel.Contains("..")) { $bad[$parts[0]] = $true; continue }
        if (-not $r.ContainsKey($parts[0])) { $r[$parts[0]] = @{} }
        $r[$parts[0]][$rel] = $e
    }
    foreach ($k in @($bad.Keys)) { $r.Remove($k) }
    return $r
}

# Writes a zip's add-on into USRDIR\mod_addons\<name>: its PDIPFS files, and from.txt naming the mod it belongs to.
function Keep-Addon([string]$usr, [string]$name, $files, [string]$modLine) {
    $dir = Join-Path $usr "mod_addons\$name"
    Remove-Item -LiteralPath $dir -Recurse -Force -ErrorAction SilentlyContinue
    foreach ($rel in $files.Keys) {
        $dst = Join-Path $dir ("PDIPFS\" + $rel.Replace('/', '\'))
        New-Item -ItemType Directory -Force (Split-Path $dst -Parent) | Out-Null
        [IO.Compression.ZipFileExtensions]::ExtractToFile($files[$rel], $dst, $true)
    }
    [IO.File]::WriteAllLines((Join-Path $dir "from.txt"), [string[]]@($modLine))
}

if ($Remove) {
    $done = 0
    foreach ($g in $games) {
        $usr = Join-Path $g.FullName "USRDIR"
        if (-not (Test-Path -LiteralPath (Join-Path $usr "mod_installed.txt"))) { continue }
        $list = [IO.File]::ReadAllLines((Join-Path $usr "mod_installed.txt"))
        $name = ($list | Where-Object { $_ -like "mod: *" } | Select-Object -First 1) -replace '^mod: ', ''
        if (-not $done) { Keep-Save "before removing $name" (@($list | Where-Object { $_ -like "unfinished: *" }).Count -gt 0) }
        $n = Remove-Mod $usr
        Say "Removed the mod from $($g.Name): $name ($n files; the game's own files are back)." Green
        $done++
    }
    if (-not $done) { Say "No mod is installed here." White }
    exit 0
}

# ---- Lunard's GT5 Sound mod, from its own zip: kept as an add-on of the installed Master Mod, then turned on below -----
if ($Zip -and -not $Addon) {
    $sz = $Zip.Trim('"')
    if ([IO.Path]::GetFileName($sz) -match 'Sound[ _]mod[ _]PDIPFS') {
        Fail "This is one part of the GT5 Sound mod's zip. Choose the whole zip as it was downloaded: it has a folder for each release of the game. Nothing was changed."
    }
    if (Test-Path -LiteralPath $sz -PathType Leaf) {
        Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
        try { $z = [IO.Compression.ZipFile]::OpenRead((Resolve-Path -LiteralPath $sz).Path) } catch { Fail "That file isn't a zip that can be read." }
        try {
            $parts = @{}; $masters = @{}     # title ID -> the Sound mod's zip, the Master Mod's zip
            foreach ($e in $z.Entries) {
                if ($e.FullName.Replace('\', '/') -notmatch '([A-Z]{4}\d{5})[^/]*/([^/]+)\.zip$') { continue }
                $id = $Matches[1]; $leaf = $Matches[2]
                if ($leaf -match 'Sound[ _]mod') { $parts[$id] = $e } elseif ($leaf -match 'Master[ _]mod') { $masters[$id] = $e }
            }
            if ($parts.Count) {
                $name = [IO.Path]::GetFileNameWithoutExtension($sz)
                Say "Mod: $name (goes over the GT5 Master Mod)" White
                $g = $games | Where-Object { Test-Path -LiteralPath (Join-Path $_.FullName "USRDIR\mod_installed.txt") } | Select-Object -First 1
                $usr = if ($g) { Join-Path $g.FullName "USRDIR" } else { "" }
                $modLine = if ($g) { [IO.File]::ReadAllLines((Join-Path $usr "mod_installed.txt")) | Where-Object { $_ -like "mod: *" } | Select-Object -First 1 } else { "" }
                if ($modLine -notmatch 'Master[ _]mod') {
                    Fail "The GT5 Sound mod needs the GT5 Master Mod first: install it with the launcher (Mods > GT5 Master Mod), then choose this zip again. Nothing was changed."
                }
                if (-not $parts.ContainsKey($g.Name)) { Fail "This mod doesn't fit the game that is installed here: the zip has no part for $($g.Name). Nothing was changed." }
                Check-ModFits $g $usr $modLine
                $need = 2.2 * $parts[$g.Name].Length + 200MB
                $drive = (Get-Item -LiteralPath $usr).PSDrive
                if ($drive -and $drive.Free -lt $need) { Fail ("Not enough free space on drive $($drive.Name): (the mod needs about {0:0.0} GB)." -f ($need / 1GB)) }
                $onList = Join-Path $usr "addon_installed.txt"
                $tmp = Join-Path $usr "mod_addons\unpacking.zip"
                New-Item -ItemType Directory -Force (Split-Path $tmp -Parent) | Out-Null
                try {
                    # K/4D is the list of the game's files, and the one file of the Master Mod this replaces: it has to be a
                    # list that names the installed Master Mod's files, so the Master Mod it was made over has to be this one.
                    if ($masters.ContainsKey($g.Name)) {
                        Say "== Checking the installed Master Mod" White
                        [IO.Compression.ZipFileExtensions]::ExtractToFile($masters[$g.Name], $tmp, $true)
                        $m = [IO.Compression.ZipFile]::OpenRead($tmp)
                        try {
                            $e = $m.GetEntry("PDIPFS/K/4D")
                            $ms = New-Object IO.MemoryStream
                            if ($e) { $s = $e.Open(); try { $s.CopyTo($ms) } finally { $s.Close() } }
                        } finally { $m.Dispose() }
                        $have = Join-Path $usr "PDIPFS_before_addon\K\4D"
                        if (-not ((Test-Path -LiteralPath $onList) -and (Test-Path -LiteralPath $have))) { $have = Join-Path $usr "PDIPFS\K\4D" }
                        if ($ms.Length -and -not ((Test-Path -LiteralPath $have) -and (Same ([IO.File]::ReadAllBytes($have)) $ms.ToArray()))) {
                            Fail "The GT5 Sound mod was made for another version of the Master Mod than the one installed here ($($modLine -replace '^mod: ', '')). Nothing was changed."
                        }
                    }
                    Say "== Taking the part for $($g.Name) out of the zip" White
                    [IO.Compression.ZipFileExtensions]::ExtractToFile($parts[$g.Name], $tmp, $true)
                    # An older version of it that is on: off first, so its own files don't stay behind.
                    if ((Test-Path -LiteralPath $onList) -and ([IO.File]::ReadAllLines($onList) -contains "addon: GT5_Sound_mod")) { $null = Remove-Addon $usr; Say "  took out the GT5 Sound mod that was installed first" }
                    $dir = Join-Path $usr "mod_addons\GT5_Sound_mod"
                    Remove-Item -LiteralPath $dir -Recurse -Force -ErrorAction SilentlyContinue
                    New-Item -ItemType Directory -Force $dir | Out-Null
                    Move-Item -LiteralPath $tmp -Destination (Join-Path $dir "files.zip") -Force
                    [IO.File]::WriteAllLines((Join-Path $dir "from.txt"), [string[]]@($modLine, "name: $name"))
                } finally { Remove-Item -LiteralPath $tmp -Force -ErrorAction SilentlyContinue }
                Say "== Turning it on" White
                $Addon = "GT5_Sound_mod"; $Zip = ""
            }
        } finally { $z.Dispose() }
    }
}

# ---- An add-on of the installed mod, on or off ----------------------------------------------------------------
if ($Addon) {
    if ($Addon -notmatch '^[A-Za-z0-9_.\-]+$' -or $Addon -like "PDIPFS*") { Fail "`"$Addon`" isn't an add-on name this knows." }
    $g = $games | Where-Object { Test-Path -LiteralPath (Join-Path $_.FullName "USRDIR\mod_installed.txt") } | Select-Object -First 1
    if (-not $g) {
        if ($Off) { Say "No game mod is installed here, so no add-on is on." White; exit 0 }
        Fail "No game mod is installed here. Install the mod first, then its add-on."
    }
    $usr = Join-Path $g.FullName "USRDIR"
    $modLine = [IO.File]::ReadAllLines((Join-Path $usr "mod_installed.txt")) | Where-Object { $_ -like "mod: *" } | Select-Object -First 1
    $onList = Join-Path $usr "addon_installed.txt"
    $onName = if (Test-Path -LiteralPath $onList) { ([IO.File]::ReadAllLines($onList) | Where-Object { $_ -like "addon: *" } | Select-Object -First 1) -replace '^addon: ', '' } else { "" }
    if ($Off) {
        if ($onName -ne $Addon) { Say "The add-on $Addon isn't on: nothing to change." White; exit 0 }
        $n = Remove-Addon $usr
        Say "Turned the add-on $Addon off: the mod's own files are back ($n files)." Green
        exit 0
    }
    if ((Read-List (Join-Path $usr "mod_installed.txt")).Unfinished) { Fail "The mod is only half installed: install it again, then its add-on." }
    if ($onName -eq $Addon -and -not (Half-On $usr)) { Say "The add-on $Addon is on already." Green; exit 0 }
    # (off always works: it only puts the mod's own files back)
    Check-ModFits $g $usr $modLine

    Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
    $kept = Join-Path $usr "mod_addons\$Addon"
    $from = Join-Path $kept "from.txt"
    if (-not ((Test-Path -LiteralPath $from) -and ([IO.File]::ReadAllLines($from) | Select-Object -First 1) -eq $modLine)) {
        # A mod installed before its add-ons were kept: they come from the mod's own zip, which has to be the one installed.
        if (-not $Zip) { Fail "The add-on's files aren't here. Installing the mod again keeps them." }
        $Zip = $Zip.Trim('"')
        if (-not (Test-Path -LiteralPath $Zip -PathType Leaf)) { Fail "Not found: $Zip" }
        if ("mod: " + [IO.Path]::GetFileNameWithoutExtension($Zip) -ne $modLine) { Fail "That zip isn't the mod that is installed ($($modLine -replace '^mod: ', '')): nothing was changed." }
        try { $z = [IO.Compression.ZipFile]::OpenRead((Resolve-Path -LiteralPath $Zip).Path) } catch { Fail "That file isn't a zip that can be read." }
        try {
            $parent = $null
            foreach ($e in @($z.Entries | Where-Object { $_.Name })) {
                $parts = $e.FullName.Replace('\', '/').Split('/')
                $i = [Array]::IndexOf($parts, "PDIPFS")
                if ($i -ge 0 -and $i -lt $parts.Length - 1 -and ($null -eq $parent -or $i -lt $parent.Count)) { $parent = @(if ($i -gt 0) { $parts[0..($i - 1)] }) }
            }
            if ($null -eq $parent) { Fail "That zip has no PDIPFS folder in it, so it isn't a mod this can install." }
            $pfx = if ($parent.Count) { ($parent -join "/") + "/" } else { "" }
            $all = Zip-Addons $z.Entries $pfx
            if (-not $all.ContainsKey($Addon)) { Fail "The mod's zip has no add-on named $Addon." }
            # The installed mod's files the add-on replaces must still be exactly the zip's.
            foreach ($rel in $all[$Addon].Keys) {
                $me = $z.GetEntry($pfx + "PDIPFS/" + $rel)
                if (-not $me) { continue }
                $have = Join-Path $usr ("PDIPFS\" + $rel.Replace('/', '\'))
                if (-not (Test-Path -LiteralPath $have)) { Fail "The installed mod's PDIPFS\$rel is missing: install the mod again, then its add-on." }
                $s = $me.Open(); $m = New-Object IO.MemoryStream
                try { $s.CopyTo($m) } finally { $s.Close() }
                if (-not (Same ([IO.File]::ReadAllBytes($have)) $m.ToArray())) { Fail "The installed mod's files aren't the ones in that zip: install the mod again, then its add-on." }
            }
            Keep-Addon $usr $Addon $all[$Addon] $modLine
        } finally { $z.Dispose() }
    }
    $src = Join-Path $kept "PDIPFS"
    $kz = Join-Path $kept "files.zip"
    $pack = $null
    $files = @{}                                    # rel -> its path, or its entry in files.zip
    if (Test-Path -LiteralPath $kz) {
        try { $pack = [IO.Compression.ZipFile]::OpenRead($kz) } catch { Fail "The add-on's files can't be read: install it again from its own zip. Nothing was changed." }
        foreach ($e in $pack.Entries) {
            $n = $e.FullName.Replace('\', '/')
            if ($e.Name -and $n.StartsWith("PDIPFS/")) { $files[$n.Substring(7)] = $e }
        }
    } else {
        Get-ChildItem -LiteralPath $src -Recurse -File -ErrorAction SilentlyContinue | ForEach-Object { $files[$_.FullName.Substring($src.Length + 1).Replace('\', '/')] = $_.FullName }
    }
    $rels = @($files.Keys)
    if (-not $rels) { Fail "The add-on's files aren't here. Installing the mod again keeps them." }
    foreach ($rel in $rels) {
        if ($rel -notmatch '^[A-Za-z0-9_.\-]+(/[A-Za-z0-9_.\-]+)*$' -or $rel.Contains("..")) { Fail "The add-on has a file name this won't write ($rel): nothing was changed." }
    }
    # Another add-on is on (or this one half): off first, so what gets kept below is the mod's own files.
    if ($onName) { $null = Remove-Addon $usr; Say "  turned the add-on $onName off first" }
    $pd = Join-Path $usr "PDIPFS"
    $keep = Join-Path $usr "PDIPFS_before_addon"
    $lines = New-Object Collections.Generic.List[string]
    $lines.Add("# Written by install_mod.ps1: the add-on that is on, and what it added (+) and replaced (*) in PDIPFS. -Addon <name> -Off reads this.")
    $lines.Add("addon: $Addon")
    $lines.Add("installed: " + (Get-Date).ToString("yyyy-MM-dd HH:mm"))
    $new = New-Object Collections.Generic.List[string]; $over = New-Object Collections.Generic.List[string]
    foreach ($rel in ($rels | Sort-Object)) {
        $dst = At $pd $rel
        if ([IO.File]::Exists($dst)) { Swap-File $dst (At $keep $rel) $usr; $lines.Add("* $rel"); $over.Add($rel) }
        else { $lines.Add("+ $rel"); $new.Add($rel) }
    }
    # The list before the first file, as for the mod: a copy cut short can still be taken off.
    $lines.Insert(3, "unfinished: on")
    Swap-File $lines $onList $usr
    try {
        Add-Files $pd $new $files $rels.Count
        foreach ($rel in @($over | Sort-Object { $_ -eq $toc })) { Swap-File $files[$rel] (At $pd $rel) $usr }      # the list of files last
        Mark-List $onList "" $usr
    } catch {
        $why = $_.Exception.Message
        $null = Remove-Addon $usr
        Fail "The add-on $Addon couldn't be turned on ($why). The mod's own files are back."
    }
    if ($pack) { $pack.Dispose() }
    Say "Turned the add-on $Addon on: $($new.Count) files added, $($over.Count) replaced (the mod's own kept in PDIPFS_before_addon)." Green
    exit 0
}

if (-not $Zip) { Fail "No mod given. Usage: install_mod.ps1 <mod.zip>   (or -Remove)" }
$Zip = $Zip.Trim('"')
if (-not (Test-Path -LiteralPath $Zip -PathType Leaf)) { Fail "Not found: $Zip" }
if (-not $games) { Fail "This install has no game update data yet (GT5\hdd0\game\<title ID>\USRDIR\PDIPFS). Install the game update the mod needs first: the launcher's Help page, Install a game update." }

Add-Type -AssemblyName System.IO.Compression, System.IO.Compression.FileSystem
try { $z = [IO.Compression.ZipFile]::OpenRead((Resolve-Path -LiteralPath $Zip).Path) } catch { Fail "That file isn't a zip that can be read." }
try {
    # The mod's files: every entry under the PDIPFS folder nearest the top of the zip.
    $files = @($z.Entries | Where-Object { $_.Name })      # folders have an empty Name
    $root = $null
    foreach ($e in $files) {
        $parts = $e.FullName.Replace('\', '/').Split('/')
        $i = [Array]::IndexOf($parts, "PDIPFS")
        if ($i -ge 0 -and $i -lt $parts.Length - 1 -and ($null -eq $root -or $i + 1 -lt $root.Count)) { $root = @($parts[0..$i]) }
    }
    if ($null -eq $root) { Fail "That zip has no PDIPFS folder in it, so it isn't a mod this can install." }
    $prefix = ($root -join "/") + "/"
    $origPrefix = $prefix.Substring(0, $prefix.Length - "PDIPFS/".Length) + "PDIPFS_ORIGINAL/"
    $mod = @{}; $orig = @{}
    foreach ($e in $files) {
        $n = $e.FullName.Replace('\', '/')
        foreach ($set in @(@($prefix, $mod), @($origPrefix, $orig))) {
            if (-not $n.StartsWith($set[0])) { continue }
            $rel = $n.Substring($set[0].Length)
            if ($rel -notmatch '^[A-Za-z0-9_.\-]+(/[A-Za-z0-9_.\-]+)*$' -or $rel.Contains("..")) { Fail "That zip has a file name this won't write ($n): nothing was changed." }
            $set[1][$rel] = $e
        }
    }
    function Bytes($entry) {
        $s = $entry.Open(); $m = New-Object IO.MemoryStream
        try { $s.CopyTo($m) } finally { $s.Close() }
        return $m.ToArray()
    }
    $modName = [IO.Path]::GetFileNameWithoutExtension($Zip)
    Say "Mod: $modName ($($mod.Count) files)" White

    # Which game it is for.
    # The zip's own name, where it says (the Master Mod's "GT5_2.11_Master_Mod_2.0.1_(EU-BCES00569).zip"): the game's
    # ID and the update it was made for.
    $nameId = if ($modName -match '([A-Z]{4}\d{5})') { $Matches[1] } else { "" }
    $nameVer = if ($modName -match '^GT5_(\d\.\d\d)_') { $Matches[1] } else { "" }
    $target = $null
    $changed = @()   # the game's own files (of the zip's originals) that a mod copied in by hand had changed already
    if ($orig.Count) {
        # The zip brings the game files it was made from: the game here must have exactly those. Where a mod
        # is installed already, the game's own copy of a file it replaced is the one in PDIPFS_before_mod.
        # A Master Mod copied in by hand (as its own guide says, before the launcher could install it) changed
        # them in place: this same version's copy of a file still shows the game is the right one; an older
        # version's doesn't, and then the zip's name has to say this game's ID and update.
        $weak = $null; $weakChanged = @()
        foreach ($g in $games) {
            $fits = $true; $other = $false; $chg = @(); $exact = 0
            foreach ($rel in $orig.Keys) {
                $have = Join-Path $g.FullName ("USRDIR\PDIPFS_before_mod\" + $rel.Replace('/', '\'))
                if (-not (Test-Path -LiteralPath $have)) { $have = Join-Path $g.FullName ("USRDIR\PDIPFS\" + $rel.Replace('/', '\')) }
                if (-not (Test-Path -LiteralPath $have)) { $fits = $false; break }
                $hb = [IO.File]::ReadAllBytes($have)
                if (Same $hb (Bytes $orig[$rel])) { $exact++; continue }
                $chg += $rel
                if (-not ($mod.ContainsKey($rel) -and (Same $hb (Bytes $mod[$rel])))) { $other = $true }
            }
            if (-not $fits) { continue }
            if (-not $other) { $target = $g; $changed = $chg; break }
            # An older version copied in by hand: the zip's name must say this game, and the game's update the one the
            # zip was made for. Update data copied in by hand can lack its PARAM.SFO (no version to read): then at least
            # one of the game's own files must still be exactly the zip's original (the same release's file).
            $gv = Game-Ver $g.FullName
            if (-not $weak -and $nameId -eq $g.Name -and (-not $nameVer -or $gv -eq $nameVer -or (-not $gv -and $exact -gt 0))) { $weak = $g; $weakChanged = $chg }
        }
        if (-not $target -and $weak) { $target = $weak; $changed = $weakChanged }
        if ($target -and $changed.Count) {
            Say "  the game's own $($changed -join ', ') had been changed already (a mod copied in by hand): replaced now, and the zip's originals kept for Remove" Yellow
        }
        if (-not $target) {
            $here = ($games | ForEach-Object { "$($_.Name) $(Game-Ver $_.FullName)".Trim() }) -join ", "
            Fail ("This mod doesn't fit the game that is installed here ($here). It needs the game update it was made for, and its zip for the same release of the game " +
                  "(the Master Mod: update 2.11 exactly, and the zip named for your game's ID). Nothing was changed.")
        }
    } elseif ($games.Count -eq 1) {
        $target = $games[0]
        Say "  note: this zip doesn't bring the game's original files, so it couldn't be checked that it fits this game version" Yellow
    } else {
        Fail "More than one game is installed here ($(($games | ForEach-Object Name) -join ', ')) and this zip doesn't say which it is for. Nothing was changed."
    }

    $usr = Join-Path $target.FullName "USRDIR"
    $pd = Join-Path $usr "PDIPFS"
    $keep = Join-Path $usr "PDIPFS_before_mod"
    $tv = Game-Ver $target.FullName
    Say "Game: $($target.Name) $(if ($tv) { $tv } else { '(an update whose version can''t be read: no PARAM.SFO)' })" White
    # A zip named for another update than the game's (the Master Mod's for 2.11, the game at 2.17): its originals can
    # still match, from PDIPFS_before_mod of a mod that was on before a game update went over it (#170).
    if ($nameVer -and $tv -and $tv -ne $nameVer) {
        Fail ("This mod doesn't fit the game that is installed here ($($target.Name) $tv): it was made for update $nameVer. " +
              "Set the game to $nameVer first (Help > Game version and DLC; remove the mod that is installed before that). Nothing was changed.")
    }
    Keep-Save "before installing $modName"
    # A mod already in this game is taken out first, so what gets kept below is the game's own files.
    if (Test-Path -LiteralPath (Join-Path $usr "mod_installed.txt")) {
        $n = Remove-Mod $usr
        Say "  took out the mod that was installed first ($n files)"
    }
    $lines = New-Object Collections.Generic.List[string]
    $lines.Add("# Written by install_mod.ps1: what the mod added (+) and replaced (*) in PDIPFS. -Remove reads this.")
    $lines.Add("mod: $modName")
    # The game update it went on (Check-ModFits reads it before an add-on goes on).
    if ($tv) { $lines.Add("game: $tv") }
    $lines.Add("installed: " + (Get-Date).ToString("yyyy-MM-dd HH:mm"))
    $lines.Add("unfinished: on")
    $list = Join-Path $usr "mod_installed.txt"
    $new = New-Object Collections.Generic.List[string]; $over = New-Object Collections.Generic.List[string]
    # Over a mod copied in by hand, the files it brought aren't the game's: the zip's originals are the game's own
    # files it replaces (the Master Mod's guide reverts with exactly those), everything else of the mod's is new.
    $byHand = $changed.Count -gt 0
    foreach ($rel in ($mod.Keys | Sort-Object)) {
        $dst = At $pd $rel
        if ($orig.ContainsKey($rel)) { Swap-File $orig[$rel] (At $keep $rel) $usr }
        elseif ([IO.File]::Exists($dst) -and -not $byHand) { Swap-File $dst (At $keep $rel) $usr }
        else { $lines.Add("+ $rel"); $new.Add($rel); continue }
        $lines.Add("* $rel"); $over.Add($rel)
    }
    # The game's own files a mod copied in by hand had changed and this one leaves alone: they stay as they are, but
    # their originals are kept, so Remove puts the game back exactly.
    $replaced = $over.Count
    foreach ($rel in $changed) {
        if ($mod.ContainsKey($rel)) { continue }
        Swap-File $orig[$rel] (At $keep $rel) $usr
        $lines.Add("* $rel"); $replaced++
    }
    # The list before the first file: a copy that is cut short can still be taken out.
    Swap-File $lines $list $usr
    try {
        # The zip's add-ons (the Master Mod's Debug_Cam_Addon), kept for -Addon; none is put on here.
        $all = Zip-Addons $z.Entries $prefix.Substring(0, $prefix.Length - "PDIPFS/".Length)
        foreach ($a in $all.Keys) {
            Keep-Addon $usr $a $all[$a] "mod: $modName"
            Say "  kept its add-on $a ($($all[$a].Count) files): off until it is turned on"
        }
        Add-Files $pd $new $mod $mod.Count
        foreach ($rel in @($over | Sort-Object { $_ -eq $toc })) { Swap-File $mod[$rel] (At $pd $rel) $usr }        # the list of files last
        Mark-List $list "" $usr
    } catch {
        $why = $_.Exception.Message
        $null = Remove-Mod $usr
        Fail "The mod couldn't be installed ($why). The game's own files are back."
    }
    Say "Installed the mod: $($new.Count) files added, $replaced replaced (kept in PDIPFS_before_mod)." Green
    Say "The first start after this can take a while: the game rebuilds its lists."
    Say "To take it out again: install_mod.ps1 -Remove (the launcher's Help page has it too)."
} finally { $z.Dispose() }
exit 0
