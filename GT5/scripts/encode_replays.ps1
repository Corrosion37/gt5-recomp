# encode_replays.ps1 - [rec] a recording's pictures (the folders of PNG frames the in-game video
# recorder makes, GT5_REC_KEY) into a video file, with the FFmpeg this install already has.
#
# Since v0.1.203 the game writes the .mp4 itself while it records, when it finds FFmpeg (the install
# has it). This script is for the recordings made as pictures: no FFmpeg found, GT5_REC_CODEC=png in
# settings.bat, or recordings from v0.1.202. -List shows both kinds.
#
# Run it from the GT5 folder, with the game closed:
#
#   powershell -ExecutionPolicy Bypass -File scripts\encode_replays.ps1 -List
#   powershell -ExecutionPolicy Bypass -File scripts\encode_replays.ps1 -All
#   powershell -ExecutionPolicy Bypass -File scripts\encode_replays.ps1 -Session 2026-12-07_18-30-05
#   powershell -ExecutionPolicy Bypass -File scripts\encode_replays.ps1 -Session 2026-12-07_18-30-05 -DeleteFrames
#
# -Session takes a recording's folder name (in the recorder's folder, GT5\screenshots\replays unless
# GT5_REC_DIR in settings.bat says otherwise) or its whole path. -All does every recording that has
# pictures and no video yet. Each one becomes <recording>\<recording>.mp4 beside its pictures; the
# frame rate is the one the recorder wrote in rec_info.txt (or -Fps, or GT5_REC_FPS, or 30).
# The game's sound (sound.wav beside the pictures) goes into the video too.
# -DeleteFrames takes the pictures away once the video is made (they are the big ones).
# -Codec: auto (default) picks H.264 (libopenh264) when the install's FFmpeg has it and falls back
# to MPEG-4 Part 2 otherwise; nvenc, amf and qsv ask for the graphics card's own H.264 encoder.
# -Bitrate ("8M") sets the H.264 bitrate; by default it is worked out from the picture's size.
# -Ffmpeg names another ffmpeg.exe; by default the install's own is used (GT5\..\ffmpeg\...\bin).
#
# The pictures are never changed. A video that was made badly (too small, dropped frames) can be
# made again: the encode reads the pictures every time.
#
# logs: nothing is written; what it does is said here (and errors of the encoder itself).
[CmdletBinding()]
param(
    [string]$Session = "",
    [switch]$All,
    [switch]$List,
    [int]$Fps = 0,
    [string]$Bitrate = "",
    [ValidateSet("auto", "openh264", "mpeg4", "nvenc", "amf", "qsv")]
    [string]$Codec = "auto",
    [string]$Out = "",
    [switch]$DeleteFrames,
    [string]$Ffmpeg = ""
)

$ErrorActionPreference = "Stop"
$gt5 = Split-Path $PSScriptRoot -Parent            # the GT5 folder
$root = Split-Path $gt5 -Parent                    # the install's folder

# ---- the recorder's folder: GT5_REC_DIR from settings.bat, else GT5\screenshots\replays -------------
$recdir = ""
$settings = Join-Path $gt5 "settings.bat"
if (Test-Path -LiteralPath $settings) {
    $m = Select-String -LiteralPath $settings -Pattern '^\s*set\s+"GT5_REC_DIR=([^"]*)"' | Select-Object -Last 1
    if ($m) { $recdir = $m.Matches[0].Groups[1].Value }
    $m2 = Select-String -LiteralPath $settings -Pattern '^\s*set\s+"GT5_REC_FPS=(\d+)"' | Select-Object -Last 1
    $script:settings_fps = if ($m2) { [int]$m2.Matches[0].Groups[1].Value } else { 0 }
}
if (-not $recdir) { $recdir = "screenshots\replays" }
if (-not [System.IO.Path]::IsPathRooted($recdir)) { $recdir = Join-Path $gt5 $recdir }

# ---- ffmpeg.exe: the install's own, else -Ffmpeg, else one on the PATH ------------------------------
$ff = $Ffmpeg
if (-not $ff) {
    $cand = Get-ChildItem -Path (Join-Path $root "ffmpeg\*\bin\ffmpeg.exe") -ErrorAction SilentlyContinue |
            Sort-Object FullName -Descending | Select-Object -First 1
    if ($cand) { $ff = $cand.FullName }
}
if (-not $ff) {
    $cmd = Get-Command ffmpeg -ErrorAction SilentlyContinue
    if ($cmd) { $ff = $cmd.Source }
}
if (-not $ff -or -not (Test-Path -LiteralPath $ff)) {
    Write-Host "encode_replays: no ffmpeg.exe found (the install's own should be in $root\ffmpeg\...)." -ForegroundColor Red
    Write-Host "Name one with -Ffmpeg <path>."
    exit 1
}
Write-Host ("encode_replays: {0}" -f $ff)

