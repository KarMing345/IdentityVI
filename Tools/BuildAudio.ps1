# Regenerates all sound effects in Content/IVI/Audio.
$project = Join-Path (Split-Path $PSScriptRoot) 'IdentityVI.uproject'
$script = (Join-Path $PSScriptRoot 'BuildAudio.py').Replace('\', '/')
$log = Join-Path (Split-Path $PSScriptRoot) 'Saved\Logs\Audio.log'
& 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' $project '-run=pythonscript' "-script=$script" `
	'-EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities' -unattended -nosplash -nullrhi "-abslog=$log" | Out-Null
Select-String -Path $log -Pattern 'AUDIO|LogPython: Error|Traceback|Fatal error' | ForEach-Object { $_.Line }
if (Select-String -Path $log -Pattern 'AUDIO DONE' -Quiet) { exit 0 } else { exit 1 }