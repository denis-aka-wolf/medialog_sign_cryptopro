[CmdletBinding()]
param(
    [string]$Configuration = 'Release',
    [string]$Runtime = 'win-x64',
    [string]$OutputRoot = ''
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

$RepositoryRoot = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$VersionFile = Join-Path $RepositoryRoot 'version'
if (-not (Test-Path -LiteralPath $VersionFile -PathType Leaf)) { throw "Version file not found: $VersionFile" }
$versionLines = @(Get-Content -LiteralPath $VersionFile | Where-Object { -not [string]::IsNullOrWhiteSpace($_) })
if ($versionLines.Count -ne 2) { throw 'Version file must contain exactly two lines: s<major.minor.patch> and c<major.minor.patch>.' }
if ($versionLines[1] -notmatch '^c(?<version>\d+\.\d+\.\d+)$') { throw "Invalid client version line in $VersionFile" }
$ProductVersion = $Matches['version']
if ([string]::IsNullOrWhiteSpace($OutputRoot)) {
    $OutputRoot = Join-Path $RepositoryRoot 'artifacts\local\installers'
}
elseif (-not [System.IO.Path]::IsPathRooted($OutputRoot)) {
    $OutputRoot = Join-Path $RepositoryRoot $OutputRoot
}
$OutputRoot = [System.IO.Path]::GetFullPath($OutputRoot)

function Invoke-Checked {
    param([Parameter(Mandatory)][string]$FilePath, [Parameter(Mandatory)][string[]]$Arguments)
    & $FilePath @Arguments
    if ($LASTEXITCODE -ne 0) {
        throw "Command failed ($LASTEXITCODE): $FilePath $($Arguments -join ' ')"
    }
}

function Get-InnoCompiler {
    $command = Get-Command 'ISCC.exe' -ErrorAction SilentlyContinue
    if ($command) { return $command.Source }

    $installRoots = @(
        [Environment]::GetFolderPath([Environment+SpecialFolder]::ProgramFiles),
        [Environment]::GetFolderPath([Environment+SpecialFolder]::ProgramFilesX86),
        $env:ProgramFiles,
        ${env:ProgramFiles(x86)}
    ) | Where-Object { -not [string]::IsNullOrWhiteSpace($_) } | Select-Object -Unique

    foreach ($version in @('Inno Setup 7', 'Inno Setup 6')) {
        foreach ($root in $installRoots) {
            $candidate = Join-Path $root "$version\ISCC.exe"
            if (Test-Path -LiteralPath $candidate -PathType Leaf) { return $candidate }
        }
    }

    throw 'Inno Setup compiler (ISCC.exe) was not found. Install Inno Setup 7 or 6, or add its folder to PATH.'
}

if ([Environment]::OSVersion.Platform -ne [PlatformID]::Win32NT) {
    throw 'The client installer must be built on Windows.'
}

$BundleScript = Join-Path $PSScriptRoot 'build-client.ps1'
$BundleRoot = Join-Path $RepositoryRoot 'artifacts\local\client'
$InstallerRoot = Join-Path $OutputRoot 'Client'
$InnoScript = Join-Path $RepositoryRoot 'installer\Inno\Client.iss'
$ArtworkScript = Join-Path $RepositoryRoot 'installer\scripts\generate-wizard-assets.ps1'

foreach ($path in @($BundleScript, $InnoScript, $ArtworkScript)) {
    if (-not (Test-Path -LiteralPath $path -PathType Leaf)) { throw "Required input not found: $path" }
}

Write-Host '[1/4] Building standalone Flutter client bundle...' -ForegroundColor Cyan
Invoke-Checked -FilePath 'powershell.exe' -Arguments @('-NoProfile','-ExecutionPolicy','Bypass','-File',$BundleScript,'-Configuration',$Configuration)

if (-not (Test-Path -LiteralPath $BundleRoot -PathType Container)) {
    throw "Client bundle was not produced: $BundleRoot"
}
foreach ($relative in @('medialog_signing_client.exe','flutter_windows.dll','data\flutter_assets','README-CLIENT.txt')) {
    if (-not (Test-Path -LiteralPath (Join-Path $BundleRoot $relative))) {
        throw "Required client bundle item is missing: $relative"
    }
}

New-Item -ItemType Directory -Path $InstallerRoot -Force | Out-Null
Write-Host '[2/4] Generating installer artwork...' -ForegroundColor Cyan
Invoke-Checked -FilePath 'powershell.exe' -Arguments @('-NoProfile','-ExecutionPolicy','Bypass','-File',$ArtworkScript)

Write-Host '[3/4] Compiling client installer...' -ForegroundColor Cyan
$iscc = Get-InnoCompiler
Invoke-Checked -FilePath $iscc -Arguments @(
    "/DClientPayloadDir=$BundleRoot",
    "/DInstallerOutputDir=$OutputRoot",
    "/DAppVersion=$ProductVersion",
    $InnoScript
)

$installerFileName = "Medialog-Client-Setup-$ProductVersion.exe"
$installer = Join-Path $OutputRoot "Installers\Client\$installerFileName"
if (-not (Test-Path -LiteralPath $installer -PathType Leaf)) { throw "Client installer was not produced: $installer" }
$destination = Join-Path $InstallerRoot $installerFileName
Copy-Item -LiteralPath $installer -Destination $destination -Force
$hash = (Get-FileHash -LiteralPath $destination -Algorithm SHA256).Hash

Write-Host '[4/4] Client installer ready.' -ForegroundColor Green
Write-Host "Client bundle: $BundleRoot"
Write-Host "Client installer: $destination"
Write-Host "SHA-256: $hash"
) { throw "Invalid client version line in $VersionFile" }
$ProductVersion = $Matches['version']
if ([string]::IsNullOrWhiteSpace($OutputRoot)) {
    $OutputRoot = Join-Path $RepositoryRoot 'artifacts\local\installers'
}
elseif (-not [System.IO.Path]::IsPathRooted($OutputRoot)) {
    $OutputRoot = Join-Path $RepositoryRoot $OutputRoot
}
$OutputRoot = [System.IO.Path]::GetFullPath($OutputRoot)

