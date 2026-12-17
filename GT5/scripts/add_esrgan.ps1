<#
add_esrgan.ps1: Real-ESRGAN for the launcher's HD pack maker (Mods page, "Upscaler"). The pack maker works without it
(its built-in upscaler needs nothing); with it, the colour of the colour textures can come from Real-ESRGAN instead,
on the graphics card through Vulkan. Alpha, normal maps and textures the game reads by texel always go the built-in way.

Real-ESRGAN is Xintao Wang and others' software, not this project's, and none of it is in this project's files.
This script either
  1. fetches the release zip of Real-ESRGAN ncnn Vulkan named in $Pin below from its authors' GitHub releases
     (about 45 MB) into GT5\deps\esrgan, after checking its SHA-256 against $Pin.Sha256, or
  2. with -Path <folder>, uses a copy the player already has (the folder holding realesrgan-ncnn-vulkan.exe and its
     models folder): nothing is fetched or copied, the folder is written to GT5\deps\esrgan\path.txt.
Licences, in one line: Real-ESRGAN and its models BSD 3-Clause, Real-ESRGAN-ncnn-vulkan MIT, ncnn BSD 3-Clause.
Nothing to accept; GT5\deps\esrgan\LICENCES.txt says where the texts are.

  powershell -File GT5\scripts\add_esrgan.ps1                    # fetch it (see the pin below)
  powershell -File GT5\scripts\add_esrgan.ps1 -Path "<your folder>\realesrgan-ncnn-vulkan"
  powershell -File GT5\scripts\add_esrgan.ps1 -Remove            # take it out (a -Path copy is left where it is)
  -NoPause: ask nothing, wait for nothing (for programs). Progress: GT5_ADD lines, see addon_common.ps1.
Exit code: 0 done, 1 failed (nothing half-fetched is left), 2 skipped (no SHA-256 in $Pin).
#>
param(
    [switch]$Remove,
    [string]$Path = '',
    [switch]$NoPause
)
$ErrorActionPreference = 'Continue'
. (Join-Path $PSScriptRoot 'addon_common.ps1')
$gt5 = Split-Path -Parent $PSScriptRoot
Initialize-AddOn $gt5 ([bool]$NoPause)
$dir = Join-Path $gt5 'deps\esrgan'

# The release: the authors' Windows build of Real-ESRGAN ncnn Vulkan v0.2.5.0, from their release page on GitHub.
# Fetched once on 17 Dec 2026 (45,474,481 bytes) and its SHA-256 written down here: any other file is deleted.
$Pin = @{
    Name   = 'Real-ESRGAN ncnn Vulkan v0.2.5.0 (20220424)'
    Url    = 'https://github.com/xinntao/Real-ESRGAN/releases/download/v0.2.5.0/realesrgan-ncnn-vulkan-20220424-windows.zip'
    Sha256 = 'abc02804e17982a3be33675e4d471e91ea374e65b70167abc09e31acb412802d'
    MB     = 45
}
$Exe = 'realesrgan-ncnn-vulkan.exe'
$Need = @($Exe, 'models\realesrgan-x4plus.param', 'models\realesrgan-x4plus.bin')
$Licences = @"
Real-ESRGAN, as the GT5 Recomp launcher's HD pack maker uses it (GT5\scripts\add_esrgan.ps1):
  Real-ESRGAN and its realesrgan-x4plus model: Xintao Wang et al., BSD 3-Clause licence,
    https://github.com/xinntao/Real-ESRGAN/blob/master/LICENSE
  Real-ESRGAN-ncnn-vulkan (the program): Xintao Wang, MIT licence,
    https://github.com/xinntao/Real-ESRGAN-ncnn-vulkan/blob/master/LICENSE
  ncnn (inside the program): Tencent, BSD 3-Clause licence, https://github.com/Tencent/ncnn/blob/master/LICENSE.txt
"@

function Test-Copy([string]$folder) {
    $miss = @($Need | Where-Object { -not (Test-Path -LiteralPath (Join-Path $folder $_)) })
    return $miss
}

if ($Remove) {
    Send-Add 'start' 0 'Real-ESRGAN'
    Send-Add 'remove' -1 'Removing'
    Remove-Tree $dir
    if (Test-Path -LiteralPath $dir) { Stop-AddOn 1 "$dir couldn't be removed (is a file in it open?)." 'Folder in use' }
    Stop-AddOn 0 'Real-ESRGAN is out again (a copy of your own that was used with -Path is left where it is).' 'Removed'
}

Send-Add 'start' 0 'Real-ESRGAN'

if ($Path) {
    $p = $Path.Trim().Trim('"')
    if (-not (Test-Path -LiteralPath $p -PathType Container)) { Stop-AddOn 1 "There is no folder $p." 'No such folder' }
    $miss = Test-Copy $p
    if ($miss.Count -gt 0) { Stop-AddOn 1 "$p doesn't hold Real-ESRGAN ncnn Vulkan: missing $($miss -join ', ')." 'Not Real-ESRGAN' }
    New-Item -ItemType Directory -Force $dir | Out-Null
    [IO.File]::WriteAllText((Join-Path $dir 'path.txt'), (Resolve-Path -LiteralPath $p).Path)
    [IO.File]::WriteAllText((Join-Path $dir 'LICENCES.txt'), $Licences)
    Stop-AddOn 0 "The HD pack maker uses Real-ESRGAN from $p." 'Real-ESRGAN set up'
}

