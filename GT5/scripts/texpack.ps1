<#
texpack.ps1: the HD pack maker, liveries and theme packs of the launcher's Mods page. It builds GT5TexPack.exe
(launcher\GT5TexPack.cs) with the C# compiler that comes with Windows when the exe is missing or older than its
source (nothing is downloaded), then runs it with the arguments given here. Everything it reads is this PC's own:
the textures the game saved (GT5\textures\dump), the player's pictures and zips.

  powershell -File GT5\scripts\texpack.ps1 make --scale 2 [--only all|world|cars|standard] [--upscaler builtin|esrgan]
  powershell -File GT5\scripts\texpack.ps1 estimate
  powershell -File GT5\scripts\texpack.ps1 remove --hd                 # the HD packs it made (only those)
  powershell -File GT5\scripts\texpack.ps1 livery-new --name "My livery" [--minutes 15] [--car <id>]
  powershell -File GT5\scripts\texpack.ps1 livery-make | livery-zip --name <n> --out <zip> | livery-install <zip>
  powershell -File GT5\scripts\texpack.ps1 theme-install <zip> | theme-remove --name <n> | theme-list
  powershell -File GT5\scripts\texpack.ps1 selftest                    # checks every step on test pictures of its own
MODDING.md section 2 says what each does. Progress: GT5_ADD lines (addon_common.ps1). Exit code: 0 done, 1 failed,
2 nothing to do (no saved textures yet, say). Stopping it any time is safe: "make" carries on where it stopped.
#>
$ErrorActionPreference = 'Continue'
. (Join-Path $PSScriptRoot 'addon_common.ps1')
$script:AddNoPause = $true
$gt5 = Split-Path -Parent $PSScriptRoot
$root = Split-Path -Parent $gt5
try { [Console]::OutputEncoding = New-Object Text.UTF8Encoding($false) } catch {}

# The source: launcher\ in an install, share_docs\launcher\ in the source tree.
$src = @((Join-Path $root 'launcher\GT5TexPack.cs'), (Join-Path $root 'share_docs\launcher\GT5TexPack.cs')) |
       Where-Object { Test-Path -LiteralPath $_ } | Select-Object -First 1
$exe = Join-Path $root 'GT5TexPack.exe'
# Left behind when this was ended while the tool was being built.
Get-ChildItem -LiteralPath $root -Filter 'GT5TexPack.new-*.exe' -File -ErrorAction SilentlyContinue |
    Where-Object { $_.Name -match '^GT5TexPack\.new-[0-9a-f]{32}\.exe$' -and $_.LastWriteTimeUtc -lt [DateTime]::UtcNow.AddHours(-1) } |
    Remove-Item -Force -ErrorAction SilentlyContinue
if (-not $src -and -not (Test-Path -LiteralPath $exe)) { Stop-AddOn 1 "launcher\GT5TexPack.cs is missing: update first." 'Update first' }

if ($src -and (-not (Test-Path -LiteralPath $exe) -or (Get-Item -LiteralPath $exe).LastWriteTimeUtc -lt (Get-Item -LiteralPath $src).LastWriteTimeUtc)) {
    $csc = @("$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319\csc.exe", "$env:WINDIR\Microsoft.NET\Framework\v4.0.30319\csc.exe") |
           Where-Object { Test-Path $_ } | Select-Object -First 1
    if (-not $csc) { Stop-AddOn 1 ".NET Framework 4 isn't installed, so the texture tool can't be built." 'No compiler' }
    Send-Add 'build' -1 'Getting the texture tool ready'
    # Built next to where it goes (see build-launcher.ps1: %TEMP% can hold a short 8.3 name).
    $tmp = Join-Path $root ("GT5TexPack.new-" + [guid]::NewGuid().ToString("N") + ".exe")
    $out = & $csc /nologo /target:exe /optimize+ /codepage:65001 "/out:$tmp" /r:System.dll /r:System.Core.dll /r:System.Drawing.dll `
                  /r:System.IO.Compression.dll /r:System.IO.Compression.FileSystem.dll $src 2>&1
    if ($LASTEXITCODE -ne 0 -or -not (Test-Path -LiteralPath $tmp)) {
        $out | ForEach-Object { Write-Host "  $_" }
        Remove-Item -LiteralPath $tmp -ErrorAction SilentlyContinue
        Stop-AddOn 1 "Building the texture tool failed (above)." 'Build failed'
    }
    try { Move-Item -LiteralPath $tmp -Destination $exe -Force -ErrorAction Stop }
    catch {
        Remove-Item -LiteralPath $tmp -ErrorAction SilentlyContinue
        if (-not (Test-Path -LiteralPath $exe)) { Stop-AddOn 1 "GT5TexPack.exe couldn't be written next to the launcher: $($_.Exception.Message)" 'Build failed' }
        Write-Host "GT5TexPack.exe is in use; the one there is used this time."
    }
}

$a = @($args) + @('--gt5', $gt5)
Write-Host ("GT5TexPack " + ($args -join ' '))
& $exe @a | ForEach-Object { Write-Host $_ }
exit $LASTEXITCODE
