# Screenshots of any map from given camera positions. -Views 'name,x,y,z,pitch,yaw;...' ; a name alone keeps the scene's own view.
param([string]$Map = 'L_Library', [string]$Views = 'overview,3000,2650,330,-12,-90', [string]$Out = 'Photos', [switch]$Packaged, [switch]$PlainMode)
$root = Split-Path $PSScriptRoot
$folder = Join-Path $root "Saved\$Out"
New-Item -ItemType Directory -Force $folder | Out-Null
$url = "/Game/IVI/Maps/$Map" + $(if ($PlainMode) { '?game=/Script/Engine.GameModeBase' } else { '' })
$options = "$url -windowed -ResX=1280 -ResY=720 -nosound -unattended -IVPhotos `"-IVTour=$folder`" `"-IVViews=$Views`" `"-abslog=$folder\$Map.log`" `"-userdir=$folder\User`""
if ($Packaged) {
	$game = Start-Process 'D:\UE\IdentityVI_Build\Windows\IdentityVI\Binaries\Win64\IdentityVI.exe' -ArgumentList $options -PassThru
} else {
	$game = Start-Process 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe' -ArgumentList "`"$root\IdentityVI.uproject`" $options -game" -PassThru
}
if (-not $game.WaitForExit(280000)) { Stop-Process -Id $game.Id -Force; Write-Output 'TIMED OUT' }
Select-String -Path "$folder\$Map.log" -Pattern 'TOUR|Fatal|Ensure condition|LogIV: Error' | ForEach-Object { $_.Line -replace '^\[[^\]]*\]\[\s*\d+\]', '' }