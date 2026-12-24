# Opens the real game (starting at the main menu) in separate windows on this PC.
# Example: Tools\PlayLocal.ps1 -Count 3
# Each window uses about 2 GB of memory.
param([ValidateRange(1, 4)][int]$Count = 2)

$project = Join-Path (Split-Path $PSScriptRoot) 'IdentityVI.uproject'
$settings = Join-Path (Split-Path $PSScriptRoot) 'Saved\LocalPlayers'
New-Item -ItemType Directory -Force $settings | Out-Null
for ($i = 0; $i -lt $Count; $i++) {
	$x = 40 + 660 * ($i % 2)
	$y = 60 + 420 * [math]::Floor($i / 2)
	Start-Process 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe' -ArgumentList "`"$project`" -game -windowed -ResX=960 -ResY=540 -WinX=$x -WinY=$y `"-GameUserSettingsINI=$settings\Player$($i + 1).ini`" -log=Player$($i + 1).log"
}
