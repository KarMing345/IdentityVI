# Draws the interface pictures into Saved\ArtSource\UI: icons, panel shapes and the logo. Run through Tools/BuildArt.ps1 -Stage ui.
# Icons come from Font Awesome 5 and letters from Nanum Gothic; both are SIL Open Font License (see Tools/Licenses).
Add-Type -AssemblyName System.Drawing
$out = Join-Path (Split-Path (Split-Path $PSScriptRoot)) 'Saved\ArtSource\UI'
New-Item -ItemType Directory -Force $out | Out-Null
$engine = 'C:\Program Files\Epic Games\UE_5.8\Engine'
$fonts = New-Object Drawing.Text.PrivateFontCollection
$fonts.AddFontFile("$engine\Plugins\VirtualProduction\RemoteControlWebInterface\WebApp\Client\src\webfonts\fa-solid-900.ttf")
$fonts.AddFontFile("$engine\Content\Editor\Slate\Fonts\NanumGothicExtraBold.ttf")
$awesome = $fonts.Families | Where-Object Name -like '*Awesome*' | Select-Object -First 1
$nanum = $fonts.Families | Where-Object Name -notlike '*Awesome*' | Select-Object -First 1
$style = foreach ($s in 'Regular', 'Bold') { if ($awesome.IsStyleAvailable($s)) { $s; break } }
$letterStyle = foreach ($s in 'Regular', 'Bold') { if ($nanum.IsStyleAvailable($s)) { $s; break } }
$format = [Drawing.StringFormat]::GenericTypographic

function New-Picture($w, $h) {
	$script:bitmap = New-Object Drawing.Bitmap $w, $h, ([Drawing.Imaging.PixelFormat]::Format32bppArgb)
	$script:g = [Drawing.Graphics]::FromImage($script:bitmap)
	$g.SmoothingMode = 'AntiAlias'; $g.PixelOffsetMode = 'HighQuality'; $g.InterpolationMode = 'HighQualityBicubic'
}
function Save-Picture($name) { $g.Dispose(); $bitmap.Save("$out\$name.png"); $bitmap.Dispose() }
function Paint($a, $r = 255, $gr = 255, $b = 255) { New-Object Drawing.SolidBrush ([Drawing.Color]::FromArgb($a, $r, $gr, $b)) }

# ---------------------------------------------------------------- icons: white on transparent, 128 px
$icons = [ordered]@{
	Computer = 0xf108; Exit = 0xf52b; Door = 0xf52a; Vent = 0xf72e; Heart = 0xf004; Help = 0xf4c4; Focus = 0xf140; Sprint = 0xf70c
	Cover = 0xf3ed; RollCall = 0xf0a1; NoRunning = 0xf256; Noise = 0xf028; Quiet = 0xf026; Chair = 0xf6c0; Lock = 0xf023; Unlock = 0xf09c
	Clock = 0xf017; Check = 0xf00c; Cross = 0xf00d; Crown = 0xf521; Ruler = 0xf545; Warning = 0xf071; Star = 0xf005; Book = 0xf02d
	Bell = 0xf0f3; User = 0xf007; Users = 0xf0c0; Search = 0xf002; Settings = 0xf013; Question = 0xf128; Play = 0xf04b; Network = 0xf1eb
	Leave = 0xf2f5; Back = 0xf060; Refresh = 0xf2f1; Down = 0xf728; Grab = 0xf255; Eye = 0xf06e; Moon = 0xf186; Pencil = 0xf303
	Trophy = 0xf091; Medal = 0xf5a2; Arrow = 0xf062; Cart = 0xf07a; Jump = 0xf102; Glasses = 0xf530; Copy = 0xf0c5; Map = 0xf279
}
foreach ($name in $icons.Keys) {
	$path = New-Object Drawing.Drawing2D.GraphicsPath
	$path.AddString([string][char]$icons[$name], $awesome, [int][Drawing.FontStyle]$style, 100, (New-Object Drawing.PointF 0, 0), $format)
	$b = $path.GetBounds()
	if ($b.Width -lt 1) { throw "no icon $name" }
	$scale = 112 / [Math]::Max($b.Width, $b.Height)
	New-Picture 128 128
	$g.TranslateTransform(64, 64); $g.ScaleTransform($scale, $scale); $g.TranslateTransform(-$b.X - $b.Width / 2, -$b.Y - $b.Height / 2)
	$g.FillPath((Paint 255), $path)
	Save-Picture "T_Icon$name"
}

