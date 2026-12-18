# Puts Microsoft's Visual C++ runtime files beside gt5.exe after a good build (build_run.ps1 runs it): msvcp140.dll,
# vcruntime140.dll and vcruntime140_1.dll, plus any other of Microsoft's msvcp140_*/vcruntime140_*/concrt140 files that
# gt5.exe or a gt5_upscale_*.dll plug-in names in its import table (none today).
#
# Why: the game is built with the DLL runtime (/MD), so Windows has to find these files. A PC that never installed
# Microsoft's Visual C++ 2015-2022 Redistributable (get-toolchain.ps1 builds without Visual Studio, which would have
# installed it) can't start the game at all ("was not found", 0xC0000135), and a PC with an older one (msvcp140
# below 14.40) risks a crash in the first std::mutex lock, as the game is compiled with newer MSVC headers. Windows
# looks in the exe's own folder first, so copies there settle both.
#
# Where from: only the redistributable folder of the MSVC the game was compiled with (Visual Studio: VCToolsRedistDir,
# then <VC>\Redist\MSVC\<version>\x64\Microsoft.VC14x.CRT; get-toolchain.ps1's tools: the same place in its msvc folder,
# when portable-msvc.py brought it), else LLVM's own copies beside clang-cl, and only when every file's own version is at
# least the compiler's (VCToolsVersion: the MSVC version of the headers). The folder's name is not the files' version
# (Visual Studio 17.14: folder 14.44.35112, files 14.44.35208, tools 14.44.35207). Never from System32. A file already
# beside gt5.exe that is as new or newer stays. When no folder qualifies nothing is copied and one line says so; the
# launcher then names a missing file if the PC lacks one. Nothing here ever stops a build: the exit code is always 0.
# The files are Microsoft's: they are copied on the player's own PC only, never committed or published (.gitignore,
# share_scan.py).
#
#   copy_vcrt.ps1 [-Build <folder>] [-ToolsDir <VCToolsInstallDir>] [-ToolsVersion <14.44.35207>]
#                 [-RedistDir <VCToolsRedistDir>] [-LlvmBin <clang-cl's folder>]
# The defaults are GT5\build and build.cmd's environment (Visual Studio's vcvars64.bat, or the portable tools).
# Tests: GT5\scripts\tests\test_copy_vcrt.ps1.
param(
    [string]$Build = "",
    [string]$ToolsDir = $env:VCToolsInstallDir,
    [string]$ToolsVersion = $env:VCToolsVersion,
    [string]$RedistDir = $env:VCToolsRedistDir,
    [string]$LlvmBin = ""
)
$ErrorActionPreference = "Continue"
if (-not $Build) { $Build = Join-Path (Split-Path $PSScriptRoot -Parent) "build" }
if (-not $LlvmBin -and $env:CLANGCL) { try { $LlvmBin = [IO.Path]::GetDirectoryName($env:CLANGCL) } catch { } }

# Always these three (gt5.exe imports them); the others only when a binary names them.
$Base = @("msvcp140.dll", "vcruntime140.dll", "vcruntime140_1.dll")
$Extra = @("msvcp140_1.dll", "msvcp140_2.dll", "msvcp140_atomic_wait.dll", "msvcp140_codecvt_ids.dll",
           "vcruntime140_threads.dll", "concrt140.dll")

