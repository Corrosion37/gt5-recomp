# An install folder that was copied or moved by hand: what names the folder it came from names this one again.
#   . GT5\scripts\own_folder.ps1;  $ok = Repair-OwnFolder <the install folder>
# setup.ps1, update.ps1 and move_install.ps1 call it; the launcher does the same at its start (app\Moved.cs, OwnFolder: change
# both). $true: Python's environment (venv) starts from a Python that is there. Nothing is said, and nothing is written
# where nothing is to be put right.
#   venv\pyvenv.cfg            the Python the environment was made from (tools\python went along) and its own folder
#   GT5\settings.bat           a folder inside the old install
#   .gt5\toolchain-path.txt    the compiler tools in tools\toolchain
function Repair-OwnFolder([string]$base) {
    $base = $base.TrimEnd('\')
    $venv = Join-Path $base "venv"; $cfg = Join-Path $venv "pyvenv.cfg"; $own = Join-Path $base "tools\python"
    if (-not (Test-Path -LiteralPath $cfg)) { return $false }
    try {
        $text = [IO.File]::ReadAllText($cfg)   # Python writes it in UTF-8
        $v = @{}
        foreach ($l in $text -split '\r?\n') { if ($l -match '^\s*(\w+)\s*=\s*(.*?)\s*$') { $v[$Matches[1]] = $Matches[2] } }
        $from = "$($v.home)".TrimEnd('\')
        $there = $from -and (Test-Path -LiteralPath (Join-Path $from "python.exe"))
        $old = $null; $foreign = $false
        if ($from -match '^(.+)\\tools\\python$' -and $Matches[1] -ine $base) { $old = $Matches[1]; $foreign = $true }
        elseif ("$($v.command)" -match ' -m venv (?:--\S+ )*"?([A-Za-z]:\\.+)\\venv"?$' -and $Matches[1] -ine $base) { $old = $Matches[1] }
        # An environment that is a link to somewhere else isn't this folder's.
        if ((Get-Item -LiteralPath $venv -Force).Attributes -band [IO.FileAttributes]::ReparsePoint) { return [bool]$there }
        if ($old) { Repair-OldPaths $base $old }
        if (-not $foreign -and $there) {
            if ($old) { Set-OwnFile $cfg (Update-CfgLine $text "command" (Update-OldPath $v.command $old $base)) }
            return $true
        }
        # The Python that went along, when the environment was made for that version (its packages are in venv already).
        if (-not (Test-Path -LiteralPath (Join-Path $venv "Scripts\python.exe")) -or -not (Test-Path -LiteralPath (Join-Path $own "python.exe"))) { return $false }
        if ("$($v.version)$($v.version_info)" -match '^(\d+)\.(\d+)' -and -not (Test-Path -LiteralPath (Join-Path $own "python$($Matches[1])$($Matches[2]).dll"))) { return $false }
        $text = Update-CfgLine $text "home" $own
        $text = Update-CfgLine $text "executable" (Join-Path $own "python.exe")
        $text = Update-CfgLine $text "command" "$(Join-Path $own 'python.exe') -m venv $venv"
        Set-OwnFile $cfg $text
        return $true
    } catch { return $false }
}
function Update-CfgLine([string]$text, [string]$key, [string]$value) {
    return [regex]::Replace($text, "(?m)^(\s*$key\s*=[ \t]*)[^\r\n]*", [Text.RegularExpressions.MatchEvaluator] { param($m) $m.Groups[1].Value + $value })
}
# The old folder's name as a whole one, with \ or /, in any letter case. A path that is there in the old folder but not in this one stays.
function Update-OldPath([string]$text, [string]$old, [string]$base) {
    foreach ($s in '\', '/') {
        $new = $base.Replace('\', $s)
        $text = [regex]::Replace($text, "(?i)" + [regex]::Escape($old.Replace('\', $s)) + '(?=[\\/"\r\n]|$)([^"\r\n]*)', [Text.RegularExpressions.MatchEvaluator] {
            param($m)
            if ((Test-Path -LiteralPath $m.Value.Trim()) -and -not (Test-Path -LiteralPath ($new + $m.Groups[1].Value).Trim())) { return $m.Value }
            return $new + $m.Groups[1].Value
        })
    }
    return $text
}
function Repair-OldPaths([string]$base, [string]$old) {
    $utf8 = New-Object Text.UTF8Encoding($false, $true)
    $set = Join-Path $base "GT5\settings.bat"; $rec = Join-Path $base ".gt5\toolchain-path.txt"
    try {
        if (Test-Path -LiteralPath $set) {
            $b = [IO.File]::ReadAllBytes($set)
            try { $t = $utf8.GetString($b) } catch { $t = [Text.Encoding]::Default.GetString($b) }
            $n = Update-OldPath $t $old $base
            if ($n -cne $t) { Set-OwnFile $set $n }
        }
    } catch { }
    try {
        # (written in the console's code page by get-toolchain.ps1, and read in it by build.cmd)
        if (Test-Path -LiteralPath $rec) {
            $b = [IO.File]::ReadAllBytes($rec); $e = $utf8
            try { $t = $e.GetString($b) } catch { $e = [Text.Encoding]::GetEncoding([Globalization.CultureInfo]::CurrentCulture.TextInfo.OEMCodePage); $t = $e.GetString($b) }
            $n = Update-OldPath $t $old $base
            if ($n -cne $t -and (Test-Path -LiteralPath (Join-Path $n.Trim() "gt5-toolchain.txt"))) { [IO.File]::WriteAllBytes($rec, $e.GetBytes($n)) }
        }
    } catch { }
}
# Whole or not at all: next to it first, then in its place.
function Set-OwnFile([string]$file, [string]$text) {
    if ([IO.File]::ReadAllText($file) -ceq $text) { return }
    $tmp = "$file.$PID.tmp"
    try {
        [IO.File]::WriteAllText($tmp, $text, (New-Object Text.UTF8Encoding($false)))
        try { [IO.File]::Replace($tmp, $file, [NullString]::Value) }
        catch { [IO.File]::Copy($tmp, $file, $true) }   # a drive that knows no replacing
    } finally { if ([IO.File]::Exists($tmp)) { [IO.File]::Delete($tmp) } }
}
