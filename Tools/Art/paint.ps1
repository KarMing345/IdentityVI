# Paints the original textures: anime faces, posters, signs, rugs and the view outside the windows. Run through Tools/BuildArt.ps1.
Add-Type -AssemblyName System.Drawing
$out = Join-Path (Split-Path (Split-Path $PSScriptRoot)) 'Saved\ArtSource\Textures'
New-Item -ItemType Directory -Force $out | Out-Null

function Color($c, $alpha = 255) { [Drawing.Color]::FromArgb($alpha, $c[0], $c[1], $c[2]) }
function Brush($c, $alpha = 255) { New-Object Drawing.SolidBrush (Color $c $alpha) }
function Points($list) { $r = for ($i = 0; $i -lt $list.Count; $i += 2) { New-Object Drawing.PointF $list[$i], $list[$i + 1] }; , [Drawing.PointF[]]$r }
function New-Canvas($w, $h) {
	$script:bitmap = New-Object Drawing.Bitmap $w, $h
	$script:g = [Drawing.Graphics]::FromImage($script:bitmap)
	$g.SmoothingMode = 'AntiAlias'; $g.TextRenderingHint = 'AntiAliasGridFit'
}
function Save-Canvas($name) { $g.Dispose(); $bitmap.Save("$out\$($name)_D.png"); $bitmap.Dispose(); "ART painted $name" }
function Blob($c, $alpha, $x, $y, $rx, $ry) {	# soft round spot
	$path = New-Object Drawing.Drawing2D.GraphicsPath
	$path.AddEllipse([single]($x - $rx), [single]($y - $ry), [single](2 * $rx), [single](2 * $ry))
	$b = New-Object Drawing.Drawing2D.PathGradientBrush $path
	$b.CenterColor = Color $c $alpha; $b.SurroundColors = [Drawing.Color[]]@(Color $c 0)
	$g.FillPath($b, $path)
}
function Curve($c, $width, $list) {
	$pen = New-Object Drawing.Pen (Color $c), $width
	$pen.StartCap = $pen.EndCap = 'Round'
	$g.DrawCurve($pen, (Points $list), 0.5)
}

