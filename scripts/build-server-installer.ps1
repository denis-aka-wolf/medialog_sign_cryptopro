[CmdletBinding()]
param(
    [string]$Configuration = 'Release',
    [string]$Runtime = 'win-x64',
    [string]$OutputRoot = '',
    [string]$ProductVersion = ''
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

$RepositoryRoot = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
$VersionFile = Join-Path $RepositoryRoot 'version'
if (-not (Test-Path -LiteralPath $VersionFile -PathType Leaf)) {
    throw "Version file not found: $VersionFile"
}
$versionLines = @(Get-Content -LiteralPath $VersionFile | Where-Object { -not [string]::IsNullOrWhiteSpace($_) })
if ($versionLines.Count -ne 2) {
    throw "Version file must contain exactly two lines: s<major.minor.patch> and c<major.minor.patch>."
}
if ($versionLines[0] -notmatch '^s(?<version>\d+\.\d+\.\d+)$') {
    throw "Invalid server version line in $VersionFile"
}
$ProductVersionFromFile = $Matches['version']
if ($versionLines[1] -notmatch '^c(?<version>\d+\.\d+\.\d+)$') {
    throw "Invalid client version line in $VersionFile"
}
if (-not [string]::IsNullOrWhiteSpace($ProductVersion) -and $ProductVersion -ne $ProductVersionFromFile) {
    throw "Requested ProductVersion '$ProductVersion' does not match server version '$ProductVersionFromFile' in version file."
}
$ProductVersion = $ProductVersionFromFile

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
    throw 'The server installer must be built on Windows.'
}
if ($Runtime -ne 'win-x64') { throw 'Installer 2.0 currently supports win-x64 only.' }

$BundleScript = Join-Path $PSScriptRoot 'build-server.ps1'
$BundleRoot = Join-Path $RepositoryRoot 'artifacts\local\server'
$StagingRoot = Join-Path $RepositoryRoot 'artifacts\local\installer-staging\server'
$PayloadRoot = Join-Path $StagingRoot 'Server\Service'
$BridgeSourceRoot = Join-Path $BundleRoot 'native-bridge'
$ProvisionerOutput = Join-Path $StagingRoot 'Server\ServiceProvisioner'
$RuntimeSource = Join-Path $RepositoryRoot 'docs\pki_sdk_docs\SDK\bin\cades-x64.msi'
$RuntimeStaging = Join-Path $StagingRoot 'Server\Runtime'
$InstallerRoot = Join-Path $OutputRoot 'Server'
$InnoScript = Join-Path $RepositoryRoot 'installer\Inno\Server.iss'
$ProvisionerProject = Join-Path $RepositoryRoot 'installer\Server\ServiceProvisioner\Medialog.ServiceProvisioner.csproj'
$ArtworkScript = Join-Path $RepositoryRoot 'installer\scripts\generate-wizard-assets.ps1'

foreach ($path in @($BundleScript, $InnoScript, $ProvisionerProject, $ArtworkScript, $RuntimeSource)) {
    if (-not (Test-Path -LiteralPath $path -PathType Leaf)) { throw "Required input not found: $path" }
}

Write-Host '[1/5] Building standalone server bundle...' -ForegroundColor Cyan
Invoke-Checked -FilePath 'powershell.exe' -Arguments @('-NoProfile','-ExecutionPolicy','Bypass','-File',$BundleScript,'-Configuration',$Configuration,'-RuntimeIdentifier',$Runtime,'-ProductVersion',$ProductVersion)

if (-not (Test-Path -LiteralPath $BundleRoot -PathType Container)) {
    throw "Server bundle was not produced: $BundleRoot"
}
foreach ($relative in @('Medialog.SigningService.exe','Medialog.SigningService.dll','appsettings.json','admin-bootstrap\Medialog.SigningService.AdminBootstrap.exe','README-SERVER.txt','native-bridge\cryptopro_native_bridge.exe')) {
    if (-not (Test-Path -LiteralPath (Join-Path $BundleRoot $relative))) {
        throw "Required server bundle item is missing: $relative"
    }
}

$expectedVersion = [Version]$ProductVersion
$actualFileVersionText = (Get-Item -LiteralPath (Join-Path $BundleRoot 'Medialog.SigningService.exe')).VersionInfo.FileVersion
try { $actualFileVersion = [Version]$actualFileVersionText }
catch { throw "Signing Service EXE has no valid numeric FileVersion: '$actualFileVersionText'." }
if ($actualFileVersion.Major -ne $expectedVersion.Major -or
    $actualFileVersion.Minor -ne $expectedVersion.Minor -or
    $actualFileVersion.Build -ne $expectedVersion.Build -or
    ($expectedVersion.Revision -ge 0 -and $actualFileVersion.Revision -ne $expectedVersion.Revision)) {
    throw "Signing Service FileVersion '$actualFileVersion' does not match release ProductVersion '$ProductVersion'."
}