# ---- which recordings -------------------------------------------------------------------------------
function Get-Sessions([string]$dir) {
    if (-not (Test-Path -LiteralPath $dir)) { return @() }
    Get-ChildItem -LiteralPath $dir -Directory | Where-Object {
        @(Get-ChildItem -LiteralPath $_.FullName -Filter "frame_*.png" -ErrorAction SilentlyContinue).Count -gt 0
    } | Sort-Object Name
}
$sessions = Get-Sessions $recdir
if ($List -or (-not $All -and -not $Session)) {
    # the recordings the game made into a video itself (no pictures): listed too, nothing to do for them
    $videos = @()
    if (Test-Path -LiteralPath $recdir) {
        $videos = @(Get-ChildItem -LiteralPath $recdir -Directory | Where-Object {
            @(Get-ChildItem -LiteralPath $_.FullName -Filter "frame_*.png" -ErrorAction SilentlyContinue).Count -eq 0 -and
            @(Get-ChildItem -LiteralPath $_.FullName -Filter "*.mp4" -ErrorAction SilentlyContinue).Count -gt 0
        } | Sort-Object Name)
    }
    if ($sessions.Count -eq 0 -and $videos.Count -eq 0) {
        Write-Host ("encode_replays: no recordings in {0}" -f $recdir)
        Write-Host "Record one in the game first (GT5_REC_KEY in settings.bat, then its key), or name one with -Session."
    } else {
        Write-Host ("Recordings in {0}:" -f $recdir)
        foreach ($s in $sessions) {
            $n = @(Get-ChildItem -LiteralPath $s.FullName -Filter "frame_*.png").Count
            $mp4 = @(Get-ChildItem -LiteralPath $s.FullName -Filter "*.mp4").Count
            Write-Host ("  {0}  ({1} pictures{2})" -f $s.Name, $n, $(if ($mp4) { ", video made" } else { "" }))
        }
        foreach ($v in $videos) {
            $mb = (@(Get-ChildItem -LiteralPath $v.FullName -Filter "*.mp4") | Measure-Object Length -Sum).Sum / 1MB
            Write-Host ("  {0}  (video made by the game, {1:N0} MB)" -f $v.Name, $mb)
        }
        if ($sessions.Count) { Write-Host "-All makes the videos of the picture recordings without one; -Session <name> one of them." }
        else { Write-Host "All of them are videos already: nothing for this script to do." }
    }
    exit 0
}

# ---- one recording's settings: its frame rate, its picture's size ------------------------------------
function Read-Info([string]$dir) {
    $info = @{ fps = 0; width = 0; height = 0 }
    $f = Join-Path $dir "rec_info.txt"
    if (Test-Path -LiteralPath $f) {
        foreach ($line in Get-Content -LiteralPath $f) {
            if ($line -match '^fps=([0-9.]+)') { $info.fps = [int][double]$Matches[1] }
            elseif ($line -match '^width=(\d+)') { $info.width = [int]$Matches[1] }
            elseif ($line -match '^height=(\d+)') { $info.height = [int]$Matches[1] }
        }
    }
    if ($info.width -eq 0) {   # the PNG's own header: IHDR, width and height at bytes 16..23, big-endian
        $first = Get-ChildItem -LiteralPath $dir -Filter "frame_*.png" | Sort-Object Name | Select-Object -First 1
        if ($first) {
            $b = New-Object byte[] 24
            $fs = [System.IO.File]::OpenRead($first.FullName)
            try { $fs.Read($b, 0, 24) | Out-Null } finally { $fs.Close() }
            $info.width = [int]$b[16] * 16777216 + [int]$b[17] * 65536 + [int]$b[18] * 256 + [int]$b[19]
            $info.height = [int]$b[20] * 16777216 + [int]$b[21] * 65536 + [int]$b[22] * 256 + [int]$b[23]
        }
    }
    return $info
}

