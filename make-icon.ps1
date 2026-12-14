$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
$sizes = @(16,20,24,32,40,48,64,96,128,256)
$arrays = @()
foreach($size in $sizes){
    $bitmap = [Drawing.Bitmap]::new($size,$size)
    $g = [Drawing.Graphics]::FromImage($bitmap)
    $g.SmoothingMode = 'AntiAlias'
    $g.Clear([Drawing.Color]::Transparent)
    $g.ScaleTransform(($size/64.0),($size/64.0))
    $path=[Drawing.Drawing2D.GraphicsPath]::new()
    $path.AddArc(2,2,26,26,180,90)
    $path.AddArc(36,2,26,26,270,90)
    $path.AddArc(36,36,26,26,0,90)
    $path.AddArc(2,36,26,26,90,90)
    $path.CloseFigure()
    $body=[Drawing.SolidBrush]::new([Drawing.Color]::FromArgb(169,55,38))
    $g.FillPath($body,$path)
    $ink=[Drawing.Color]::FromArgb(255,251,238)
    $pen=[Drawing.Pen]::new($ink,[float]4.6)
    $pen.StartCap='Round'
    $pen.EndCap='Round'
    $pen.LineJoin='Round'
    $line = [Drawing.PointF[]]@([Drawing.PointF]::new(11,35),[Drawing.PointF]::new(19,35),[Drawing.PointF]::new(25,18),[Drawing.PointF]::new(34,46),[Drawing.PointF]::new(41,28),[Drawing.PointF]::new(45,35),[Drawing.PointF]::new(53,35))
    $g.DrawLines($pen,$line)
    $m=[IO.MemoryStream]::new()
    $bitmap.Save($m,[Drawing.Imaging.ImageFormat]::Png)
    $arrays+=,($m.ToArray())
    $m.Dispose()
    $pen.Dispose()
    $body.Dispose()
    $path.Dispose()
    $g.Dispose()
    $bitmap.Dispose()
}
$stream=[IO.File]::Create((Join-Path $PSScriptRoot 'meter.ico'))
$w=[IO.BinaryWriter]::new($stream)
$w.Write([uint16]0)
$w.Write([uint16]1)
$w.Write([uint16]$sizes.Count)
$pos=6+16*$sizes.Count
for($i=0;$i -lt $sizes.Count;$i++){
    $w.Write([byte]($sizes[$i]%256))
    $w.Write([byte]($sizes[$i]%256))
    $w.Write([uint16]0)
    $w.Write([uint16]1)
    $w.Write([uint16]32)
    $w.Write([int]$arrays[$i].Length)
    $w.Write([int]$pos)
    $pos+=$arrays[$i].Length
}
foreach($arr in $arrays){$w.Write([byte[]]$arr)}
$w.Dispose()
$stream.Dispose()