if (Test-Path -LiteralPath $StagingRoot) { Remove-Item -LiteralPath $StagingRoot -Recurse -Force }
New-Item -ItemType Directory -Path $PayloadRoot,$ProvisionerOutput,$RuntimeStaging,$InstallerRoot -Force | Out-Null
Copy-Item -Path (Join-Path $BundleRoot '*') -Destination $PayloadRoot -Recurse -Force
Remove-Item -LiteralPath (Join-Path $PayloadRoot 'native-bridge') -Recurse -Force
Copy-Item -LiteralPath $RuntimeSource -Destination (Join-Path $RuntimeStaging 'cades-x64.msi') -Force
if ((Get-Item -LiteralPath (Join-Path $RuntimeStaging 'cades-x64.msi')).Length -lt 100KB) {
    throw 'Bundled CAdES Runtime MSI appears incomplete.'
}

# The installer helper merges this defaults file into appsettings.json at install time.
# Keep the original deployment bundle unchanged for manual deployments.
Rename-Item -LiteralPath (Join-Path $PayloadRoot 'appsettings.json') -NewName 'appsettings.defaults.json'

Write-Host '[2/5] Publishing service provisioning helper...' -ForegroundColor Cyan
Invoke-Checked -FilePath 'dotnet' -Arguments @(
    'publish',$ProvisionerProject,'--configuration',$Configuration,
    '--runtime',$Runtime,'--self-contained','true',
    '-p:PublishSingleFile=true','-p:IncludeNativeLibrariesForSelfExtract=true',"-p:Version=$ProductVersion",
    '--output',$ProvisionerOutput
)
$helper = Join-Path $ProvisionerOutput 'Medialog.ServiceProvisioner.exe'
if (-not (Test-Path -LiteralPath $helper)) { throw 'Medialog.ServiceProvisioner.exe was not produced.' }

Write-Host '[3/5] Generating installer artwork...' -ForegroundColor Cyan
Invoke-Checked -FilePath 'powershell.exe' -Arguments @('-NoProfile','-ExecutionPolicy','Bypass','-File',$ArtworkScript)

Write-Host '[4/5] Compiling server installer...' -ForegroundColor Cyan
$iscc = Get-InnoCompiler
Invoke-Checked -FilePath $iscc -Arguments @(
    "/DServerPayloadDir=$PayloadRoot",
    "/DBridgePayloadDir=$BridgeSourceRoot",
    "/DInstallerOutputDir=$StagingRoot",
    "/DAppVersion=$ProductVersion",
    $InnoScript
)

$installer = Join-Path $StagingRoot 'Installers\Server\Medialog-Server-Setup.exe'
if (-not (Test-Path -LiteralPath $installer -PathType Leaf)) { throw "Server installer was not produced: $installer" }
$destination = Join-Path $InstallerRoot 'Medialog-Server-Setup.exe'
Copy-Item -LiteralPath $installer -Destination $destination -Force
$hash = (Get-FileHash -LiteralPath $destination -Algorithm SHA256).Hash

Write-Host '[5/5] Server installer ready.' -ForegroundColor Green
Write-Host "Server bundle: $BundleRoot"
Write-Host "Server installer: $destination"
Write-Host "SHA-256: $hash"

# Advance the server patch version only after the installer has been produced and hashed.
$versionParts = $ProductVersion.Split('.')
$nextServerVersion = "$($versionParts[0]).$($versionParts[1]).$([int]$versionParts[2] + 1)"
$clientVersion = $versionLines[1].Substring(1)
$updatedVersionContent = "s$nextServerVersion`r`nc$clientVersion`r`n"
[System.IO.File]::WriteAllText($VersionFile, $updatedVersionContent, (New-Object System.Text.UTF8Encoding($false)))
Write-Host "Next server version: $nextServerVersion"
Write-Host "Client version unchanged: $clientVersion"

# Advance only the server patch version after the installer has been fully produced.
$versionParts = $ProductVersion.Split('.')
$nextServerVersion = "$($versionParts[0]).$($versionParts[1]).$([int]$versionParts[2] + 1)"
$updatedVersionContent = "s$nextServerVersion`r`nc$($versionLines[1].Substring(1))`r`n"
[System.IO.File]::WriteAllText($VersionFile, $updatedVersionContent, (New-Object System.Text.UTF8Encoding($false)))
Write-Host "Next server version: $nextServerVersion"
Write-Host "Client version unchanged: $($versionLines[1].Substring(1))"
 -or $versionLines[1] -notmatch '^c(?<version>\d+\.\d+\.\d+)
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
    throw 'The server installer must be built on Windows.'
}
if ($Runtime -ne 'win-x64') { throw 'Installer 2.0 currently supports win-x64 only.' }