function Test-Encoder([string]$exe, [string]$name) {
    # cmd /c: the 2>nul stays inside cmd (PowerShell 5.1 turns a redirected native stderr into an
    # error under $ErrorActionPreference = "Stop")
    $o = cmd /c "`"$exe`" -hide_banner -encoders 2>nul" | Out-String
    return $o -match ([regex]::Escape($name))
}

function Encode-One($sess, [string]$tag) {
    $dir = $sess.FullName
    $frames = @(Get-ChildItem -LiteralPath $dir -Filter "frame_*.png" | Sort-Object Name)
    if ($frames.Count -eq 0) { Write-Host ("$tag : no pictures"); return $false }
    $info = Read-Info $dir
    $fps = $Fps
    if ($fps -le 0) { $fps = $info.fps }
    if ($fps -le 0 -and $script:settings_fps -gt 0) { $fps = $script:settings_fps }
    if ($fps -le 0) { $fps = 30 }
    if ($fps -lt 5 -or $fps -gt 240) { Write-Host ("$tag : the frame rate ($fps) makes no sense"); return $false }
    $w = $info.width; $h = $info.height
    if ($w -le 0 -or $h -le 0) { Write-Host ("$tag : the pictures' size is not known"); return $false }
    $br = $Bitrate
    if (-not $br) {
        $bits = [long]$w * $h * $fps * 0.08      # about 0.08 bits per pixel per picture: good for races
        if ($bits -lt 2000000) { $bits = 2000000 }
        if ($bits -gt 20000000) { $bits = 20000000 }
        $br = "{0:N2}M" -f ($bits / 1e6)
    }
    $out = $Out
    if (-not $out) { $out = Join-Path $dir ($sess.Name + ".mp4") }

    $encoders = @{
        openh264 = "libopenh264"; mpeg4 = "mpeg4"; nvenc = "h264_nvenc"; amf = "h264_amf"; qsv = "h264_qsv"
    }
    $order = if ($Codec -eq "auto") { @("openh264", "mpeg4") } else { @($Codec) }
    foreach ($c in $order) {
        $name = $encoders[$c]
        if ($c -ne "mpeg4" -and -not (Test-Encoder $ff $name)) {
            Write-Host ("$tag : this FFmpeg has no $name encoder; trying another")
            continue
        }
        $args2 = @("-y", "-hide_banner", "-loglevel", "error", "-stats",
                   "-framerate", $fps, "-start_number", "1",
                   "-i", (Join-Path $dir "frame_%06d.png"))
        $wav = Join-Path $dir "sound.wav"            # the game's sound, recorded beside the pictures
        if (Test-Path -LiteralPath $wav) { $args2 += @("-i", $wav, "-map", "0:v", "-map", "1:a", "-c:a", "aac", "-b:a", "192k") }
        switch ($c) {
            "openh264" { $args2 += @("-c:v", "libopenh264", "-b:v", $br) }
            "mpeg4"    { $args2 += @("-c:v", "mpeg4", "-q:v", "4") }
            "nvenc"    { $args2 += @("-c:v", "h264_nvenc", "-rc", "vbr", "-b:v", $br) }
            "amf"      { $args2 += @("-c:v", "h264_amf", "-b:v", $br) }
            "qsv"      { $args2 += @("-c:v", "h264_qsv", "-b:v", $br) }
        }
        if ($c -ne "mpeg4") {
            if (($w % 2) -ne 0 -or ($h % 2) -ne 0) {   # H.264 wants even numbers
                $args2 += @("-vf", "scale=trunc(iw/2)*2:trunc(ih/2)*2")
            }
            $args2 += @("-pix_fmt", "yuv420p")
        }
        $args2 += @("-movflags", "+faststart", $out)
        Write-Host ("$tag : {0} pictures at {1} fps, {2}x{3}, {4} -> {5}" -f $frames.Count, $fps, $w, $h, $name, $out)
        & $ff @args2
        if ($LASTEXITCODE -eq 0) {
            $fi = Get-Item -LiteralPath $out
            Write-Host ("$tag : made {0} ({1:N1} MB)" -f $fi.FullName, ($fi.Length / 1MB)) -ForegroundColor Green
            if ($DeleteFrames) {
                foreach ($f in $frames) { Remove-Item -LiteralPath $f.FullName -Force -ErrorAction SilentlyContinue }
                Write-Host ("$tag : the pictures are gone (rec_info.txt stays)")
            }
            return $true
        }
        Write-Host ("$tag : $name failed (exit $LASTEXITCODE)")
    }
    Write-Host ("$tag : no video was made. The pictures are in $dir") -ForegroundColor Red
    return $false
}

# ---- do them ------------------------------------------------------------------------------------------
$todo = @()
if ($All) {
    foreach ($s in $sessions) {
        if (@(Get-ChildItem -LiteralPath $s.FullName -Filter "*.mp4").Count -gt 0) {
            Write-Host ("$($s.Name): a video is already there; left alone")
            continue
        }
        $todo += $s
    }
    if ($todo.Count -eq 0) { Write-Host "encode_replays: nothing to do"; exit 0 }
} else {
    $path = $Session
    if (-not [System.IO.Path]::IsPathRooted($path)) {
        $maybe = Join-Path $recdir $Session
        if (Test-Path -LiteralPath $maybe) { $path = $maybe }
    }
    if (-not (Test-Path -LiteralPath $path)) {
        Write-Host ("encode_replays: $Session is not a folder (recordings are in $recdir)") -ForegroundColor Red
        exit 1
    }
    $item = Get-Item -LiteralPath $path
    if (-not $item.PSIsContainer) { Write-Host "encode_replays: that is not a folder"; exit 1 }
    $todo += $item
}

$bad = 0
foreach ($s in $todo) { if (-not (Encode-One $s $s.Name)) { $bad = 1 } }
exit $bad
