# check-my-pc.ps1: what to expect from GT5 Recomp on this PC, before installing anything.
#
#   Right-click > Run with PowerShell, or:  powershell -ExecutionPolicy Bypass -File check-my-pc.ps1
#
# Reads the processor, the graphics card and its driver date, the memory, the free space on each drive, the Windows
# version and the screen, and says in plain words what to expect in races and where to start with the settings. The
# expectations come from players' reports (docs\WILL-IT-RUN.md); the processor and graphics card are judged by the
# same rules as the launcher's "Find my best settings" (launcher\GT5Launcher.cs, TuneRules), and the install time by
# the installer's own estimate (GT5-Installer.bat, Get-InstallMinutes). All of it is a rough guess.
#
# It installs nothing, changes nothing, needs no administrator rights and uses no network. Windows PowerShell 5.1.
#
# For trying the rules on other PCs (nothing is read from this one for what is given):
#   -AsCpu "AMD Ryzen 5 3600 6-Core Processor" -AsCores 6 -AsThreads 12 -AsGpu "NVIDIA GeForce GTX 1650" -AsVramGB 4
#   -NoAvx2 (as if the processor had no AVX2), -NoPause (don't wait for Enter at the end)
param([string]$AsCpu = "", [int]$AsCores = 0, [int]$AsThreads = 0, [int]$AsMhz = 0, [string]$AsGpu = "",
      [int]$AsVramGB = 0, [switch]$NoAvx2, [switch]$NoPause)

$ErrorActionPreference = "Continue"
$Opt = [Text.RegularExpressions.RegexOptions]'IgnoreCase, CultureInvariant'
function Test-Re([string]$s, [string]$re) { return [regex]::IsMatch("$s", $re, $Opt) }
function Get-Re([string]$s, [string]$re) { return [regex]::Match("$s", $re, $Opt) }
function Say([string]$s = "", [string]$c = "Gray") { Write-Host $s -ForegroundColor $c }
function Get-Digit([string]$s) { return [int]([string]$s[0]) }

# ---- the launcher's rules (GT5Launcher.cs, TuneRules), line for line ------------------------------------------------

