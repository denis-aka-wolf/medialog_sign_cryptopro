[CmdletBinding()]
param(
    [string]$CryptoProSdkRoot = 'C:\Program Files (x86)\Crypto Pro\SDK',
    [string]$Configuration = 'Release',
    [string]$RuntimeIdentifier = 'win-x64'
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

function Invoke-Checked {
    param(
        [Parameter(Mandatory = $true)][string]$FilePath,
        [Parameter(Mandatory = $true)][string[]]$Arguments
    )

    & $FilePath @Arguments
    if ($LASTEXITCODE -ne 0) {
        throw "Command failed ($LASTEXITCODE): $FilePath $($Arguments -join ' ')"
    }
}

$ProjectRoot = Split-Path -Parent $PSScriptRoot
$ServiceProject = Join-Path $ProjectRoot 'service\Medialog.SigningService\Medialog.SigningService.csproj'
$BootstrapProject = Join-Path $ProjectRoot 'service\Medialog.SigningService.AdminBootstrap\Medialog.SigningService.AdminBootstrap.csproj'
$NativeDir = Join-Path $ProjectRoot 'native'
$BuildDir = Join-Path $NativeDir 'build-x64'
$OutputRoot = Join-Path $ProjectRoot 'artifacts\local\server'
$StagingRoot = Join-Path $ProjectRoot 'artifacts\local\server.building'
$BridgeExe = Join-Path $BuildDir "$Configuration\cryptopro_native_bridge.exe"

if ([Environment]::OSVersion.Platform -ne [PlatformID]::Win32NT) {
    throw 'The server bundle must be built on Windows x64.'
}
if (-not (Get-Command dotnet -ErrorAction SilentlyContinue)) {
    throw '.NET 10 SDK was not found. Install the .NET 10 SDK and retry.'
}
if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) {
    throw 'CMake 3.24 or newer was not found in PATH.'
}
if (-not (Test-Path -LiteralPath (Join-Path $CryptoProSdkRoot 'include\cades.h'))) {
    throw "CryptoPro SDK header not found: $CryptoProSdkRoot\include\cades.h"
}
if (-not (Test-Path -LiteralPath (Join-Path $CryptoProSdkRoot 'lib\amd64\cades.lib'))) {
    throw "CryptoPro x64 import library not found: $CryptoProSdkRoot\lib\amd64\cades.lib"
}
if (-not (Test-Path -LiteralPath $ServiceProject)) {
    throw "Signing Service project not found: $ServiceProject"
}
if (-not (Test-Path -LiteralPath $BootstrapProject)) {
    throw "AdminBootstrap project not found: $BootstrapProject"
}

$null = New-Item -ItemType Directory -Force -Path (Split-Path -Parent $OutputRoot)
if (Test-Path -LiteralPath $StagingRoot) {
    Remove-Item -LiteralPath $StagingRoot -Recurse -Force
}
$null = New-Item -ItemType Directory -Force -Path $StagingRoot
$null = New-Item -ItemType Directory -Force -Path (Join-Path $StagingRoot 'admin-bootstrap')

