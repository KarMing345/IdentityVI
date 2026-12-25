# Saves the five Epic Online Services keys, so friends on other networks can join with a room code.
# Get them for free at https://dev.epicgames.com/portal -> your product -> Product Settings.
# The keys go into Config\Windows\WindowsEngine.ini, which Git ignores. Run PackageGame.ps1 afterwards.
$file = Join-Path (Split-Path $PSScriptRoot) 'Config\Windows\WindowsEngine.ini'
$lines = @('[EOSSDK.Platform.IdentityVI]')
foreach ($name in 'ProductId', 'SandboxId', 'DeploymentId', 'ClientId', 'ClientSecret') {
	do { $value = (Read-Host "Paste the $name").Trim() } while ($value -notmatch '^[A-Za-z0-9+/=_-]{8,}$')
	$lines += "$name=$value"
}
New-Item -ItemType Directory -Force (Split-Path $file) | Out-Null
[IO.File]::WriteAllLines($file, $lines)
"Saved. Tell Claude the keys are in, and it will test and package the game."
