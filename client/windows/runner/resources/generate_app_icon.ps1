Add-Type -AssemblyName System.Drawing

$size = 256
$bitmap = [System.Drawing.Bitmap]::new($size, $size, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
$graphics = [System.Drawing.Graphics]::FromImage($bitmap)
$graphics.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
$graphics.CompositingQuality = [System.Drawing.Drawing2D.CompositingQuality]::HighQuality
$graphics.Clear([System.Drawing.Color]::Transparent)

try {
    $shieldPath = [System.Drawing.Drawing2D.GraphicsPath]::new()
    $shieldPath.AddPolygon([System.Drawing.Point[]]@(
        [System.Drawing.Point]::new(128, 16),
        [System.Drawing.Point]::new(218, 56),
        [System.Drawing.Point]::new(212, 145),
        [System.Drawing.Point]::new(190, 195),
        [System.Drawing.Point]::new(128, 242),
        [System.Drawing.Point]::new(66, 195),
        [System.Drawing.Point]::new(44, 145),
        [System.Drawing.Point]::new(38, 56)
    ))
    $shieldBrush = [System.Drawing.Drawing2D.LinearGradientBrush]::new(
        [System.Drawing.Rectangle]::new(35, 15, 190, 230),
        [System.Drawing.Color]::FromArgb(18,165,255),
        [System.Drawing.Color]::FromArgb(6,27,104),
        [System.Drawing.Drawing2D.LinearGradientMode]::ForwardDiagonal
    )
    $graphics.FillPath($shieldBrush, $shieldPath)
    $edgePen = [System.Drawing.Pen]::new([System.Drawing.Color]::FromArgb(56,191,255), 4)
    $graphics.DrawPath($edgePen, $shieldPath)

    $nib = [System.Drawing.Drawing2D.GraphicsPath]::new()
    $nib.AddPolygon([System.Drawing.Point[]]@(
        [System.Drawing.Point]::new(128, 55),
        [System.Drawing.Point]::new(91, 126),
        [System.Drawing.Point]::new(111, 157),
        [System.Drawing.Point]::new(128, 196),
        [System.Drawing.Point]::new(145, 157),
        [System.Drawing.Point]::new(165, 126)
    ))
    $graphics.FillPath([System.Drawing.Brushes]::White, $nib)
    $spinePen = [System.Drawing.Pen]::new([System.Drawing.Color]::FromArgb(8,116,232), 6)
    $spinePen.StartCap = [System.Drawing.Drawing2D.LineCap]::Round
    $spinePen.EndCap = [System.Drawing.Drawing2D.LineCap]::Round
    $graphics.DrawLine($spinePen, 128, 57, 128, 193)
    $centerBrush = [System.Drawing.SolidBrush]::new([System.Drawing.Color]::FromArgb(7,85,200))
    $centerPen = [System.Drawing.Pen]::new([System.Drawing.Color]::White, 2)
    $graphics.FillEllipse($centerBrush, 116, 116, 24, 24)
    $graphics.DrawEllipse($centerPen, 116, 116, 24, 24)

    $orbit = [System.Drawing.Drawing2D.GraphicsPath]::new()
    $orbit.AddBezier(26, 164, 70, 207, 151, 185, 218, 109)
    $orbit.AddBezier(218, 109, 245, 78, 239, 51, 212, 43)
    $orbitBrush = [System.Drawing.Drawing2D.LinearGradientBrush]::new(
        [System.Drawing.Point]::new(20, 180),
        [System.Drawing.Point]::new(238, 45),
        [System.Drawing.Color]::FromArgb(0,212,255),
        [System.Drawing.Color]::FromArgb(6,47,186)
    )
    $orbitPen = [System.Drawing.Pen]::new($orbitBrush, 13)
    $orbitPen.StartCap = [System.Drawing.Drawing2D.LineCap]::Round
    $orbitPen.EndCap = [System.Drawing.Drawing2D.LineCap]::Round
    $graphics.DrawPath($orbitPen, $orbit)

    $pngStream = [System.IO.MemoryStream]::new()
    $bitmap.Save($pngStream, [System.Drawing.Imaging.ImageFormat]::Png)
    $png = $pngStream.ToArray()
    $icoStream = [System.IO.MemoryStream]::new()
    $writer = [System.IO.BinaryWriter]::new($icoStream)
    $writer.Write([UInt16]0)
    $writer.Write([UInt16]1)
    $writer.Write([UInt16]1)
    $writer.Write([Byte]0)
    $writer.Write([Byte]0)
    $writer.Write([Byte]0)
    $writer.Write([Byte]0)
    $writer.Write([UInt16]1)
    $writer.Write([UInt16]32)
    $writer.Write([UInt32]$png.Length)
    $writer.Write([UInt32]22)
    $writer.Write($png)
    $writer.Flush()
    [System.IO.File]::WriteAllBytes((Join-Path $PSScriptRoot 'app_icon.ico'), $icoStream.ToArray())
}
finally {
    $graphics.Dispose()
    $bitmap.Dispose()
}