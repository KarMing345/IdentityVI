# Rebuilds the art and the maps. WARNING: overwrites manual edits to them. Close the Unreal Editor first.
# -Stage model   Blender: textures, props, characters (writes Saved\ArtSource)
# -Stage import  Unreal: textures, materials, meshes, characters
# -Stage anims   both: the characters' movements (moves.py -> Content\IVI\Anims)
# -Stage effects Unreal: stun stars, footprints, chair glow
# -Stage ui      both: icons, logo, portraits, font (writes Content\IVI\UI)
# -Stage maps    Unreal: blueprints, L_Library, L_Library_A to D, L_MainMenu, L_Lobby
param([string[]]$Stage = @('model', 'import', 'effects', 'anims', 'ui', 'maps'))
$Stage = $Stage -split ','	# powershell -File passes "a,b" as one string
$root = Split-Path $PSScriptRoot
$art = Join-Path $PSScriptRoot 'Art'
$logs = Join-Path $root 'Saved\Logs'
New-Item -ItemType Directory -Force $logs | Out-Null

if ($Stage -contains 'model') {
	$blender = Get-ChildItem 'C:\Program Files\Blender Foundation\*\blender.exe' | Select-Object -Last 1 -ExpandProperty FullName
	& (Join-Path $art 'FetchTextures.ps1')
	# models that no script makes any more must not be imported again
	foreach ($folder in 'Meshes', 'Building', 'Characters') { Remove-Item (Join-Path $root "Saved\ArtSource\$folder\*.json") -ErrorAction SilentlyContinue }
	& (Join-Path $art 'paint.ps1')
	$jobs = @(@('characters', ''), @('props', 'building'), @('props', 'shelves'), @('props', 'props')) | ForEach-Object {
		$log = Join-Path $logs "Art_$($_[0])$($_[1])"
		Start-Process $blender -ArgumentList "-b --python-exit-code 1 -P `"$art\$($_[0]).py`" -- $($_[1])" -RedirectStandardOutput "$log.log" -RedirectStandardError "$log.err" -PassThru -WindowStyle Hidden
	}
	foreach ($job in $jobs) { $null = $job.Handle }	# keeps ExitCode readable
	$jobs | Wait-Process
	if (@($jobs | Where-Object ExitCode -ne 0).Count) { Write-Output "Blender failed, see $logs\Art_*.err"; exit 1 }
}
if ($Stage -contains 'ui') {
	$blender = Get-ChildItem 'C:\Program Files\Blender Foundation\*\blender.exe' | Select-Object -Last 1 -ExpandProperty FullName
	& (Join-Path $art 'ui.ps1')
	& $blender -b --python-exit-code 1 -P (Join-Path $art 'portraits.py') | Select-String 'PORTRAITS DONE' | ForEach-Object Line
	if ($LASTEXITCODE -ne 0) { Write-Output 'Blender failed on portraits.py'; exit 1 }
}
if ($Stage -contains 'anims') {
	$blender = Get-ChildItem 'C:\Program Files\Blender Foundation\*\blender.exe' | Select-Object -Last 1 -ExpandProperty FullName
	& $blender -b --python-exit-code 1 -P (Join-Path $art 'moves.py') | Select-String 'MOVES DONE' | ForEach-Object Line
	if ($LASTEXITCODE -ne 0) { Write-Output 'Blender failed on moves.py'; exit 1 }
	Remove-Item (Join-Path $root 'Content\IVI\Anims\A_*.uasset') -ErrorAction SilentlyContinue
}
foreach ($pair in @(@('import', 'import_art', 'ART DONE'), @('effects', 'import_effects', 'EFFECTS DONE'), @('anims', 'import_anims', 'ANIMS DONE'), @('ui', 'import_ui', 'UI DONE'), @('maps', 'build_maps', 'MAPS DONE'))) {
	if ($Stage -notcontains $pair[0]) { continue }
	if ($pair[0] -eq 'maps') {
		# generated files; Unreal cannot replace blueprints that something else has already loaded
		foreach ($old in 'Blueprints\BP_*.uasset', 'Data\DA_MatchConfig.uasset', 'Maps\L_Library*.umap', 'Maps\L_MainMenu.umap', 'Maps\L_Lobby.umap') {
			Remove-Item (Join-Path $root "Content\IVI\$old") -ErrorAction SilentlyContinue
		}
	}
	$log = Join-Path $logs "$($pair[1]).log"
	$script = (Join-Path $art "$($pair[1]).py").Replace('\', '/')
	& 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' (Join-Path $root 'IdentityVI.uproject') '-run=pythonscript' "-script=$script" `
		'-EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities,GeometryScripting' -unattended -nosplash -nullrhi "-abslog=$log" | Out-Null
	Select-String -Path $log -Pattern '^\[.*LogPython: (ART|MAPS|Error)' | ForEach-Object { $_.Line -replace '^\[[^\]]*\]\[\s*\d+\]', '' }
	if (-not (Select-String -Path $log -Pattern $pair[2] -Quiet)) { exit 1 }
}
exit 0