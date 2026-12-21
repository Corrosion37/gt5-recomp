# The GT5 Master Mod (by Nenkai and ddm, https://gt5mm.gt-mod.site/) in one step. The launcher's Help > Master Mod
# runs it; by hand:
#   powershell -ExecutionPolicy Bypass -File GT5\scripts\master_mod.ps1 -Get      the newest version, downloaded and installed
#   powershell -ExecutionPolicy Bypass -File GT5\scripts\master_mod.ps1 -Show     what's installed, and the newest version
#   powershell -ExecutionPolicy Bypass -File GT5\scripts\master_mod.ps1 -Remove   the game's own files back
#
# The mod needs the game at update 2.11 exactly (the launcher changes it first, with game_version.ps1 -To 2.11).
# -Get reads the mod's own download page for the zip made for this game's ID (Europe BCES00569, North America
# BCUS98114, Asia BCAS20108, Japan BCJS30001), downloads it into <install>\downloads\mods (kept, so a second try
# doesn't fetch it again) and installs it with install_mod.ps1, which checks it against the game before anything
# is changed. A Master Mod already in the game is replaced, whether it was installed this way or copied in by hand
# (the mod's own guide: a new version goes over the old one). Saves aren't touched.
# Exit codes: 0 done, 2 not done.
param([switch]$Show, [switch]$Get, [switch]$Remove, [string]$Gt5 = "", [string]$Page = "https://gt5mm.gt-mod.site/downloads.html")
$ErrorActionPreference = "Continue"
if (-not $Gt5) { $Gt5 = Split-Path $PSScriptRoot -Parent }
$base = Split-Path $Gt5 -Parent
$cache = Join-Path $base "downloads\mods"
try { [Net.ServicePointManager]::SecurityProtocol = [Net.ServicePointManager]::SecurityProtocol -bor [Net.SecurityProtocolType]::Tls12 } catch { }

function Say([string]$s, [string]$c = "Gray") { Write-Host $s -ForegroundColor $c }
function Fail([string]$s) { Say $s Yellow; exit 2 }

if ($Remove) {
    & powershell.exe -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot "install_mod.ps1") -Remove -Gt5 $Gt5
    exit $LASTEXITCODE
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

# ---- The game: its ID and the update it is at --------------------------------------------------------------------
$known = @("BCES00569", "BCUS98114", "BCAS20108", "BCJS30001")
$sfo = Read-Sfo (Join-Path $Gt5 "vfs\PS3_GAME\PARAM.SFO")
$title = if ($sfo -and $sfo["TITLE_ID"]) { ([string]$sfo["TITLE_ID"]).Trim() } else { "" }
if (-not $title -or $known -notcontains $title) {
    foreach ($gd in @(Get-ChildItem (Join-Path $Gt5 "hdd0\game") -Directory -ErrorAction SilentlyContinue)) {
        if ($known -contains $gd.Name) { $title = $gd.Name; break }
    }
}
$gameDir = Join-Path $Gt5 "hdd0\game\$title"
$usr = Join-Path $gameDir "USRDIR"
$ver = "1.00"
$s = Read-Sfo (Join-Path $gameDir "PARAM.SFO")
if ($s -and $s["APP_VER"]) { $ver = ([string]$s["APP_VER"]).Trim().TrimStart("0") }
elseif ((Test-Path -LiteralPath (Join-Path $gameDir "USRDIR\PDIPFS")) -and (Test-Path -LiteralPath (Join-Path $Gt5 "input\EBOOT.elf"))) {
    # Update data copied in by hand (from a PS3 or RPCS3) often comes without its PARAM.SFO: an update's executable
    # (not one of the discs') says the game is updated, though not to which version (""). install_mod.ps1's check of
    # the game's own files then decides whether the mod fits.
    $discSha = @("1535B865EC7DD58E7704B378B8621532ECF844E1", "40126D2D14B0A95B9601BB11E3A6E778186067AC", "49A3662D4B541BB4E0C2E72D2602F89FEB710E71")
    if ($discSha -notcontains (Get-FileHash -LiteralPath (Join-Path $Gt5 "input\EBOOT.elf") -Algorithm SHA1).Hash) { $ver = "" }
}
# What is installed: install_mod.ps1's list names the zip ("mod: GT5_2.11_Master_Mod_2.0.0_(EU-BCES00569)").
$modName = ""
$list = Join-Path $usr "mod_installed.txt"
if (Test-Path -LiteralPath $list) {
    $l = [IO.File]::ReadAllLines($list) | Where-Object { $_ -like "mod: *" } | Select-Object -First 1
    if ($l) { $modName = $l.Substring(5).Trim() }
}
$mmVer = if ($modName -match 'Master_Mod_([0-9][0-9A-Za-z.]*)') { $Matches[1] } else { "" }