function Invoke-Checked {
    param([Parameter(Mandatory)][string]$FilePath, [Parameter(Mandatory)][string[]]$Arguments)
    & $FilePath @Arguments
    if ($LASTEXITCODE -ne 0) {
        throw "Command failed ($LASTEXITCODE): $FilePath $($Arguments -join ' ')"
    }
}

function Get-InnoCompiler {
    $command = Get-Command 'ISCC.exe' -ErrorAction SilentlyContinue
    if ($command) { return $command.Source }

    $installRoots = @(
        [Environment]::GetFolderPath([Environment+SpecialFolder]::ProgramFiles),
        [Environment]::GetFolderPath([Environment+SpecialFolder]::ProgramFilesX86),
        $env:ProgramFiles,
        ${env:ProgramFiles(x86)}
    ) | Where-Object { -not [string]::IsNullOrWhiteSpace($_) } | Select-Object -Unique

    foreach ($version in @('Inno Setup 7', 'Inno Setup 6')) {
        foreach ($root in $installRoots) {
            $candidate = Join-Path $root "$version\ISCC.exe"
            if (Test-Path -LiteralPath $candidate -PathType Leaf) { return $candidate }
        }
    }

    throw 'Inno Setup compiler (ISCC.exe) was not found. Install Inno Setup 7 or 6, or add its folder to PATH.'
}

if ([Environment]::OSVersion.Platform -ne [PlatformID]::Win32NT) {
    throw 'The client installer must be built on Windows.'
}

$BundleScript = Join-Path $PSScriptRoot 'build-client.ps1'
$BundleRoot = Join-Path $RepositoryRoot 'artifacts\local\client'
$InstallerRoot = Join-Path $OutputRoot 'Client'
$InnoScript = Join-Path $RepositoryRoot 'installer\Inno\Client.iss'
$ArtworkScript = Join-Path $RepositoryRoot 'installer\scripts\generate-wizard-assets.ps1'

foreach ($path in @($BundleScript, $InnoScript, $ArtworkScript)) {
    if (-not (Test-Path -LiteralPath $path -PathType Leaf)) { throw "Required input not found: $path" }
}

Write-Host '[1/4] Building standalone Flutter client bundle...' -ForegroundColor Cyan
Invoke-Checked -FilePath 'powershell.exe' -Arguments @('-NoProfile','-ExecutionPolicy','Bypass','-File',$BundleScript,'-Configuration',$Configuration)

if (-not (Test-Path -LiteralPath $BundleRoot -PathType Container)) {
    throw "Client bundle was not produced: $BundleRoot"
}
foreach ($relative in @('medialog_signing_client.exe','flutter_windows.dll','data\flutter_assets','README-CLIENT.txt')) {
    if (-not (Test-Path -LiteralPath (Join-Path $BundleRoot $relative))) {
        throw "Required client bundle item is missing: $relative"
    }
}

New-Item -ItemType Directory -Path $InstallerRoot -Force | Out-Null
Write-Host '[2/4] Generating installer artwork...' -ForegroundColor Cyan
Invoke-Checked -FilePath 'powershell.exe' -Arguments @('-NoProfile','-ExecutionPolicy','Bypass','-File',$ArtworkScript)

Write-Host '[3/4] Compiling client installer...' -ForegroundColor Cyan
$iscc = Get-InnoCompiler
Invoke-Checked -FilePath $iscc -Arguments @(
    "/DClientPayloadDir=$BundleRoot",
    "/DInstallerOutputDir=$OutputRoot",
    "/DAppVersion=$ProductVersion",
    $InnoScript
)

$installerFileName = "Medialog-Client-Setup-$ProductVersion.exe"
$installer = Join-Path $OutputRoot "Installers\Client\$installerFileName"
if (-not (Test-Path -LiteralPath $installer -PathType Leaf)) { throw "Client installer was not produced: $installer" }
$destination = Join-Path $InstallerRoot $installerFileName
Copy-Item -LiteralPath $installer -Destination $destination -Force
$hash = (Get-FileHash -LiteralPath $destination -Algorithm SHA256).Hash

Write-Host '[4/4] Client installer ready.' -ForegroundColor Green
Write-Host "Client bundle: $BundleRoot"
Write-Host "Client installer: $destination"
Write-Host "SHA-256: $hash"