if (-not $NoPause) { Write-Host $Licences }
if ($Pin.Sha256 -notmatch '^[0-9A-Fa-f]{64}$') {
    Stop-AddOn 2 ("Fetching Real-ESRGAN isn't switched on in this version yet (its download isn't pinned: add_esrgan.ps1, `$Pin). " +
                  "If you have Real-ESRGAN ncnn Vulkan already, run this script with -Path <its folder>, or use the launcher's `"Use a copy I have`".") 'Not pinned yet'
}
$miss = Test-Copy $dir
if ($miss.Count -eq 0 -and (Test-Path -LiteralPath (Join-Path $dir 'pin.txt')) -and (Get-Content -LiteralPath (Join-Path $dir 'pin.txt') -Raw).Trim() -eq $Pin.Sha256) {
    Stop-AddOn 0 'Real-ESRGAN is there already.' 'Real-ESRGAN set up'
}

# Fetch: curl.exe (in Windows 10 and 11), its file's size for the bar.
$curl = Join-Path $env:WINDIR 'System32\curl.exe'
if (-not (Test-Path -LiteralPath $curl)) { Stop-AddOn 1 "curl.exe isn't in Windows\System32 on this PC: get Real-ESRGAN ncnn Vulkan yourself and use -Path." 'No curl' }
Remove-Tree $dir
New-Item -ItemType Directory -Force $dir | Out-Null
$zip = Join-Path $dir 'download.zip.part'
Write-Host "Fetching $($Pin.Name) from $($Pin.Url)"
$total = [double]$Pin.MB * 1MB
# A connection can crawl for an hour while a new one is quick (seen on 17 Dec 2026: 10 KB a second, then 12 MB). Under
# 50 KB a second for 20 seconds curl stops, and the next try goes on where it stopped; the last one takes any speed
# and stops only when nothing comes for a minute.
$slow = @('--speed-limit', '50000', '--speed-time', '20')
foreach ($try in 1..8) {
    if ($try -eq 8) { $slow = @('--speed-limit', '1', '--speed-time', '60') }
    $pr = Start-Process -FilePath $curl -ArgumentList (@('-L', '--fail', '--silent', '--show-error', '--connect-timeout', '30', '-C', '-') + $slow + @('-o', "`"$zip`"", "`"$($Pin.Url)`"")) -NoNewWindow -PassThru
    $null = $pr.Handle   # keeps the exit code readable after it ends
    while (-not $pr.HasExited) {
        Start-Sleep -Milliseconds 500
        $have = 0; if (Test-Path -LiteralPath $zip) { $have = (Get-Item -LiteralPath $zip).Length }
        Send-Add 'fetch' ([math]::Min(80, 80 * $have / [math]::Max(1, $total))) 'Downloading'
    }
    $pr.WaitForExit()
    if ($pr.ExitCode -eq 0 -or $pr.ExitCode -eq 22) { break }   # 22: the server said no
    if ($try -lt 8) { Write-Host "The download was slow or stopped (curl $($pr.ExitCode)): trying again."; Start-Sleep -Seconds 2 }
}
if ($pr.ExitCode -ne 0 -or -not (Test-Path -LiteralPath $zip)) {
    $code = $pr.ExitCode
    Remove-Tree $dir
    if ($code -eq 6 -or $code -eq 7 -or $code -eq 28) { Stop-AddOn 1 "Couldn't reach github.com (curl $code): check the internet connection." 'No internet' }
    Stop-AddOn 1 "The download stopped (curl $code). Nothing was kept." 'Download failed'
}
Send-Add 'check' 82 'Checking'
$sha = (Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash
if ($sha -ne $Pin.Sha256.ToUpperInvariant()) {
    Remove-Tree $dir
    Stop-AddOn 1 "The download isn't the file of $($Pin.Name) (SHA-256 $sha), so it was deleted. Please report this." 'Unexpected download'
}
$tmp = Join-Path $dir 'unpack'
try {
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    [IO.Compression.ZipFile]::ExtractToDirectory($zip, $tmp)
} catch { Remove-Tree $dir; Stop-AddOn 1 "The zip couldn't be unpacked: $($_.Exception.Message)" 'Unpack failed' }
$found = Get-ChildItem -LiteralPath $tmp -Recurse -Filter $Exe -File | Select-Object -First 1
if (-not $found) { Remove-Tree $dir; Stop-AddOn 1 "The zip holds no $Exe." 'Unexpected download' }
Get-ChildItem -LiteralPath $found.DirectoryName -Force | ForEach-Object { Move-Item -LiteralPath $_.FullName -Destination $dir -Force }
Remove-Tree $tmp
Remove-Item -LiteralPath $zip -Force -ErrorAction SilentlyContinue
$miss = Test-Copy $dir
if ($miss.Count -gt 0) { Remove-Tree $dir; Stop-AddOn 1 "The release is missing $($miss -join ', ')." 'Unexpected download' }
[IO.File]::WriteAllText((Join-Path $dir 'LICENCES.txt'), $Licences)
[IO.File]::WriteAllText((Join-Path $dir 'pin.txt'), $Pin.Sha256)
Send-Add 'check' 98 'Checking'
Stop-AddOn 0 "Real-ESRGAN is in $dir. Licences: GT5\deps\esrgan\LICENCES.txt." 'Real-ESRGAN set up'
