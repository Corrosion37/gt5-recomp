# Runs move_install.py with the port's own Python, for the launcher (Help > Move the install...).
#   move_install.ps1 -What copy -To "<the new folder>"      or      -What delete-old
param([Parameter(Mandatory = $true)][ValidateSet('copy', 'delete-old')][string]$What, [string]$To = '')
$ErrorActionPreference = 'Continue'
[Console]::OutputEncoding = New-Object Text.UTF8Encoding $false
$py = Join-Path $PSScriptRoot '..\..\venv\Scripts\python.exe'
$own = Join-Path $PSScriptRoot 'own_folder.ps1'   # copied by hand before
if (Test-Path -LiteralPath $own) { . $own; $null = Repair-OwnFolder (Split-Path (Split-Path $PSScriptRoot)) }
if (-not (Test-Path -LiteralPath $py)) { Write-Host 'GT5_ADD fail - Update first'; Write-Host 'move: nopython'; exit 1 }
$a = @('-X', 'utf8', '-u', (Join-Path $PSScriptRoot 'move_install.py'), $What)
if ($What -eq 'copy') { $a += $To.TrimEnd('\') }
& $py @a
exit $LASTEXITCODE
