# A download that goes on where it stopped, for get-git.ps1, get-python.ps1, get-ffmpeg.ps1 and get-toolchain.ps1. They
# dot-source it and call Get-File. GT5-Installer.bat runs before this file is on the PC and has its own copy.

# One run of curl.exe: its exit code, and the server's answer (200, 206, 404; 000: none). It shows only its errors;
# get-toolchain.ps1 has its own, with curl's bar.
function Invoke-Curl([string[]]$a) {
    $global:LASTEXITCODE = -1
    $http = & curl.exe -sS @a
    return @{ Code = $LASTEXITCODE; Http = "$http".Trim() }
}
# Windows' own download, always from the start.
function Invoke-WebFile([string]$url, [string]$file) {
    $ProgressPreference = "SilentlyContinue"
    Invoke-WebRequest -Uri $url -OutFile $file -UseBasicParsing -ErrorAction Stop
}
function Write-Fetch([string]$t) { Write-Host "            $t" -ForegroundColor Yellow }

# ==== Get-File: the same lines in GT5\scripts\fetch_file.ps1 and GT5-Installer.bat (GT5\scripts\tests\test_fetch_file.py compares them)
# $url into $file, which must have the SHA-256 $sha. Returns "ok", "lost" (it didn't come) or the SHA-256 of the wrong
# file that came instead (deleted). What has come stays on disk, also for the next start, and curl goes on from there
# as often as it takes while the file grows. A whole file that is wrong is deleted and fetched once more from the start.
$FetchWaits = @(2, 5, 10, 20, 30, 30, 30)   # seconds before the next try; the later ones after tries that brought nothing
$FetchStall = 20                            # seconds with (nearly) nothing until a connection counts as dropped
function Get-FileSize([string]$f) { try { return [long](New-Object IO.FileInfo($f)).Length } catch { return [long]0 } }
function Get-File([string]$url, [string]$file, [string]$sha) {
    if ((Test-Path -LiteralPath $file) -and (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash -eq $sha) { return "ok" }
    foreach ($round in 1, 2) {
        if (-not (Get-Rest $url $file)) { return "lost" }
        $h = "$((Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash)"
        if ($h -eq $sha) { return "ok" }
        Remove-Item -LiteralPath $file -Force -ErrorAction SilentlyContinue
        if ($round -eq 1) { Write-Fetch "the download is damaged; trying again from the start..." }
    }
    return $h
}
# The rest of $file, or all of it. True when curl or Windows says it is whole.
function Get-Rest([string]$url, [string]$file) {
    $first = Get-FileSize $file; $best = $first; $none = 0; $slow = 0; $from = @("-C", "-"); $ssl = @()
    while (Get-Command curl.exe -ErrorAction SilentlyContinue) {
        # Under 50 KB a second it takes a new connection, which is often quick; after three of those the line itself is slow.
        $least = if ($slow -lt 3) { "50000" } else { "1000" }
        $r = Invoke-Curl (@("-L", "--fail", "--connect-timeout", "30", "--speed-limit", $least, "--speed-time", "$FetchStall", "-w", "%{http_code}") + $from + $ssl + @("-o", $file, $url))
        if ($r.Code -eq 0 -or $r.Http -eq "416") { return (Test-Path -LiteralPath $file) }   # 416: nothing is left to send
        if ($r.Code -eq 33 -and $from) { $from = @(); continue }                             # this server only sends whole files
        if ($r.Code -eq 35 -and -not $ssl) {
            # curl couldn't reach the certificate's revocation server ("CRYPT_E_REVOCATION_OFFLINE", #76: some networks
            # block it). The file is checked against its SHA-256 either way.
            Write-Fetch "trying again without the certificate revocation check (still checked by its SHA-256)..."
            $ssl = @("--ssl-no-revoke"); continue
        }
        # It can't start, can't write the file, or the server says no (not "too busy"): another try changes nothing.
        if ($r.Code -lt 0 -or $r.Code -eq 23 -or ($r.Code -eq 22 -and $r.Http -match '^4' -and $r.Http -notmatch '^4(08|29)$')) { break }
        if ($r.Code -eq 28) { $slow++ }
        $have = Get-FileSize $file
        if ($have -gt $best) { $best = $have; $none = 0 } else { $none++ }
        if ($none -ge $(if ($best -gt $first) { $FetchWaits.Count + 1 } else { 4 })) { break }   # 4: no connection at all
        if ($best -eq $first) { Write-Fetch "the download didn't start; trying again..." }
        elseif ($from) { Write-Fetch "the download broke off at $([math]::Floor($have / 1MB)) MB; trying again, what's done is kept..." }
        else { Write-Fetch "the download broke off at $([math]::Floor($have / 1MB)) MB; trying again from the start..." }
        Start-Sleep -Seconds $FetchWaits[[math]::Max(0, $none - 1)]
    }
    if ($best -gt $first) { return $false }
    # No curl, or nothing came through it: Windows' own download, which also goes through the PC's proxy settings.
    try {
        Invoke-WebFile $url "$file.web"
        Move-Item -LiteralPath "$file.web" -Destination $file -Force -ErrorAction Stop
        return $true
    } catch { Write-Fetch $_.Exception.Message }
    Remove-Item -LiteralPath "$file.web" -Force -ErrorAction SilentlyContinue
    return $false
}
# ==== end of Get-File
