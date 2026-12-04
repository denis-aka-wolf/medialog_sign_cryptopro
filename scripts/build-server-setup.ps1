[CmdletBinding()]
param(
    [string]$ProductVersion = '',
    [string]$OutputRoot = ''
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

$RepositoryRoot = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$BuildScript = Join-Path $PSScriptRoot 'build-server-installer.ps1'

function Assert-PowerShellSyntax {
    param([Parameter(Mandatory = $true)][string]$Path)

    $tokens = $null
    $parseErrors = $null
    [System.Management.Automation.Language.Parser]::ParseFile(
        $Path,
        [ref]$tokens,
        [ref]$parseErrors
    ) | Out-Null

    if ($parseErrors.Count -gt 0) {
        $details = ($parseErrors | ForEach-Object {
            '{0}:{1}: {2}' -f $_.Extent.StartLineNumber, $_.Extent.StartColumnNumber, $_.Message
        }) -join [Environment]::NewLine
        throw "PowerShell syntax validation failed for '$Path':$([Environment]::NewLine)$details"
    }
}

if ([Environment]::OSVersion.Platform -ne [PlatformID]::Win32NT) {
    throw 'The server installer must be built on Windows x64.'
}
if (-not [Environment]::Is64BitOperatingSystem) {
    throw 'The server installer requires Windows x64.'
}
if (-not (Test-Path -LiteralPath $BuildScript -PathType Leaf)) {
    throw "Server installer build script not found: $BuildScript"
}

# Parse every PowerShell file that participates in the server installer build
# or is embedded into the installer and executed on the target server.
$PowerShellInputs = @(
    $PSCommandPath,
    $BuildScript,
    (Join-Path $PSScriptRoot 'build-server.ps1'),
    (Join-Path $RepositoryRoot 'installer\scripts\generate-wizard-assets.ps1'),
    (Join-Path $RepositoryRoot 'scripts\provision-first-admin-token.ps1')
)
foreach ($path in $PowerShellInputs) {
    if (-not (Test-Path -LiteralPath $path -PathType Leaf)) {
        throw "Required PowerShell build input is missing: $path"
    }
    Assert-PowerShellSyntax -Path $path
}
Write-Host 'PowerShell syntax validation passed for all server-build scripts and the embedded bootstrap script.' -ForegroundColor Green

foreach ($tool in @('dotnet', 'cmake')) {
    if (-not (Get-Command $tool -ErrorAction SilentlyContinue)) {
        throw "Required build tool '$tool' was not found in PATH."
    }
}
foreach ($relative in @(
    'docs\pki_sdk_docs\SDK\include\cades.h',
    'docs\pki_sdk_docs\SDK\lib\amd64\cades.lib',
    'docs\pki_sdk_docs\SDK\bin\cades-x64.msi',
    'installer\Inno\Server.iss',
    'installer\Server\ServiceProvisioner\Medialog.ServiceProvisioner.csproj'
)) {
    $path = Join-Path $RepositoryRoot $relative
    if (-not (Test-Path -LiteralPath $path -PathType Leaf)) {
        throw "Required server installer input is missing: $path"
    }
}

$arguments = @(
    '-NoProfile',
    '-ExecutionPolicy', 'Bypass',
    '-File', $BuildScript,
    '-SkipGitPull',
    '-DeferReleaseCommit'
)
if (-not [string]::IsNullOrWhiteSpace($ProductVersion)) {
    $arguments += @('-ProductVersion', $ProductVersion)
}
if (-not [string]::IsNullOrWhiteSpace($OutputRoot)) {
    $arguments += @('-OutputRoot', $OutputRoot)
}

Write-Host 'Starting local Server Setup build. Git pull, version bump, commit and push are disabled.' -ForegroundColor Cyan
$WindowsPowerShell = Join-Path $env:SystemRoot 'System32\WindowsPowerShell\v1.0\powershell.exe'
if (-not (Test-Path -LiteralPath $WindowsPowerShell -PathType Leaf)) {
    throw "Windows PowerShell 5.1 was not found: $WindowsPowerShell"
}
& $WindowsPowerShell @arguments
if ($LASTEXITCODE -ne 0) {
    throw "Server Setup build failed with exit code $LASTEXITCODE."
}

$versionFile = Join-Path $RepositoryRoot 'version'
$versionLines = @(Get-Content -LiteralPath $versionFile | Where-Object { -not [string]::IsNullOrWhiteSpace($_) })
if ($versionLines.Count -ne 2 -or $versionLines[0] -notmatch '^s(?<version>\d+\.\d+\.\d+)$') {
    throw "Cannot determine server installer version from '$versionFile'."
}
$builtVersion = $Matches['version']
$installerRoot = if ([string]::IsNullOrWhiteSpace($OutputRoot)) {
    Join-Path $RepositoryRoot 'artifacts\local\installers\Server'
} elseif ([System.IO.Path]::IsPathRooted($OutputRoot)) {
    Join-Path ([System.IO.Path]::GetFullPath($OutputRoot)) 'Server'
} else {
    Join-Path (Join-Path $RepositoryRoot $OutputRoot) 'Server'
}
$installerPath = Join-Path $installerRoot "medialog_sign_cryptopro_server_$builtVersion.exe"
if (-not (Test-Path -LiteralPath $installerPath -PathType Leaf)) {
    throw "Build script returned success, but the expected installer is missing: $installerPath"
}
$file = Get-Item -LiteralPath $installerPath
if ($file.Length -lt 1MB) {
    throw "Installer file is unexpectedly small ($($file.Length) bytes): $installerPath"
}
$hash = (Get-FileHash -LiteralPath $installerPath -Algorithm SHA256).Hash

Write-Host ''
Write-Host 'SERVER INSTALLER BUILD COMPLETED.' -ForegroundColor Green
Write-Host "Version:  $builtVersion"
Write-Host "File:     $installerPath"
Write-Host "Size:     $($file.Length) bytes"
Write-Host "SHA-256:  $hash"
Write-Host ''
Write-Host 'No Git operation was performed by this local build entry point.' -ForegroundColor Green