# How fast one core of this processor runs the game, an i5-9400F = 100, from its name; the clock only for a name it
# doesn't know.
function Get-CpuIndex([string]$name, [int]$mhz) {
    $n = [regex]::Replace("$name", '\((R|TM)\)', '', $Opt)
    if (Test-Re $n 'AMD Custom APU (0405|0932)') { return 85 }          # Steam Deck
    $m = Get-Re $n 'Ryzen\s+(?:AI\s+)?(?:\d+\s+)?(?:PRO\s+)?(?:HX\s+)?(\d)(\d)(\d)(\d?)([A-Z0-9]*)'
    if ($m.Success -and -not (Test-Re $n 'Threadripper')) {
        $a = Get-Digit $m.Groups[1].Value; $c = Get-Digit $m.Groups[3].Value
        $suf = $m.Groups[5].Value.ToUpperInvariant()
        $ai = (Test-Re $n 'Ryzen\s+AI') -or $m.Groups[4].Value -eq ""
        if ($ai) { $zen = 170 }
        elseif ($a -eq 1) { $zen = 75 }
        elseif ($a -eq 2) { $zen = 82 }
        elseif ($a -eq 3) { $zen = if ($suf.StartsWith("G") -or $suf.StartsWith("U") -or $suf.StartsWith("H")) { 82 } else { 100 } }
        elseif ($a -eq 4) { $zen = 100 }
        elseif ($a -eq 5) { $zen = if ($suf.StartsWith("U") -and $c -eq 0) { 100 } else { 125 } }
        elseif ($a -eq 6) { $zen = 130 }
        elseif ($a -eq 7) { $zen = if ($suf -eq "" -or $suf.StartsWith("X")) { 155 } elseif ($c -le 2) { 100 } elseif ($c -eq 3) { 125 } else { 155 } }
        elseif ($a -eq 8) { $zen = 155 }
        else { $zen = 170 }
        $zen = [double]$zen
        if ($suf.Contains("X3D")) { $zen *= 1.12 }
        if ($suf.StartsWith("U")) { $zen *= 0.8 } elseif ($suf.StartsWith("H")) { $zen *= 0.92 }
        return [int][math]::Round($zen)
    }
    if (Test-Re $n 'Threadripper') { return 110 }
    if (Test-Re $n '\bFX-|\bA\d+-\d|Phenom|Athlon\s+(II|X\d)|Opteron') { return 50 }
    if (Test-Re $n 'Athlon') { return 70 }
    $m = Get-Re $n 'Core\s+Ultra\s+\d\s+(\d)(\d\d)([A-Z]*)'
    if ($m.Success) {
        $v = if ($m.Groups[1].Value -eq "1") { 140.0 } else { 160.0 }
        $suf = $m.Groups[3].Value.ToUpperInvariant()
        if ($suf.StartsWith("U") -or $suf.StartsWith("V")) { $v *= 0.85 } elseif ($suf.StartsWith("H")) { $v *= 0.92 }
        return [int][math]::Round($v)
    }
    $m = Get-Re $n '\bi[3579]-?\s*(\d{3,5})([A-Z]*)(\d?)'
    if ($m.Success) {
        $d = $m.Groups[1].Value; $suf = ($m.Groups[2].Value + $m.Groups[3].Value).ToUpperInvariant()
        if ($d.Length -eq 5) { $gen = [int]$d.Substring(0, 2) }
        elseif ($d.Length -eq 4 -and $d[0] -eq '1') { $gen = [int]$d.Substring(0, 2) }
        elseif ($d.Length -eq 4) { $gen = Get-Digit $d }
        else { $gen = 1 }
        $byGen = @(50, 50, 60, 65, 75, 78, 85, 90, 95, 100, 103, 120, 140, 155, 158)
        $v = [double]$byGen[[math]::Max(0, [math]::Min($byGen.Count - 1, $gen))]
        if ([regex]::IsMatch($suf, '^(U|Y|G\d|P)')) { $v *= 0.8 }
        elseif ($suf.StartsWith("H")) { $v *= 0.92 }
        elseif ($suf.StartsWith("T")) { $v *= 0.9 }
        return [int][math]::Round($v)
    }
    $m = Get-Re $n 'Xeon.*?E[357]-\d{4}\w*\s*v(\d)'
    if ($m.Success) {
        $byV = @(60, 60, 65, 75, 78, 85, 90)
        $v = [int]$m.Groups[1].Value
        $minus = if (Test-Re $n 'E[57]-') { 8 } else { 0 }
        return $byV[[math]::Max(0, [math]::Min($byV.Count - 1, $v))] - $minus
    }
    if (Test-Re $n 'Xeon.*?E[357]-\d{4}') { return 60 }
    if (Test-Re $n 'Xeon.*?\b(W-\d{4,5}|w[579]-)') { return 110 }
    if (Test-Re $n 'Xeon') { return 80 }
    if (Test-Re $n 'Pentium.*G\d{4}|Pentium\s+Gold') { return 85 }
    if (Test-Re $n 'Celeron|Pentium|Atom|Intel\s+Processor\s+N\d|\bN\d{3}\b') { return 55 }
    if ($mhz -gt 0) { return [math]::Max(50, [math]::Min(150, [int][math]::Truncate($mhz / 36))) }
    return 90
}

# 0 very light work only ... 4 plenty. Threads count too: the game keeps about six busy.
function Get-CpuTier([int]$idx, [int]$co, [int]$th, [bool]$avx2) {
    if (-not $avx2) { $idx = [math]::Min($idx, 85) }
    if ($th -le 0) { $th = 4 }
    if ($co -le 0) { $co = [math]::Max(1, [int][math]::Truncate($th / 2)) }
    if ($th -lt 4 -or $co -lt 2 -or $idx -lt 70) { return 0 }
    if ($co -le 4 -and $idx -lt 85) { return 0 }
    if ($co -le 4 -or $th -le 6 -or $idx -lt 95) { return 1 }
    if ($idx -lt 115) { return 2 }
    if ($idx -lt 145) { return 3 }
    return 4
}