$BundleScript = Join-Path $PSScriptRoot 'build-server.ps1'
$BundleRoot = Join-Path $RepositoryRoot 'artifacts\local\server'
$StagingRoot = Join-Path $RepositoryRoot 'artifacts\local\installer-staging\server'
$PayloadRoot = Join-Path $StagingRoot 'Server\Service'
$BridgeSourceRoot = Join-Path $BundleRoot 'native-bridge'
$ProvisionerOutput = Join-Path $StagingRoot 'Server\ServiceProvisioner'
$RuntimeSource = Join-Path $RepositoryRoot 'docs\pki_sdk_docs\SDK\bin\cades-x64.msi'
$RuntimeStaging = Join-Path $StagingRoot 'Server\Runtime'
$InstallerRoot = Join-Path $OutputRoot 'Server'
$InnoScript = Join-Path $RepositoryRoot 'installer\Inno\Server.iss'
$ProvisionerProject = Join-Path $RepositoryRoot 'installer\Server\ServiceProvisioner\Medialog.ServiceProvisioner.csproj'
$ArtworkScript = Join-Path $RepositoryRoot 'installer\scripts\generate-wizard-assets.ps1'

foreach ($path in @($BundleScript, $InnoScript, $ProvisionerProject, $ArtworkScript, $RuntimeSource)) {
    if (-not (Test-Path -LiteralPath $path -PathType Leaf)) { throw "Required input not found: $path" }
}

Write-Host '[1/5] Building standalone server bundle...' -ForegroundColor Cyan
Invoke-Checked -FilePath 'powershell.exe' -Arguments @('-NoProfile','-ExecutionPolicy','Bypass','-File',$BundleScript,'-Configuration',$Configuration,'-RuntimeIdentifier',$Runtime,'-ProductVersion',$ProductVersion)

if (-not (Test-Path -LiteralPath $BundleRoot -PathType Container)) {
    throw "Server bundle was not produced: $BundleRoot"
}
foreach ($relative in @('Medialog.SigningService.exe','Medialog.SigningService.dll','appsettings.json','admin-bootstrap\Medialog.SigningService.AdminBootstrap.exe','README-SERVER.txt','native-bridge\cryptopro_native_bridge.exe')) {
    if (-not (Test-Path -LiteralPath (Join-Path $BundleRoot $relative))) {
        throw "Required server bundle item is missing: $relative"
    }
}

$expectedVersion = [Version]$ProductVersion
$actualFileVersionText = (Get-Item -LiteralPath (Join-Path $BundleRoot 'Medialog.SigningService.exe')).VersionInfo.FileVersion
try { $actualFileVersion = [Version]$actualFileVersionText }
catch { throw "Signing Service EXE has no valid numeric FileVersion: '$actualFileVersionText'." }
if ($actualFileVersion.Major -ne $expectedVersion.Major -or
    $actualFileVersion.Minor -ne $expectedVersion.Minor -or
    $actualFileVersion.Build -ne $expectedVersion.Build -or
    ($expectedVersion.Revision -ge 0 -and $actualFileVersion.Revision -ne $expectedVersion.Revision)) {
    throw "Signing Service FileVersion '$actualFileVersion' does not match release ProductVersion '$ProductVersion'."
}

if (Test-Path -LiteralPath $StagingRoot) { Remove-Item -LiteralPath $StagingRoot -Recurse -Force }
New-Item -ItemType Directory -Path $PayloadRoot,$ProvisionerOutput,$RuntimeStaging,$InstallerRoot -Force | Out-Null
Copy-Item -Path (Join-Path $BundleRoot '*') -Destination $PayloadRoot -Recurse -Force
Remove-Item -LiteralPath (Join-Path $PayloadRoot 'native-bridge') -Recurse -Force
Copy-Item -LiteralPath $RuntimeSource -Destination (Join-Path $RuntimeStaging 'cades-x64.msi') -Force
if ((Get-Item -LiteralPath (Join-Path $RuntimeStaging 'cades-x64.msi')).Length -lt 100KB) {
    throw 'Bundled CAdES Runtime MSI appears incomplete.'
}

# The installer helper merges this defaults file into appsettings.json at install time.
# Keep the original deployment bundle unchanged for manual deployments.
Rename-Item -LiteralPath (Join-Path $PayloadRoot 'appsettings.json') -NewName 'appsettings.defaults.json'

