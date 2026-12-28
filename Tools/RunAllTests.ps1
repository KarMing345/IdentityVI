# Runs every match scenario at the same time, starting each one only when there is enough free memory.
# -Packaged tests D:\UE\IdentityVI_Build. -Only picks scenarios by name, e.g. -Only Mechanics,Full4
param([switch]$Packaged, [string[]]$Only)

$scenarios = [ordered]@{
	Mechanics       = '-Mechanics -Render -Port 7801'
	MechanicsClient = '-Mechanics -ClientTeacher -Render -Port 7811'
	Full4           = '-Players 4 -ClientTeacher -Render -Port 7821 -Map L_Library_A'
	Full3           = '-Port 7831 -Map L_Library_B'
	TeacherWins     = '-TeacherWins -ClientTeacher -Port 7841 -Map L_Library_C'
	NineRooms       = '-Players 4 -Port 7861 -Map L_Library_D'
}
$perProcess = if ($Packaged) { 0.45 } else { 1.3 }
$jobs = @()
foreach ($name in $scenarios.Keys) {
	if ($Only -and $name -notin $Only) { continue }
	$need = 1.5 + 4 * $perProcess
	$deadline = (Get-Date).AddMinutes(5)
	while ((Get-CimInstance Win32_OperatingSystem).FreePhysicalMemory / 1MB -lt $need -and (Get-Date) -lt $deadline) { Start-Sleep -Seconds 1 }
	$arguments = "-NoProfile -ExecutionPolicy Bypass -File `"$PSScriptRoot\RunSmokeTest.ps1`" $($scenarios[$name])"
	if ($Packaged) { $arguments += ' -Packaged' }
	$out = Join-Path (Split-Path $PSScriptRoot) "Saved\Logs\Result_$name.txt"
	$jobs += [pscustomobject]@{ Name = $name; Out = $out; Process = Start-Process powershell -ArgumentList $arguments -PassThru -WindowStyle Hidden -RedirectStandardOutput $out }
	$null = $jobs[-1].Process.Handle	# keeps ExitCode readable
	Start-Sleep -Seconds 4	# let it allocate memory before the next check
}
$failed = 0
foreach ($job in $jobs) {
	$job.Process.WaitForExit()
	"######## $($job.Name): exit $($job.Process.ExitCode)"
	Get-Content $job.Out
	if ($job.Process.ExitCode -ne 0) { $failed++ }
}
"FAILED SCENARIOS: $failed of $($jobs.Count)"
exit $failed