# Renders L_Library once as student and once as teacher (host + 1 hidden client each).
# Output: Saved\Screenshots\Student.png and Teacher.png
param([int]$ShotSeconds = 55, [int]$TimeoutSeconds = 130)

$root = Split-Path $PSScriptRoot
$project = Join-Path $root 'IdentityVI.uproject'
$bin = 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64'
$logs = Join-Path $root 'Saved\Logs\Shot'
New-Item -ItemType Directory -Force $logs | Out-Null

foreach ($view in @(@{ Name = 'student'; Extra = '-IVClientTeacher'; Port = 7790 }, @{ Name = 'teacher'; Extra = ''; Port = 7791 })) {
	$log = Join-Path $logs "$($view.Name).log"
	if (Test-Path $log) { Remove-Item $log -Force -Confirm:$false }
	$common = "-game -nosound -unattended -nosplash -IVSmoke $($view.Extra)"
	$processes = @(Start-Process "$bin\UnrealEditor.exe" -PassThru -ArgumentList "`"$project`" /Game/IVI/Maps/L_Library?listen?DevPlayers=2 $common -windowed -ResX=1280 -ResY=720 -IVShot=$ShotSeconds -port=$($view.Port) `"-abslog=$log`"")
	$deadline = (Get-Date).AddSeconds($TimeoutSeconds)
	while ((Get-Date) -lt $deadline -and -not $processes[0].HasExited -and -not ((Test-Path $log) -and (Select-String -Path $log -Pattern 'IpNetDriver listening on port' -Quiet))) { Start-Sleep -Milliseconds 500 }
	$processes += Start-Process "$bin\UnrealEditor-Cmd.exe" -PassThru -WindowStyle Hidden -ArgumentList "`"$project`" 127.0.0.1:$($view.Port) $common -nullrhi -IVShot=$($ShotSeconds + 5)"
	while (($processes | Where-Object { -not $_.HasExited }) -and (Get-Date) -lt $deadline) { Start-Sleep -Milliseconds 500 }
	# Only stops the two processes started above.
	$processes | Where-Object { -not $_.HasExited } | ForEach-Object { "$($view.Name) timeout: stopping $($_.Id)"; Stop-Process -Id $_.Id -Force }
}
Get-ChildItem (Join-Path $root 'Saved\Screenshots') -Filter *.png -ErrorAction SilentlyContinue | ForEach-Object { "$($_.FullName) $($_.LastWriteTime)" }
