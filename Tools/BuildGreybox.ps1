# Regenerates the library map, its assets and the sounds. WARNING: overwrites manual edits to them.
# Close the Unreal Editor first.
$project = Join-Path (Split-Path $PSScriptRoot) 'IdentityVI.uproject'
$script = (Join-Path $PSScriptRoot 'BuildGreybox.py').Replace('\', '/')
$log = Join-Path (Split-Path $PSScriptRoot) 'Saved\Logs\Greybox.log'
& 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' $project '-run=pythonscript' "-script=$script" `
	'-EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities' -unattended -nosplash -nullrhi "-abslog=$log" | Out-Null
Select-String -Path $log -Pattern 'GREYBOX|LogPython: Error|Traceback|Fatal error' | ForEach-Object { $_.Line }
if (Select-String -Path $log -Pattern 'GREYBOX DONE' -Quiet) { exit 0 } else { exit 1 }