# 0 integrated or very old ... 4 high end, from the name; the card's own memory where the name says nothing.
function Get-GpuTier([string]$name, [int]$mb) {
    $n = "$name".Trim()
    $byMem = if ($mb -ge 8192) { 3 } elseif ($mb -ge 6144) { 2 } elseif ($mb -ge 3072) { 1 } elseif ($mb -gt 0) { 0 } else { 1 }
    if ($n -eq "") { return $byMem }
    $laptop = Test-Re $n 'Laptop|Mobile|Max-Q|\b\d{3,4}M\b'
    $shared = $false
    $t = -1
    if (Test-Re $n 'Custom GPU (0405|0932)|Van Gogh|Sephiroth') { $t = 0; $shared = $true }
    elseif (Test-Re $n '\bArc\b') {
        $m = Get-Re $n '\b([AB])(\d)(\d\d)'
        if (-not $m.Success) { $t = 1 }
        elseif ($m.Groups[1].Value.ToUpperInvariant() -eq "B") { $t = 3 }
        elseif ($m.Groups[2].Value -eq "3") { $t = 1 }
        elseif ($m.Groups[2].Value -eq "5") { $t = 2 }
        else { $t = 3 }
    }
    elseif (Test-Re $n 'Intel') { $t = 0 }
    elseif (Test-Re $n 'Radeon\s+(\d)(\d)0M\b') {
        $m = Get-Re $n 'Radeon\s+(\d)(\d)0M\b'
        $t = if ((Get-Digit $m.Groups[1].Value) -ge 7) { 1 } else { 0 }
        $shared = $true
    }
    elseif (Test-Re $n 'Radeon(\s*\(TM\))?\s+(Graphics|Vega|R[2-7]\b)|Vega\s+\d+\s+Graphics') { $t = 0 }
    elseif (($m = Get-Re $n 'RX\s*(\d{3,4})\s*(XT|GRE|XTX)?').Success) {
        $num = [int]$m.Groups[1].Value
        if ($num -lt 1000) { $t = if ($num -ge 580 -or $num -eq 480) { 2 } elseif ($num -ge 570 -or $num -eq 470) { 1 } else { 0 } }
        elseif ($num -lt 6000) { $t = if ($num -ge 5700) { 3 } elseif ($num -ge 5500) { 2 } else { 1 } }
        elseif ($num -lt 7000) { $t = if ($num -ge 6800) { 4 } elseif ($num -ge 6600) { 3 } else { 1 } }
        elseif ($num -lt 8000) { $t = if ($num -ge 7700) { 4 } else { 3 } }
        else { $t = if ($num -ge 9070) { 4 } else { 3 } }
    }
    elseif (Test-Re $n '\b(R[579]|HD)\s+\d') { $t = 0 }
    elseif ((($m = Get-Re $n 'RTX\s*A?(\d{2})(\d0)').Success) -and -not (Test-Re $n 'Quadro')) {
        $series = [int]$m.Groups[1].Value; $model = [int]$m.Groups[2].Value
        if ($series -eq 20) { $t = if ($model -ge 70) { 3 } else { 2 } }
        elseif ($series -eq 30) { $t = if ($model -ge 80) { 4 } elseif ($model -ge 60) { 3 } else { 2 } }
        elseif ($series -eq 40) { $t = if ($model -ge 70) { 4 } elseif ($model -ge 60) { 3 } else { 2 } }
        elseif ($series -ge 50) { $t = if ($model -ge 70) { 4 } else { 3 } }
        else { $t = 3 }
    }
    elseif (($m = Get-Re $n 'GTX\s*(\d{3,4})\s*(Ti|SUPER)?').Success) {
        $num = [int]$m.Groups[1].Value
        $plus = $m.Groups[2].Success -and $m.Groups[2].Value -ne ""
        if ($num -ge 1600) { $t = if ($num -ge 1660) { 2 } elseif ($num -ge 1650) { if ($plus) { 2 } else { 1 } } else { 0 } }
        elseif ($num -ge 1000) { $t = if ($num -ge 1080) { 3 } elseif ($num -ge 1060) { 2 } elseif ($num -eq 1050 -and $plus) { 1 } else { 0 } }
        else { $t = if ($num -ge 960) { 1 } else { 0 } }
        if ($num -eq 1060 -and $mb -gt 0 -and $mb -lt 4096) { $t = 1 }
        if ($num -eq 980 -and $plus) { $t = 2 }
    }
    elseif (Test-Re $n '\b(GT|MX)\s*\d') { $t = 0 }
    elseif (Test-Re $n 'Quadro|RTX') { $t = 2 }
    if ($t -lt 0) { $t = $byMem }
    if ($laptop -and $t -gt 0 -and -not (Test-Re $n 'Radeon\s+\d{3}M')) { $t-- }
    if ($mb -gt 0 -and $mb -lt 2048 -and $t -gt 0 -and -not $shared) { $t = 0 }
    return $t
}

