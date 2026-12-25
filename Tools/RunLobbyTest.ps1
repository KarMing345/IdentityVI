# Multi-process test of menu -> lobby -> match -> lobby -> menu. 1 host + 2 clients.
# -Render shows the host window and saves Menu/Lobby/LeaveMenu.png to Saved\Screenshots.
param([switch]$Render, [int]$TimeoutSeconds = 200)

$root = Split-Path $PSScriptRoot
$project = Join-Path $root 'IdentityVI.uproject'
$editor = 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$logs = Join-Path $root 'Saved\Logs\Lobby'
New-Item -ItemType Directory -Force $logs | Out-Null
Get-ChildItem $logs -Filter *.log | Remove-Item -Force -Confirm:$false
Remove-Item "$logs\code.txt" -ErrorAction SilentlyContinue

function Start-Instance($mode, $display = '-nullrhi') {
	# Separate settings file per process so the test never overwrites the player's saved name.
	Start-Process $editor -PassThru -WindowStyle Hidden -ArgumentList "`"$project`" -game $display -nosound -unattended -nosplash -IVLobbyTest=$mode `"-IVCodeFile=$logs\code.txt`" `"-GameUserSettingsINI=$logs\$mode.ini`" `"-abslog=$logs\$mode.log`""
}

$deadline = (Get-Date).AddSeconds($TimeoutSeconds)
$processes = @(Start-Instance 'Host' $(if ($Render) { '-windowed -ResX=1280 -ResY=720' } else { '-nullrhi' }))
$hostLog = "$logs\Host.log"
while ((Get-Date) -lt $deadline -and -not $processes[0].HasExited -and -not ((Test-Path $hostLog) -and (Select-String -Path $hostLog -Pattern 'IpNetDriver listening on port' -Quiet))) { Start-Sleep -Milliseconds 500 }
$processes += Start-Instance 'Find'
$processes += Start-Instance 'Code'
while (($processes | Where-Object { -not $_.HasExited }) -and (Get-Date) -lt $deadline) { Start-Sleep -Milliseconds 500 }
# Only stops the three processes started above.
$processes | Where-Object { -not $_.HasExited } | ForEach-Object { "TIMEOUT: stopping $($_.Id)"; Stop-Process -Id $_.Id -Force }

$passed = 0
foreach ($name in 'Host', 'Find', 'Code') {
	"== $name"
	Select-String -Path "$logs\$name.log" -CaseSensitive -Pattern 'LOBBYTEST (ok|failed|RESULT)|Fatal error|Ensure condition|Assertion failed|LogIV: (Warning|Error)' |
		ForEach-Object { $_.Line -replace '^\[[^\]]*\]\[[^\]]*\]', '' }
	if (Select-String -Path "$logs\$name.log" -Pattern 'LOBBYTEST RESULT: PASS' -Quiet) { $passed++ }
}
"PASSED $passed / 3"
if ($passed -eq 3) { exit 0 } else { exit 1 }
