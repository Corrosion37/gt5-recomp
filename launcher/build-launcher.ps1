# Builds GT5Launcher.exe (the settings / play / update window) in the install folder, with the C# compiler
# that comes with Windows (.NET Framework 4): nothing is downloaded. build.cmd runs this after every game
# build, so the launcher is rebuilt with each update; it can also be run by itself:
#   powershell -ExecutionPolicy Bypass -File launcher\build-launcher.ps1 [-Shortcut]
# -Shortcut also puts "Gran Turismo 5 (PC)" on the desktop. An existing shortcut of that name that starts
# this install's GT5\play.bat is switched to the launcher.
param([switch]$Shortcut)
$ErrorActionPreference = "Continue"
$root = Split-Path $PSScriptRoot -Parent
$src = Join-Path $PSScriptRoot "GT5Launcher.cs"
# Windows of their own files (GT5Launcher.<name>.cs, parts of the same classes) are built into the same exe.
$srcs = @($src) + @(Get-ChildItem -LiteralPath $PSScriptRoot -Filter "GT5Launcher.*.cs" -File -ErrorAction SilentlyContinue | ForEach-Object { $_.FullName })
$exe = Join-Path $root "GT5Launcher.exe"
$csc = @("$env:WINDIR\Microsoft.NET\Framework64\v4.0.30319\csc.exe", "$env:WINDIR\Microsoft.NET\Framework\v4.0.30319\csc.exe") |
       Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $csc) { Write-Host "launcher: .NET Framework 4 isn't installed, so the launcher can't be built (GT5\play.bat still works)." -ForegroundColor Yellow; exit 0 }

# GT5Link.exe: online parties (the launcher's Online parties page starts it). A running one is set aside the same
# way as an open launcher below, and the set-aside file goes at the next build.
$linkSrc = Join-Path $PSScriptRoot "GT5Link.cs"
if (Test-Path $linkSrc) {
    $linkExe = Join-Path $root "GT5Link.exe"
    Get-ChildItem -LiteralPath $root -Filter "GT5Link.exe.old*" -File -ErrorAction SilentlyContinue |
        ForEach-Object { Remove-Item -LiteralPath $_.FullName -Force -ErrorAction SilentlyContinue }
    Get-ChildItem -LiteralPath $root -Filter "GT5Link.new-*.exe" -File -ErrorAction SilentlyContinue |
        ForEach-Object { Remove-Item -LiteralPath $_.FullName -Force -ErrorAction SilentlyContinue }
    # Built next to where it goes, not in %TEMP%: with a space in the Windows user name, %TEMP% holds a short
    # 8.3 name (NAME~1), and Windows PowerShell's -LiteralPath commands can refuse it ("An object at the specified
    # path ...\NAME~1 does not exist"), so the new exe never took its place and the install stopped.
    $linkTmp = Join-Path $root ("GT5Link.new-" + [guid]::NewGuid().ToString("N") + ".exe")
    $out = & $csc /nologo /target:exe /optimize+ /codepage:65001 "/out:$linkTmp" /r:System.Web.Extensions.dll $linkSrc 2>&1
    if ($LASTEXITCODE -ne 0 -or -not (Test-Path $linkTmp)) {
        Write-Host "launcher: building GT5Link.exe failed (online parties won't start; everything else works):" -ForegroundColor Yellow
        $out | ForEach-Object { Write-Host "  $_" }
    } else {
        try { Move-Item -LiteralPath $linkTmp -Destination $linkExe -Force -ErrorAction Stop }
        catch {
            $old = "$linkExe.old-" + (Get-Date -Format "yyyyMMddHHmmss")
            try {
                Rename-Item -LiteralPath $linkExe -NewName (Split-Path $old -Leaf) -ErrorAction Stop
                Move-Item -LiteralPath $linkTmp -Destination $linkExe -ErrorAction Stop
            } catch {
                Remove-Item -LiteralPath $linkTmp -ErrorAction SilentlyContinue
                Write-Host "launcher: GT5Link.exe couldn't be replaced ($($_.Exception.Message)); the next update tries again." -ForegroundColor Yellow
            }
        }
    }
}

# The icon: the game's own, made from your disc's ICON0.PNG (the installer makes the same one).
$icon = Join-Path $root "tools\gt5.ico"
$png = Join-Path $root "GT5\vfs\PS3_GAME\ICON0.PNG"
if (-not (Test-Path $png)) { $png = Join-Path $root "vfs\PS3_GAME\ICON0.PNG" }   # a bare GT5 folder
if ((Test-Path $png) -and -not (Test-Path $icon)) {
    try {
        New-Item -ItemType Directory -Force (Split-Path $icon) | Out-Null
        Add-Type -AssemblyName System.Drawing
        $img = [Drawing.Image]::FromFile($png); $bmp = New-Object Drawing.Bitmap 256, 256
        $g = [Drawing.Graphics]::FromImage($bmp); $g.InterpolationMode = "HighQualityBicubic"; $g.Clear([Drawing.Color]::Transparent)
        $h = [int](256 * $img.Height / $img.Width); $g.DrawImage($img, 0, [int]((256 - $h) / 2), 256, $h)
        $ms = New-Object IO.MemoryStream; $bmp.Save($ms, [Drawing.Imaging.ImageFormat]::Png); $data = $ms.ToArray(); $img.Dispose()
        $o = New-Object IO.MemoryStream; $w = New-Object IO.BinaryWriter($o)
        $w.Write([uint16]0); $w.Write([uint16]1); $w.Write([uint16]1)
        $w.Write([byte]0); $w.Write([byte]0); $w.Write([byte]0); $w.Write([byte]0)
        $w.Write([uint16]1); $w.Write([uint16]32); $w.Write([uint32]$data.Length); $w.Write([uint32]22); $w.Write($data)
        [IO.File]::WriteAllBytes($icon, $o.ToArray())
    } catch {}
}