# ---------------------------------------------------------------- faces
# Units are the head units of characters.py: x -19..19, z -19..19 around the centre of the head.
function Eye($side, $look) {
	$w, $h = $look.w, $look.h
	$state = $g.Save()
	$g.TranslateTransform($side * 6.6, -4.6)
	$g.ScaleTransform($side, 1)		# +x is now the outer corner
	$white = New-Object Drawing.Drawing2D.GraphicsPath
	$white.AddClosedCurve((Points @((-$w), (0.02 * $h), (-0.62 * $w), (0.66 * $h), (0.1 * $w), (0.86 * $h), (0.75 * $w), (0.55 * $h), $w, 0, (0.65 * $w), (-0.66 * $h), 0, (-0.84 * $h), (-0.62 * $w), (-0.68 * $h))), 0.5)
	$g.FillPath((Brush @(255, 253, 250)), $white)
	$g.SetClip($white)
	$ir, $iz = ($w * 0.66), ($h * 0.86)
	$box = New-Object Drawing.RectangleF (-$ir - 0.1), (-$iz - 0.1), (2 * $ir), (2 * $iz)
	$g.FillEllipse((Brush $look.dark), $box)
	$inner = New-Object Drawing.RectangleF (-$ir + 0.18), (-$iz + 0.15), (2 * $ir - 0.56), (2 * $iz - 0.5)
	$grad = New-Object Drawing.Drawing2D.LinearGradientBrush (New-Object Drawing.PointF 0, (-$iz - 0.2)), (New-Object Drawing.PointF 0, ($iz + 0.2)), (Color $look.light), (Color $look.iris)
	$g.FillEllipse($grad, $inner)
	$g.FillEllipse((Brush $look.dark), [single](-$ir * 0.42 - 0.1), [single](-$iz * 0.38), [single]($ir * 0.84), [single]($iz * 0.86))
	Blob $look.dark 170 -0.1 ($iz * 0.95) ($ir * 1.3) ($iz * 0.75)
	Blob $look.light 230 0 (-$iz * 0.68) ($ir * 0.75) ($iz * 0.36)
	$g.FillRectangle((Brush @(120, 110, 140) 60), [single](-$w), [single](0.52 * $h), [single](2 * $w), [single]$h)	# shadow of the lid
	$g.ResetClip()
	# upper lashes, fold and lower line
	$lash = Points @((-1.04 * $w), ($look.inner * $h), (-0.64 * $w), (0.72 * $h), (0.1 * $w), (1.0 * $h), (0.82 * $w), (0.66 * $h), (1.22 * $w), ($look.wing * $h), (0.92 * $w), (0.20 * $h), (0.7 * $w), (0.46 * $h), (0.1 * $w), (0.78 * $h), (-0.58 * $w), (0.56 * $h))
	$g.FillClosedCurve((Brush $look.line), $lash, 'Winding', 0.45)
	if ($look.lashes) {
		foreach ($k in 0, 1) { Curve $look.line 0.34 @((($w * (0.95 - 0.18 * $k))), ((0.36 + 0.2 * $k) * $h), ($w * (1.36 - 0.12 * $k)), ((0.66 + 0.22 * $k) * $h)) }
	}
	Curve $look.fold 0.16 @((-0.55 * $w), (0.98 * $h), (0.1 * $w), (1.22 * $h), (0.8 * $w), (0.94 * $h))
	Curve $look.fold 0.24 @((-0.35 * $w), (-0.86 * $h), (0.15 * $w), (-0.94 * $h), (0.7 * $w), (-0.7 * $h))
	$g.FillPolygon((Brush $look.brow), (Points $look.browShape))
	$g.Restore($state)
	# highlights sit on the same side of both eyes
	$cx = $side * 6.6
	$g.FillEllipse([Drawing.Brushes]::White, [single]($cx - 0.62 * $ir), [single](-4.6 + 0.22 * $iz), [single](0.62 * $ir), [single](0.5 * $iz))
	$g.FillEllipse([Drawing.Brushes]::White, [single]($cx + 0.22 * $ir), [single](-4.6 - 0.62 * $iz), [single](0.3 * $ir), [single](0.24 * $iz))
}
function Face($name, $look) {
	New-Canvas 1024 1024
	$g.Clear((Color $look.skin))
	$g.TranslateTransform(512, 512)
	$g.ScaleTransform(1024 / 38, -1024 / 38)
	$g.TranslateTransform(0, 2.0)		# the chin is short, so everything sits a little higher
	Blob $look.shade 90 0 -20 12 5
	foreach ($s in -1, 1) { Blob $look.blush $look.blushAlpha ($s * 9.8) -9.8 3.2 1.9 }
	foreach ($s in -1, 1) { Eye $s $look }
	Curve $look.fold 0.34 @(-0.35, -8.9, 0, -9.1, 0.35, -8.9)		# nose
	if ($look.smile) {
		$m = New-Object Drawing.Drawing2D.GraphicsPath
		$m.AddClosedCurve((Points @(-2.1, -11.0, 0, -11.35, 2.1, -11.0, 1.1, -12.7, -1.1, -12.7)), 0.4)
		$g.FillPath((Brush @(176, 74, 72)), $m)
		$g.SetClip($m); Blob @(246, 150, 142) 255 0 -13.0 1.9 1.1; $g.ResetClip()
		Curve $look.line 0.26 @(-2.4, -10.8, 0, -11.35, 2.4, -10.8)
	} else { Curve $look.line 0.34 $look.mouth }
	foreach ($l in $look.lines) { Curve $look.fold 0.22 $l }
	Save-Canvas "face$name"
}
$line = @(58, 38, 40)
Face 'Scholar' @{ inner = 0.24; skin = @(255, 229, 210); shade = @(232, 184, 164); blush = @(247, 150, 140); blushAlpha = 150; w = 4.3; h = 5.5; wing = 0.34; iris = @(92, 62, 48); light = @(196, 142, 92); dark = @(52, 32, 30); line = $line; fold = @(196, 132, 116)
	brow = @(74, 50, 44); browShape = @(-3.0, 7.3, 0.4, 7.9, 4.0, 6.6, 4.1, 6.0, 0.5, 7.0, -3.0, 6.5); mouth = @(-1.7, -11.5, 0, -11.9, 1.7, -11.4) }
