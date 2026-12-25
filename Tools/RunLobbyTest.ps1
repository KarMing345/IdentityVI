# Multi-process test of menu -> lobby -> match -> lobby -> menu. 1 host + 2 clients.
# -Online uses the real online rooms (needs the keys from SetupOnline.ps1 and internet).
# -BadKeys gives the host wrong keys, to check that it falls back to a room on this network.
# -Packaged tests the game in D:\UE\IdentityVI_Build instead of the editor build.
# -Render shows the host window and saves Menu/Lobby/LeaveMenu.png to Saved\Screenshots.
param([switch]$Render, [switch]$Online, [switch]$BadKeys, [switch]$Packaged, [int]$TimeoutSeconds = 200)

$root = Split-Path $PSScriptRoot
$project = Join-Path $root 'IdentityVI.uproject'
$editor = 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$packagedExe = 'D:\UE\IdentityVI_Build\Windows\IdentityVI\Binaries\Win64\IdentityVI.exe'
$logs = Join-Path $root 'Saved\Logs\Lobby'
New-Item -ItemType Directory -Force $logs | Out-Null
Get-ChildItem $logs -Filter *.log | Remove-Item -Force -Confirm:$false
Remove-Item "$logs\code.txt" -ErrorAction SilentlyContinue

function Start-Instance($mode, $display = '-nullrhi') {
	$net = if ($Online) { "-IVFreshDevice" } elseif ($BadKeys -and $mode -eq "Host") {
		(("ProductId", "SandboxId", "DeploymentId", "ClientId", "ClientSecret") | ForEach-Object { "-ini:Engine:[EOSSDK.Platform.IdentityVI]:$_=0123456789abcdef0123456789abcdef" }) -join " "
	} else { "-IVOffline" }
	# Separate settings file per process so the test never overwrites the player's saved name.
	$exe, $first = if ($Packaged) { $packagedExe, "`"-userdir=$logs\User_$mode`"" } else { $editor, "`"$project`"" }
	Start-Process $exe -PassThru -WindowStyle Hidden -ArgumentList "$first -game $display -nosound -unattended -nosplash -IVLobbyTest=$mode $net `"-IVCodeFile=$logs\code.txt`" `"-GameUserSettingsINI=$logs\$mode.ini`" `"-abslog=$logs\$mode.log`""
}

$deadline = (Get-Date).AddSeconds($TimeoutSeconds)
$processes = @(Start-Instance 'Host' $(if ($Render) { '-windowed -ResX=1280 -ResY=720' } else { '-nullrhi' }))
$hostLog = "$logs\Host.log"
while ((Get-Date) -lt $deadline -and -not $processes[0].HasExited -and -not ((Test-Path $hostLog) -and (Select-String -Path $hostLog -Pattern 'IpNetDriver listening on port|Online room: EOS_Success' -Quiet))) { Start-Sleep -Milliseconds 500 }
$processes += Start-Instance 'Find'
$processes += Start-Instance 'Code'
while (($processes | Where-Object { -not $_.HasExited }) -and (Get-Date) -lt $deadline) { Start-Sleep -Milliseconds 500 }
# Only stops the three processes started above.
$processes | Where-Object { -not $_.HasExited } | ForEach-Object { "TIMEOUT: stopping $($_.Id)"; Stop-Process -Id $_.Id -Force }

$passed = 0
foreach ($name in 'Host', 'Find', 'Code') {
	"== $name"
	Select-String -Path "$logs\$name.log" -CaseSensitive -Pattern 'LOBBYTEST (ok|failed|RESULT)|Fatal error|Ensure condition|Assertion failed|LogIV: (Warning|Error)|LogIV: Display: Online' |
		ForEach-Object { $_.Line -replace '^\[[^\]]*\]\[[^\]]*\]', '' }
	if (Select-String -Path "$logs\$name.log" -Pattern 'LOBBYTEST RESULT: PASS' -Quiet) { $passed++ }
}
# Without keys the game quietly uses this network, which must not count as an online pass.
if ($Online -and -not (Select-String -Path $hostLog -Pattern 'Online room: EOS_Success' -Quiet)) { 'FAILED: the host never opened an online room'; $passed = 0 }
"PASSED $passed / 3"
if ($passed -eq 3) { exit 0 } else { exit 1 }