# GT5CourseMaker.exe: the track editor (the Mods page's Course Maker button starts it). Its own script builds it
# from coursemaker\*.cs the same way: an open one is set aside, and set-aside files go at the next build.
$cmBuild = Join-Path $root "coursemaker\build-coursemaker.ps1"
if (Test-Path -LiteralPath $cmBuild) { & $cmBuild }

# Launchers an earlier build set aside because they were open (below): gone once nothing runs them.
Get-ChildItem -LiteralPath $root -Filter "GT5Launcher.exe.old*" -File -ErrorAction SilentlyContinue |
    ForEach-Object { Remove-Item -LiteralPath $_.FullName -Force -ErrorAction SilentlyContinue }
Get-ChildItem -LiteralPath $root -Filter "GT5Launcher.new-*.exe" -File -ErrorAction SilentlyContinue |
    ForEach-Object { Remove-Item -LiteralPath $_.FullName -Force -ErrorAction SilentlyContinue }
# Built next to where it goes, not in %TEMP%: with a space in the Windows user name, %TEMP% holds a short
# 8.3 name (NAME~1), and Windows PowerShell's -LiteralPath commands can refuse it ("An object at the specified
# path ...\NAME~1 does not exist"), so the new exe never took its place and the install stopped.
$tmp = Join-Path $root ("GT5Launcher.new-" + [guid]::NewGuid().ToString("N") + ".exe")
$cscArgs = @("/nologo", "/target:winexe", "/optimize+", "/codepage:65001", "/out:$tmp",
             "/r:System.dll", "/r:System.Drawing.dll", "/r:System.Windows.Forms.dll", "/r:System.Web.Extensions.dll")
if (Test-Path $icon) { $cscArgs += "/win32icon:$icon" }
# The launcher's translations (GT5\lang\<code>.txt, shared with the in-game menu), built into the exe.
foreach ($langDir in @((Join-Path $root "GT5\lang"), (Join-Path (Split-Path $root -Parent) "GT5\lang"))) {
    if (-not (Test-Path -LiteralPath $langDir)) { continue }
    Get-ChildItem -LiteralPath $langDir -Filter "*.txt" -File | Where-Object { $_.Name -ne "strings_en.txt" } |
        ForEach-Object { $cscArgs += ("/resource:" + $_.FullName + ",lang." + $_.Name.ToLowerInvariant()) }
    break
}
$out = & $csc @cscArgs $srcs 2>&1
if ($LASTEXITCODE -ne 0 -or -not (Test-Path $tmp)) {
    Write-Host "launcher: building it failed (GT5\play.bat still works):" -ForegroundColor Yellow
    $out | ForEach-Object { Write-Host "  $_" }
    exit 0
}
try {
    Move-Item -LiteralPath $tmp -Destination $exe -Force -ErrorAction Stop
    Write-Host "launcher: built GT5Launcher.exe"
} catch {
    # It is open (a player keeps it open for days). Windows lets a running program's file be renamed: the open one
    # goes on from GT5Launcher.exe.old, the new one takes its name, and the next start is the new one (the old file
    # goes at the next build).
    $old = "$exe.old"
    if (Test-Path -LiteralPath $old) { $old = "$exe.old-" + (Get-Date -Format "yyyyMMddHHmmss") }
    try {
        Rename-Item -LiteralPath $exe -NewName (Split-Path $old -Leaf) -ErrorAction Stop
        Move-Item -LiteralPath $tmp -Destination $exe -ErrorAction Stop
        Write-Host "launcher: built GT5Launcher.exe (the open one is set aside as $(Split-Path $old -Leaf) until it closes)"
    } catch {
        if ((Test-Path -LiteralPath $old) -and -not (Test-Path -LiteralPath $exe)) { Rename-Item -LiteralPath $old -NewName "GT5Launcher.exe" -ErrorAction SilentlyContinue }
        Remove-Item -LiteralPath $tmp -ErrorAction SilentlyContinue
        Write-Host "launcher: GT5Launcher.exe couldn't be replaced ($($_.Exception.Message)); the next update tries again." -ForegroundColor Yellow
        exit 0
    }
}

# The desktop shortcut.
try {
    $desk = [Environment]::GetFolderPath("Desktop")
    $lnkPath = Join-Path $desk "Gran Turismo 5 (PC).lnk"
    $ws = New-Object -ComObject WScript.Shell
    $make = $Shortcut
    if (Test-Path $lnkPath) {
        $old = $ws.CreateShortcut($lnkPath)
        $make = $make -or ($old.TargetPath -ieq (Join-Path $root "GT5\play.bat"))
    }
    if ($make) {
        $l = $ws.CreateShortcut($lnkPath)
        $l.TargetPath = $exe; $l.WorkingDirectory = $root; $l.WindowStyle = 1
        $l.Description = "Gran Turismo 5 for PC: settings, play, updates"
        if (Test-Path $icon) { $l.IconLocation = "$icon,0" }
        $l.Save()
        Write-Host "launcher: the desktop shortcut 'Gran Turismo 5 (PC)' opens the launcher"
    }
} catch {}
exit 0