Face 'Athlete' @{ inner = 0.16; skin = @(246, 205, 172); shade = @(214, 156, 124); blush = @(236, 128, 104); blushAlpha = 130; w = 4.3; h = 5.2; wing = 0.42; iris = @(120, 74, 30); light = @(232, 170, 80); dark = @(60, 34, 24); line = $line; fold = @(178, 112, 88)
	brow = @(66, 42, 34); browShape = @(-3.2, 6.1, 0.6, 7.3, 4.2, 6.6, 4.4, 5.8, 0.7, 6.2, -3.2, 5.1); smile = $true }
Face 'Monitor' @{ inner = 0.26; skin = @(255, 234, 221); shade = @(238, 190, 178); blush = @(250, 146, 150); blushAlpha = 170; w = 4.5; h = 6.0; wing = 0.30; iris = @(52, 92, 122); light = @(138, 206, 220); dark = @(34, 44, 72); line = @(56, 36, 48); fold = @(206, 138, 134); lashes = $true
	brow = @(82, 58, 58); browShape = @(-2.8, 7.8, 0.5, 8.0, 3.9, 6.7, 4.0, 6.4, 0.5, 7.5, -2.8, 7.4); mouth = @(-1.5, -11.3, 0, -11.8, 1.5, -11.3) }
Face 'Teacher' @{ inner = -0.10; skin = @(240, 204, 176); shade = @(204, 154, 126); blush = @(214, 130, 110); blushAlpha = 60; w = 4.0; h = 3.7; wing = 0.45; iris = @(70, 54, 46); light = @(130, 100, 78); dark = @(34, 26, 28); line = @(44, 32, 34); fold = @(172, 116, 94)
	brow = @(44, 38, 42); browShape = @(-4.2, 3.9, 0.8, 7.0, 4.8, 7.2, 5.2, 6.1, 0.9, 5.3, -4.3, 2.1); mouth = @(-2.5, -12.2, 0, -11.5, 2.5, -12.2)
	lines = @(@(-0.8, 0.6, -0.55, 2.4), @(0.8, 0.6, 0.55, 2.4)) }

# ---------------------------------------------------------------- signs and posters
function Text($text, $size, $c, $x, $y, $w, $h, $style = 'Bold', $align = 'Center') {
	$font = New-Object Drawing.Font 'Segoe UI', $size, ([Drawing.FontStyle]$style), 'Pixel'
	$f = New-Object Drawing.StringFormat; $f.Alignment = $align; $f.LineAlignment = 'Center'
	$g.DrawString($text, $font, (Brush $c), (New-Object Drawing.RectangleF $x, $y, $w, $h), $f)
}
function Round($c, $x, $y, $w, $h, $r) {
	$p = New-Object Drawing.Drawing2D.GraphicsPath
	$p.AddArc($x, $y, 2 * $r, 2 * $r, 180, 90); $p.AddArc($x + $w - 2 * $r, $y, 2 * $r, 2 * $r, 270, 90)
	$p.AddArc($x + $w - 2 * $r, $y + $h - 2 * $r, 2 * $r, 2 * $r, 0, 90); $p.AddArc($x, $y + $h - 2 * $r, 2 * $r, 2 * $r, 90, 90); $p.CloseFigure()
	$g.FillPath((Brush $c), $p)
}
$navy, $cream, $yellow, $sky, $coral, $mint = @(44, 62, 92), @(255, 250, 236), @(255, 205, 84), @(126, 200, 236), @(242, 120, 104), @(140, 208, 180)