# ---------------------------------------------------------------- shapes; the HUD cuts Round, RoundLine and Shadow into nine pieces
function Rounded([single]$x, [single]$y, [single]$w, [single]$h, [single]$r) {
	$p = New-Object Drawing.Drawing2D.GraphicsPath
	$p.AddArc($x, $y, 2 * $r, 2 * $r, 180, 90); $p.AddArc($x + $w - 2 * $r, $y, 2 * $r, 2 * $r, 270, 90)
	$p.AddArc($x + $w - 2 * $r, $y + $h - 2 * $r, 2 * $r, 2 * $r, 0, 90); $p.AddArc($x, $y + $h - 2 * $r, 2 * $r, 2 * $r, 90, 90)
	$p.CloseFigure(); , $p
}
New-Picture 128 128; $g.FillPath((Paint 255), (Rounded 0 0 128 128 48)); Save-Picture 'T_Round'
New-Picture 128 128; $g.DrawPath((New-Object Drawing.Pen ([Drawing.Color]::White), 8), (Rounded 4 4 120 120 44)); Save-Picture 'T_RoundLine'
# a mouse with the button to press filled in
foreach ($side in 'Left', 'Right') {
	New-Picture 128 128
	$body = Rounded 29 9 70 110 35
	$g.SetClip((New-Object Drawing.RectangleF $(if ($side -eq 'Left') { 24, 4, 37, 48 } else { 67, 4, 37, 48 })))
	$g.FillPath((Paint 255), $body)
	$g.ResetClip()
	$g.DrawPath((New-Object Drawing.Pen ([Drawing.Color]::White), 9), $body)
	$g.FillRectangle((Paint 255), 30, 50, 68, 7)
	$g.FillRectangle((Paint 255), 60.5, 10, 7, 42)
	Save-Picture "T_IconMouse$side"
}
New-Picture 256 256; $g.FillEllipse((Paint 255), 1, 1, 254, 254); Save-Picture 'T_Circle'
New-Picture 256 256; $g.DrawEllipse((New-Object Drawing.Pen ([Drawing.Color]::White), 22), 12, 12, 232, 232); Save-Picture 'T_Ring'

