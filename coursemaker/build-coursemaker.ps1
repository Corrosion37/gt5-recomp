# Builds GT5CourseMaker.exe (the track editor) in the install folder, with the C# compiler that comes with
# Windows (.NET Framework 4): nothing is downloaded. The launcher's build script builds it too; it can also be
# run by itself:
#   powershell -ExecutionPolicy Bypass -File coursemaker\build-coursemaker.ps1 [-Out <exe path>]
param([string]$Out)
$ErrorActionPreference = "Continue"
$root = Split-Path $PSScriptRoot -Parent
$exe = if ($Out) { $Out } else { Join-Path $root "GT5CourseMaker.exe" }
$csc = @("$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319\csc.exe", "$env:WINDIR\Microsoft.NET\Framework\v4.0.30319\csc.exe") |
       Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $csc) { Write-Host "course maker: .NET Framework 4 isn't installed, so GT5 Course Maker can't be built." -ForegroundColor Yellow; exit 0 }

$src = @(Get-ChildItem -LiteralPath $PSScriptRoot -Filter "*.cs" -File | ForEach-Object { $_.FullName })
$icon = Join-Path $root "tools\gt5.ico"
# Course Maker exes an earlier build set aside because they were open (below): gone once nothing runs them.
Get-ChildItem -LiteralPath (Split-Path $exe) -Filter "GT5CourseMaker.exe.old*" -File -ErrorAction SilentlyContinue |
    ForEach-Object { Remove-Item -LiteralPath $_.FullName -Force -ErrorAction SilentlyContinue }
Get-ChildItem -LiteralPath (Split-Path $exe) -Filter "GT5CourseMaker.new-*.exe" -File -ErrorAction SilentlyContinue |
    ForEach-Object { Remove-Item -LiteralPath $_.FullName -Force -ErrorAction SilentlyContinue }
# Built next to where it goes, not in %TEMP%: with a space in the Windows user name, %TEMP% holds a short
# 8.3 name (NAME~1), and Windows PowerShell's -LiteralPath commands can refuse it ("An object at the specified
# path ...\NAME~1 does not exist"), so the new exe never took its place and the install stopped.
$tmp = Join-Path (Split-Path $exe) ("GT5CourseMaker.new-" + [guid]::NewGuid().ToString("N") + ".exe")
$cscArgs = @("/nologo", "/target:winexe", "/optimize+", "/codepage:65001", "/nowarn:0649,0169,0414,0618", "/out:$tmp",
             "/r:System.dll", "/r:System.Core.dll", "/r:System.Drawing.dll", "/r:System.Windows.Forms.dll",
             "/r:System.Web.Extensions.dll", "/r:System.IO.Compression.dll", "/r:System.Xaml.dll")
$fw = Split-Path $csc
foreach ($n in @("WindowsBase", "PresentationCore", "PresentationFramework", "UIAutomationProvider", "UIAutomationTypes")) { $cscArgs += "/r:$fw\WPF\$n.dll" }
if (Test-Path $icon) { $cscArgs += "/win32icon:$icon" }
# the drawings (art\<name>.jpg) go inside the exe as art.<name>.jpg
foreach ($f in @(Get-ChildItem -LiteralPath (Join-Path $PSScriptRoot "art") -Filter "*.jpg" -File -ErrorAction SilentlyContinue)) { $cscArgs += "/resource:$($f.FullName),art.$($f.Name)" }
# translations (lang\<code>.txt) go inside the exe as cm.<code>.txt
Get-ChildItem -LiteralPath (Join-Path $PSScriptRoot "lang") -Filter "*.txt" -File -ErrorAction SilentlyContinue |
    ForEach-Object { $cscArgs += ("/resource:" + $_.FullName + ",cm." + $_.Name) }
# real circuits (circuits\<id>.json, map data (c) OpenStreetMap contributors, ODbL) go inside as circuit.<id>.json
Get-ChildItem -LiteralPath (Join-Path $PSScriptRoot "circuits") -Filter "*.json" -File -ErrorAction SilentlyContinue |
    ForEach-Object { $cscArgs += ("/resource:" + $_.FullName + ",circuit." + $_.Name) }
$out =& $csc @cscArgs $src 2>&1
if ($LASTEXITCODE -ne 0 -or -not (Test-Path $tmp)) {
    Write-Host "course maker: building it failed (the game and the launcher are not affected):" -ForegroundColor Yellow
    $out | ForEach-Object { Write-Host "  $_" }
    exit 0
}
try {
    Move-Item -LiteralPath $tmp -Destination $exe -Force -ErrorAction Stop
    Write-Host "course maker: built GT5CourseMaker.exe"
} catch {
    # It is open. Windows lets a running program's file be renamed: the open one goes on from
    # GT5CourseMaker.exe.old, the new one takes its name (the old file goes at the next build).
    $old = "$exe.old"
    if (Test-Path -LiteralPath $old) { $old = "$exe.old-" + (Get-Date -Format "yyyyMMddHHmmss") }
    try {
        Rename-Item -LiteralPath $exe -NewName (Split-Path $old -Leaf) -ErrorAction Stop
        Move-Item -LiteralPath $tmp -Destination $exe -ErrorAction Stop
        Write-Host "course maker: built GT5CourseMaker.exe (the open one is set aside as $(Split-Path $old -Leaf) until it closes)"
    } catch {
        if ((Test-Path -LiteralPath $old) -and -not (Test-Path -LiteralPath $exe)) { Rename-Item -LiteralPath $old -NewName "GT5CourseMaker.exe" -ErrorAction SilentlyContinue }
        Remove-Item -LiteralPath $tmp -ErrorAction SilentlyContinue
        Write-Host "course maker: GT5CourseMaker.exe couldn't be replaced ($($_.Exception.Message)); the next update tries again." -ForegroundColor Yellow
    }
}
exit 0
