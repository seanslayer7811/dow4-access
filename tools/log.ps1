# Development: what the mod logged after the last time this ran, shortened. -Raw shows everything.
param([switch]$Raw, [int]$Max = 400)
$log = 'C:\Program Files (x86)\Steam\steamapps\common\DawnOfWar4\DawnOfWar4\DoW4 Access\dow4access.log'
$mark = Join-Path $env:TEMP 'dow4-mark.txt'
$l = @(Get-Content $log -Encoding UTF8); $n = 0; if (Test-Path $mark) { $n = [int](Get-Content $mark) }; if ($n -gt $l.Count) { $n = 0 }
Set-Content $mark $l.Count
$dump = $false
foreach ($x in ($l | Select-Object -Skip $n)) {
    $s = $x.Substring([Math]::Min(14, $x.Length))
    if ($Raw) { $s; continue }
    if ($s -match '^ITEMS (.*)') { $dump = $s -match 'Ctrl\+F12'; if ($dump) { $s }; continue }
    if ($s -match '^  ') {
        if (-not $dump -or $s -match 'NavigationButton|PartyLobbyView|SettingsButton|PowerButton|^  view|left out: (DropDownEl|Battleslot|BattleSlot)') { continue }
        $p = $s -split ' \| '
        if ($p.Count -ge 7) { $s = '  ' + $p[0].Trim() + ' {' + $p[1] + '; ' + ($p[4] -replace '^.*\.', '') + '; ' + ($p[5] -replace '^.*\.', '') + '} ' + ($p[6] -replace '^tip: $', '') }
    }
    $s.Substring(0, [Math]::Min($Max, $s.Length))
}