# ---- The newest version on the mod's own download page: the link for this game's ID ------------------------------
function Find-Newest {
    try {
        $req = [Net.HttpWebRequest]::Create($Page)
        $req.UserAgent = "gt5-pc-master-mod"; $req.Timeout = 20000; $req.ReadWriteTimeout = 20000
        $resp = $req.GetResponse()
        try { $html = (New-Object IO.StreamReader($resp.GetResponseStream())).ReadToEnd() } finally { $resp.Close() }
    } catch { return $null }
    $rx = 'href\s*=\s*["'']([^"'']*?Master_Mod_([0-9][0-9A-Za-z.]*)_(?:\(|%28)[A-Za-z]+-' + $title + '(?:\)|%29)\.zip)["'']'
    $m = [regex]::Match($html, $rx)
    if (-not $m.Success) { return $null }
    $url = [Uri]::new([Uri]$Page, [Net.WebUtility]::HtmlDecode($m.Groups[1].Value)).AbsoluteUri
    $file = [Uri]::UnescapeDataString([IO.Path]::GetFileName(([Uri]$url).AbsolutePath))
    if ($file -notmatch '^[A-Za-z0-9_.()\-]+\.zip$') { return $null }
    return [pscustomobject]@{ Url = $url; Ver = $m.Groups[2].Value; File = $file }
}

if ($Show) {
    Write-Output "title=$title"
    Write-Output "version=$ver"
    Write-Output "mod=$modName"
    Write-Output "mmver=$mmVer"
    $n = if ($title) { Find-Newest } else { $null }
    if ($n) { Write-Output "newest=$($n.Ver)"; Write-Output "file=$($n.File)" } else { Write-Output "newest=" }
    # Megabytes of Sony's updates still to download to reach 2.11 (game_version.ps1's own figure).
    $gv = Join-Path $PSScriptRoot "game_version.ps1"
    if ($ver -and $ver -ne "2.11" -and (Test-Path -LiteralPath $gv)) {
        foreach ($line in (& powershell.exe -NoProfile -ExecutionPolicy Bypass -File $gv -Show -Gt5 $Gt5 2>$null)) {
            if ("$line" -match '^version=02\.11 mb=(\d+)') { Write-Output "mb211=$($Matches[1])" }
        }
    }
    exit 0
}

if (-not $Get) { Fail "Usage: master_mod.ps1 -Get | -Show | -Remove" }
if (-not $title) { Fail "The game wasn't found in this install (GT5\vfs\PS3_GAME\PARAM.SFO)." }
if ($ver -and $ver -ne "2.11") { Fail "The game isn't at update 2.11 (it is at $ver): the Master Mod needs 2.11 exactly. The launcher's Help > Master Mod changes it first; by hand: game_version.ps1 -To 2.11." }
if (-not $ver) { Say "  the game update's version can't be read (no PARAM.SFO in GT5\hdd0\game\$title): the check of the game's own files decides" Yellow }

Say "== Finding the newest Master Mod for $title" White
$n = Find-Newest
$zip = $null
if ($n) {
    Say "  version $($n.Ver): $($n.File)"
    $zip = Join-Path $cache $n.File
} else {
    # The site couldn't be read: a zip this downloaded before still does.
    $old = @(Get-ChildItem -LiteralPath $cache -Filter "*Master_Mod_*$title*.zip" -ErrorAction SilentlyContinue | Sort-Object LastWriteTime -Descending)
    if (-not $old) { Fail "The Master Mod's site couldn't be reached (gt5mm.gt-mod.site). Try again later, or download the zip for your game ($title) from the site and use Help > Master Mod > Install from a zip." }
    $zip = $old[0].FullName
    Say "  the mod's site couldn't be reached: using the copy downloaded before, $($old[0].Name)" Yellow
}