try {
    Write-Host '[1/4] Building Native Bridge (x64)...' -ForegroundColor Cyan
    Invoke-Checked -FilePath 'cmake' -Arguments @(
        '-S', $NativeDir,
        '-B', $BuildDir,
        '-A', 'x64',
        "-DCRYPTOPRO_SDK_ROOT=$CryptoProSdkRoot"
    )
    Invoke-Checked -FilePath 'cmake' -Arguments @(
        '--build', $BuildDir,
        '--config', $Configuration,
        '--parallel'
    )

    if (-not (Test-Path -LiteralPath $BridgeExe)) {
        throw "Native Bridge executable was not produced: $BridgeExe"
    }
    Write-Host '[2/4] Publishing self-contained Signing Service...' -ForegroundColor Cyan
    Invoke-Checked -FilePath 'dotnet' -Arguments @(
        'publish', $ServiceProject,
        '--configuration', $Configuration,
        '--runtime', $RuntimeIdentifier,
        '--self-contained', 'true',
        '--output', $StagingRoot,
        '-p:UseAppHost=true'
    )

    Write-Host '[3/4] Publishing AdminBootstrap...' -ForegroundColor Cyan
    Invoke-Checked -FilePath 'dotnet' -Arguments @(
        'publish', $BootstrapProject,
        '--configuration', $Configuration,
        '--runtime', $RuntimeIdentifier,
        '--self-contained', 'true',
        '--output', (Join-Path $StagingRoot 'admin-bootstrap'),
        '-p:UseAppHost=true'
    )

    Copy-Item -LiteralPath $BridgeExe -Destination (Join-Path $StagingRoot 'cryptopro_native_bridge.exe')

    # The Bridge is built with the dynamic MSVC runtime (/MD). Include the matching
    # x64 runtime DLLs when Visual Studio Build Tools exposes its redistributable folder.
    $ProgramFilesX86 = [Environment]::GetFolderPath([Environment+SpecialFolder]::ProgramFilesX86)
    if ([string]::IsNullOrWhiteSpace($ProgramFilesX86)) {
        $ProgramFilesX86 = $env:ProgramFiles
    }
    $VsWhere = Join-Path $ProgramFilesX86 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (Test-Path -LiteralPath $VsWhere) {
        $VsInstall = & $VsWhere -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.Redist.14.Latest -property installationPath
        if ($LASTEXITCODE -eq 0 -and $VsInstall) {
            $RedistRoot = Join-Path $VsInstall 'VC\Redist\MSVC'
            if (Test-Path -LiteralPath $RedistRoot) {
                $RuntimeDirs = Get-ChildItem -LiteralPath $RedistRoot -Directory -Recurse -Filter 'x64' |
                    ForEach-Object { Join-Path $_.FullName 'Microsoft.VC143.CRT' } |
                    Where-Object { Test-Path -LiteralPath $_ } |
                    Sort-Object -Descending
                $RuntimeDir = $RuntimeDirs | Select-Object -First 1
                if ($RuntimeDir) {
                    Get-ChildItem -LiteralPath $RuntimeDir -File -Filter '*.dll' |
                        Copy-Item -Destination $StagingRoot -Force
                }
            }
        }
    }

    Write-Host '[4/4] Checking bundle contents...' -ForegroundColor Cyan
    $RequiredFiles = @(
        'Medialog.SigningService.exe',
        'Medialog.SigningService.dll',
        'Medialog.SigningService.deps.json',
        'Medialog.SigningService.runtimeconfig.json',
        'appsettings.json',
        'cryptopro_native_bridge.exe',
        'admin-bootstrap\Medialog.SigningService.AdminBootstrap.exe'
    )
    foreach ($RelativePath in $RequiredFiles) {
        $FullPath = Join-Path $StagingRoot $RelativePath
        if (-not (Test-Path -LiteralPath $FullPath -PathType Leaf)) {
            throw "Required server bundle file is missing: $RelativePath"
        }
    }

    $Readme = @'
MEDIALOG SIGNING SERVER BUNDLE
==============================

Contents:
- Medialog.SigningService.exe and self-contained .NET publish files
- appsettings.json
- cryptopro_native_bridge.exe
- admin-bootstrap\Medialog.SigningService.AdminBootstrap.exe and its publish files

The .NET runtime is included by self-contained publish.

REQUIRED ON THE TARGET WINDOWS x64 MACHINE:
- CryptoPro CSP installed, licensed and configured.
- CryptoPro CAdES Runtime x64 installed.
- A Windows service identity with the required profile, CurrentUser\My certificate/key access,
  and permissions to the configured %ProgramData%\Medialog\SigningService directories.
- HTTPS certificate/PKI provisioning and firewall configuration appropriate for the host.

CryptoPro CSP and CAdES Runtime are machine-level licensed components. They are intentionally
not copied from the SDK or bundled with this application. The MSVC x64 runtime DLLs are copied
when found in the Visual Studio Build Tools redistributable directory. If they are absent from
this folder, install the Microsoft Visual C++ x64 Redistributable on the target machine.
The CryptoPro SDK is needed only to build cryptopro_native_bridge.exe.

Default HTTPS port: 8443.
Native Bridge path: .\cryptopro_native_bridge.exe

AdminBootstrap is a one-time administrative utility, not a second Windows service.
It requires the CSR and output paths described by the AdminBootstrap command-line usage.
'@
    Set-Content -LiteralPath (Join-Path $StagingRoot 'README-SERVER.txt') -Value $Readme -Encoding UTF8

    if (Test-Path -LiteralPath $OutputRoot) {
        Remove-Item -LiteralPath $OutputRoot -Recurse -Force
    }
    Move-Item -LiteralPath $StagingRoot -Destination $OutputRoot

    Write-Host ''
    Write-Host 'SERVER BUNDLE CREATED:' -ForegroundColor Green
    Write-Host $OutputRoot -ForegroundColor Green
    Write-Host 'Copy this entire server folder to the target Windows x64 machine.' -ForegroundColor Green
}
catch {
    Write-Error $_
    throw
}
finally {
    if (Test-Path -LiteralPath $StagingRoot) {
        Remove-Item -LiteralPath $StagingRoot -Recurse -Force
    }
}