New-Canvas 768 1024		# reading week
$g.Clear((Color $sky))
Blob @(255, 255, 255) 255 160 230 150 60; Blob @(255, 255, 255) 255 600 330 170 64
Text "READ`nMORE" 170 $navy 0 90 768 400
$g.FillPolygon((Brush $cream), (Points @(384, 640, 250, 585, 90, 610, 90, 850, 250, 825, 384, 880, 518, 825, 678, 850, 678, 610, 518, 585)))
Curve $navy 8 @(384, 640, 250, 585, 90, 610); Curve $navy 8 @(384, 640, 518, 585, 678, 610); Curve $navy 8 @(384, 880, 250, 825, 90, 850); Curve $navy 8 @(384, 880, 518, 825, 678, 850)
Curve $navy 8 @(384, 640, 384, 880); Curve $navy 8 @(90, 610, 90, 850); Curve $navy 8 @(678, 610, 678, 850)
foreach ($k in 0..3) { Curve $sky 9 @(130, (660 + 40 * $k), 240, (644 + 40 * $k), 345, (684 + 40 * $k)); Curve $sky 9 @(638, (660 + 40 * $k), 528, (644 + 40 * $k), 423, (684 + 40 * $k)) }
Round $yellow 184 915 400 70 35; Text 'READING WEEK' 42 $navy 184 913 400 70
Save-Canvas 'poster0'

New-Canvas 768 1024		# rules
$g.Clear((Color $cream))
$g.FillRectangle((Brush $coral), 0, 0, 768, 210); Text 'LIBRARY RULES' 84 $cream 0 0 768 210
$n = 0
foreach ($rule in 'No running', 'Keep quiet', 'No food or drinks', 'Return your books', 'Obey the teacher') {
	$g.FillEllipse((Brush $yellow), 60, 265 + 145 * $n, 96, 96); Text "$($n + 1)" 60 $navy 60 (262 + 145 * $n) 96 96
	Text $rule 58 $navy 190 (265 + 145 * $n) 560 96 'Bold' 'Near'; $n++
}
Save-Canvas 'poster1'

New-Canvas 768 1024		# quiet please
$g.Clear((Color $mint))
Round $cream 124 130 520 430 90; $g.FillPolygon((Brush $cream), (Points @(280, 540, 270, 680, 400, 540)))
Text 'Shh...' 170 $navy 124 130 520 420
Text "QUIET`nPLEASE" 140 $cream 0 660 768 330
Save-Canvas 'poster2'

New-Canvas 1024 640		# notice board
$g.Clear((Color @(214, 168, 116)))
$rng = New-Object Random 4
for ($i = 0; $i -lt 2600; $i++) { $g.FillEllipse((Brush @(150, 104, 62) $rng.Next(20, 80)), $rng.Next(1024), $rng.Next(640), 5, 4) }
Round $yellow 332 26 360 78 20; Text 'NOTICES' 50 $navy 332 22 360 82
$spots = @(@(60, 60, 200, 260, 'EXAM TIMETABLE', 0), @(300, 140, 220, 190, 'SPORTS DAY', 1), @(560, 130, 190, 250, 'CHESS CLUB', 2), @(790, 60, 180, 220, 'LOST: BLUE UMBRELLA', 3), @(70, 370, 260, 210, 'TOP READERS', 4), @(370, 370, 180, 220, 'CHOIR PRACTICE', 0), @(600, 420, 200, 170, 'RECYCLE PAPER', 2), @(830, 330, 150, 250, 'CANTEEN MENU', 1))
$tones = @(255, 255, 250), @(190, 228, 246), @(255, 236, 170), @(255, 206, 196), @(204, 236, 214)
foreach ($s in $spots) {
	$state = $g.Save(); $g.TranslateTransform($s[0] + $s[2] / 2, $s[1] + $s[3] / 2); $g.RotateTransform($rng.Next(-5, 6)); $g.TranslateTransform(-$s[2] / 2, -$s[3] / 2)
	$g.FillRectangle((Brush @(90, 60, 40) 70), 6, 8, $s[2], $s[3]); $g.FillRectangle((Brush $tones[$s[5]]), 0, 0, $s[2], $s[3])
	Text $s[4] 25 $navy 8 16 ($s[2] - 16) 66
	for ($y = 96; $y -lt $s[3] - 16; $y += 20) { $g.FillRectangle((Brush @(120, 130, 150) 150), 20, $y, ($s[2] - 40) * (0.6 + 0.4 * $rng.NextDouble()), 6) }
	$g.FillEllipse((Brush $coral), $s[2] / 2 - 9, 2, 18, 18); $g.Restore($state)
}
Save-Canvas 'board'