# soft pictures are computed per pixel
Add-Type -ReferencedAssemblies System.Drawing -TypeDefinition @'
using System; using System.Drawing; using System.Drawing.Imaging; using System.Runtime.InteropServices;
public static class Soft {
	public static void Make(string path, int w, int h, Func<double, double, double> alpha) {
		var px = new byte[w * h * 4];
		for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
			double a = Math.Max(0, Math.Min(1, alpha((x + 0.5) / w, (y + 0.5) / h)));
			int i = (y * w + x) * 4; px[i] = px[i + 1] = px[i + 2] = 255; px[i + 3] = (byte)(a * 255 + 0.5);
		}
		using (var b = new Bitmap(w, h, PixelFormat.Format32bppArgb)) {
			var d = b.LockBits(new Rectangle(0, 0, w, h), ImageLockMode.WriteOnly, b.PixelFormat);
			Marshal.Copy(px, 0, d.Scan0, px.Length); b.UnlockBits(d); b.Save(path);
		}
	}
	static double Smooth(double t) { t = Math.Max(0, Math.Min(1, t)); return t * t * (3 - 2 * t); }
	public static void All(string dir) {
		Make(dir + "/T_Glow.png", 256, 256, (x, y) => { double d = 2 * Math.Sqrt((x - .5) * (x - .5) + (y - .5) * (y - .5)); return Math.Pow(Smooth(1 - d), 1.5); });
		Make(dir + "/T_Shadow.png", 128, 128, (x, y) => { double qx = Math.Max(0, Math.Abs(x - .5) - .125), qy = Math.Max(0, Math.Abs(y - .5) - .125); return Smooth(1 - Math.Sqrt(qx * qx + qy * qy) / .375); });
		Make(dir + "/T_Vignette.png", 256, 256, (x, y) => { double u = Math.Abs(2 * x - 1), v = Math.Abs(2 * y - 1); return Smooth((Math.Pow(Math.Pow(u, 3) + Math.Pow(v, 3), 1 / 3.0) - .62) / .5); });
		Make(dir + "/T_FadeRight.png", 256, 16, (x, y) => Smooth(1 - x));
		Make(dir + "/T_FadeUp.png", 16, 256, (x, y) => Smooth(y));
		Make(dir + "/T_FadeSides.png", 256, 16, (x, y) => Smooth(Math.Min(x, 1 - x) * 3.2));
	}
}
'@
[Soft]::All($out.Replace('\', '/'))

# ---------------------------------------------------------------- logo: cut-out letters and a red teacher's stamp
New-Picture 1024 384
$letters = 'IDENTITY'.ToCharArray()
$tilt = -4, 3, -2, 4, -3, 2, -4, 3
$rise = 4, -6, 5, -4, 6, -5, 3, -4
$shapes = @(); $x = 34.0
for ($i = 0; $i -lt $letters.Count; $i++) {
	$p = New-Object Drawing.Drawing2D.GraphicsPath
	$p.AddString([string]$letters[$i], $nanum, [int][Drawing.FontStyle]$letterStyle, 190, (New-Object Drawing.PointF 0, 0), $format)
	$b = $p.GetBounds()
	$m = New-Object Drawing.Drawing2D.Matrix
	$m.Translate($x, 46 + $rise[$i]); $m.RotateAt($tilt[$i], (New-Object Drawing.PointF ($b.Width / 2), 75)); $m.Translate(-$b.X, -$b.Y)
	$p.Transform($m); $shapes += $p
	$x += $b.Width + 17
}
$logoWidth = $x
foreach ($layer in @(@(34, 255, 9, 16, 38, 8), @(30, 255, 18, 34, 74, 0), @(12, 255, 255, 250, 236, 0))) {
	$pen = New-Object Drawing.Pen ([Drawing.Color]::FromArgb($layer[1], $layer[2], $layer[3], $layer[4])), $layer[0]
	$pen.LineJoin = 'Round'
	$state = $g.Save(); $g.TranslateTransform(0, $layer[5])
	foreach ($p in $shapes) { $g.DrawPath($pen, $p) }
	$g.Restore($state)
}
$fill = New-Object Drawing.Drawing2D.LinearGradientBrush (New-Object Drawing.PointF 0, 30), (New-Object Drawing.PointF 0, 220), ([Drawing.Color]::FromArgb(255, 214, 92)), ([Drawing.Color]::FromArgb(255, 142, 52))
foreach ($p in $shapes) { $g.FillPath($fill, $p) }
# the stamp
$g.TranslateTransform(790, 272); $g.RotateTransform(-9)
$g.FillPath((Paint 255 9 16 38), (Rounded -152 -76 304 160 34))
$g.FillPath((Paint 255 255 250 236), (Rounded -146 -76 292 148 32))
$g.FillPath((Paint 255 226 62 58), (Rounded -134 -64 268 124 24))
$g.DrawPath((New-Object Drawing.Pen ([Drawing.Color]::FromArgb(255, 255, 224, 214)), 4), (Rounded -122 -52 244 100 16))
$p = New-Object Drawing.Drawing2D.GraphicsPath
$p.AddString('VI', $nanum, [int][Drawing.FontStyle]$letterStyle, 104, (New-Object Drawing.PointF 0, 0), $format)
$b = $p.GetBounds(); $g.TranslateTransform(-$b.X - $b.Width / 2, -$b.Y - $b.Height / 2 - 2)
$g.FillPath((Paint 255 255 250 236), $p)
Save-Picture 'T_Logo'
"UI PICTURES DONE $(@(Get-ChildItem $out -Filter *.png).Count), logo letters end at $([int]$logoWidth)"