# ---- reading this PC ------------------------------------------------------------------------------------------------

# Call it inside @(...): one object comes back unrolled, and a CimInstance alone has no .Count.
function Get-Cim([string]$class) {
    try { return @(Get-CimInstance $class -ErrorAction Stop) } catch { }
    try { return @(Get-WmiObject $class -ErrorAction Stop) } catch { }
    return @()
}

# AVX2 and SSE4.2 as the installer asks Windows for them (GT5-Installer.bat, Get-PcProblem). An older Windows that
# doesn't know the entries answers no to all of them: then the processor is given the benefit of the doubt.
function Get-CpuFeatures {
    $r = @{ Avx2 = $true; Sse42 = $true; Known = $false }
    try {
        if (-not ("CheckMyPc.Cpu" -as [type])) {
            Add-Type -Namespace CheckMyPc -Name Cpu -MemberDefinition @'
[DllImport("kernel32.dll")] public static extern bool IsProcessorFeaturePresent(uint feature);
[DllImport("kernel32.dll")] public static extern ulong GetEnabledXStateFeatures();
'@
        }
        if (([CheckMyPc.Cpu]::GetEnabledXStateFeatures() -band 4) -eq 0) {
            $r.Avx2 = $false; $r.Known = $true
            if ([CheckMyPc.Cpu]::IsProcessorFeaturePresent(36) -or [CheckMyPc.Cpu]::IsProcessorFeaturePresent(37) -or [CheckMyPc.Cpu]::IsProcessorFeaturePresent(38)) {
                $r.Sse42 = [CheckMyPc.Cpu]::IsProcessorFeaturePresent(38)
            }
        }
        elseif ([CheckMyPc.Cpu]::IsProcessorFeaturePresent(39)) { $r.Avx2 = [CheckMyPc.Cpu]::IsProcessorFeaturePresent(40); $r.Known = $true }
    } catch { }
    return $r
}

# A graphics card's own memory in MB: the driver's entry in the registry (readable without administrator rights),
# else Windows' own figure (which stops at 4 GB).
function Get-VramMb($vc) {
    $mb = 0
    try {
        $cls = 'HKLM:\SYSTEM\CurrentControlSet\Control\Class\{4d36e968-e325-11ce-bfc1-08002be10318}'
        foreach ($k in @(Get-ChildItem $cls -ErrorAction SilentlyContinue)) {
            if ($k.PSChildName -notmatch '^\d{4}$') { continue }
            $p = Get-ItemProperty $k.PSPath -ErrorAction SilentlyContinue
            if (-not $p -or "$($p.DriverDesc)" -ne "$($vc.Name)") { continue }
            $q = $p.'HardwareInformation.qwMemorySize'
            if ($q) { $mb = [int]([uint64]$q / 1MB); break }
            $q = $p.'HardwareInformation.MemorySize'
            if ($q -is [byte[]] -and $q.Length -ge 4) { $mb = [int]([BitConverter]::ToUInt32($q, 0) / 1MB); break }
            if ($q -is [int] -or $q -is [long]) { $mb = [int]([uint64][uint32]$q / 1MB); break }
        }
    } catch { }
    if ($mb -le 0 -and $vc.AdapterRAM) { try { $mb = [int]([uint64][uint32]$vc.AdapterRAM / 1MB) } catch { } }
    return $mb
}