# "14.44.35207" -> 14.44.35207 (major.minor.build), else $null.
function Get-Ver([string]$s) {
    if ("$s" -match '^\s*(\d+)\.(\d+)\.(\d+)') { return New-Object Version ([int]$Matches[1]), ([int]$Matches[2]), ([int]$Matches[3]) }
    return $null
}
# A file's own version (major.minor.build), else $null.
function Get-FileVer([string]$p) {
    try { $v = [Diagnostics.FileVersionInfo]::GetVersionInfo($p) } catch { return $null }
    if (-not ($v.FileMajorPart -or $v.FileMinorPart -or $v.FileBuildPart)) { return $null }
    return New-Object Version $v.FileMajorPart, $v.FileMinorPart, $v.FileBuildPart
}
# The DLL names a PE file imports (its import and delay-load tables), lower case; none when it can't be read.
# Only the headers and the name strings are read, so a 300 MB exe costs nothing.
function Get-Imports([string]$file) {
    $names = New-Object Collections.Generic.List[string]
    $fs = $null
    try {
        $fs = [IO.File]::Open($file, [IO.FileMode]::Open, [IO.FileAccess]::Read, [IO.FileShare]::ReadWrite)
        $br = New-Object IO.BinaryReader($fs)
        $fs.Position = 0x3C; $pe = $br.ReadInt32()
        $fs.Position = $pe; if ($br.ReadUInt32() -ne 0x4550) { return @() }          # "PE\0\0"
        $fs.Position = $pe + 6; $nsec = $br.ReadUInt16()
        $fs.Position = $pe + 20; $optSize = $br.ReadUInt16()
        $opt = $pe + 24
        $fs.Position = $opt; $magic = $br.ReadUInt16()
        $dirs = if ($magic -eq 0x20B) { $opt + 112 } else { $opt + 96 }             # PE32+ / PE32 data directories
        $fs.Position = $dirs + 1 * 8; $impRva = $br.ReadUInt32()
        $fs.Position = $dirs + 13 * 8; $delayRva = $br.ReadUInt32()
        $secs = @()
        for ($i = 0; $i -lt $nsec; $i++) {
            $fs.Position = $opt + $optSize + 40 * $i + 8
            $vsize = $br.ReadUInt32(); $va = $br.ReadUInt32(); $rawSize = $br.ReadUInt32(); $raw = $br.ReadUInt32()
            $secs += , @([int64]$va, [int64][math]::Max($vsize, $rawSize), [int64]$raw)
        }
        $toOff = { param([int64]$rva) foreach ($s in $secs) { if ($rva -ge $s[0] -and $rva -lt $s[0] + $s[1]) { return $rva - $s[0] + $s[2] } }; return -1 }
        # (import table: 20-byte entries, the name's RVA at 12; delay-load table: 32-byte entries, the name's RVA at 4)
        foreach ($t in @(@($impRva, 20, 12), @($delayRva, 32, 4))) {
            if (-not $t[0]) { continue }
            $o = & $toOff $t[0]
            if ($o -lt 0) { continue }
            for ($k = 0; $k -lt 1024; $k++) {
                $fs.Position = $o + $t[1] * $k
                $d = $br.ReadBytes($t[1])
                if ($d.Length -lt $t[1] -or @($d -ne 0).Count -eq 0) { break }       # an entry of zeros ends the table
                $no = & $toOff ([BitConverter]::ToUInt32($d, $t[2]))
                if ($no -lt 0) { continue }
                $fs.Position = $no
                $b = $br.ReadBytes(260)
                $n = [Array]::IndexOf($b, [byte]0)
                if ($n -lt 0) { $n = $b.Length }
                if ($n -gt 0) { $names.Add([Text.Encoding]::ASCII.GetString($b, 0, $n).ToLowerInvariant()) }
            }
        }
    } catch { } finally { if ($fs) { $fs.Dispose() } }
    return $names.ToArray()
}

function Write-Vcrt([string]$m) { Write-Host "Visual C++ runtime: $m" }

