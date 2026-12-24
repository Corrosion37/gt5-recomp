# A change of the game's version that can always be taken back. The game is built on this PC for one version of the
# game, so a version that can't be built used to leave an executable and data no build fits: the version that worked
# a minute before was gone too (12 Dec 2026, #144). From the first file a change touches until the game is built for
# the new version, what it replaces is kept, and there is a note in .gt5\version-change.txt. A build that fails or is
# cancelled, or a PC that goes off half way, then costs nothing: the version before comes back as it was.
#
#   version_change.ps1 -Begin     before the first file is touched (install_pkg.ps1, game_version.ps1)
#   version_change.ps1 -SetAside  the installed update's data aside as a whole (a change that starts from scratch)
#   version_change.ps1 -Ready     the new version is in place and only has to be built
#   version_change.ps1 -Keep      right before the game's code is converted: the code and the game built so far aside
#   version_change.ps1 -Commit    the game is built: what was kept goes
#   version_change.ps1 -Back      everything as it was before -Begin
#   version_change.ps1 -Settle    a change that was cut short: gone back, or left alone when it only has to be built
#   version_change.ps1 -Show      what the note says
#
# Where things are kept (renamed on the same drive, so it takes no time and no room; only EBOOT.elf, 25 MB, and the
# small converter lists are copies):
#   GT5\hdd0\version-change   files\ + undo.txt: what the update packages replaced and added (ps3_unlock.py --undo)
#                             whole\<title ID>: the update data as a whole (-SetAside)
#   .gt5\version-change       EBOOT.elf, gt5.exe, gt5.pdb, generated, spu, gen (GT5\src\gen), analysis
# The compiled objects are not kept (they are 2 GB): after going back, the ones made during the change are deleted, so
# the next update's build compiles those files again.
#
# -Back can be stopped anywhere and run again: each thing is one rename, and what is already back is skipped. Saves are
# never touched (they are in GT5\gamedata). A mod that was in the game before the change comes back with it; one put in
# during it (the Master Mod's button) is taken out first by install_mod.ps1 -Remove.
#
# -Back ends with a line for the launcher:  GT5_VERSION_BACK from=1.00 to=2.05 mod=0 rebuild=0
# (mod=1: a mod was taken out again; rebuild=1: there was no built game before either, so it has to be built now).
# Exit codes: 0 done (or nothing to do), 2 not done, 3 -Settle: waits for its build, 4 another window is at it.
param([switch]$Begin, [switch]$SetAside, [switch]$Ready, [switch]$Keep, [switch]$Commit, [switch]$Back, [switch]$Settle,
      [switch]$Show, [string]$Gt5 = "", [string]$Title = "", [int]$Owner = 0)