function Get-DriverDate($vc) {
    $d = $vc.DriverDate
    if ($d -is [datetime]) { return $d }
    if ("$d" -match '^\d{8}') { try { return [datetime]::ParseExact("$d".Substring(0, 8), "yyyyMMdd", [Globalization.CultureInfo]::InvariantCulture) } catch { } }
    return $null
}

# The installer's own estimate of its work on this PC, in minutes (GT5-Installer.bat, Get-InstallMinutes): the
# development PC's times scaled by a short single-thread loop and shared among the cores. Downloads come on top.
function Get-InstallMinutes([int]$cores, [int]$threads, [double]$ramBytes) {
    try {
        $best = 1e9
        for ($r = 0; $r -lt 3; $r++) {
            $sw = [Diagnostics.Stopwatch]::StartNew(); $x = 0
            for ($i = 0; $i -lt 1000000; $i++) { $x = ($x * 31 + $i) % 1000003 }
            $best = [math]::Min($best, $sw.Elapsed.TotalSeconds)
        }
        $speed = 0.142 / [math]::Max(0.001, $best)
        if ($threads -lt 1) { $threads = [Environment]::ProcessorCount }
        if ($cores -lt 1) { $cores = [math]::Max(1, [int]($threads / 2)) }
        $jobs = [math]::Min($threads, [math]::Max(1, [math]::Floor($ramBytes / 2GB)))
        $par = [math]::Min($jobs, $cores + 0.3 * [math]::Max(0, $threads - $cores))
        $build = 3550 / $speed / [math]::Max(1, $par * 0.7) + 80 / $speed + 20
        $lpar = [math]::Min(16, $cores + 0.3 * [math]::Max(0, $threads - $cores))
        $lift = (80 + 170 * 16 / [math]::Max(1, $lpar)) / $speed
        $other = 240 + 90 / $speed
        return [int]([math]::Ceiling(($build + $lift + $other) / 60 / 5) * 5)
    } catch { return 0 }
}

# ---- read --------------------------------------------------------------------------------------------------------------

$test = ($AsCpu -ne "" -or $AsGpu -ne "")
$procs = @(Get-Cim Win32_Processor)
$cpuName = if ($AsCpu) { $AsCpu } elseif ($procs.Count) { ("$($procs[0].Name)" -replace '\s+', ' ').Trim() } else { "" }
$cores = if ($AsCores) { $AsCores } else { [int](($procs | Measure-Object NumberOfCores -Sum).Sum) }
$threads = if ($AsThreads) { $AsThreads } else { [int](($procs | Measure-Object NumberOfLogicalProcessors -Sum).Sum) }
if ($threads -lt 1 -and -not $AsCpu) { $threads = [Environment]::ProcessorCount }
$mhz = if ($AsMhz) { $AsMhz } elseif ($procs.Count) { [int]$procs[0].MaxClockSpeed } else { 0 }
$feat = Get-CpuFeatures
if ($NoAvx2) { $feat.Avx2 = $false; $feat.Known = $true }
if ($AsCpu -and -not $NoAvx2) { $feat = @{ Avx2 = $true; Sse42 = $true; Known = $false } }

