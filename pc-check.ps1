# Keeps the install, the build and the game off processors that calculate wrongly. Dot-sourced by setup.ps1,
# update.ps1, GT5-Installer.bat and GT5\scripts\build_run.ps1; by hand:
#   powershell -ExecutionPolicy Bypass -File pc-check.ps1         (runs the check and prints the result)
#   powershell -ExecutionPolicy Bypass -File pc-check.ps1 -Save   (runs it afresh and keeps the result, as the
#                                                                   launcher's "Check again" does)
#
# Why: the game is built on your PC by long calculations (git unpacking the code, Python tools that turn the
# game's code into C++, then the compiler). They assume every processor gives the right answer. On some PCs one
# or two cores don't: git then says a download is damaged ("inflate: data stream error", "bad object"), a tool
# stops with an error that makes no sense, the compiler crashes, or, worse, a wrong result goes unnoticed into
# the game. Seen on 13th and 14th generation Intel desktop processors.
#
# What it does: GT5\scripts\pc_check.py gives the same small jobs to every logical processor, all busy at once as
# in a build (git packing generated files, the compiler compiling one fixed source, Python work like the lift's;
# under a minute), and compares the answers. If all agree, nothing changes. If some processors give errors or
# different answers, they and the other half of their core are left out: this process and everything it starts
# (git, the code generation, the compiler) keep to the processors that passed; the launcher and the game read
# the same result. The result is kept in .gt5\pc-check.json. It is checked again after 30 days, and at once when
# a step fails the way a wrong calculation makes things fail (Test-WrongCalculation below). A processor that
# failed stays out until a fresh check passes it ("Check again" on the launcher's Play page, or -Save above).
# Fixing the PC is the real cure (the newest BIOS, the processor maker's default settings, no overclock, the
# maker's warranty); the port just doesn't let it break the install.

function Get-PcCheckPc {
    # This PC as the kept result names it: the processor's name and how many logical processors it has.
    $cpu = ""
    try { $cpu = "$((Get-CimInstance Win32_Processor -ErrorAction Stop | Select-Object -First 1).Name)".Trim() } catch { }
    @{ processor = $cpu; logical = [Environment]::ProcessorCount }
}

function Read-PcCheck {
    # The kept result for this PC, however old, or $null (none, unreadable, or made on another processor).
    param([string]$Base, $Pc = $null)
    if (-not $Pc) { $Pc = Get-PcCheckPc }
    $rec = Join-Path $Base ".gt5\pc-check.json"
    if (-not (Test-Path -LiteralPath $rec)) { return $null }
    try {
        $r = Get-Content -LiteralPath $rec -Raw | ConvertFrom-Json
        if ("$($r.processor)" -ne $Pc.processor -or [int]$r.logical -ne $Pc.logical) { return $null }
        $when = [datetime]::MinValue
        try { $when = [datetime]$r.when } catch { }
        # the jobs it ran (a check from before v0.1.222 ran only the Python one)
        $jobs = @("lift")
        if ($null -ne $r.jobs) { $jobs = @($r.jobs | ForEach-Object { "$_" }) }
        return @{ bad = @($r.bad | Where-Object { $null -ne $_ } | ForEach-Object { [int]$_ }); when = $when
                  found = "$($r.found)"; jobs = $jobs }
    } catch { return $null }
}

function Set-ProcessorsLeftOut {
    # Keeps this process, and every program it starts from now on, off the processors in $Bad. Returns "" when
    # that is done, else why not.
    param([int[]]$Bad)
    $n = [Environment]::ProcessorCount
    $mask = [long]0
    for ($i = 0; $i -lt $n; $i++) { if ($Bad -notcontains $i) { $mask = $mask -bor ([long]1 -shl $i) } }
    try {
        $p = [Diagnostics.Process]::GetCurrentProcess()
        $cur = [long]$p.ProcessorAffinity
        if (($cur -band $mask) -ne 0) { $mask = $cur -band $mask }     # inside a limit somebody already set
        if ($mask -ne $cur) { $p.ProcessorAffinity = [IntPtr]$mask }
        return ""
    } catch { return $_.Exception.Message }
}

