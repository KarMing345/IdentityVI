# Downloads the CC0 photo textures (polyhaven.com, free for any use, no attribution needed). Skips files that are already there.
[Net.ServicePointManager]::SecurityProtocol = 'Tls12'
$ProgressPreference = 'SilentlyContinue'
$target = Join-Path (Split-Path (Split-Path $PSScriptRoot)) 'Saved\ArtSource\Textures'
New-Item -ItemType Directory -Force $target | Out-Null
$headers = @{ 'User-Agent' = 'GameAssetFetcher/1.0' }
foreach ($id in 'herringbone_parquet', 'dark_wood', 'grey_plaster_02', 'brown_leather', 'rusty_metal_02', 'poly_wool_herringbone', 'marble_01') {
	$files = $null
	foreach ($map in @(@('Diffuse', 'D'), @('nor_dx', 'N'), @('Rough', 'R'))) {
		$path = Join-Path $target "$($id)_$($map[1]).jpg"
		if (Test-Path $path) { continue }
		if (-not $files) { $files = Invoke-RestMethod "https://api.polyhaven.com/files/$id" -Headers $headers }
		$entry = $files.($map[0]).'2k'.jpg
		if (([uri]$entry.url).Host -notmatch '(^|\.)polyhaven\.(org|com)$') { throw "Unexpected host: $($entry.url)" }
		Invoke-WebRequest $entry.url -OutFile $path -Headers $headers -UseBasicParsing
		if ((Get-FileHash $path -Algorithm MD5).Hash -ne $entry.md5) { Remove-Item $path; throw "Bad download: $path" }
	}
}