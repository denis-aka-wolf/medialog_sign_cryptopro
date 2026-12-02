[CmdletBinding()]
param(
    [Parameter(Mandatory)][object]$Record,
    [Parameter(Mandatory)][string]$RepositoryRoot,
    [Parameter(Mandatory)][string]$OutputRoot
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

$manifestPath = Join-Path $OutputRoot 'release-manifest.json'
$legacyManifestPath = Join-Path $RepositoryRoot 'release-manifest.json'
$builds = @()

# Keep the cumulative manifest beside the installer outputs. Migrate the former
# repository-root file only when the output-local manifest does not exist.
$sourceManifestPath = $manifestPath
if (-not (Test-Path -LiteralPath $sourceManifestPath -PathType Leaf) -and
    (Test-Path -LiteralPath $legacyManifestPath -PathType Leaf)) {
    $sourceManifestPath = $legacyManifestPath
}

if (Test-Path -LiteralPath $sourceManifestPath -PathType Leaf) {
    try {
        $existing = Get-Content -LiteralPath $sourceManifestPath -Raw | ConvertFrom-Json
    }
    catch {
        throw "Cannot parse existing release manifest '$sourceManifestPath': $($_.Exception.Message)"
    }

    if ($null -ne $existing -and $existing.PSObject.Properties.Name -contains 'builds') {
        $builds = @($existing.builds)
    }
    elseif ($null -ne $existing) {
        # Migrate the former single-record manifest format.
        $builds = @($existing)
    }
}

$builds += [pscustomobject]$Record

$manifest = [ordered]@{
    product = 'Medialog Sign CryptoPro'
    installerGeneration = '2.0'
    installerTechnology = 'Inno Setup (ISCC)'
    builds = @($builds)
}

New-Item -ItemType Directory -Path $OutputRoot -Force | Out-Null

$json = $manifest | ConvertTo-Json -Depth 20
$tempPath = "$manifestPath.$([Guid]::NewGuid().ToString('N')).tmp"
try {
    [System.IO.File]::WriteAllText(
        $tempPath,
        $json + [Environment]::NewLine,
        (New-Object System.Text.UTF8Encoding($false))
    )
    Move-Item -LiteralPath $tempPath -Destination $manifestPath -Force
}
finally {
    if (Test-Path -LiteralPath $tempPath) {
        Remove-Item -LiteralPath $tempPath -Force -ErrorAction SilentlyContinue
    }
}

[pscustomobject]@{
    Path = $manifestPath
    BuildCount = $builds.Count
}
