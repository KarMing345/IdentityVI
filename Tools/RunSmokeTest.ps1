# Multi-process network smoke test: 1 listen server + 2 clients, no rendering.
# -ClientTeacher : a remote client plays the teacher instead of the host.
# -Port          : use different ports to run two tests at once.
# -TeacherWins   : run the scenario where the teacher catches everyone (book cart, chair, instant end).
param([switch]$ClientTeacher, [switch]$TeacherWins, [int]$Port = 7777, [int]$TimeoutSeconds = 150)

$root = Split-Path $PSScriptRoot
$project = Join-Path $root 'IdentityVI.uproject'
$editor = 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$logs = Join-Path $root "Saved\Logs\Smoke$Port"
New-Item -ItemType Directory -Force $logs | Out-Null
Get-ChildItem $logs -Filter *.log | Remove-Item -Force -Confirm:$false

$common = '-game -nullrhi -nosound -unattended -nosplash -IVSmoke'
if ($ClientTeacher) { $common += ' -IVClientTeacher' }
if ($TeacherWins) { $common += ' -IVTeacherWins' }
function Start-Instance($name, $url, $extra) {
	Start-Process $editor -PassThru -WindowStyle Hidden -ArgumentList "`"$project`" $url $common $extra `"-abslog=$logs\$name.log`""
}

$processes = @(Start-Instance 'server' '/Game/IVI/Maps/L_Library?listen?DevPlayers=3' "-port=$Port")
$deadline = (Get-Date).AddSeconds($TimeoutSeconds)
while (-not ((Test-Path "$logs\server.log") -and (Select-String -Path "$logs\server.log" -Pattern 'IpNetDriver listening on port' -Quiet))) {
	if ((Get-Date) -gt $deadline -or $processes[0].HasExited) { break }
	Start-Sleep -Milliseconds 500
}
$processes += Start-Instance 'client1' "127.0.0.1:$Port" ''
$processes += Start-Instance 'client2' "127.0.0.1:$Port" ''

while (($processes | Where-Object { -not $_.HasExited }) -and (Get-Date) -lt $deadline) { Start-Sleep -Milliseconds 500 }
# Only stops the three processes started above.
$processes | Where-Object { -not $_.HasExited } | ForEach-Object { "TIMEOUT: stopping $($_.Id)"; Stop-Process -Id $_.Id -Force }

foreach ($name in 'server', 'client1', 'client2') {
	"== $name"
	Select-String -Path "$logs\$name.log" -CaseSensitive -Pattern 'SMOKE|Fatal error|Ensure condition|Assertion failed|Script call stack|LogIV: (Warning|Error)|Network failure' |
		ForEach-Object { $_.Line -replace '^\[[^\]]*\]\[[^\]]*\]', '' }
}
if (Select-String -Path "$logs\server.log" -Pattern 'SMOKE RESULT: PASS' -Quiet) { exit 0 } else { exit 1 }
