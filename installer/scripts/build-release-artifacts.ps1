[CmdletBinding()]
param(
    [string]$Configuration = 'Release',
    [string]$Runtime = 'win-x64',
    [string]$OutputDirectory = ''
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

$RepositoryRoot = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
if ([string]::IsNullOrWhiteSpace($OutputDirectory)) {
    $OutputDirectory = Join-Path $RepositoryRoot 'artifacts\installer-staging'
}
elseif (-not [System.IO.Path]::IsPathRooted($OutputDirectory)) {
    $OutputDirectory = Join-Path $RepositoryRoot $OutputDirectory
}
$OutputDirectory = [System.IO.Path]::GetFullPath($OutputDirectory)

$ServiceProject = Join-Path $RepositoryRoot 'service\Medialog.SigningService\Medialog.SigningService.csproj'
$ProvisionerProject = Join-Path $RepositoryRoot 'installer\Server\ServiceProvisioner\Medialog.ServiceProvisioner.csproj'
$ClientDirectory = Join-Path $RepositoryRoot 'client'
$ClientScript = Join-Path $RepositoryRoot 'installer\Inno\Client.iss'
$ServerScript = Join-Path $RepositoryRoot 'installer\Inno\Server.iss'
$BridgeExecutable = Join-Path $RepositoryRoot 'native\build-x64\Release\cryptopro_native_bridge.exe'

function Require-Command([string]$Name, [string]$Hint) {
    if (-not (Get-Command $Name -ErrorAction SilentlyContinue)) {
        throw "$Name was not found. $Hint"
    }
}

function Invoke-Checked {
    param([string]$FilePath, [string[]]$Arguments)
    & $FilePath @Arguments
    if ($LASTEXITCODE -ne 0) {
        throw "Command failed ($LASTEXITCODE): $FilePath $($Arguments -join ' ')"
    }
}

Require-Command 'dotnet' 'Install the .NET 10 SDK.'
Require-Command 'flutter' 'Install Flutter SDK and add flutter to PATH.'

$IsccCommand = Get-Command 'ISCC.exe' -ErrorAction SilentlyContinue
$Iscc = if ($IsccCommand) { $IsccCommand.Source } else { '' }
if ([string]::IsNullOrWhiteSpace($Iscc)) {
    $ProgramFilesX86 = [Environment]::GetFolderPath([Environment+SpecialFolder]::ProgramFilesX86)
    $Candidate = Join-Path $ProgramFilesX86 'Inno Setup 6\ISCC.exe'
    if (Test-Path -LiteralPath $Candidate) { $Iscc = $Candidate }
}
if ([string]::IsNullOrWhiteSpace($Iscc) -or -not (Test-Path -LiteralPath $Iscc)) {
    throw 'Inno Setup 6 compiler (ISCC.exe) was not found. Install Inno Setup 6 and retry.'
}

foreach ($Path in @($ServiceProject, $ProvisionerProject, $ClientScript, $ServerScript,
    (Join-Path $ClientDirectory 'pubspec.yaml'), $BridgeExecutable)) {
    if (-not (Test-Path -LiteralPath $Path)) {
        throw "Required input not found: $Path"
    }
}

$ServiceOutput = Join-Path $OutputDirectory 'Server\Service'
$ClientOutput = Join-Path $OutputDirectory 'Client\Application'
$ProvisionerOutput = Join-Path $OutputDirectory 'Server\ServiceProvisioner'
$InstallerRoot = Join-Path $OutputDirectory 'Installers'
$ClientInstallerOutput = Join-Path $InstallerRoot 'Client'
$ServerInstallerOutput = Join-Path $InstallerRoot 'Server'

foreach ($Directory in @($ServiceOutput, $ClientOutput, $ClientInstallerOutput, $ServerInstallerOutput, $ProvisionerOutput)) {
    if (Test-Path -LiteralPath $Directory) {
        Remove-Item -LiteralPath $Directory -Recurse -Force
    }
    New-Item -ItemType Directory -Path $Directory -Force | Out-Null
}

if ($Runtime -ne 'win-x64') { throw 'Installer 2.0 currently supports win-x64 only.' }

Write-Host '[1/6] Publishing Signing Service (self-contained win-x64)...' -ForegroundColor Cyan
Invoke-Checked -FilePath 'dotnet' -Arguments @(
    'publish', $ServiceProject, '--configuration', $Configuration,
    '--runtime', $Runtime, '--self-contained', 'true', '--output', $ServiceOutput
)

$DefaultConfig = Join-Path $ServiceOutput 'appsettings.json'
if (-not (Test-Path -LiteralPath $DefaultConfig)) {
    throw 'The published service appsettings.json template is missing.'
}
Copy-Item -LiteralPath $DefaultConfig -Destination (Join-Path $ServiceOutput 'appsettings.defaults.json') -Force
Remove-Item -LiteralPath $DefaultConfig -Force

Write-Host '[2/6] Building Flutter Windows client...' -ForegroundColor Cyan
Push-Location $ClientDirectory
try {
    Invoke-Checked -FilePath 'flutter' -Arguments @('pub', 'get')
    Invoke-Checked -FilePath 'flutter' -Arguments @('build', 'windows', '--release')
}
finally { Pop-Location }

$FlutterBundle = Join-Path $ClientDirectory 'build\windows\x64\runner\Release'
if (-not (Test-Path -LiteralPath $FlutterBundle)) {
    throw "Flutter Windows bundle was not found: $FlutterBundle"
}
Copy-Item -Path (Join-Path $FlutterBundle '*') -Destination $ClientOutput -Recurse -Force
Copy-Item -LiteralPath $BridgeExecutable -Destination (Join-Path $ServiceOutput 'cryptopro_native_bridge.exe') -Force

foreach ($File in @('Medialog.SigningService.exe','Medialog.SigningService.dll','appsettings.defaults.json','cryptopro_native_bridge.exe')) {
    if (-not (Test-Path -LiteralPath (Join-Path $ServiceOutput $File))) {
        throw "Required server artifact is missing: $File"
    }
}
if (-not (Test-Path -LiteralPath (Join-Path $ClientOutput 'medialog_signing_client.exe'))) {
    throw 'Flutter client executable is missing from the staged bundle.'
}

Write-Host '[3/6] Publishing service provisioning helper...' -ForegroundColor Cyan
Invoke-Checked -FilePath 'dotnet' -Arguments @(
    'publish', $ProvisionerProject, '--configuration', $Configuration,
    '--runtime', $Runtime, '--self-contained', 'true',
    '-p:PublishSingleFile=true', '-p:IncludeNativeLibrariesForSelfExtract=true',
    '--output', $ProvisionerOutput
)
$ProvisionerExe = Join-Path $ProvisionerOutput 'Medialog.ServiceProvisioner.exe'
if (-not (Test-Path -LiteralPath $ProvisionerExe)) {
    throw 'Medialog.ServiceProvisioner.exe was not produced.'
}

Write-Host '[4/6] Generating branded wizard artwork...' -ForegroundColor Cyan
$ArtworkScript = Join-Path $RepositoryRoot 'installer\scripts\generate-wizard-assets.ps1'
Invoke-Checked -FilePath 'powershell.exe' -Arguments @('-NoProfile', '-ExecutionPolicy', 'Bypass', '-File', $ArtworkScript)

Write-Host '[5/6] Compiling branded Inno Setup packages...' -ForegroundColor Cyan
Invoke-Checked -FilePath $Iscc -Arguments @(
    "/DClientPayloadDir=$ClientOutput",
    "/DInstallerOutputDir=$OutputDirectory",
    $ClientScript
)
Invoke-Checked -FilePath $Iscc -Arguments @(
    "/DServerPayloadDir=$ServiceOutput",
    "/DInstallerOutputDir=$OutputDirectory",
    $ServerScript
)

$ClientSetupExe = Join-Path $ClientInstallerOutput 'Medialog-Client-Setup.exe'
$ServerSetupExe = Join-Path $ServerInstallerOutput 'Medialog-Server-Setup.exe'
foreach ($Installer in @($ClientSetupExe, $ServerSetupExe)) {
    if (-not (Test-Path -LiteralPath $Installer)) {
        throw "Inno Setup package was not produced: $Installer"
    }
}

Write-Host '[6/6] Calculating release hashes...' -ForegroundColor Cyan
$Manifest = [ordered]@{
    product = 'Medialog Sign CryptoPro'
    installerGeneration = '2.0'
    installerTechnology = 'Inno Setup 6'
    architecture = $Runtime
    configuration = $Configuration
    stagedAtUtc = [DateTime]::UtcNow.ToString('O')
    client = [ordered]@{
        installer = 'Installers/Client/Medialog-Client-Setup.exe'
        sha256 = (Get-FileHash -LiteralPath $ClientSetupExe -Algorithm SHA256).Hash
        supportedScopes = @('per-user', 'per-machine')
        ordinaryUninstall = 'removes application files and shortcuts; preserves user data'
        fullUninstall = 'explicit /FULLCLEANUP action; removes client-owned LocalAppData settings'
    }
    server = [ordered]@{
        installer = 'Installers/Server/Medialog-Server-Setup.exe'
        sha256 = (Get-FileHash -LiteralPath $ServerSetupExe -Algorithm SHA256).Hash
        serviceName = 'MedialogSigningService'
        serviceIdentityPolicy = 'dedicated Windows account; LocalSystem forbidden'
        ordinaryUninstall = 'removes service, binaries and product firewall rule; preserves ProgramData'
        fullUninstall = 'explicit /FULLCLEANUP action; removes ProgramData after destructive confirmation'
        healthCheck = 'HTTPS GET /api/v1/health'
        cryptoAcceptance = 'requires separate Bridge diagnostics and test-signature validation under service identity'
    }
    prerequisites = @(
        'Windows x64',
        '.NET 10 self-contained server payload',
        'CryptoPro CSP x64 (vendor installer; not bundled)',
        'CryptoPro CAdES Runtime x64 (vendor installer; not bundled)'
    )
    codeSigning = 'not signed unless an Authenticode signing step is configured'
    acceptance = 'build and packaging only; target-Windows install, upgrade, repair, uninstall and CryptoPro tests remain mandatory'
}
$ManifestPath = Join-Path $OutputDirectory 'release-manifest.json'
$Manifest | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $ManifestPath -Encoding UTF8

Write-Host '[7/7] Installer 2.0 packages staged.' -ForegroundColor Green
Write-Host "Server Setup: $ServerSetupExe"
Write-Host "Client Setup: $ClientSetupExe"
Write-Host "Manifest: $ManifestPath"
Write-Host 'Packages are not considered production-ready until Windows acceptance and CryptoPro signing tests pass.' -ForegroundColor Yellow