# Graphics cards: the real ones (not remote-desktop, mirror or other stand-in adapters), best first.
$cards = @()
foreach ($vc in @(Get-Cim Win32_VideoController)) {
    $nm = "$($vc.Name)".Trim()
    if ($nm -eq "" -or (Test-Re $nm 'Microsoft Basic|Remote|Virtual|Parsec|Citrix|DisplayLink|Mirage|Spacedesk|IddCx|Hyper-V|Meta ')) { continue }
    if ("$($vc.PNPDeviceID)" -like 'ROOT\*') { continue }
    $mb = Get-VramMb $vc
    $cards += [pscustomobject]@{ Name = $nm; Mb = $mb; Tier = (Get-GpuTier $nm $mb); Driver = "$($vc.DriverVersion)"
                                 Date = (Get-DriverDate $vc); W = [int]$vc.CurrentHorizontalResolution
                                 H = [int]$vc.CurrentVerticalResolution; Hz = [int]$vc.CurrentRefreshRate }
}
if ($AsGpu) {
    $mb = $AsVramGB * 1024
    $cards = @([pscustomobject]@{ Name = $AsGpu; Mb = $mb; Tier = (Get-GpuTier $AsGpu $mb); Driver = ""; Date = $null; W = 0; H = 0; Hz = 0 })
}
$cards = @($cards | Sort-Object Tier, Mb -Descending)
$gpu = if ($cards.Count) { $cards[0] } else { $null }
$screen = @($cards | Where-Object { $_.H -gt 0 } | Select-Object -First 1)

$ramBytes = 0.0
foreach ($pm in @(Get-Cim Win32_PhysicalMemory)) { $ramBytes += [double]$pm.Capacity }
if ($ramBytes -le 0) { $cs = @(Get-Cim Win32_ComputerSystem); if ($cs.Count) { $ramBytes = [double]$cs[0].TotalPhysicalMemory } }
$ramGB = [int][math]::Round($ramBytes / 1GB)

$disks = @(Get-Cim Win32_LogicalDisk | Where-Object { $_.DriveType -eq 3 -and $_.Size } | Sort-Object DeviceID)
$os = @(Get-Cim Win32_OperatingSystem)
$osName = if ($os.Count) { "$($os[0].Caption)".Trim() } else { "Windows" }
$build = if ($os.Count) { [int]$os[0].BuildNumber } else { [Environment]::OSVersion.Version.Build }
$osVer = [Environment]::OSVersion.Version
$is64 = [Environment]::Is64BitOperatingSystem
$arm = ("$env:PROCESSOR_ARCHITECTURE" -eq "ARM64") -or ("$env:PROCESSOR_ARCHITEW6432" -eq "ARM64")
$battery = @(Get-Cim Win32_Battery).Count -gt 0

# ---- judge ----------------------------------------------------------------------------------------------------------

$idx = Get-CpuIndex $cpuName $mhz
$ct = Get-CpuTier $idx $cores $threads ([bool]$feat.Avx2)
$gt = if ($gpu) { [int]$gpu.Tier } else { 1 }
$laptopCpu = Test-Re $cpuName '\bi[3579]-?\s*\d{3,5}(U|Y|G\d|P|H)|Ryzen.*\d{4}(U|H|HS|HX)\b|Core\s+Ultra\s+\d\s+\d{3}[UVH]'
$intelIgpu = $gpu -and (Test-Re $gpu.Name 'Intel') -and -not (Test-Re $gpu.Name '\bArc\b')
$arc = $gpu -and (Test-Re $gpu.Name '\bArc\b')
$rtx = $gpu -and (Test-Re $gpu.Name 'RTX')

$stops = @()
if ($arm) { $stops += "This is Windows on ARM. The game is built for x64 processors and has not been tried on ARM." }
if (-not $is64) { $stops += "This is a 32-bit Windows: the game needs a 64-bit Windows 10 or 11." }
if ($osVer.Major -lt 10) { $stops += "This Windows is too old: Windows 10 or 11 is needed." }
if (-not $feat.Sse42) { $stops += "This processor has no SSE4.2 (Intel before 2008, AMD before 2011): the game can't run on it." }
if ($ramGB -gt 0 -and $ramGB -lt 8) { $stops += "This PC has $ramGB GB of memory; the installer needs at least 8 GB." }
if (-not $gpu -and -not $test) { $stops += "No graphics card was found (only stand-in display adapters). The game needs a DirectX 12 card." }

$needGB = 25
$roomy = @($disks | Where-Object { [double]$_.FreeSpace / 1GB -ge $needGB + 2 })
if ($disks.Count -and -not $roomy.Count -and -not $test) { $stops += "No drive has the about 27 GB free that the install needs (25 GB, and about 2 GB more while it builds)." }