Write-Host '[2/5] Publishing service provisioning helper...' -ForegroundColor Cyan
Invoke-Checked -FilePath 'dotnet' -Arguments @(
    'publish',$ProvisionerProject,'--configuration',$Configuration,
    '--runtime',$Runtime,'--self-contained','true',
    '-p:PublishSingleFile=true','-p:IncludeNativeLibrariesForSelfExtract=true',"-p:Version=$ProductVersion",
    '--output',$ProvisionerOutput
)
$helper = Join-Path $ProvisionerOutput 'Medialog.ServiceProvisioner.exe'
if (-not (Test-Path -LiteralPath $helper)) { throw 'Medialog.ServiceProvisioner.exe was not produced.' }

Write-Host '[3/5] Generating installer artwork...' -ForegroundColor Cyan
Invoke-Checked -FilePath 'powershell.exe' -Arguments @('-NoProfile','-ExecutionPolicy','Bypass','-File',$ArtworkScript)

Write-Host '[4/5] Compiling server installer...' -ForegroundColor Cyan
$iscc = Get-InnoCompiler
Invoke-Checked -FilePath $iscc -Arguments @(
    "/DServerPayloadDir=$PayloadRoot",
    "/DBridgePayloadDir=$BridgeSourceRoot",
    "/DInstallerOutputDir=$StagingRoot",
    "/DAppVersion=$ProductVersion",
    $InnoScript
)

$installer = Join-Path $StagingRoot 'Installers\Server\Medialog-Server-Setup.exe'
if (-not (Test-Path -LiteralPath $installer -PathType Leaf)) { throw "Server installer was not produced: $installer" }
$destination = Join-Path $InstallerRoot 'Medialog-Server-Setup.exe'
Copy-Item -LiteralPath $installer -Destination $destination -Force
$hash = (Get-FileHash -LiteralPath $destination -Algorithm SHA256).Hash

Write-Host '[5/5] Server installer ready.' -ForegroundColor Green
Write-Host "Server bundle: $BundleRoot"
Write-Host "Server installer: $destination"
Write-Host "SHA-256: $hash"
) {
    throw "Version file must contain exactly two lines: s<major.minor.patch> and c<major.minor.patch>."
}
$ProductVersionFromFile = $Matches['version']
if (-not [string]::IsNullOrWhiteSpace($ProductVersion) -and $ProductVersion -ne $ProductVersionFromFile) {
    throw "Requested ProductVersion '$ProductVersion' does not match server version '$ProductVersionFromFile' in version file."
}
$ProductVersion = $ProductVersionFromFile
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
    throw 'The server installer must be built on Windows.'
}
if ($Runtime -ne 'win-x64') { throw 'Installer 2.0 currently supports win-x64 only.' }

$BundleScript = Join-Path $PSScriptRoot 'build-server.ps1'
$BundleRoot = Join-Path $RepositoryRoot 'artifacts\local\server'
$StagingRoot = Join-Path $RepositoryRoot 'artifacts\local\installer-staging\server'
$PayloadRoot = Join-Path $StagingRoot 'Server\Service'
$BridgeSourceRoot = Join-Path $BundleRoot 'native-bridge'
$ProvisionerOutput = Join-Path $StagingRoot 'Server\ServiceProvisioner'
$RuntimeSource = Join-Path $RepositoryRoot 'docs\pki_sdk_docs\SDK\bin\cades-x64.msi'
$RuntimeStaging = Join-Path $StagingRoot 'Server\Runtime'
$InstallerRoot = Join-Path $OutputRoot 'Server'
$InnoScript = Join-Path $RepositoryRoot 'installer\Inno\Server.iss'
$ProvisionerProject = Join-Path $RepositoryRoot 'installer\Server\ServiceProvisioner\Medialog.ServiceProvisioner.csproj'
$ArtworkScript = Join-Path $RepositoryRoot 'installer\scripts\generate-wizard-assets.ps1'

foreach ($path in @($BundleScript, $InnoScript, $ProvisionerProject, $ArtworkScript, $RuntimeSource)) {
    if (-not (Test-Path -LiteralPath $path -PathType Leaf)) { throw "Required input not found: $path" }
}

Write-Host '[1/5] Building standalone server bundle...' -ForegroundColor Cyan
Invoke-Checked -FilePath 'powershell.exe' -Arguments @('-NoProfile','-ExecutionPolicy','Bypass','-File',$BundleScript,'-Configuration',$Configuration,'-RuntimeIdentifier',$Runtime,'-ProductVersion',$ProductVersion)