function Get-LeftOutNote {
    # Leaves $Bad out and returns the sentence for the player.
    param([int[]]$Bad)
    $good = [Environment]::ProcessorCount - $Bad.Count
    if ($good -lt 2) {
        return "Most processors failed the check. The install may not finish. See README.md: A processor that calculates wrongly"
    }
    $err = Set-ProcessorsLeftOut -Bad $Bad
    $which = if ($Bad.Count -eq 1) { "Processor $($Bad[0])" } else { "Processors $($Bad -join ', ')" }
    if ($err) { return "$which failed the check but couldn't be left out ($err)." }
    return "$which failed the check and won't be used. See README.md: A processor that calculates wrongly"
}

function Use-KnownGoodProcessors {
    # Quick, without a check: leaves out the processors the kept result names, however old it is. For work that
    # comes before the check is due or can run (git at the start of an update, a build started by hand).
    # Returns a sentence for the player when processors were left out, else nothing.
    param([string]$Base)
    $n = [Environment]::ProcessorCount
    if ($n -lt 3 -or $n -gt 64) { return }
    $r = Read-PcCheck -Base $Base
    if (-not $r -or -not $r.bad.Count) { return }
    return (Get-LeftOutNote -Bad $r.bad)
}

function Use-GoodProcessors {
    # Runs the check when it is due (no result kept for this PC, one older than 30 days, -Again after a failure that
    # looks like a wrong calculation, -Fresh to start over) and leaves out the processors that failed.
    # Returns a sentence for the player when processors were left out, else nothing. -Show prints the check's table.
    param([string]$Base, [string]$Py, [switch]$Again, [switch]$Fresh, [switch]$Show)
    $script = Join-Path $Base "GT5\scripts\pc_check.py"
    $n = [Environment]::ProcessorCount
    if ($n -lt 3 -or $n -gt 64) { return }      # nothing to choose from, or more than one processor group
    $pc = Get-PcCheckPc
    $kept = Read-PcCheck -Base $Base -Pc $pc
    # (arrays set one by one: "$x = if ... { @() }" would make an empty one $null)
    $old = @()
    if ($kept) { $old = @($kept.bad) }
    $bad = $null
    if ($kept -and -not $Again -and -not $Fresh -and ((Get-Date) - $kept.when).TotalDays -lt 30) { $bad = $old }
    $canRun = $Py -and (Test-Path -LiteralPath $script) -and (Test-Path -LiteralPath $Py)
    if ($null -eq $bad -and -not $canRun) { $bad = $old }      # the check can't run yet: keep to what is known
    if ($null -ne $bad -and $kept -and $canRun -and -not $Again -and -not $Fresh) {
        # Due too when a job the kept check couldn't run can run now (git or the compiler weren't there yet, or an
        # older check ran only the Python job).
        $now = @("$(& $Py -I $script --list-jobs 2>$null)".Trim() -split '\s+' | Where-Object { $_ })
        if (@($now | Where-Object { $kept.jobs -notcontains $_ }).Count) { $bad = $null }
    }
    if ($null -eq $bad) {
        Write-Host "            Checking this PC (under a minute)..."
        $tmp = Join-Path ([IO.Path]::GetTempPath()) ("gt5_pc_check_" + [guid]::NewGuid().ToString("N") + ".json")
        $a = @("-I", "-X", "utf8", $script, "--json", $tmp)
        if ($Again -or $Fresh) { $a += @("--rounds", "6", "--rounds-other", "2") }
        $out = @(& $Py @a)
        $code = $LASTEXITCODE
        if ($Show) { $out | ForEach-Object { Write-Host "            $_" } }
        $j = $null
        try { if (Test-Path -LiteralPath $tmp) { $j = Get-Content -LiteralPath $tmp -Raw | ConvertFrom-Json } } catch { }
        Remove-Item -LiteralPath $tmp -Force -ErrorAction SilentlyContinue
        if (-not $j -or $code -eq 2) {
            Write-Host "            The check couldn't run."
            $bad = $old
        } else {
            # the whole core of each processor that went wrong (pc_check.py's leave_out; older ones: just those)
            $new = @($j.bad.PSObject.Properties | ForEach-Object { [int]$_.Name })
            if ($null -ne $j.leave_out) { $new = @($j.leave_out | ForEach-Object { [int]$_ }) }
            # A processor that failed once stays out (the faults come and go) until a fresh check passes it.
            $bad = @(@($old) + @($new) | Sort-Object -Unique)
            if ($Fresh) { $bad = @($new | Sort-Object -Unique) }
            $found = if ($new.Count) { (Get-Date).ToString("yyyy-MM-dd") } elseif ($bad.Count -and $kept) { $kept.found } else { "" }
            $result = @($out | Where-Object { "$_" -match '^(RESULT|  processor|To leave out)' } | ForEach-Object { "$_".Trim() })
            try {
                New-Item -ItemType Directory -Force (Join-Path $Base ".gt5") | Out-Null
                $save = [ordered]@{ when = (Get-Date).ToString("s"); processor = $pc.processor; logical = $n
                                    bad = @($bad); found = "$found"; jobs = @($j.jobs); result = @($result) } | ConvertTo-Json
                [IO.File]::WriteAllText((Join-Path $Base ".gt5\pc-check.json"), $save)
            } catch { }
            if (-not $bad.Count) { Write-Host "            Passed" }
        }
    }
    if (-not $bad.Count) { return }
    return (Get-LeftOutNote -Bad $bad)
}

