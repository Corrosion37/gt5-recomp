# Runs vertical.py with the port's own Python, for the launcher (Vertical video).
#   vertical.ps1 -Video "<file.mp4>" [-Hud on|off] [-Out "<file.mp4>"]
param([Parameter(Mandatory = $true)][string]$Video, [ValidateSet('on', 'off', 'auto')][string]$Hud = 'auto', [string]$Out = '')
$ErrorActionPreference = 'Continue'
[Console]::OutputEncoding = New-Object Text.UTF8Encoding $false
$py = Join-Path $PSScriptRoot '..\..\venv\Scripts\python.exe'
if (-not (Test-Path -LiteralPath $py)) { Write-Host 'GT5_ADD fail - Update first'; exit 1 }
$a = @('-X', 'utf8', '-u', (Join-Path $PSScriptRoot 'vertical.py'), 'make', $Video, '--hud', $Hud)
if ($Out) { $a += '--out', $Out }
& $py @a
exit $LASTEXITCODE
