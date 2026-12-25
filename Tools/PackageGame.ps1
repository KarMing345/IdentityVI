# Packages a standalone Windows build into D:\UE\IdentityVI_Build and zips it for teammates.
# Close the Unreal Editor first. The first run takes long because every shader is compiled.
param([string]$Output = 'D:\UE\IdentityVI_Build', [switch]$SkipZip)

$root = Split-Path $PSScriptRoot
$log = Join-Path $root 'Saved\Logs\Package.log'
$batch = 'C:\Program Files\Epic Games\UE_5.8\Engine\Build\BatchFiles'
# Compile separately: -WaitMutex queues behind other Unreal projects, while RunUAT -build would just fail.
foreach ($target in 'IdentityVIEditor', 'IdentityVI') {
	$buildLog = Join-Path $root "Saved\Logs\Build_$target.log"
	& "$batch\Build.bat" $target Win64 Development "-Project=$root\IdentityVI.uproject" -WaitMutex *> $buildLog
	if ($LASTEXITCODE -ne 0) {
		$code = $LASTEXITCODE
		Select-String -Path $buildLog -Pattern 'error |LNK\d+|Result:' | Select-Object -ExpandProperty Line -Unique | Select-Object -First 30
		exit $code
	}
	"$target compiled"
}
& "$batch\RunUAT.bat" BuildCookRun "-project=$root\IdentityVI.uproject" `
	-noP4 -utf8output -platform=Win64 -clientconfig=Development -cook -stage -pak -iostore -prereqs -archive "-archivedirectory=$Output" *> $log
$code = $LASTEXITCODE
Select-String -Path $log -Pattern 'error C\d|LNK\d+|: Error: |BUILD SUCCESSFUL|BUILD FAILED|AutomationTool exiting' | Select-Object -ExpandProperty Line -Unique | Select-Object -First 30
if ($code -ne 0) { exit $code }

Copy-Item (Join-Path $PSScriptRoot 'HowToPlay.txt') "$Output\Windows\HowToPlay.txt" -Force
# The interface font and icons are under the SIL Open Font License, which must travel with them.
Copy-Item (Join-Path $PSScriptRoot "Licenses") "$Output\Windows" -Recurse -Force
if (-not $SkipZip) {
	# tar is much faster than Compress-Archive and has no 2 GB limit
	# Saved holds settings and logs from playing on this PC; never ship it.
	& "$env:SystemRoot\System32\tar.exe" -a -c --exclude "Windows/IdentityVI/Saved" --exclude "Windows/Engine/Saved" -f "$Output\IdentityVI_Windows.zip" -C $Output Windows
	if ($LASTEXITCODE -ne 0) { "zip failed"; exit 1 }
}
Get-ChildItem $Output -Filter *.zip | ForEach-Object { "$($_.FullName) $([math]::Round($_.Length/1MB)) MB" }
exit 0
