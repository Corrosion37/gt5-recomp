# Runs the build for build.cmd (inside its Visual Studio environment) and recovers from a crashed or
# damaged compile, which heavy parallel builds do now and then, especially on some 13th/14th-gen Intel
# CPUs: a compiler crash leaves no object and is simply redone; a damaged object (the link then fails
# with undefined "llvm." symbols) is deleted so it gets compiled again. Each retry halves the jobs.
#   build_run.ps1 -Jobs <n> [targets...]      (the whole output also goes to build\last_build.log)
param([int]$Jobs = 8, [Parameter(ValueFromRemainingArguments = $true)][string[]]$Targets)
$build = Join-Path (Split-Path $PSScriptRoot -Parent) "build"
$log = Join-Path $build "last_build.log"

# The compiler's warnings go to build\last_build.log (the whole output, as before) but not to the screen, and so not
# into the update window's GT5\logs\update.log: the runtime's -Wall is clang-cl's /Wall (every warning clang has), some
# 15,000 warnings and 40,000 lines of source excerpts in a full runtime build. A warning's excerpt lines, its notes and
# its "In file included from" lines go with it; errors with all of theirs, ninja's [n/total] lines and every other line
# are shown as before. GT5_BUILD_WARNINGS=1 shows the warnings too.
$showWarnings = $env:GT5_BUILD_WARNINGS -and $env:GT5_BUILD_WARNINGS -ne "0"
function Select-BuildLines {
    begin { $drop = $false; $inc = New-Object System.Collections.Generic.List[string]; $left = 0 }
    process {
        $l = [string]$_
        if ($showWarnings) { return $l }
        if ($l.StartsWith("In file included from ")) { $inc.Add($l); return }
        if ($l.StartsWith("clang-cl: warning: ")) { $drop = $true; $left++; return }   # e.g. an option it ignores
        if ($l -match '(\(\d+,\d+\)|:\d+:\d+): (warning|note|error|fatal error):') {
            $kind = $Matches[2]
            if ($kind -eq "warning") { $drop = $true; $left++ } elseif ($kind -ne "note") { $drop = $false }
            if ($drop) { $inc.Clear(); return }
        }
        elseif ($l -match '^\s*\d*\s*\|') { if ($drop) { return } }                  # a source excerpt line
        elseif ($l -match '^\d+ warnings? generated\.$') { $drop = $false; return }   # (not when errors are counted too)
        else { $drop = $false }
        foreach ($x in $inc) { $x }
        $inc.Clear()
        $l
    }
    end {
        foreach ($x in $inc) { $x }
        if ($left -gt 0) { "($left compiler warnings are not shown here; build\last_build.log has the whole output.)" }
    }
}

# Processors this PC's check found calculating wrongly are left out of the compiler too, also in a build started by
# hand (the install's pc-check.ps1 says why). When the build stops the way a wrong calculation makes it stop (a
# compiler crash, a damaged object), the processors are checked again before the next try.
$base = Split-Path (Split-Path $PSScriptRoot -Parent) -Parent
$pcCheck = Join-Path $base "pc-check.ps1"
$pcPy = Join-Path $base "venv\Scripts\python.exe"
if (-not (Test-Path -LiteralPath $pcPy)) { $pcPy = Join-Path $base "tools\python\python.exe" }
$pcAgain = $false
if (Test-Path -LiteralPath $pcCheck) {
    . $pcCheck
    $pcNote = Use-KnownGoodProcessors -Base $base
    if ($pcNote) { Write-Host $pcNote }
}

function Invoke-Build([int]$j) {
    $t = if ($Targets) { " --target " + ($Targets -join " ") } else { "" }
    cmd /c "cmake --build `"$build`" -j $j$t 2>&1" | Tee-Object -FilePath $log | Select-BuildLines | Out-Host
    return $LASTEXITCODE
}

# Objects the linker found calling "llvm.*" (compiler-internal names): written damaged, so delete them.
function Remove-DamagedObjects {
    $bad = @{}; $inLlvm = $false
    foreach ($l in (Get-Content -LiteralPath $log -ErrorAction SilentlyContinue)) {
        if ($l -match 'error: undefined symbol: (\S+)') { $inLlvm = $Matches[1].StartsWith("llvm.") }
        elseif ($inLlvm -and $l -match '>>>\s+(\S+\.obj):') { $bad[$Matches[1]] = $true }
    }
    foreach ($o in $bad.Keys) {
        $p = Join-Path $build $o
        if (Test-Path -LiteralPath $p) { Remove-Item -LiteralPath $p -Force; Write-Host "  removed damaged $o (it will be compiled again)" }
    }
}

# A GT5\spu from an older version may have a closed permission list ("Access is denied" from ninja).
& (Join-Path $PSScriptRoot "fix_spu_access.ps1")
if ($LASTEXITCODE -ne 0) { exit 1 }
# The game's data: joins a GT.VOL split by a FAT32 dump, and says when it's missing (the build itself
# doesn't need it, so this never stops the build).
& (Join-Path $PSScriptRoot "fix_game_files.ps1")
$global:LASTEXITCODE = 0
# After a good build: Microsoft's Visual C++ runtime files beside gt5.exe from the compiler's own redistributable, so
# the game starts on a PC without (or with an old) Visual C++ Redistributable (copy_vcrt.ps1; it never stops the
# build), then the launcher (GT5Launcher.exe in the install folder), rebuilt with every update.
function Exit-Built {
    if (-not $Targets -or $Targets -contains "gt5") {
        try { & (Join-Path $PSScriptRoot "copy_vcrt.ps1") } catch { Write-Host "Visual C++ runtime: nothing was copied ($($_.Exception.Message))." }
        $global:LASTEXITCODE = 0
    }
    $lb = Join-Path (Split-Path (Split-Path $PSScriptRoot -Parent) -Parent) "launcher\build-launcher.ps1"
    if ((-not $Targets -or $Targets -contains "gt5") -and (Test-Path $lb)) { & $lb }
    exit 0
}
Write-Host "Building with $Jobs parallel jobs (set GT5_JOBS to change)."
if ((Invoke-Build $Jobs) -eq 0) { Exit-Built }
# Up to four retries: the linker names only a few files per error, so damaged objects surface one at a time.
foreach ($try in 1..4) {
    $Jobs = [math]::Max(1, [int][math]::Floor($Jobs / 2))
    Write-Host ""
    Write-Host "The build stopped. Trying again with $Jobs parallel jobs; it carries on where it stopped..." -ForegroundColor Yellow
    if (-not $pcAgain -and (Get-Command Test-WrongCalculation -ErrorAction SilentlyContinue) -and
        (Test-WrongCalculation -Lines @(Get-Content -LiteralPath $log -ErrorAction SilentlyContinue))) {
        $pcAgain = $true
        Write-Host "The compiler crashed or wrote a damaged file: checking the processors first (under a minute)." -ForegroundColor Yellow
        $pcNote = Use-GoodProcessors -Base $base -Py $pcPy -Again
        if ($pcNote) { Write-Host $pcNote -ForegroundColor Yellow }
    }
    Remove-DamagedObjects
    if ((Invoke-Build $Jobs) -eq 0) { Exit-Built }
}
exit 1