if (-not (Test-Path -LiteralPath $BundleRoot -PathType Container)) {
    throw "Server bundle was not produced: $BundleRoot"
}
foreach ($relative in @('Medialog.SigningService.exe','Medialog.SigningService.dll','appsettings.json','admin-bootstrap\Medialog.SigningService.AdminBootstrap.exe','README-SERVER.txt','native-bridge\cryptopro_native_bridge.exe')) {
    if (-not (Test-Path -LiteralPath (Join-Path $BundleRoot $relative))) {
        throw "Required server bundle item is missing: $relative"
    }
}

$expectedVersion = [Version]$ProductVersion
$actualFileVersionText = (Get-Item -LiteralPath (Join-Path $BundleRoot 'Medialog.SigningService.exe')).VersionInfo.FileVersion
try { $actualFileVersion = [Version]$actualFileVersionText }
catch { throw "Signing Service EXE has no valid numeric FileVersion: '$actualFileVersionText'." }
if ($actualFileVersion.Major -ne $expectedVersion.Major -or
    $actualFileVersion.Minor -ne $expectedVersion.Minor -or
    $actualFileVersion.Build -ne $expectedVersion.Build -or
    ($expectedVersion.Revision -ge 0 -and $actualFileVersion.Revision -ne $expectedVersion.Revision)) {
    throw "Signing Service FileVersion '$actualFileVersion' does not match release ProductVersion '$ProductVersion'."
}

if (Test-Path -LiteralPath $StagingRoot) { Remove-Item -LiteralPath $StagingRoot -Recurse -Force }
New-Item -ItemType Directory -Path $PayloadRoot,$ProvisionerOutput,$RuntimeStaging,$InstallerRoot -Force | Out-Null
Copy-Item -Path (Join-Path $BundleRoot '*') -Destination $PayloadRoot -Recurse -Force
Remove-Item -LiteralPath (Join-Path $PayloadRoot 'native-bridge') -Recurse -Force
Copy-Item -LiteralPath $RuntimeSource -Destination (Join-Path $RuntimeStaging 'cades-x64.msi') -Force
if ((Get-Item -LiteralPath (Join-Path $RuntimeStaging 'cades-x64.msi')).Length -lt 100KB) {
    throw 'Bundled CAdES Runtime MSI appears incomplete.'
}

# The installer helper merges this defaults file into appsettings.json at install time.
# Keep the original deployment bundle unchanged for manual deployments.
Rename-Item -LiteralPath (Join-Path $PayloadRoot 'appsettings.json') -NewName 'appsettings.defaults.json'

Write-Host '[2/5] Publishing service provisioning helper...' -ForegroundColor Cyan
Invoke-Checked -FilePath 'dotnet' -Arguments @(
    'publish',$ProvisionerProject,'--configuration',$Configuration,
    '--runtime',$Runtime,'--self-contained','true',
    '-p:PublishSingleFile=true','-p:IncludeNativeLibrariesForSelfExtract=true',"-p:Version=$ProductVersion",
    '--output',$ProvisionerOutput
)
$helper = Join-Path $ProvisionerOutput 'Medialog.ServiceProvisioner.exe'
if (-not (Test-Path -LiteralPath $helper)) { throw 'Medialog.ServiceProvisioner.exe was not produced.' }

Write-Host '[3/5] Generating installer artwork...' -ForegroundColor Cyan
Invoke-Checked -FilePath 'powershell.exe' -Arguments @('-NoProfile','-ExecutionPolicy','Bypass','-File',$ArtworkScript)

Write-Host '[4/5] Compiling server installer...' -ForegroundColor Cyan
$iscc = Get-InnoCompiler
Invoke-Checked -FilePath $iscc -Arguments @(
    "/DServerPayloadDir=$PayloadRoot",
    "/DBridgePayloadDir=$BridgeSourceRoot",
    "/DInstallerOutputDir=$StagingRoot",
    "/DAppVersion=$ProductVersion",
    $InnoScript
)

$installer = Join-Path $StagingRoot 'Installers\Server\Medialog-Server-Setup.exe'
if (-not (Test-Path -LiteralPath $installer -PathType Leaf)) { throw "Server installer was not produced: $installer" }
$destination = Join-Path $InstallerRoot 'Medialog-Server-Setup.exe'
Copy-Item -LiteralPath $installer -Destination $destination -Force
$hash = (Get-FileHash -LiteralPath $destination -Algorithm SHA256).Hash

Write-Host '[5/5] Server installer ready.' -ForegroundColor Green
Write-Host "Server bundle: $BundleRoot"
Write-Host "Server installer: $destination"
Write-Host "SHA-256: $hash"
