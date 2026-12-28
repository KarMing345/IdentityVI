# Multi-process network test of a whole match: 1 listen server + (Players - 1) clients.
# -Players       : 3, or 4 for a real 1v3 match.
# -ClientTeacher : a remote client plays the teacher instead of the host.
# -TeacherWins   : the teacher catches everyone (book cart, chair, fainting, final lesson).
# -ChairEnd      : with -TeacherWins, the last free student escapes, so the match ends with the one on the chair.
# -Mechanics     : calibration, abilities, noise, vault limit, self-recovery, spectating, vents. Needs 4 players.
# -Packaged      : test the packaged game in D:\UE\IdentityVI_Build instead of the editor build (much less memory).
# -Render        : show the host window and save a screenshot after every step (packaged or editor).
# -CloseUp       : with -Render, film the teacher and the first student from the side to check their movements.
# -Map           : which map, L_Library or L_Library_A to L_Library_D.
# -Port          : use different ports to run several tests at once.
param([switch]$ClientTeacher, [switch]$TeacherWins, [switch]$ChairEnd, [switch]$Mechanics, [switch]$Packaged, [switch]$Render, [switch]$CloseUp,
	[ValidateRange(3, 4)][int]$Players = 3, [int]$Port = 7777, [int]$TimeoutSeconds = 230, [string]$Map = 'L_Library')

if ($Mechanics) { $Players = 4 }
$root = Split-Path $PSScriptRoot
$project = Join-Path $root 'IdentityVI.uproject'
$editor = 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$packagedExe = 'D:\UE\IdentityVI_Build\Windows\IdentityVI\Binaries\Win64\IdentityVI.exe'
$logs = Join-Path $root "Saved\Logs\Smoke$Port"
New-Item -ItemType Directory -Force $logs | Out-Null
Get-ChildItem $logs -File | Where-Object { $_.Extension -in '.log', '.txt', '.png' } | Remove-Item -Force -Confirm:$false

# -multihome keeps the test on this PC, so Windows never asks for a firewall exception.
$common = "-game -multihome=127.0.0.1 -nosound -unattended -nosplash -IVSmoke -IVStudents=$($Players - 1) `"-IVOrders=$logs\orders.txt`""
if ($ClientTeacher) { $common += ' -IVClientTeacher' }
if ($TeacherWins) { $common += ' -IVTeacherWins' }
if ($ChairEnd) { $common += ' -IVChairEnd' }
if ($CloseUp) { $common += " -IVCloseUp" }
if ($Mechanics) { $common += ' -IVMechanics' }
function Start-Instance($name, $url, $extra) {
	$exe, $first = if ($Packaged) { $packagedExe, '' } else { $editor, "`"$project`"" }
	# Own user folder per process: no shared settings, and nothing is written into the packaged game.
	Start-Process $exe -PassThru -WindowStyle Hidden -ArgumentList "$first $url $common $extra `"-userdir=$logs\User_$name`" `"-abslog=$logs\$name.log`""
}

$display = if ($Render) { "-windowed -ResX=1280 -ResY=720 `"-IVShots=$logs`"" } else { '-nullrhi' }
$processes = @(Start-Instance 'server' "/Game/IVI/Maps/${Map}?listen?DevPlayers=$Players" "-port=$Port $display")
$deadline = (Get-Date).AddSeconds($TimeoutSeconds)
while (-not ((Test-Path "$logs\server.log") -and (Select-String -Path "$logs\server.log" -Pattern 'IpNetDriver listening on port' -Quiet))) {
	if ((Get-Date) -gt $deadline -or $processes[0].HasExited) { break }
	Start-Sleep -Milliseconds 300
}
$names = @('server')
for ($i = 1; $i -lt $Players; $i++) {
	$names += "client$i"
	$processes += Start-Instance "client$i" "127.0.0.1:$Port" '-nullrhi'
}

while (($processes | Where-Object { -not $_.HasExited }) -and (Get-Date) -lt $deadline) {
	# Once the host is gone the clients only sit in the main menu.
	if ($processes[0].HasExited -and $deadline -gt (Get-Date).AddSeconds(8)) { $deadline = (Get-Date).AddSeconds(8) }
	Start-Sleep -Milliseconds 300
}
# Only stops the processes started above.
$processes | Where-Object { -not $_.HasExited } | ForEach-Object { "TIMEOUT: stopping $($_.Id)"; Stop-Process -Id $_.Id -Force }

$ok = Select-String -Path "$logs\server.log" -Pattern 'SMOKE RESULT: PASS' -Quiet
foreach ($name in $names) {
	"== $name"
	$log = "$logs\$name.log"
	Select-String -Path $log -CaseSensitive -Pattern 'SMOKE|Fatal error|Ensure condition|Assertion failed|Script call stack|LogIV: (Warning|Error)|Network failure|Failed to find object' |
		Where-Object { $_.Line -notmatch 'orders written|14 m apart' } | ForEach-Object { $_.Line -replace '^\[[^\]]*\]\[[^\]]*\]', '' }
	if (-not (Select-String -Path $log -Pattern 'SMOKE LOCAL client=' -Quiet)) { "BAD: $name never reached the result"; $ok = $false }
	if (Select-String -Path $log -CaseSensitive -Pattern 'Fatal error|Ensure condition|Assertion failed|LogIV: Error' -Quiet) { "BAD: errors in $name"; $ok = $false }
}
if ($Mechanics) {
	$all = Get-ChildItem $logs -Filter *.log | Select-String -Pattern 'SMOKE LOCAL'
	$needed = @('reveal EIVRevealReason::Noise', 'reveal EIVRevealReason::CalibrationFailed', 'reveal EIVRevealReason::RollCall', 'spectating a teammate', 'carried: watching the teacher', 'released: own view again')
	if (-not $ClientTeacher) { $needed += 'footprints are visible' }	# drawn by the teacher's HUD, and clients have no picture
	foreach ($need in $needed) {
		if (-not ($all | Where-Object { $_.Line -match $need })) { "BAD: nobody logged '$need'"; $ok = $false }
	}
}
if ($ok) { 'OVERALL PASS'; exit 0 } else { 'OVERALL FAIL'; exit 1 }