function Test-WrongCalculation {
    # Whether a failed step's output looks like a processor calculating wrongly, not like the network or a full
    # disk: git finding data it unpacked or packed itself damaged, the compiler or another tool crashing.
    param([object[]]$Lines)
    $t = (@($Lines) | ForEach-Object { "$_" }) -join "`n"
    if (-not $t) { return $false }
    $damage = 'inflate: data stream error|inflate returned|invalid distance too far back|incorrect data check|' +
              'incorrect header check|invalid (stored block lengths|block type|code lengths set|literal/lengths set|distances set)|' +
              'pack has bad object|bad object|is corrupt|corrupt (loose )?object|hash mismatch|SHA1 COLLISION|' +
              'does not match index|delta replay|serious inflate inconsistency|unknown object type|unable to unpack .* header'
    $crash = 'PLEASE submit a bug report|clang frontend command failed|Stack dump:|LLVM ERROR|Internal compiler error|' +
             'fatal error C1001|Exception Code: 0x[cC]000001[dD]|Illegal instruction|error: undefined symbol: llvm\.'
    $net = 'early EOF|unexpected disconnect|Could not resolve host|Failed to connect|timed out|Connection (was )?(reset|refused)|' +
           'SSL|schannel|RPC failed|remote end hung up|unable to access|HTTP [45][0-9][0-9]'
    if ($t -match $damage -or $t -match $crash) { return $true }
    return ($t -match 'index-pack failed|invalid index-pack output|unpack-objects failed' -and $t -notmatch $net)
}

# Run by itself: the check, in full, and what the port would do about it; with -Save a fresh check that is kept.
if ($MyInvocation.InvocationName -ne '.') {
    $base = $PSScriptRoot
    $py = Join-Path $base "venv\Scripts\python.exe"
    if (-not (Test-Path -LiteralPath $py)) { $py = Join-Path $base "tools\python\python.exe" }
    if (-not (Test-Path -LiteralPath $py)) { Write-Host "Run setup.ps1 first: the check needs the port's Python."; exit 2 }
    if ($args -contains "-Save") {
        $note = Use-GoodProcessors -Base $base -Py $py -Fresh -Show
        if ($note) { Write-Host $note }
        exit 0
    }
    & $py -I -X utf8 (Join-Path $base "GT5\scripts\pc_check.py") @args
    exit $LASTEXITCODE
}
