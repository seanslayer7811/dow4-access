# Development: from the running game at "press any key"/main menu nothing is done here; this only restarts with a build.
param([switch]$Build)
$root = Split-Path $PSScriptRoot
cmd /c "$root\build.cmd" | Where-Object { $_ -notmatch 'vswhere|operable program' }
if ($LASTEXITCODE -ne 0) { throw 'build failed' }
& (Join-Path $PSScriptRoot 'restart.ps1') -Wait 56
& (Join-Path $PSScriptRoot 'log.ps1') | Select-Object -Last 2
