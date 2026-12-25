# Saves the five Epic Online Services keys, so friends on other networks can join with a room code.
# Get them for free at https://dev.epicgames.com/portal -> your product -> Product Settings.
# The keys go into Config\Windows\WindowsEngine.ini, which Git ignores. Run PackageGame.ps1 afterwards.
# Only asks for what is missing. The secret is taken from the clipboard and never shown. -Reset starts over.
param([switch]$Reset)
$file = Join-Path (Split-Path $PSScriptRoot) 'Config\Windows\WindowsEngine.ini'
$values = @{}
if (-not $Reset -and (Test-Path $file)) {
	Get-Content $file | Where-Object { $_ -match '^(\w+)=(.+)$' } | ForEach-Object { $null = $_ -match '^(\w+)=(.+)$'; $values[$matches[1]] = $matches[2].Trim() }
}
foreach ($name in 'ProductId', 'SandboxId', 'DeploymentId', 'ClientId') {
	while ($values[$name] -notmatch '^[A-Za-z0-9_-]{8,}$') { $values[$name] = (Read-Host "Paste the $name").Trim() }
}
while ($values['ClientSecret'] -notmatch '^[A-Za-z0-9+/=_-]{30,}$') {
	$null = Read-Host 'Copy the Client Secret on the Epic page, then press Enter here (do not paste)'
	$copied = "$(Get-Clipboard -Raw)".Trim()
	if ($copied -match '^[A-Za-z0-9+/=_-]{30,}$' -and $values.Values -notcontains $copied) { $values['ClientSecret'] = $copied }
	else { 'That is not the Client Secret. Use the copy button next to the dots, then try again.' }
}
New-Item -ItemType Directory -Force (Split-Path $file) | Out-Null
[IO.File]::WriteAllLines($file, @('[EOSSDK.Platform.IdentityVI]') + ('ProductId', 'SandboxId', 'DeploymentId', 'ClientId', 'ClientSecret' | ForEach-Object { "$_=$($values[$_])" }))
'Saved. Tell Claude the keys are in, and it will test and package the game.'