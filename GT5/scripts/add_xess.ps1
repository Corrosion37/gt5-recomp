<#
add_xess.ps1: Intel XeSS for this PC's game: upscaling and anti-aliasing with Direct3D 12, on any graphics card
that can run the game with it. The launcher runs this when XeSS is picked as Upscaling; update.ps1 builds the
plug-in again after an update where XeSS is in. The game works the same without it.

XeSS is Intel's software, not this project's, and none of it is in this project's files. This script:
  1. fetches the parts of Intel's XeSS SDK it needs at a fixed release from Intel's own public repository with
     git (https://github.com/intel/xess: about 60 MB to download, about 140 MB on disk: two headers, the licence,
     and libxess.dll) into GT5\deps\xess, and checks it is exactly that release (kept there, so later runs
     fetch nothing);
  2. checks that libxess.dll is the one this script was written for (SHA-256) and is signed by Intel;
  3. builds GT5\build\gt5_upscale_xess.dll (this project's small plug-in, GT5\src\upscale\upscale_xess.cpp)
     against Intel's headers with the compiler the game is built with, and puts libxess.dll and Intel's licence
     texts beside it (about 75 MB next to the game).
Intel lets everyone use and pass on these files unchanged, with its licence beside them; there is nothing to
accept, the script says where the text is. gt5.exe itself is not rebuilt: it looks for the plug-in when it starts.

  powershell -File GT5\scripts\add_xess.ps1            # add Intel XeSS (or build its plug-in again)
  powershell -File GT5\scripts\add_xess.ps1 -Remove    # take it out again
  -SdkDir <folder>: use a copy of the same SDK release already on this PC (its top folder, the one that
                    holds bin\ and inc\) instead of git.
  -NoPause: ask nothing, wait for nothing (for programs). Progress: GT5_ADD lines, see addon_common.ps1.
Exit code: 0 done, 1 failed (an earlier copy, if any, is left as it was).
#>
param(
    [switch]$Remove,
    [string]$SdkDir = '',
    [switch]$NoPause
)
$ErrorActionPreference = 'Continue'
. (Join-Path $PSScriptRoot 'addon_common.ps1')
$gt5 = Split-Path -Parent $PSScriptRoot
Initialize-AddOn $gt5 ([bool]$NoPause)
$build = Join-Path $gt5 'build'
$deps = Join-Path $gt5 'deps\xess'
$plug = Join-Path $build 'gt5_upscale_xess.dll'

# The release, by the commit git checks it against, and Intel's DLL of that release by its SHA-256.
$Pin = @{ Name = 'Intel XeSS SDK 3.0.2'; Url = 'https://github.com/intel/xess.git'; Tag = 'v3.0.2'
          Commit = '8fe81bdbbaf00b3c1b733fd0d830c333dc84e6f0' }
$Dlls = @(
    @{ Name = 'libxess.dll'; Sha = '251659DD84A3E84DE67C886A4186E01F3ECA49B00641906FE38BB6B807E5D5B7' }
)
# Intel's licence and the notices of what is inside its DLL, and their names next to the game.
$Texts = @(
    @{ From = 'LICENSE.txt';              To = 'intel_xess_license.txt' },
    @{ From = 'third-party-programs.txt'; To = 'intel_xess_third_party.txt' }
)
# What is taken out of Intel's repository (git sparse-checkout patterns, from its top folder).
$Paths = @(
    '/inc/xess/xess.h',
    '/inc/xess/xess_d3d12.h',
    '/bin/libxess.dll',
    '/LICENSE.txt',
    '/third-party-programs.txt'
)

Send-Add 'start' 0 'Intel XeSS'
if (Test-GameRunning $build) { Stop-AddOn 1 'The game is running: close it first, then run this again.' 'Game running' }
if ($Remove) {
    Send-Add 'remove' 50 'Removing'
    Remove-Item -Force $plug, (Join-Path $build 'gt5_upscale_xess.lib') -ErrorAction SilentlyContinue
    foreach ($t in $Texts) { Remove-Item -Force (Join-Path $build $t.To) -ErrorAction SilentlyContinue }
    foreach ($d in $Dlls) { Remove-Item -Force (Join-Path $build $d.Name) -ErrorAction SilentlyContinue }
    Remove-Tree $deps
    Stop-AddOn 0 'Intel XeSS removed.' 'Removed'
}
if (-not (Test-Path (Join-Path $build 'gt5.exe'))) {
    Stop-AddOn 1 "There's no game build in $build yet. Run setup first (setup.bat in the install folder)." 'No game build'
}
$src = Join-Path $gt5 'src\upscale\upscale_xess.cpp'
if (-not (Test-Path $src)) { Stop-AddOn 1 "This version of the game has no XeSS plug-in source ($src): update first." 'Update first' }
# gt5_upscale.h (the interface the game and the plug-in share) is the runtime's: ps3recomp\libs\video.
$iface = Join-Path (Split-Path $gt5 -Parent) 'ps3recomp\libs\video'
if (-not (Test-Path (Join-Path $iface 'gt5_upscale.h'))) { Stop-AddOn 1 "This version of the game has no upscaler interface ($iface\gt5_upscale.h): update first." 'Update first' }

# ---- Intel's SDK -----------------------------------------------------------------------------------------
$sdk = if ($SdkDir) { $SdkDir } else { Join-Path $deps 'xess' }
$inc = Join-Path $sdk 'inc'
$bin = Join-Path $sdk 'bin'
$need = @((Join-Path $inc 'xess\xess.h'), (Join-Path $inc 'xess\xess_d3d12.h')) + @($Texts | ForEach-Object { Join-Path $sdk $_.From }) + @($Dlls | ForEach-Object { Join-Path $bin $_.Name })
function Test-SdkFiles { foreach ($f in $need) { if (-not (Test-Path $f)) { return $false } }; return $true }
if (-not $SdkDir) {
    $have = if (Test-Path (Join-Path $sdk '.git')) { git -C $sdk rev-parse HEAD 2>$null } else { '' }
    # Fetched again unless it is that release and whole (a fetch cut short leaves files out).
    if ($have -ne $Pin.Commit -or -not (Test-SdkFiles)) {
        Remove-Tree $sdk
        if (Test-Path $sdk) { Stop-AddOn 1 "$sdk couldn't be emptied for a new download (is a file in it open?). Nothing was changed." 'Folder in use' }
        New-Item -ItemType Directory -Force $deps | Out-Null
        Write-Host "== Fetching $($Pin.Name) from Intel ($($Pin.Url)): about 60 MB"
        # Only what is needed: nothing is checked out until the list of paths is set.
        $rc = Invoke-Fetch @('-c', 'advice.detachedHead=false', 'clone', '--quiet', '--depth', '1', '--branch', $Pin.Tag, '--filter=blob:none', '--no-checkout', $Pin.Url, "`"$sdk`"") $sdk 3 0 10 'Downloading'
        if (-not $rc) { Invoke-GitQuiet -C $sdk sparse-checkout set --no-cone @Paths; $rc = $LASTEXITCODE }
        if (-not $rc) { $rc = Invoke-Fetch @('-C', "`"$sdk`"", '-c', 'advice.detachedHead=false', 'checkout', '--quiet', $Pin.Tag) $sdk 135 10 60 'Downloading' }
        if ($rc) {
            Remove-Item -Recurse -Force $sdk -ErrorAction SilentlyContinue
            Stop-AddOn 1 'Fetching the SDK failed: check the internet connection and run this again. Nothing was changed.' 'No internet'
        }
        $have = git -C $sdk rev-parse HEAD 2>$null
        $missing = if ($have -eq $Pin.Commit) { Get-MissingSdkFiles $sdk $need } else { @() }
        if ($have -ne $Pin.Commit -or $missing.Count) {
            Remove-Item -Recurse -Force $sdk -ErrorAction SilentlyContinue
            Stop-BadSdk 'The SDK' "$have" $Pin.Commit $missing
        }
    }
}
Send-Add 'check' 60 'Checking'
foreach ($f in $need) { if (-not (Test-Path $f)) { Stop-AddOn 1 "The SDK in $sdk is missing $f." 'Download incomplete' } }
# Intel's DLL must be Intel's, and the one of this release: hash and signature are checked before it is
# put next to the game.
foreach ($d in $Dlls) {
    $f = Join-Path $bin $d.Name
    $sha = (Get-FileHash $f -Algorithm SHA256).Hash
    if ($sha -ne $d.Sha) {
        Stop-AddOn 1 "$($d.Name) in the SDK isn't the file of $($Pin.Name) (SHA-256 $sha). Nothing was changed. Please report this." 'Unexpected download'
    }
    $sig = Get-AuthenticodeSignature $f
    if ($sig.Status -ne 'Valid' -or $sig.SignerCertificate.Subject -notmatch 'Intel Corporation') {
        Stop-AddOn 1 "$($d.Name) in the SDK isn't signed by Intel ($($sig.Status)). Nothing was changed. Please report this." 'Unexpected download'
    }
}

# ---- Intel's licence -------------------------------------------------------------------------------------
Write-Host ''
Write-Host 'Intel XeSS is Intel''s software. Its licence lets everyone use these files unchanged; the text is here and is'
Write-Host 'copied next to the game:'
Write-Host "  $(Join-Path $sdk 'LICENSE.txt')"

# ---- The plug-in -----------------------------------------------------------------------------------------
Write-Host '== Building the XeSS plug-in (a few seconds)'
Send-Add 'build' 70 'Building'
if (-not (Import-CompilerEnv $PSScriptRoot)) { Stop-AddOn 1 "Couldn't set up the compiler (build.cmd's reason is above). Nothing else was changed." 'No compiler' }
$cc = $env:CLANGCL
$tmp = Join-Path $gt5 'deps\xess_build'
Remove-Item -Recurse -Force $tmp -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force $tmp | Out-Null
Push-Location $tmp
# Nothing of Intel's is linked: the plug-in loads libxess.dll by name when the game starts.
# /D_DISABLE_CONSTEXPR_MUTEX_CONSTRUCTOR: std::mutex as the game has it (GT5\CMakeLists.txt says why).
& $cc /nologo /O2 /MD /EHsc /W3 /LD /D_DISABLE_CONSTEXPR_MUTEX_CONSTRUCTOR -fuse-ld=lld -Wno-unknown-pragmas -Wno-deprecated-declarations -Wno-missing-braces "/I$inc" "/I$iface" $src "/Fe:$(Join-Path $tmp 'gt5_upscale_xess.dll')" `
    /link wintrust.lib crypt32.lib advapi32.lib user32.lib
$rc = $LASTEXITCODE
Pop-Location
if ($rc -or -not (Test-Path (Join-Path $tmp 'gt5_upscale_xess.dll'))) {
    Stop-AddOn 1 'Building the plug-in failed (see above). Nothing else was changed. Please report it with this text.' 'Build failed'
}
# Intel's files first and the plug-in last: the plug-in being there is what says XeSS is in.
Send-Add 'build' 92 'Building'
try {
    foreach ($d in $Dlls) { Copy-Item -Force (Join-Path $bin $d.Name) (Join-Path $build $d.Name) -ErrorAction Stop }
    foreach ($t in $Texts) { Copy-Item -Force (Join-Path $sdk $t.From) (Join-Path $build $t.To) -ErrorAction Stop }
    Copy-Item -Force (Join-Path $tmp 'gt5_upscale_xess.dll') $plug -ErrorAction Stop
} catch { Stop-AddOn 1 "Copying the files next to the game failed: $($_.Exception.Message)" 'Copy failed' }
Remove-Item -Recurse -Force $tmp -ErrorAction SilentlyContinue
Stop-AddOn 0 'Intel XeSS added.' 'Intel XeSS ready'
