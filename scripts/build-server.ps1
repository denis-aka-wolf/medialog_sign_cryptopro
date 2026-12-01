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

function Remove-DirectoryBestEffort {
    param([Parameter(Mandatory = $true)][string]$Path)

    if (-not (Test-Path -LiteralPath $Path)) { return }
    try {
        Remove-Item -LiteralPath $Path -Recurse -Force -ErrorAction Stop
    }
    catch {
        Write-Warning "Could not remove temporary directory '$Path': $($_.Exception.Message)"
    }
}

$ProjectRoot = Split-Path -Parent $PSScriptRoot
$ServiceProject = Join-Path $ProjectRoot 'service\Medialog.SigningService\Medialog.SigningService.csproj'
$BootstrapProject = Join-Path $ProjectRoot 'service\Medialog.SigningService.AdminBootstrap\Medialog.SigningService.AdminBootstrap.csproj'
$NativeDir = Join-Path $ProjectRoot 'native'
$BuildDir = Join-Path $NativeDir 'build-x64'
$LocalArtifactsRoot = Join-Path $ProjectRoot 'artifacts\local'
$OutputRoot = Join-Path $LocalArtifactsRoot 'server'
$BuildToken = '{0}-{1}' -f $PID, ([Guid]::NewGuid().ToString('N'))
$StagingRoot = Join-Path $LocalArtifactsRoot "server.building.$BuildToken"
$BackupRoot = Join-Path $LocalArtifactsRoot "server.backup.$BuildToken"
$BridgeExe = Join-Path $BuildDir "$Configuration\cryptopro_native_bridge.exe"
$PreviousOutputMoved = $false
$NewOutputInstalled = $false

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

$null = New-Item -ItemType Directory -Force -Path $LocalArtifactsRoot
$null = New-Item -ItemType Directory -Path $StagingRoot
$null = New-Item -ItemType Directory -Path (Join-Path $StagingRoot 'admin-bootstrap')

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

    if (-not (Test-Path -LiteralPath $BridgeExe -PathType Leaf)) {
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

    Copy-Item -LiteralPath $BridgeExe -Destination (Join-Path $StagingRoot 'cryptopro_native_bridge.exe') -Force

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

    # Swap only after the new bundle has passed every validation check. Keep the old
    # bundle as a rollback copy until the new directory has been installed successfully.
    if (Test-Path -LiteralPath $OutputRoot) {
        Write-Host 'Preserving previous server bundle before replacement...' -ForegroundColor Yellow
        try {
            Move-Item -LiteralPath $OutputRoot -Destination $BackupRoot -ErrorAction Stop
            $PreviousOutputMoved = $true
        }
        catch {
            throw "Could not move the existing server bundle '$OutputRoot'. It may be in use by the running service. Stop the service and retry. Details: $($_.Exception.Message)"
        }
    }

    try {
        # Moving a freshly published directory can fail on Windows when a process
        # briefly holds a handle to one of its files (for example, antivirus scanning).
        # Copy the validated contents into the output directory instead. The previous
        # bundle remains in BackupRoot until the copy and post-copy validation succeed.
        $null = New-Item -ItemType Directory -Path $OutputRoot -Force
        Get-ChildItem -LiteralPath $StagingRoot -Force | ForEach-Object {
            Copy-Item -LiteralPath $_.FullName -Destination $OutputRoot -Recurse -Force -ErrorAction Stop
        }

        foreach ($RelativePath in $RequiredFiles) {
            $InstalledPath = Join-Path $OutputRoot $RelativePath
            if (-not (Test-Path -LiteralPath $InstalledPath -PathType Leaf)) {
                throw "Copied server bundle is incomplete. Required file is missing: $RelativePath"
            }
        }

        $NewOutputInstalled = $true
    }
    catch {
        $copyError = $_
        if (Test-Path -LiteralPath $OutputRoot) {
            Remove-DirectoryBestEffort -Path $OutputRoot
        }
        if ($PreviousOutputMoved -and (Test-Path -LiteralPath $BackupRoot) -and -not (Test-Path -LiteralPath $OutputRoot)) {
            try {
                Move-Item -LiteralPath $BackupRoot -Destination $OutputRoot -ErrorAction Stop
                $PreviousOutputMoved = $false
            }
            catch {
                throw "Failed to copy the new server bundle and failed to restore the previous bundle. Staging remains at '$StagingRoot'; backup remains at '$BackupRoot'. Copy error: $($copyError.Exception.Message). Restore error: $($_.Exception.Message)"
            }
        }
        throw "Could not install the validated server bundle into '$OutputRoot'. The previous bundle has been restored when one existed. Details: $($copyError.Exception.Message)"
    }

    Write-Host ''
    Write-Host 'SERVER BUNDLE CREATED:' -ForegroundColor Green
    Write-Host $OutputRoot -ForegroundColor Green
    Write-Host 'Copy this entire server folder to the target Windows x64 machine.' -ForegroundColor Green

    if ($PreviousOutputMoved) {
        Remove-DirectoryBestEffort -Path $BackupRoot
        $PreviousOutputMoved = $false
    }
}
catch {
    Write-Host "SERVER BUNDLE BUILD FAILED: $($_.Exception.Message)" -ForegroundColor Red
    throw
}
finally {
    if (-not $NewOutputInstalled -and $PreviousOutputMoved -and
        (Test-Path -LiteralPath $BackupRoot) -and -not (Test-Path -LiteralPath $OutputRoot)) {
        try {
            Move-Item -LiteralPath $BackupRoot -Destination $OutputRoot -ErrorAction Stop
            Write-Warning 'Restored the previous server bundle after the failed build.'
        }
        catch {
            Write-Warning "Could not restore previous server bundle automatically. Backup remains at '$BackupRoot': $($_.Exception.Message)"
        }
    }

    Remove-DirectoryBestEffort -Path $StagingRoot
}