New-Canvas 512 160; $g.Clear((Color @(20, 150, 92))); Text 'EXIT' 128 @(255, 255, 255) 0 -8 512 170; Save-Canvas 'exit'
New-Canvas 512 256; $g.Clear((Color @(255, 250, 240))); $g.FillRectangle((Brush @(214, 56, 50)), 0, 0, 512, 120); Text 'DETENTION' 70 @(255, 255, 255) 0 -6 512 126; Text 'stand here' 62 @(214, 56, 50) 0 120 512 130; Save-Canvas 'detention'
New-Canvas 512 320		# computer that still has to be hacked, and one that is done; the material adds the colour
$g.Clear((Color @(46, 120, 206))); Round @(255, 255, 255) 60 50 392 220 18; $g.FillRectangle((Brush @(196, 220, 244)), 60, 70, 392, 26)
Text 'PASSWORD' 46 @(46, 120, 206) 60 100 392 60; Round @(226, 236, 248) 100 176 312 60 12; foreach ($k in 0..4) { $g.FillEllipse((Brush $navy), 134 + 54 * $k, 194, 24, 24) }
Save-Canvas 'screen'
New-Canvas 512 320; $g.Clear((Color @(34, 160, 96))); Text 'UNLOCKED' 66 @(255, 255, 255) 0 196 512 90
$pen = New-Object Drawing.Pen ([Drawing.Color]::White), 30; $pen.StartCap = $pen.EndCap = 'Round'; $pen.LineJoin = 'Round'; $g.DrawLines($pen, (Points @(188, 116, 238, 164, 330, 60))); Save-Canvas 'screendone'