function Invoke-CopyVcrt {
    $exe = Join-Path $Build "gt5.exe"
    if (-not [IO.File]::Exists($exe)) { return }                                 # nothing built to put them beside

    # The MSVC the game was compiled with: VCToolsVersion and VCToolsInstallDir's folder name, the higher when they
    # differ (build.cmd's portable tools set only the folder; a Visual Studio prompt it was started from may have
    # left VCToolsVersion behind).
    $toolVer = Get-Ver $ToolsVersion
    $tools = "$ToolsDir".Trim().TrimEnd('\', '/')
    $leafVer = if ($tools) { Get-Ver ([IO.Path]::GetFileName($tools)) } else { $null }
    if ($leafVer -and (-not $toolVer -or $leafVer -gt $toolVer)) { $toolVer = $leafVer }
    if (-not $toolVer) {
        Write-Vcrt "the compiler's MSVC version isn't known here, so no runtime files were put beside gt5.exe; the game uses the Visual C++ Redistributable installed in Windows."
        return
    }

    # The files to bring: the three, and any other runtime file the exe or a plug-in imports.
    $need = New-Object Collections.Generic.List[string]
    foreach ($f in $Base) { $need.Add($f) }
    $bins = @($exe) + @(Get-ChildItem -LiteralPath $Build -Filter "gt5_upscale_*.dll" -File -ErrorAction SilentlyContinue | ForEach-Object { $_.FullName })
    foreach ($b in $bins) { foreach ($n in (Get-Imports $b)) { if ($Extra -contains $n -and -not $need.Contains($n)) { $need.Add($n) } } }

    # The folders that may have them, in order of preference.
    $cands = New-Object Collections.Generic.List[object]
    $seen = @{}
    $addCrt = {
        param([string]$redist, [string]$what)
        if (-not $redist) { return }
        $x64 = Join-Path $redist.TrimEnd('\', '/') "x64"
        if (-not [IO.Directory]::Exists($x64)) { return }
        foreach ($d in @(Get-ChildItem -LiteralPath $x64 -Directory -Filter "Microsoft.VC14*.CRT" -ErrorAction SilentlyContinue | Sort-Object Name -Descending)) {
            $k = $d.FullName.ToLowerInvariant()
            if (-not $seen.ContainsKey($k)) { $seen[$k] = 1; $cands.Add(@{ Dir = $d.FullName; What = $what }) }
        }
    }
    & $addCrt $RedistDir "the compiler's redistributable folder"
    if ($tools) {
        # <VC>\Tools\MSVC\<version> -> <VC>\Redist\MSVC\<each version>, newest first
        $vc = [IO.Path]::GetDirectoryName([IO.Path]::GetDirectoryName([IO.Path]::GetDirectoryName($tools)))
        if ($vc) {
            $rr = Join-Path (Join-Path $vc "Redist") "MSVC"
            if ([IO.Directory]::Exists($rr)) {
                $vers = @(Get-ChildItem -LiteralPath $rr -Directory -ErrorAction SilentlyContinue | Where-Object { Get-Ver $_.Name } |
                          Sort-Object { Get-Ver $_.Name } -Descending)
                foreach ($d in $vers) { & $addCrt $d.FullName "the compiler's redistributable folder" }
            }
        }
    }
    if ($LlvmBin -and [IO.Directory]::Exists($LlvmBin)) { $cands.Add(@{ Dir = $LlvmBin.TrimEnd('\', '/'); What = "LLVM's own copies" }) }

    # The first folder with every file, each at least the compiler's version.
    $pick = $null; $older = $null
    foreach ($c in $cands) {
        $ok = $true; $low = $null
        foreach ($f in $need) {
            $p = Join-Path $c.Dir $f
            $v = if ([IO.File]::Exists($p)) { Get-FileVer $p } else { $null }
            if (-not $v) { $ok = $false; break }
            if ($v -lt $toolVer) { $ok = $false; if (-not $low -or $v -lt $low) { $low = $v } }
        }
        if ($ok) { $pick = $c; break }
        if ($low -and (-not $older -or $low -gt $older)) { $older = $low }
    }
    if (-not $pick) {
        $was = if ($older) { " (the ones found are $older)" } else { "" }
        Write-Vcrt "no copy of version $toolVer or newer came with the compiler$was, so none were put beside gt5.exe; the game uses the Visual C++ Redistributable installed in Windows."
        return
    }

    $copied = @(); $kept = @(); $failed = @(); $why = ""; $ver = $null
    foreach ($f in $need) {
        $src = Join-Path $pick.Dir $f
        $dst = Join-Path $Build $f
        $sv = Get-FileVer $src
        if (-not $ver -or $sv -gt $ver) { $ver = $sv }
        if ([IO.File]::Exists($dst)) {
            $dv = Get-FileVer $dst
            if ($dv -and $dv -ge $sv) { $kept += $f; continue }
        }
        try { [IO.File]::Copy($src, $dst, $true); $copied += $f }
        catch {
            $failed += $f
            $e = $_.Exception; while ($e.InnerException) { $e = $e.InnerException }
            if (-not $why) { $why = $e.Message }
        }
    }
    if ($copied) { Write-Vcrt "put $($copied -join ', ') ($ver) beside gt5.exe, from $($pick.What) ($($pick.Dir))." }
    elseif (-not $failed) { Write-Vcrt "the files beside gt5.exe are up to date ($($kept -join ', '))." }
    if ($failed) { Write-Vcrt "couldn't put $($failed -join ', ') beside gt5.exe ($why); the game uses the copy there or the one installed in Windows." }
}

try { Invoke-CopyVcrt }
catch { Write-Vcrt "nothing was copied ($($_.Exception.Message)); the game uses the Visual C++ Redistributable installed in Windows." }
exit 0
