[CmdletBinding()]
param(
    [string]$OutputDirectory = ''
)

$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing

# Resolve the default after script startup. PowerShell does not reliably populate
# $PSScriptRoot while evaluating parameter default expressions invoked with -File.
if ([string]::IsNullOrWhiteSpace($OutputDirectory)) {
    $OutputDirectory = Join-Path $PSScriptRoot '..\assets'
}
$OutputDirectory = [System.IO.Path]::GetFullPath($OutputDirectory)
New-Item -ItemType Directory -Path $OutputDirectory -Force | Out-Null

function New-MedialogWizardBitmap {
    param(
        [int]$Width,
        [int]$Height,
        [string]$Path,
        [bool]$IncludeWordmark
    )

    $bitmap = [System.Drawing.Bitmap]::new(
        $Width, $Height, [System.Drawing.Imaging.PixelFormat]::Format24bppRgb)
    $graphics = [System.Drawing.Graphics]::FromImage($bitmap)
    $graphics.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
    $graphics.CompositingQuality = [System.Drawing.Drawing2D.CompositingQuality]::HighQuality
    $graphics.Clear([System.Drawing.Color]::FromArgb(6, 27, 74))

    try {
        $background = [System.Drawing.Drawing2D.LinearGradientBrush]::new(
            [System.Drawing.Rectangle]::new(0, 0, $Width, $Height),
            [System.Drawing.Color]::FromArgb(5, 23, 67),
            [System.Drawing.Color]::FromArgb(12, 72, 150),
            [System.Drawing.Drawing2D.LinearGradientMode]::ForwardDiagonal)
        $graphics.FillRectangle($background, 0, 0, $Width, $Height)
        $background.Dispose()

        $orbitPen = [System.Drawing.Pen]::new(
            [System.Drawing.Color]::FromArgb(90, 28, 180, 255),
            [Math]::Max(1.0, $Width / 35.0))
        $graphics.DrawArc($orbitPen, -($Width * 0.55), $Height * 0.24,
            $Width * 1.65, $Height * 0.48, 205, 235)
        $graphics.DrawArc($orbitPen, $Width * 0.18, $Height * 0.02,
            $Width * 1.05, $Height * 0.35, 20, 190)
        $orbitPen.Dispose()

        $shieldWidth = if ($IncludeWordmark) { $Width * 0.54 } else { $Width * 0.66 }
        $shieldHeight = if ($IncludeWordmark) { $Height * 0.33 } else { $Height * 0.72 }
        $left = ($Width - $shieldWidth) / 2
        $top = if ($IncludeWordmark) { $Height * 0.22 } else { $Height * 0.12 }
        $points = [System.Drawing.PointF[]]@(
            [System.Drawing.PointF]::new($left + $shieldWidth * 0.5, $top),
            [System.Drawing.PointF]::new($left + $shieldWidth, $top + $shieldHeight * 0.18),
            [System.Drawing.PointF]::new($left + $shieldWidth * 0.94, $top + $shieldHeight * 0.58),
            [System.Drawing.PointF]::new($left + $shieldWidth * 0.78, $top + $shieldHeight * 0.82),
            [System.Drawing.PointF]::new($left + $shieldWidth * 0.5, $top + $shieldHeight),
            [System.Drawing.PointF]::new($left + $shieldWidth * 0.22, $top + $shieldHeight * 0.82),
            [System.Drawing.PointF]::new($left + $shieldWidth * 0.06, $top + $shieldHeight * 0.58),
            [System.Drawing.PointF]::new($left, $top + $shieldHeight * 0.18)
        )
        $shieldPath = [System.Drawing.Drawing2D.GraphicsPath]::new()
        $shieldPath.AddPolygon($points)
        $shieldBrush = [System.Drawing.Drawing2D.LinearGradientBrush]::new(
            [System.Drawing.RectangleF]::new($left, $top, $shieldWidth, $shieldHeight),
            [System.Drawing.Color]::FromArgb(18, 165, 255),
            [System.Drawing.Color]::FromArgb(5, 45, 130),
            [System.Drawing.Drawing2D.LinearGradientMode]::ForwardDiagonal)
        $graphics.FillPath($shieldBrush, $shieldPath)
        $edge = [System.Drawing.Pen]::new([System.Drawing.Color]::FromArgb(130, 220, 255), [Math]::Max(1.5, $Width / 75.0))
        $graphics.DrawPath($edge, $shieldPath)

        $nib = [System.Drawing.Drawing2D.GraphicsPath]::new()
        $nib.AddPolygon([System.Drawing.PointF[]]@(
            [System.Drawing.PointF]::new($left + $shieldWidth * 0.5, $top + $shieldHeight * 0.18),
            [System.Drawing.PointF]::new($left + $shieldWidth * 0.29, $top + $shieldHeight * 0.56),
            [System.Drawing.PointF]::new($left + $shieldWidth * 0.5, $top + $shieldHeight * 0.84),
            [System.Drawing.PointF]::new($left + $shieldWidth * 0.71, $top + $shieldHeight * 0.56)
        ))
        $graphics.FillPath([System.Drawing.Brushes]::White, $nib)
        $spine = [System.Drawing.Pen]::new([System.Drawing.Color]::FromArgb(5, 65, 155), [Math]::Max(1.5, $Width / 70.0))
        $graphics.DrawLine($spine, $left + $shieldWidth * 0.5, $top + $shieldHeight * 0.2,
            $left + $shieldWidth * 0.5, $top + $shieldHeight * 0.82)

        if ($IncludeWordmark) {
            $font = [System.Drawing.Font]::new('Segoe UI Semibold', [Math]::Max(8, $Width * 0.085),
                [System.Drawing.FontStyle]::Bold, [System.Drawing.GraphicsUnit]::Pixel)
            $format = [System.Drawing.StringFormat]::new()
            $format.Alignment = [System.Drawing.StringAlignment]::Center
            $rect = [System.Drawing.RectangleF]::new(5, $Height * 0.68, $Width - 10, $Height * 0.12)
            $graphics.DrawString('MEDIALOG SIGN', $font, [System.Drawing.Brushes]::White, $rect, $format)
            $smallFont = [System.Drawing.Font]::new('Segoe UI', [Math]::Max(7, $Width * 0.047),
                [System.Drawing.FontStyle]::Regular, [System.Drawing.GraphicsUnit]::Pixel)
            $smallRect = [System.Drawing.RectangleF]::new(5, $Height * 0.79, $Width - 10, $Height * 0.1)
            $graphics.DrawString('CRYPTOPRO', $smallFont,
                [System.Drawing.SolidBrush]::new([System.Drawing.Color]::FromArgb(180, 225, 255)),
                $smallRect, $format)
            $font.Dispose(); $smallFont.Dispose(); $format.Dispose()
        }

        $bitmap.Save($Path, [System.Drawing.Imaging.ImageFormat]::Bmp)
        $shieldPath.Dispose(); $shieldBrush.Dispose(); $edge.Dispose()
        $nib.Dispose(); $spine.Dispose()
    }
    finally {
        $graphics.Dispose()
        $bitmap.Dispose()
    }
}

New-MedialogWizardBitmap -Width 164 -Height 314 -Path (Join-Path $OutputDirectory 'wizard-side.bmp') -IncludeWordmark $true
New-MedialogWizardBitmap -Width 164 -Height 164 -Path (Join-Path $OutputDirectory 'wizard-small.bmp') -IncludeWordmark $false
Write-Host "Installer artwork created in $OutputDirectory" -ForegroundColor Green
