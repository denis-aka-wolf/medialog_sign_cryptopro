Add-Type -AssemblyName System.Drawing

$size = 256
$bitmap = New-Object System.Drawing.Bitmap($size, $size, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
$graphics = [System.Drawing.Graphics]::FromImage($bitmap)
$graphics.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
$graphics.CompositingQuality = [System.Drawing.Drawing2D.CompositingQuality]::HighQuality
$graphics.Clear([System.Drawing.Color]::Transparent)

try {
    $shieldPath = New-Object System.Drawing.Drawing2D.GraphicsPath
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
    $shieldBrush = New-Object System.Drawing.Drawing2D.LinearGradientBrush(
        [System.Drawing.Rectangle]::new(35, 15, 190, 230),
        [System.Drawing.Color]::FromArgb(18,165,255),
        [System.Drawing.Color]::FromArgb(6,27,104),
        45
    )
    $graphics.FillPath($shieldBrush, $shieldPath)
    $edgePen = New-Object System.Drawing.Pen([System.Drawing.Color]::FromArgb(56,191,255), 4)
    $graphics.DrawPath($edgePen, $shieldPath)

    $nib = New-Object System.Drawing.Drawing2D.GraphicsPath
    $nib.AddPolygon([System.Drawing.Point[]]@(
        [System.Drawing.Point]::new(128, 55),
        [System.Drawing.Point]::new(91, 126),
        [System.Drawing.Point]::new(111, 157),
        [System.Drawing.Point]::new(128, 196),
        [System.Drawing.Point]::new(145, 157),
        [System.Drawing.Point]::new(165, 126)
    ))
    $graphics.FillPath([System.Drawing.Brushes]::White, $nib)
    $spinePen = New-Object System.Drawing.Pen([System.Drawing.Color]::FromArgb(8,116,232), 6)
    $spinePen.StartCap = [System.Drawing.Drawing2D.LineCap]::Round
    $spinePen.EndCap = [System.Drawing.Drawing2D.LineCap]::Round
    $graphics.DrawLine($spinePen, 128, 57, 128, 193)
    $graphics.FillEllipse((New-Object System.Drawing.SolidBrush([System.Drawing.Color]::FromArgb(7,85,200))), 116, 116, 24, 24)
    $graphics.DrawEllipse((New-Object System.Drawing.Pen([System.Drawing.Color]::White, 2)), 116, 116, 24, 24)

    $orbit = New-Object System.Drawing.Drawing2D.GraphicsPath
    $orbit.AddBezier(26, 164, 70, 207, 151, 185, 218, 109)
    $orbit.AddBezier(218, 109, 245, 78, 239, 51, 212, 43)
    $orbitPen = New-Object System.Drawing.Pen(
        (New-Object System.Drawing.Drawing2D.LinearGradientBrush(
            [System.Drawing.Point]::new(20, 180),
            [System.Drawing.Point]::new(238, 45),
            [System.Drawing.Color]::FromArgb(0,212,255),
            [System.Drawing.Color]::FromArgb(6,47,186)
        )),
        13
    )
    $orbitPen.StartCap = [System.Drawing.Drawing2D.LineCap]::Round
    $orbitPen.EndCap = [System.Drawing.Drawing2D.LineCap]::Round
    $graphics.DrawPath($orbitPen, $orbit)

    $pngStream = New-Object System.IO.MemoryStream
    $bitmap.Save($pngStream, [System.Drawing.Imaging.ImageFormat]::Png)
    $png = $pngStream.ToArray()
    $icoStream = New-Object System.IO.MemoryStream
    $writer = New-Object System.IO.BinaryWriter($icoStream)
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