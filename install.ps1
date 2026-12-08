# Installs DoW4 Access into the Dawn of War IV folder (development install from this source tree).
# -Uninstall removes it and puts back anything it replaced.
param([switch]$Uninstall, [string]$GameDir = "C:\Program Files (x86)\Steam\steamapps\common\DawnOfWar4\DawnOfWar4")
$ErrorActionPreference = 'Stop'
$backup = Join-Path $PSScriptRoot 'backup-game-files'
$files = @(
    @{ Src = (Join-Path $PSScriptRoot 'build\version.dll'); Name = 'version.dll' },
    @{ Src = (Join-Path $PSScriptRoot 'nvda\nvdaControllerClient.dll'); Name = 'nvdaControllerClient.dll' }
)
if (-not (Test-Path (Join-Path $GameDir 'DawnOfWar4.exe'))) { throw "DawnOfWar4.exe not found in $GameDir" }
if (Get-Process DawnOfWar4 -ErrorAction SilentlyContinue) { throw 'Close Dawn of War IV first.' }
New-Item -ItemType Directory -Force $backup | Out-Null
foreach ($f in $files) {
    $dest = Join-Path $GameDir $f.Name
    $saved = Join-Path $backup $f.Name
    if ($Uninstall) {
        if (Test-Path $saved) { Copy-Item $saved $dest -Force; Remove-Item $saved; "Restored $($f.Name)" }
        elseif (Test-Path $dest) { Remove-Item $dest -Force; "Removed $($f.Name)" }
    } else {
        if ((Test-Path $dest) -and -not (Test-Path $saved)) {
            # Back up only a file that is not one of ours (ours: same bytes as the source, or the mod's DLL).
            $mine = ((Get-FileHash $dest).Hash -eq (Get-FileHash $f.Src).Hash) -or (Select-String -Path $dest -Pattern 'DoW4 Access' -SimpleMatch -Quiet)
            if (-not $mine) { Copy-Item $dest $saved; "Backed up existing $($f.Name)" }
        }
        Copy-Item $f.Src $dest -Force
        # A copy cut short (the game holding the file) leaves a broken file: check it is whole.
        if ((Get-FileHash $dest).Hash -ne (Get-FileHash $f.Src).Hash) { throw "$($f.Name) did not copy completely. Close the game and run install.ps1 again." }
        "Installed $($f.Name)"
    }
}
if (-not $Uninstall) { "Log: $GameDir\DoW4 Access\activity.log" }
