# Development: closes the game (from the menus only), installs the build and starts the game again.
param([int]$Wait = 45)
$g = Get-Process DawnOfWar4 -ErrorAction Ignore
if ($g) { $null = $g.CloseMainWindow(); if (-not $g.WaitForExit(20000)) { throw 'The game did not close.' }; Start-Sleep 2 }
& (Join-Path $PSScriptRoot '..\install.ps1') | Out-Null
Start-Process 'steam://rungameid/2272360'
Start-Sleep $Wait