function Zip-Ok([string]$p) {
    try {
        Add-Type -AssemblyName System.IO.Compression.FileSystem
        $z = [IO.Compression.ZipFile]::OpenRead($p)
        try { return [bool]($z.Entries | Where-Object { $_.FullName -match '(^|/)PDIPFS/.+' } | Select-Object -First 1) } finally { $z.Dispose() }
    } catch { return $false }
}

if ($n -and -not ((Test-Path -LiteralPath $zip) -and (Zip-Ok $zip))) {
    New-Item -ItemType Directory -Force $cache | Out-Null
    $drive = (Get-Item -LiteralPath $cache).PSDrive
    if ($drive -and $drive.Free -lt 1.5GB) { Fail "Not enough free space for the Master Mod on drive $($drive.Name): (it needs about 1.5 GB: the zip and its files)." }
    Say "== Downloading the Master Mod $($n.Ver) from the mod's site" White
    $part = "$zip.part"
    $ok = $false
    for ($try = 1; $try -le 4 -and -not $ok; $try++) {
        $have = if (Test-Path -LiteralPath $part) { (Get-Item -LiteralPath $part).Length } else { 0 }
        try {
            $req = [Net.HttpWebRequest]::Create($n.Url)
            $req.UserAgent = "gt5-pc-master-mod"; $req.Timeout = 60000; $req.ReadWriteTimeout = 60000
            if ($have -gt 0) { $req.AddRange([int64]$have) }
            $resp = $req.GetResponse()
            if ($have -gt 0 -and [int]$resp.StatusCode -ne 206) { $have = 0 }   # the server sent it all: start over
            $len = $resp.ContentLength
            $total = $len + $have
            $in = $resp.GetResponseStream()
            $out = New-Object IO.FileStream($part, $(if ($have -gt 0) { [IO.FileMode]::Append } else { [IO.FileMode]::Create }), [IO.FileAccess]::Write)
            try {
                $buf = New-Object byte[] (1MB); $got = $have; $tick = [Environment]::TickCount
                while (($k = $in.Read($buf, 0, $buf.Length)) -gt 0) {
                    $out.Write($buf, 0, $k); $got += $k
                    if ([Environment]::TickCount - $tick -ge 1000) {
                        $tick = [Environment]::TickCount
                        Write-Host ("  {0:0} MB of {1:0} MB" -f ($got / 1MB), ($total / 1MB))
                    }
                }
            } finally { $out.Close(); $in.Close(); $resp.Close() }
            if ($len -lt 0 -or (Get-Item -LiteralPath $part).Length -eq $total) { $ok = $true }
        } catch {
            # 416: the part is already as long as the file (or longer: the site's file changed), so nothing is left to ask for
            $web = $_.Exception
            while ($web -and $web -isnot [Net.WebException]) { $web = $web.InnerException }
            if ($have -gt 0 -and $web -and $web.Response -and [int]$web.Response.StatusCode -eq 416) {
                if (Zip-Ok $part) { $ok = $true } else { Remove-Item -LiteralPath $part -Force -ErrorAction SilentlyContinue }
                continue
            }
            Say "  the download stopped ($($_.Exception.Message)); trying again" Yellow
            Start-Sleep -Seconds ([math]::Min(30, 5 * $try))
        }
    }
    if (-not $ok) { Fail "Downloading the Master Mod didn't work. Try again later: what's downloaded is kept." }
    if (-not (Zip-Ok $part)) { Remove-Item -LiteralPath $part -Force; Fail "The download isn't a zip with the mod's files in it: nothing was changed. Try again later." }
    Move-Item -LiteralPath $part -Destination $zip -Force
    Say ("  downloaded ({0:0} MB)" -f ((Get-Item -LiteralPath $zip).Length / 1MB)) Green
} elseif ($n) {
    Say "  already downloaded before: $zip"
}

Say "== Installing it" White
& powershell.exe -NoProfile -ExecutionPolicy Bypass -File (Join-Path $PSScriptRoot "install_mod.ps1") $zip -Gt5 $Gt5
exit $LASTEXITCODE