# ---- say ------------------------------------------------------------------------------------------------------------

Say ""
Say "GT5 Recomp: what to expect on this PC" White
Say "(Nothing was installed or changed, and nothing was sent anywhere.)"
Say ""
$avxText = if (-not $feat.Known) { "" } elseif ($feat.Avx2) { ", AVX2: yes" } else { ", AVX2: no" }
Say ("Processor:  {0} ({1} cores, {2} threads{3})" -f $cpuName, $cores, $threads, $avxText)
if ($gpu) {
    $mem = if ($gpu.Mb -ge 1024) { ", {0} GB" -f [math]::Round($gpu.Mb / 1024) } else { "" }
    $drv = if ($gpu.Date) { ", driver from {0}" -f $gpu.Date.ToString("d MMMM yyyy", [Globalization.CultureInfo]::InvariantCulture) } else { "" }
    Say ("Graphics:   {0}{1}{2}" -f $gpu.Name, $mem, $drv)
    foreach ($c in ($cards | Select-Object -Skip 1)) { Say ("            also {0}" -f $c.Name) }
} else { Say "Graphics:   none found" }
if ($ramGB -gt 0) { Say ("Memory:     {0} GB" -f $ramGB) }
if ($disks.Count) { Say ("Free space: " + (($disks | ForEach-Object { "{0} {1} GB" -f $_.DeviceID, [math]::Floor([double]$_.FreeSpace / 1GB) }) -join ", ")) }
$osBits = if ($arm) { "ARM" } elseif ($is64) { "64-bit" } else { "32-bit" }
Say ("Windows:    {0}, build {1}, {2}" -f $osName, $build, $osBits)
if ($screen.Count) { Say ("Screen:     {0} x {1} at {2} Hz" -f $screen[0].W, $screen[0].H, $screen[0].Hz) }
Say ""

if ($stops.Count) {
    Say "Can it run?  Not as it is:" Yellow
    foreach ($s in $stops) { Say "  - $s" Yellow }
    Say ""
} else {
    Say "Can it run?  Yes, it should install and start." Green
    Say ""
}

# In races: the players' reports for this kind of processor (docs\WILL-IT-RUN.md).
Say "In races (the processor sets the pace there):" White
# The settings step follows the launcher's tiers; the words follow the reports, which split by cores first.
$say = if ($ct -le 1 -and $cores -gt 0 -and $cores -le 4) { 0 } else { $ct }
switch ($say) {
    0 { Say "  A processor with 4 cores or fewer, or a slow one for the game. Players with 4-core desktops and laptops"
        Say "  report 20 to 30 frames a second in races at best, and less with a full grid of 16 cars." }
    1 { Say "  Like an older 6-core processor. Players with one (an i5-9400F) got about 34 frames a second in a full"
        Say "  16-car race with the game's own settings, about 55 with the lighter settings, and 60 most of the"
        Say "  time with 8 or fewer opponents." }
    2 { Say "  Like a Ryzen 5 3600 or an Intel 10th or 11th generation 6-core. Players report 30 to 45 in full races,"
        Say "  with dips at the start, and 60 in time trials and smaller races. Car detail at 50 % helps most." }
    3 { Say "  A fast processor for the game. Players with these report 30 to 50 at the start of a full race, rising to"
        Say "  60 once the cars spread out, and 60 in time trials." }
    4 { Say "  One of the fastest for the game. Players report 45 to 60 in full races and 60 with fewer cars." }
}
if (-not $feat.Avx2) { Say "  This processor has no AVX2: the installer builds the slower version of the game for it." }
if (Test-Re $cpuName 'AMD Custom APU (0405|0932)') { Say "  A Steam Deck: 15 to 20 frames a second in races today, with pauses." }
Say ""