$ErrorActionPreference = "Continue"
if (-not $Gt5) { $Gt5 = Split-Path $PSScriptRoot -Parent }
$Gt5 = $Gt5.TrimEnd('\')
$base = Split-Path $Gt5 -Parent
$mark = Join-Path $base ".gt5\version-change.txt"
$code = Join-Path $base ".gt5\version-change"
$data = Join-Path $Gt5 "hdd0\version-change"
$games = Join-Path $Gt5 "hdd0\game"
$elf = Join-Path $Gt5 "input\EBOOT.elf"
$build = Join-Path $Gt5 "build"
# The converted code: its folder in GT5, its name in .gt5\version-change.
$parts = @(@("generated", "generated"), @("spu", "spu"), @("src\gen", "gen"))

function Say([string]$s, [string]$c = "Gray") { Write-Host $s -ForegroundColor $c }

# ---- The note ----------------------------------------------------------------------------------------------------
# "key value" lines, the last one "end". Written beside itself first and flushed, so there is always a whole one.
function Read-Note {
    $seen = $false
    foreach ($f in @($mark, "$mark.new")) {
        if (-not (Test-Path -LiteralPath $f)) { continue }
        if ($f -eq $mark) { $seen = $true }
        $h = @{}
        try { $lines = [IO.File]::ReadAllLines($f) } catch { continue }
        foreach ($l in $lines) { if ($l -match '^([a-z]+)(?: (.*))?$') { $h[$Matches[1]] = "$($Matches[2])".Trim() } }
        if ($h.ContainsKey("end")) { return $h }
    }
    # A note that can't be read (the PC went off as it was written): what was kept still says what was before.
    if ($seen) { return @{ stage = "install" } }
    return $null
}
function Write-Note([hashtable]$h) {
    New-Item -ItemType Directory -Force (Split-Path $mark -Parent) | Out-Null
    $lines = foreach ($k in @("stage", "title", "from", "to", "mod", "elf", "exe", "kept", "lost", "since", "tries", "owner")) { if ("$($h[$k])" -ne "") { "$k $($h[$k])" } }
    $b = [Text.Encoding]::ASCII.GetBytes((@($lines) + "end" -join "`r`n") + "`r`n")
    $fs = New-Object IO.FileStream("$mark.new", [IO.FileMode]::Create)
    try { $fs.Write($b, 0, $b.Length); $fs.Flush($true) } finally { $fs.Close() }
    if (Test-Path -LiteralPath $mark) {
        try { [IO.File]::Replace("$mark.new", $mark, [NullString]::Value); return } catch { }
        [IO.File]::Delete($mark)
    }
    [IO.File]::Move("$mark.new", $mark)
}
function Get-OwnerText([int]$id) {
    if ($id -le 0) { return "" }
    try { return "$id $((Get-Process -Id $id -ErrorAction Stop).StartTime.ToUniversalTime().Ticks)" } catch { return "" }
}
# Another window (setup.bat by hand, say) is working on this change right now.
function Test-OtherAtIt([hashtable]$h) {
    $o = "$($h.owner)"
    if (-not $o) { return $false }
    $id = [int]($o.Split(" ")[0])
    return $id -ne $Owner -and (Get-OwnerText $id) -eq $o
}

# ---- Files ---------------------------------------------------------------------------------------------------------
# A program that was just ended (the compiler, after Cancel) can hold a file for a moment: tried for a while.
function Move-Path([string]$from, [string]$to, [int]$tries = 20) {
    $dir = Split-Path $to -Parent
    if (-not [IO.Directory]::Exists($dir)) { [void][IO.Directory]::CreateDirectory($dir) }
    for ($i = 1; ; $i++) {
        try {
            if ([IO.Directory]::Exists($from)) { [IO.Directory]::Move($from, $to) } else { [IO.File]::Move($from, $to) }
            return $true
        } catch {
            $script:why = $_.Exception.InnerException.Message
            if ($i -ge $tries) { return $false }
            Start-Sleep -Milliseconds 500
        }
    }
}
function Test-Path2([string]$p) { return [IO.File]::Exists($p) -or [IO.Directory]::Exists($p) }
function Clear-ReadOnly([string]$dir) {
    foreach ($f in [IO.Directory]::GetFiles($dir)) { try { [IO.File]::SetAttributes($f, [IO.FileAttributes]::Normal) } catch { } }
    foreach ($d in [IO.Directory]::GetDirectories($dir)) {
        if (([IO.File]::GetAttributes($d) -band [IO.FileAttributes]::ReparsePoint) -eq 0) { Clear-ReadOnly $d }
    }
}
# A folder with everything in it. .NET's Delete takes a link inside it (a folder moved to another drive) as a link.
function Remove-Tree([string]$p) {
    for ($i = 1; $i -le 5 -and (Test-Path2 $p); $i++) {
        try { if ([IO.File]::Exists($p)) { [IO.File]::Delete($p) } else { [IO.Directory]::Delete($p, $true) }; return $true }
        catch {
            try { Clear-ReadOnly $p } catch { }
            if ($i -gt 1) { Start-Sleep -Milliseconds 500 }
        }
    }
    return -not (Test-Path2 $p)
}
function Remove-OneFile([string]$p) {
    if (-not [IO.File]::Exists($p)) { return }
    try { [IO.File]::Delete($p) } catch { try { [IO.File]::SetAttributes($p, [IO.FileAttributes]::Normal); [IO.File]::Delete($p) } catch { } }
}

# ---- The game ------------------------------------------------------------------------------------------------------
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
$discSha = @("1535B865EC7DD58E7704B378B8621532ECF844E1", "40126D2D14B0A95B9601BB11E3A6E778186067AC", "49A3662D4B541BB4E0C2E72D2602F89FEB710E71")
# The version as people write it: 1.00 ... 2.17, or 2.xx for an update whose data came without its PARAM.SFO.
function Get-GameVersion([string]$id) {
    $s = if ($id) { Read-Sfo (Join-Path $games "$id\PARAM.SFO") } else { $null }
    if ($s -and $s["APP_VER"]) { return ([string]$s["APP_VER"]).Trim() -replace '^0', '' }
    if ((Test-Path -LiteralPath $elf) -and $discSha -notcontains (Get-FileHash -LiteralPath $elf -Algorithm SHA1).Hash) { return "2.xx" }
    return "1.00"
}
function Get-Title {
    $s = Read-Sfo (Join-Path $Gt5 "vfs\PS3_GAME\PARAM.SFO")
    if ($s -and $s["TITLE_ID"]) { return ([string]$s["TITLE_ID"]).Trim() }
    foreach ($d in @(Get-ChildItem -LiteralPath $games -Directory -ErrorAction SilentlyContinue)) { if ($d.Name -match '^[A-Z]{4}\d{5}$') { return $d.Name } }
    return ""
}
function Get-Mods { return @(Get-ChildItem -LiteralPath $games -Directory -ErrorAction SilentlyContinue | Where-Object { Test-Path -LiteralPath (Join-Path $_.FullName "USRDIR\mod_installed.txt") }) }

# The kept things and the note go. What can't go now (a file in use) goes with the next change, or when the launcher starts.
function Remove-Kept([hashtable]$h) {
    $a = Remove-Tree $data; $b = Remove-Tree $code
    if ($a -and $b) { Remove-OneFile "$mark.new"; Remove-OneFile $mark; return }
    $h.stage = "done"; $h.owner = ""
    Write-Note $h
}

# ---- Back ----------------------------------------------------------------------------------------------------------
# What the packages replaced goes back over the game's data, what they added goes (ps3_unlock.py's undo.txt).
function Undo-Packages {
    $ok = $true
    $files = Join-Path $data "files"
    if ([IO.Directory]::Exists($files)) {
        foreach ($f in [IO.Directory]::GetFiles($files, "*", [IO.SearchOption]::AllDirectories)) {
            $rel = $f.Substring($files.Length + 1)
            if ($rel.EndsWith(".part")) { continue }       # a copy that was cut short: the file itself never moved
            $dst = Join-Path $games $rel
            Remove-OneFile $dst
            if (-not (Move-Path $f $dst 8)) { $ok = $false; Say "  $rel couldn't be put back ($($script:why))" Yellow; break }
        }
    }
    $list = Join-Path $data "undo.txt"
    if ([IO.File]::Exists($list)) {
        $dirs = New-Object Collections.Generic.List[string]
        foreach ($l in [IO.File]::ReadAllLines($list)) {
            $kind, $rel = $l.Split("`t", 2)
            if (-not $rel -or $rel.Contains("..") -or [IO.Path]::IsPathRooted($rel)) { continue }
            $p = Join-Path $games $rel.Replace('/', '\')
            if ($kind -eq "dir") { $dirs.Add($p); continue }
            Remove-OneFile "$p.pkgpart"
            if ($kind -eq "new") { Remove-OneFile $p; if ([IO.File]::Exists($p)) { $ok = $false; Say "  $rel couldn't be removed" Yellow } }
        }
        # The folders they added, when nothing but empty folders is left in them (a mod's, taken out half way, say).
        for ($i = $dirs.Count - 1; $i -ge 0; $i--) {
            if (-not [IO.Directory]::Exists($dirs[$i])) { continue }
            foreach ($d in @([IO.Directory]::GetDirectories($dirs[$i], "*", [IO.SearchOption]::AllDirectories) | Sort-Object Length -Descending) + $dirs[$i]) {
                try { [IO.Directory]::Delete($d, $false) } catch { }
            }
        }
    }
    return $ok
}

# The objects compiled from the other version's code look newer than the code that is back, so the next build would
# take them for its own: everything the build folder's subfolders got since the code was put aside goes.
function Remove-NewObjects([long]$since) {
    if ($since -le 0 -or -not [IO.Directory]::Exists($build)) { return }
    $from = (New-Object DateTime($since, [DateTimeKind]::Utc)).AddSeconds(-3)    # exFAT keeps times to 2 seconds
    $n = 0
    foreach ($sub in [IO.Directory]::GetDirectories($build)) {
        foreach ($f in [IO.Directory]::GetFiles($sub, "*", [IO.SearchOption]::AllDirectories)) {
            if ($f -match '\.(obj|lib|c|cpp|h|inc|stamp|res)$' -and [IO.File]::GetLastWriteTimeUtc($f) -ge $from) { Remove-OneFile $f; $n++ }
        }
    }
    if ($n) { Say "  $n file(s) of the unfinished build removed" }
}

function Invoke-Back([hashtable]$h) {
    Say "== Putting the game back as it was" White
    $h.stage = "back"; $h.owner = Get-OwnerText $PID
    Write-Note $h
    $ok = $true; $modOut = 0
    # A mod that came with this change first: its list says what it did to files that were there before. Where the whole
    # folder was set aside, the new one goes altogether.
    $whole = Join-Path $data "whole"
    $aside = @(if ([IO.Directory]::Exists($whole)) { [IO.Directory]::GetDirectories($whole) })
    if ("$($h.mod)" -eq "0" -and @(Get-Mods).Count) {
        $modOut = 1
        if (-not $aside.Count) {
            & powershell -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot "install_mod.ps1") -Remove -Gt5 $Gt5 | Out-Host
            # Cut short once, right before its last step: every file is back already and only the list is left.
            foreach ($g in @(Get-Mods)) {
                $usr = Join-Path $g.FullName "USRDIR"
                if (-not (Test-Path -LiteralPath (Join-Path $usr "PDIPFS_before_mod"))) { Remove-OneFile (Join-Path $usr "mod_installed.txt") }
            }
            # One of its files is in use: nothing else is touched yet, and the next try goes on from here (not for ever).
            $h.tries = 1 + [int]"0$($h.tries)"
            if (@(Get-Mods).Count -and $h.tries -le 3) {
                $h.owner = ""; Write-Note $h
                Say "The game isn't back as it was yet: a file is in use. Run this again (the launcher does it when it starts)." Yellow
                exit 2
            }
        }
    }
    if ("$($h.mod)" -eq "0" -and -not $aside.Count) {
        # (a mod's copy cut short before its list was written leaves only these, with nothing of the game changed)
        foreach ($g in @(Get-ChildItem -LiteralPath $games -Directory -ErrorAction SilentlyContinue)) {
            if (Test-Path -LiteralPath (Join-Path $g.FullName "USRDIR\mod_installed.txt")) { continue }
            foreach ($d in "PDIPFS_before_mod", "mod_addons") { [void](Remove-Tree (Join-Path $g.FullName "USRDIR\$d")) }
        }
    }
    foreach ($d in $aside) {
        $live = Join-Path $games (Split-Path $d -Leaf)
        if ([IO.Directory]::Exists($live) -and -not (Move-Path $live (Join-Path $data ("gone-" + [guid]::NewGuid().ToString("N"))))) {
            $ok = $false; Say "  GT5\hdd0\game\$(Split-Path $d -Leaf) is in use ($($script:why))" Yellow; continue
        }
        if (-not (Move-Path $d $live)) { $ok = $false; Say "  the game's update data couldn't be put back ($($script:why))" Yellow }
    }
    if (-not (Undo-Packages)) { $ok = $false }

    # The executable, the converted code and the built game.
    $k = Join-Path $code "EBOOT.elf"
    if ([IO.File]::Exists($k)) {
        Remove-OneFile $elf
        if (-not (Move-Path $k $elf)) { $ok = $false; Say "  GT5\input\EBOOT.elf couldn't be put back ($($script:why))" Yellow }
    } elseif ("$($h.elf)" -eq "0") { Remove-OneFile $elf }       # there was none before: setup unlocks the disc's
    foreach ($n in "gt5.exe", "gt5.pdb") {
        $k = Join-Path $code $n
        if (-not [IO.File]::Exists($k)) { continue }
        $live = Join-Path $build $n
        Remove-OneFile $live
        if (-not (Move-Path $k $live)) { if ($n -eq "gt5.exe") { $ok = $false }; Say "  GT5\build\$n couldn't be put back ($($script:why))" Yellow }
    }
    $lost = "$($h.lost)"
    foreach ($p in @($parts) + , @("analysis", "analysis")) {
        $k = Join-Path $code $p[1]; $live = Join-Path $Gt5 $p[0]
        if (-not [IO.Directory]::Exists($k)) { continue }
        # Without it the game still plays; the next update then converts the code again.
        if ([IO.Directory]::Exists($live) -and -not (Move-Path $live (Join-Path $code ("gone-" + [guid]::NewGuid().ToString("N"))))) { $lost += " $($p[0])"; continue }
        if (-not (Move-Path $k $live)) { $lost += " $($p[0])" }
    }
    if ($lost.Trim()) { Remove-OneFile (Join-Path $Gt5 "analysis\lift_stamp.txt") }
    $since = [long]0; [void][long]::TryParse("$($h.since)", [ref]$since)
    Remove-NewObjects $since
    if (-not $ok) {
        $h.lost = $lost.Trim(); $h.owner = ""; Write-Note $h
        Say "The game isn't back as it was yet: a file is in use. Run this again (the launcher does it when it starts)." Yellow
        exit 2
    }
    Remove-Kept $h
    $from = if ($h.from) { $h.from } else { Get-GameVersion (Get-Title) }
    $rebuild = [int](-not [IO.File]::Exists((Join-Path $build "gt5.exe")))
    Say "The game is at version $from again, as it was before." Green
    if ($rebuild) { Say "It isn't built for that version yet: run setup.bat (or setup.ps1) once." }
    Write-Host "GT5_VERSION_BACK from=$from to=$(if ($h.to) { $h.to } else { '2.xx' }) mod=$modOut rebuild=$rebuild"
}

# ---- Done ----------------------------------------------------------------------------------------------------------
function Invoke-Commit([hashtable]$h) {
    $h.stage = "done"; $h.owner = Get-OwnerText $PID
    Write-Note $h
    # The update data was set aside as a whole: the player's own pictures, tracks and replays in it come along.
    $whole = Join-Path $data "whole"; $all = $true
    foreach ($d in @(if ([IO.Directory]::Exists($whole)) { [IO.Directory]::GetDirectories($whole) })) {
        foreach ($n in "photo", "course", "replay", "mygame", "vou") {
            $own = Join-Path $d "USRDIR\$n"
            if (-not [IO.Directory]::Exists($own)) { continue }
            $to = Join-Path $games "$(Split-Path $d -Leaf)\USRDIR\$n"
            foreach ($f in [IO.Directory]::GetFiles($own, "*", [IO.SearchOption]::AllDirectories)) {
                $dst = Join-Path $to $f.Substring($own.Length + 1)
                if (-not [IO.File]::Exists($dst) -and -not (Move-Path $f $dst 6)) { $all = $false }
            }
        }
    }
    if (-not $all) { $h.owner = ""; Write-Note $h; return }      # one is in use: the next start of the launcher does the rest
    Remove-Kept $h
}

# ---------------------------------------------------------------------------------------------------------------------
$note = Read-Note
if ($Show) {
    if (-not $note) { Write-Output "stage=none"; exit 0 }
    foreach ($k in "stage", "title", "from", "to", "mod", "elf", "exe", "kept", "lost") { Write-Output "$k=$($note[$k])" }
    Write-Output "busy=$([int](Test-OtherAtIt $note))"
    exit 0
}
if ($note -and (Test-OtherAtIt $note)) { Say "The game's version is being changed in another window." Yellow; exit 4 }

# The save as it is now, a zip in GT5\save_backups, before the version changes (as install_mod.ps1 makes one before a mod):
# going to an older version starts from scratch, and an older game may not read what the newer one wrote. The newest 10 of
# these stay. When it can't be made, the version isn't changed either. (install_mod.ps1 has the same.)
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

if ($Begin) {
    if ($note -and $note.stage -eq "build") {
        # The change before this one was never built: this one goes on top of it, and back still means the version that was built.
        $note.stage = "install"; $note.owner = Get-OwnerText $Owner
        Write-Note $note
        exit 0
    }
    if ($note) { if ($note.stage -eq "done") { Invoke-Commit $note } else { Invoke-Back $note } }
    if (-not (Remove-Tree $data) -or -not (Remove-Tree $code)) { Say "A file in GT5\hdd0\version-change or .gt5\version-change is in use: nothing was changed." Yellow; exit 2 }
    $kept = Backup-Save "before changing the game's version"
    if (-not $kept.ok) { Say "The save couldn't be backed up first ($($kept.text)): nothing was changed." Yellow; exit 2 }
    if ($kept.text) { Say "  $($kept.text)" }
    $id = if ($Title) { $Title } else { Get-Title }
    $h = @{ stage = "install"; title = $id; from = (Get-GameVersion $id); mod = [int](@(Get-Mods).Count -gt 0)
            elf = [int][IO.File]::Exists($elf); exe = [int][IO.File]::Exists((Join-Path $build "gt5.exe")); owner = (Get-OwnerText $Owner) }
    try {
        [void][IO.Directory]::CreateDirectory($code)
        if ($h.elf) {
            [IO.File]::Copy($elf, (Join-Path $code "EBOOT.part"), $true)
            [IO.File]::Move((Join-Path $code "EBOOT.part"), (Join-Path $code "EBOOT.elf"))
        }
        Write-Note $h
    } catch { Say "The game's version can't be kept for going back ($($_.Exception.Message)): nothing was changed." Yellow; exit 2 }
    exit 0
}

if (-not $note) { exit 0 }

if ($SetAside) {
    $live = Join-Path $games $Title
    if (-not $Title -or -not [IO.Directory]::Exists($live)) { exit 0 }
    if (Move-Path $live (Join-Path $data "whole\$Title") 6) { exit 0 }
    Say "Couldn't move GT5\hdd0\game\$Title aside ($($script:why)). Is the game running?" Yellow
    exit 2
}

if ($Ready) {
    $note.stage = "build"; $note.to = Get-GameVersion $note.title; $note.owner = ""
    Write-Note $note
    exit 0
}

if ($Keep) {
    if ($note.stage -ne "build" -or $note.kept -eq "1") { exit 0 }
    if (-not $note.since) { $note.since = [DateTime]::UtcNow.Ticks }
    $note.owner = Get-OwnerText $Owner
    Write-Note $note
    $lost = @()
    foreach ($p in $parts) {
        $live = Join-Path $Gt5 $p[0]; $k = Join-Path $code $p[1]
        if ([IO.Directory]::Exists($k) -or -not [IO.Directory]::Exists($live)) { continue }
        if (-not (Move-Path $live $k 6)) { $lost += $p[0]; Say "  GT5\$($p[0]) couldn't be kept ($($script:why))" }
    }
    # The converter's lists are small, and the next conversion starts from them: a copy.
    $live = Join-Path $Gt5 "analysis"; $k = Join-Path $code "analysis"
    if ([IO.Directory]::Exists($live) -and -not [IO.Directory]::Exists($k)) {
        [void](Remove-Tree "$k.part")
        try { Copy-Item -LiteralPath $live -Destination "$k.part" -Recurse -Force -ErrorAction Stop; [IO.Directory]::Move("$k.part", $k) }
        catch { $lost += "analysis"; Say "  GT5\analysis couldn't be kept ($($_.Exception.Message))" }
    }
    foreach ($n in "gt5.pdb", "gt5.exe") {
        $live = Join-Path $build $n; $k = Join-Path $code $n
        if ([IO.File]::Exists($k) -or -not [IO.File]::Exists($live)) { continue }
        if (Move-Path $live $k 6) { continue }
        if ($n -ne "gt5.exe") { continue }
        try { [IO.File]::Copy($live, "$k.part", $true); [IO.File]::Move("$k.part", $k) }
        catch { Say "GT5\build\gt5.exe couldn't be kept for going back ($($_.Exception.Message)). Is the game running?" Yellow; exit 2 }
    }
    $note.kept = "1"; $note.lost = ($lost -join " ")
    Write-Note $note
    exit 0
}

if ($Commit) {
    # (DLC installed while an update from before it still waits for its build: that one still can go back)
    if ($note.stage -eq "install" -and $note.to) { $note.stage = "build"; $note.owner = ""; Write-Note $note; exit 0 }
    Invoke-Commit $note
    exit 0
}
if ($Back) { if ($note.stage -eq "done") { Invoke-Commit $note } else { Invoke-Back $note }; exit 0 }
if ($Settle) {
    if ($note.stage -eq "build") {
        if ($Owner) { $note.owner = Get-OwnerText $Owner; Write-Note $note }
        exit 3
    }
    if ($note.stage -eq "done") { Invoke-Commit $note }
    else { Say "A change of the game's version was cut short."; Invoke-Back $note }
    exit 0
}
Say "version_change.ps1: -Begin, -SetAside, -Ready, -Keep, -Commit, -Back, -Settle or -Show" Yellow
exit 2
