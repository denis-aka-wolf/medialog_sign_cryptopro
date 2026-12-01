[CmdletBinding()]
param(
    [string]$SdkArchiveRoot = '',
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
$LocalArtifactsRoot = Join-Path $ProjectRoot 'artifacts\local'
$OutputRoot = Join-Path $LocalArtifactsRoot 'server'
if ([string]::IsNullOrWhiteSpace($SdkArchiveRoot)) { $SdkArchiveRoot = Join-Path $ProjectRoot 'docs\pki_sdk_docs' }
$SdkArchiveRoot = [System.IO.Path]::GetFullPath($SdkArchiveRoot)
$BuildToken = '{0}-{1}' -f $PID, ([Guid]::NewGuid().ToString('N'))
$StagingRoot = Join-Path $LocalArtifactsRoot "server.building.$BuildToken"
$BackupRoot = Join-Path $LocalArtifactsRoot "server.backup.$BuildToken"
$BridgeOutputRoot = Join-Path $StagingRoot 'native-bridges'
$NativeWorkRoot = Join-Path $StagingRoot '.native-build-work'
$SdkVersions = @('5.0.11455', '5.0.12000', '5.0.13003', '5.0.13840')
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
if (-not (Get-Command Expand-Archive -ErrorAction SilentlyContinue)) {
    throw 'PowerShell Expand-Archive is required to unpack CryptoPro SDK archives.'
}
foreach ($version in $SdkVersions) {
    $archive = Join-Path $SdkArchiveRoot "sdk_$version.zip"
    if (-not (Test-Path -LiteralPath $archive -PathType Leaf)) {
        throw "CryptoPro SDK archive not found: $archive"
    }
}
if (-not (Test-Path -LiteralPath $ServiceProject)) {
    throw "Signing Service project not found: $ServiceProject"
}
if (-not (Test-Path -LiteralPath $BootstrapProject)) {
    throw "AdminBootstrap project not found: $BootstrapProject"
}

$null = New-Item -ItemType Directory -Force -Path $LocalArtifactsRoot
$null = New-Item -ItemType Directory -Path $StagingRoot

try {
    Write-Host '[1/4] Publishing self-contained Signing Service...' -ForegroundColor Cyan
    Invoke-Checked -FilePath 'dotnet' -Arguments @(
        'publish', $ServiceProject,
        '--configuration', $Configuration,
        '--runtime', $RuntimeIdentifier,
        '--self-contained', 'true',
        '--output', $StagingRoot,
        '-p:UseAppHost=true'
    )

    Write-Host '[2/4] Publishing AdminBootstrap...' -ForegroundColor Cyan
    Invoke-Checked -FilePath 'dotnet' -Arguments @(
        'publish', $BootstrapProject,
        '--configuration', $Configuration,
        '--runtime', $RuntimeIdentifier,
        '--self-contained', 'true',
        '--output', (Join-Path $StagingRoot 'admin-bootstrap'),
        '-p:UseAppHost=true'
    )

    $null = New-Item -ItemType Directory -Force -Path $BridgeOutputRoot,$NativeWorkRoot

    Write-Host '[3/4] Building Native Bridge variants for all supported CryptoPro SDK versions...' -ForegroundColor Cyan
    foreach ($version in $SdkVersions) {
        Write-Host "  -> CryptoPro SDK $version" -ForegroundColor Yellow
        $extractRoot = Join-Path $NativeWorkRoot "sdk-$version"
        $buildRoot = Join-Path $NativeWorkRoot "build-$version"
        $archive = Join-Path $SdkArchiveRoot "sdk_$version.zip"
        $null = New-Item -ItemType Directory -Force -Path $extractRoot
        Expand-Archive -LiteralPath $archive -DestinationPath $extractRoot -Force

        # SDK archives are not guaranteed to have the same top-level directory.
        # Resolve the SDK root from the x64 import library, then verify that its
        # matching CAdES header belongs to the same SDK tree.
        $sdkRoot = $null
        $headers = @(Get-ChildItem -LiteralPath $extractRoot -Filter 'cades.h' -File -Recurse -ErrorAction Stop)
        $libraries = @(Get-ChildItem -LiteralPath $extractRoot -Filter 'cades.lib' -File -Recurse -ErrorAction Stop |
            Where-Object {
                $_.Directory.Name -ieq 'amd64' -and
                $_.Directory.Parent -and
                $_.Directory.Parent.Name -ieq 'lib'
            })

        foreach ($library in $libraries) {
            $candidateRoot = $library.Directory.Parent.Parent.FullName
            $includeRoot = Join-Path $candidateRoot 'include'
            $matchingHeader = $headers | Where-Object {
                $_.FullName.StartsWith($includeRoot + [System.IO.Path]::DirectorySeparatorChar, [System.StringComparison]::OrdinalIgnoreCase)
            } | Select-Object -First 1

            if ($null -ne $matchingHeader) {
                $sdkRoot = $candidateRoot
                break
            }
        }

        if ([string]::IsNullOrWhiteSpace($sdkRoot)) {
            $headerPaths = @($headers | Select-Object -First 10 | ForEach-Object { $_.FullName.Replace($extractRoot, '<SDK>') })
            $libraryPaths = @(Get-ChildItem -LiteralPath $extractRoot -Filter '*.lib' -File -Recurse -ErrorAction SilentlyContinue |
                Where-Object { $_.Name -ieq 'cades.lib' -or $_.Directory.Name -ieq 'amd64' } |
                Select-Object -First 20 |
                ForEach-Object { $_.FullName.Replace($extractRoot, '<SDK>') })

            throw ("SDK {0} archive layout is unsupported. Expected cades.h under an include directory and cades.lib under lib\\amd64. Found headers: [{1}]. Found candidate libraries: [{2}]." -f
                $version, ($headerPaths -join '; '), ($libraryPaths -join '; '))
        }

        Invoke-Checked -FilePath 'cmake' -Arguments @(
            '-S', $NativeDir,
            '-B', $buildRoot,
            '-A', 'x64',
            "-DCRYPTOPRO_SDK_ROOT=$sdkRoot"
        )
        Invoke-Checked -FilePath 'cmake' -Arguments @('--build', $buildRoot, '--config', $Configuration, '--parallel')

        $bridgeExe = Join-Path $buildRoot "$Configuration\cryptopro_native_bridge.exe"
        if (-not (Test-Path -LiteralPath $bridgeExe -PathType Leaf)) {
            throw "Native Bridge for SDK $version was not produced: $bridgeExe"
        }
        $versionOutput = Join-Path $BridgeOutputRoot $version
        $null = New-Item -ItemType Directory -Force -Path $versionOutput
        Copy-Item -LiteralPath $bridgeExe -Destination (Join-Path $versionOutput 'cryptopro_native_bridge.exe') -Force
        if ((Get-Item -LiteralPath (Join-Path $versionOutput 'cryptopro_native_bridge.exe')).Length -lt 100KB) {
            throw "Native Bridge for SDK $version appears incomplete."
        }
    }
    try {
        Remove-Item -LiteralPath $NativeWorkRoot -Recurse -Force -ErrorAction Stop
    }
    catch {
        throw "Could not remove temporary SDK/build files before packaging: $($_.Exception.Message)"
    }

    Write-Host '[4/4] Checking bundle contents...' -ForegroundColor Cyan
    $RequiredFiles = @(
        'Medialog.SigningService.exe',
        'Medialog.SigningService.dll',
        'Medialog.SigningService.deps.json',
        'Medialog.SigningService.runtimeconfig.json',
        'appsettings.json',
        'admin-bootstrap\Medialog.SigningService.AdminBootstrap.exe'
    )
    foreach ($version in $SdkVersions) { $RequiredFiles += "native-bridges\$version\cryptopro_native_bridge.exe" }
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
- native-bridges\<CSP-version>\cryptopro_native_bridge.exe for each supported CryptoPro CSP SDK
- admin-bootstrap\Medialog.SigningService.AdminBootstrap.exe and its publish files

The .NET runtime is included by self-contained publish.

REQUIRED ON THE TARGET WINDOWS x64 MACHINE:
- CryptoPro CSP installed, licensed and configured.
- CryptoPro CAdES Runtime x64 installed.
- A Windows service identity with the required profile, CurrentUser\My certificate/key access,
  and permissions to the configured %ProgramData%\Medialog\SigningService directories.
- HTTPS certificate/PKI provisioning and firewall configuration appropriate for the host.

The bundle contains four Native Bridge builds. The Server Setup installer detects the installed
CryptoPro CSP version, selects only the matching Bridge, and validates it before stopping or
replacing an existing service. If the installed CSP version is not one of the bundled versions,
installation stops without modifying the existing service.

CryptoPro CSP is a machine-level licensed prerequisite and is not included in the application bundle.
The Server Setup installer separately packages cades-x64.msi and installs the CAdES C API Runtime
silently when its initial Native Bridge preflight reports that the runtime is missing.
The separate cadescom-x64.msi package is not a substitute for cades-x64.msi.
The Native Bridge links the MSVC runtime statically, so a separate Microsoft Visual C++ Redistributable
is not required for the Bridge itself.

For manual deployment, copy the Bridge matching the installed CSP version from native-bridges\<version>
to the server root as cryptopro_native_bridge.exe before starting the service.

Default HTTPS port: 8443.
AdminBootstrap is a one-time administrative utility, not a second Windows service.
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