Say "Picture (the graphics card):" White
if (-not $gpu) { Say "  No graphics card was found to judge." }
else {
    switch ($gt) {
        0 { Say "  Built-in or older graphics: 720p is the place to start." }
        1 { Say "  Enough for 1080p (like a GeForce GTX 1650 or Radeon RX 570)." }
        2 { Say "  Enough for 1080p and most of 1440p." }
        3 { Say "  Enough for 1440p; 4K with DLSS or FSR." }
        4 { Say "  Enough for 4K." }
    }
    # setup.ps1 adds AMD FSR on every PC, and NVIDIA DLSS on an RTX card when its licence was shown by Install.
    if ($rtx) { Say "  NVIDIA RTX: the install adds DLSS and DLAA (NVIDIA's licence is named next to the Install button)." }
    elseif ($gt -ge 1) { Say "  The install adds AMD FSR, which runs on this card too (FSR 4 only on the Radeon RX 6000, 7000 and 9000)." }
    if ($intelIgpu) { Say "  Intel built-in graphics: several players have had the game stop or freeze on these. It isn't known why yet." Yellow }
    if ($arc) { Say "  Intel Arc: one player's Arc A380 stops when the car lists are scrolled fast (issue #143, open)." Yellow }
    if ($gpu.Date -and ((Get-Date) - $gpu.Date).TotalDays -gt 365) {
        Say ("  The graphics driver is from {0}, more than a year old. A newer one from the card maker's site may help." -f $gpu.Date.ToString("MMMM yyyy", [Globalization.CultureInfo]::InvariantCulture)) Yellow
    }
}
Say ""

# Where to start: the launcher's own first guess (TuneRules.Guess) from the processor and the graphics card.
$step = if ($ct -eq 0) { 3 } elseif ($ct -eq 1) { 2 } elseif ($ct -eq 2) { 1 } else { 0 }
if ($gt -eq 0 -and $step -lt 3) { $step = 3 } elseif ($gt -eq 1 -and $step -lt 1) { $step = 1 }
$stepName = @("Original", "Lighter", "Light", "Very light")[$step]
$h = if ($screen.Count) { $screen[0].H } else { 1080 }
if ($step -ge 3) { $res = "720p" }
elseif ($h -ge 2000) { $res = if ($gt -ge 4) { "4K" } elseif ($gt -eq 3) { "1440p (4K with DLSS or FSR)" } elseif ($gt -eq 2) { "1440p" } else { "1080p" } }
elseif ($h -ge 1400) { $res = if ($gt -ge 2) { "1440p" } else { "1080p" } }
else { $res = "1080p" }
Say "Where to start (launcher > Performance and Display pages):" White
Say ("  Detail preset: {0}. Resolution: {1}. Automatic detail: on." -f $stepName, $res)
if ($step -ge 3) { Say "  Very light also runs the game at its own 30 frames a second: steady, instead of swinging below 60." }
if ($ct -le 2) { Say "  In full races, Car detail at 50 % does the most. Cars in a race 8 helps a lot where the game allows it." }
Say "  The launcher's Suggest settings button makes the same guess, and a better one after your first drive."
Say ""

Say "Install:" White
$mins = Get-InstallMinutes $cores $threads $ramBytes
if ($mins -gt 0 -and -not $test) { Say ("  The installer's own work: about {0} minutes on this PC, plus the downloads (about 1.5 GB). A guess." -f $mins) }
if ($ramGB -ge 8 -and $ramGB -lt 16) { Say "  With $ramGB GB of memory the first build runs fewer jobs at once and takes longer. Close other programs while it builds." }
if ($roomy.Count) { Say ("  Drives with room for it (27 GB or more free): " + (($roomy | ForEach-Object { $_.DeviceID }) -join ", ")) }
if ($battery -or $laptopCpu) { Say "  A laptop: plug it in and pick Windows' Best performance power mode, for the build and for races." }
Say ""
Say "These are rough guesses from players' reports, not promises. More, with the table they come from:"
Say "  https://github.com/MormonFTP-hub/gt5-recomp/blob/main/docs/WILL-IT-RUN.md"
Say ""

if (-not $NoPause) { try { [void](Read-Host "Press Enter to close") } catch { } }