# ---------------------------------------------------------------- outside and floor
New-Canvas 4096 1024	# the school at night behind the windows, five windows wide (762 each); the moon is only in the first
$grad = New-Object Drawing.Drawing2D.LinearGradientBrush (New-Object Drawing.PointF 0, 0), (New-Object Drawing.PointF 0, 820), (Color @(22, 36, 88)), (Color @(92, 116, 178))
$g.FillRectangle($grad, 0, 0, 4096, 1024)
$rng = New-Object Random 9
for ($i = 0; $i -lt 420; $i++) { $d = 2 + 4 * $rng.NextDouble(); $g.FillEllipse((Brush @(255, 250, 225) $rng.Next(110, 255)), $rng.Next(4096), $rng.Next(560), $d, $d) }
Blob @(255, 240, 190) 150 250 230 220 220; $g.FillEllipse((Brush @(255, 246, 208)), 180, 160, 140, 140); $g.FillEllipse((Brush @(240, 224, 178)), 212, 188, 28, 28); $g.FillEllipse((Brush @(240, 224, 178)), 262, 240, 20, 20)
foreach ($c in @(560, 330, 150, 26), @(1000, 250, 190, 30), @(1110, 226, 120, 34), @(1900, 400, 200, 28), @(2650, 190, 170, 30), @(2740, 214, 120, 26), @(3400, 330, 190, 30)) { $g.FillEllipse((Brush @(150, 168, 214) 110), $c[0] - $c[2], $c[1] - $c[3], 2 * $c[2], 2 * $c[3]) }
foreach ($b in @(820, 520, 620), @(2360, 560, 420), @(3160, 500, 600)) {	# school blocks, some rooms still lit
	$g.FillRectangle((Brush @(58, 66, 112)), $b[0], $b[1], $b[2], 380); $g.FillRectangle((Brush @(40, 46, 86)), ($b[0] - 15), ($b[1] - 20), ($b[2] + 30), 30)
	for ($k = 0; $k -lt [int](($b[2] - 40) / 92); $k++) { foreach ($r in 0, 1, 2) { $on = $rng.NextDouble() -lt 0.45; $g.FillRectangle((Brush $(if ($on) { @(255, 208, 116) } else { @(36, 44, 84) })), ($b[0] + 32 + 92 * $k), ($b[1] + 36 + 92 * $r), 60, 56) } }
}
for ($i = 0; $i -lt 1000; $i++) { $x = $rng.Next(-40, 4136); $y = 830 + $rng.Next(-1, 2) * 40 - [int](100 * [Math]::Abs([Math]::Sin($x / 210.0))) + $rng.Next(60); $r = $rng.Next(34, 74); $t = $rng.NextDouble(); $g.FillEllipse((Brush @([int](24 + 26 * $t), [int](52 + 40 * $t), [int](74 + 34 * $t))), $x - $r, $y - $r, 2 * $r, 2 * $r) }
$g.FillRectangle((Brush @(30, 58, 76)), 0, 910, 4096, 120)
Save-Canvas 'view'
foreach ($r in 0, 1) {
	New-Canvas 1024 700
	$main = @((94, 164, 204), (244, 196, 96))[$r]; $band = @(250, 246, 232)
	$g.Clear((Color $main)); $pen = New-Object Drawing.Pen (Color $band), 22; $g.DrawRectangle($pen, 48, 48, 928, 604); $pen.Width = 6; $g.DrawRectangle($pen, 82, 82, 860, 536)
	for ($x = 160; $x -lt 900; $x += 118) { for ($y = 150; $y -lt 600; $y += 100) { $o = 59 * (($y / 100) % 2 -eq 1); $g.FillEllipse((Brush $band 150), $x + $o * 0 - 9, $y - 9, 18, 18) } }
	for ($i = 0; $i -lt 9000; $i++) { $g.FillRectangle((Brush @(60, 60, 80) 16), $rng.Next(1024), $rng.Next(700), 5, 2) }
	Save-Canvas "rug$r"
}
# round rug with the library's emblem: open book, moon and stars
New-Canvas 1024 1024
$navy = @(38, 62, 122); $cream = @(250, 240, 214); $gold = @(246, 188, 84)
$g.Clear((Color $navy))
$g.TranslateTransform(512, 512)
foreach ($ring in @(486, 26, $gold), @(436, 8, $cream)) { $pen = New-Object Drawing.Pen (Color $ring[2]), $ring[1]; $g.DrawEllipse($pen, -$ring[0], -$ring[0], 2 * $ring[0], 2 * $ring[0]) }
for ($k = 0; $k -lt 24; $k++) { $a = $k * [Math]::PI / 12; $g.FillEllipse((Brush $cream), [single](386 * [Math]::Cos($a) - 9), [single](386 * [Math]::Sin($a) - 9), 18, 18) }
$g.FillEllipse((Brush $gold), -110, -300, 220, 220); $g.FillEllipse((Brush $navy), -50, -326, 210, 210)
foreach ($s in @(-200, -170, 34), @(214, -150, 28), @(-250, -20, 20), @(262, 0, 22), @(150, -276, 18)) {
	$star = for ($k = 0; $k -lt 10; $k++) { $a = $k * [Math]::PI / 5 - [Math]::PI / 2; $r = $(if ($k % 2) { 0.45 } else { 1 }) * $s[2]; $s[0] + $r * [Math]::Cos($a); $s[1] + $r * [Math]::Sin($a) }
	$g.FillPolygon((Brush $gold), (Points $star))
}
foreach ($s in -1, 1) {
	$g.FillPolygon((Brush $gold), (Points @(0, 226, ($s * 262), 196, ($s * 262), 18, 0, 50)))
	$g.FillPolygon((Brush $cream), (Points @(($s * 6), 200, ($s * 90), 168, ($s * 240), 172, ($s * 240), -6, ($s * 90), -8, ($s * 6), 30)))
	$pen = New-Object Drawing.Pen (Color $navy 150), 7
	for ($k = 0; $k -lt 4; $k++) { $g.DrawLine($pen, ($s * 40), (46 + 34 * $k), ($s * 206), (26 + 36 * $k)) }
}
$rng = New-Object Random 4
for ($i = 0; $i -lt 9000; $i++) { $g.FillRectangle((Brush @(60, 60, 80) 16), $rng.Next(-512, 512), $rng.Next(-512, 512), 5, 2) }
Save-Canvas 'emblem'
