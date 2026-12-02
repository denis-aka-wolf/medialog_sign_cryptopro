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
if (-not (Test-Path -LiteralPath $VersionFile -PathType Leaf)) { throw "Version file not found: $VersionFile" }
$versionLines = @(Get-Content -LiteralPath $VersionFile | Where-Object { -not [string]::IsNullOrWhiteSpace($_) })
if ($versionLines.Count -ne 2) { throw 'Version file must contain exactly two lines: s<major.minor.patch> and c<major.minor.patch>.' }
if ($versionLines[0] -notmatch '^s(?<version>\d+\.\d+\.\d+)$') { throw 'Invalid server version line in version file.' }
$ReleaseVersion = $Matches['version']
if ($versionLines[1] -notmatch '^c(?<version>\d+\.\d+\.\d+)$') { throw 'Invalid client version line in version file.' }
$ClientVersion = $Matches['version']
if (-not [string]::IsNullOrWhiteSpace($ProductVersion) -and $ProductVersion -ne $ReleaseVersion) { throw "ProductVersion '$ProductVersion' does not match server version '$ReleaseVersion' in version file." }
$ProductVersion = $ReleaseVersion

if ([string]::IsNullOrWhiteSpace($OutputRoot)) {
    $OutputRoot = Join-Path $RepositoryRoot 'artifacts\local\installers'
} elseif (-not [System.IO.Path]::IsPathRooted($OutputRoot)) {
    $OutputRoot = Join-Path $RepositoryRoot $OutputRoot
}
$OutputRoot = [System.IO.Path]::GetFullPath($OutputRoot)

function Invoke-Checked {
    param([Parameter(Mandatory)][string]$ScriptPath, [Parameter(Mandatory)][string[]]$Arguments)
    & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $ScriptPath @Arguments
    if ($LASTEXITCODE -ne 0) { throw "Release step failed ($LASTEXITCODE): $ScriptPath" }
}

$ServerInstallerScript = Join-Path $PSScriptRoot 'build-server-installer.ps1'
$ClientInstallerScript = Join-Path $PSScriptRoot 'build-client-installer.ps1'

Write-Host '=== MEDIALOG SIGN CRYPTOPRO: FULL WINDOWS RELEASE ===' -ForegroundColor Cyan
Invoke-Checked -ScriptPath $ServerInstallerScript -Arguments @('-Configuration',$Configuration,'-Runtime',$Runtime,'-OutputRoot',$OutputRoot,'-ProductVersion',$ProductVersion)
Invoke-Checked -ScriptPath $ClientInstallerScript -Arguments @('-Configuration',$Configuration,'-Runtime',$Runtime,'-OutputRoot',$OutputRoot)

$serverInstallerFileName = "Medialog-Server-Setup-$ProductVersion.exe"
$server = Join-Path $OutputRoot "Server\$serverInstallerFileName"
$clientInstallerFileName = "Medialog-Client-Setup-$ClientVersion.exe"
$client = Join-Path $OutputRoot "Client\$clientInstallerFileName"
foreach ($path in @($server,$client)) { if (-not (Test-Path -LiteralPath $path -PathType Leaf)) { throw "Release artifact missing: $path" } }

$manifest = [ordered]@{
    product = 'Medialog Sign CryptoPro'
    installerGeneration = '2.0'
    installerTechnology = 'Inno Setup (ISCC)'
    architecture = $Runtime
    configuration = $Configuration
    productVersion = $ProductVersion
    serverVersion = $ProductVersion
    clientVersion = $ClientVersion
    serverVersion = $ProductVersion
    clientVersion = $ClientVersion
    createdAtUtc = [DateTime]::UtcNow.ToString('O')
    server = [ordered]@{
        deploymentBundle = 'artifacts/local/server'
        installer = "Server/$serverInstallerFileName"
        nativeBridge = [ordered]@{
            path = 'artifacts/local/server/native-bridge/cryptopro_native_bridge.exe'
            sha256 = (Get-FileHash -LiteralPath (Join-Path $RepositoryRoot 'artifacts\local\server\native-bridge\cryptopro_native_bridge.exe') -Algorithm SHA256).Hash
            cadesSdkVersion = '2.0.15273'
        }
        bridgeSelection = 'Single Bridge build; target machine provides CryptoPro CSP and CAdES Runtime.'
        sha256 = (Get-FileHash -LiteralPath $server -Algorithm SHA256).Hash
    }
    client = [ordered]@{
        deploymentBundle = 'artifacts/local/client'
        installer = "Client/$clientInstallerFileName"
        sha256 = (Get-FileHash -LiteralPath $client -Algorithm SHA256).Hash
    }
    note = "The server builder compiles one Native Bridge against the shared CAdES SDK 2.0.15273. The server installer preflights the single Native Bridge against the target machine's CryptoPro CSP and CAdES Runtime before changing the existing service."
}
$manifestPath = Join-Path $OutputRoot 'release-manifest.json'
$manifest | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath $manifestPath -Encoding UTF8

Write-Host ''
Write-Host 'FULL RELEASE CREATED.' -ForegroundColor Green
Write-Host "Server bundle: artifacts\local\server"
Write-Host "Client bundle: artifacts\local\client"
Write-Host "Server installer: $server"
Write-Host "Client installer: $client"
Write-Host "Manifest: $manifestPath"
) { throw 'Invalid client version line in version file.' }
$ClientVersion = $Matches['version']
if (-not [string]::IsNullOrWhiteSpace($ProductVersion) -and $ProductVersion -ne $ReleaseVersion) { throw "ProductVersion '$ProductVersion' does not match server version '$ReleaseVersion' in version file." }
$ProductVersion = $ReleaseVersion

if ([string]::IsNullOrWhiteSpace($OutputRoot)) {
    $OutputRoot = Join-Path $RepositoryRoot 'artifacts\local\installers'
} elseif (-not [System.IO.Path]::IsPathRooted($OutputRoot)) {
    $OutputRoot = Join-Path $RepositoryRoot $OutputRoot
}
$OutputRoot = [System.IO.Path]::GetFullPath($OutputRoot)

function Invoke-Checked {
    param([Parameter(Mandatory)][string]$ScriptPath, [Parameter(Mandatory)][string[]]$Arguments)
    & powershell.exe -NoProfile -ExecutionPolicy Bypass -File $ScriptPath @Arguments
    if ($LASTEXITCODE -ne 0) { throw "Release step failed ($LASTEXITCODE): $ScriptPath" }
}

$ServerInstallerScript = Join-Path $PSScriptRoot 'build-server-installer.ps1'
$ClientInstallerScript = Join-Path $PSScriptRoot 'build-client-installer.ps1'

Write-Host '=== MEDIALOG SIGN CRYPTOPRO: FULL WINDOWS RELEASE ===' -ForegroundColor Cyan
Invoke-Checked -ScriptPath $ServerInstallerScript -Arguments @('-Configuration',$Configuration,'-Runtime',$Runtime,'-OutputRoot',$OutputRoot,'-ProductVersion',$ProductVersion)
Invoke-Checked -ScriptPath $ClientInstallerScript -Arguments @('-Configuration',$Configuration,'-Runtime',$Runtime,'-OutputRoot',$OutputRoot)

$serverInstallerFileName = "Medialog-Server-Setup-$ProductVersion.exe"
$server = Join-Path $OutputRoot "Server\$serverInstallerFileName"
$client = Join-Path $OutputRoot 'Client\Medialog-Client-Setup.exe'
foreach ($path in @($server,$client)) { if (-not (Test-Path -LiteralPath $path -PathType Leaf)) { throw "Release artifact missing: $path" } }

$manifest = [ordered]@{
    product = 'Medialog Sign CryptoPro'
    installerGeneration = '2.0'
    installerTechnology = 'Inno Setup (ISCC)'
    architecture = $Runtime
    configuration = $Configuration
    productVersion = $ProductVersion
    createdAtUtc = [DateTime]::UtcNow.ToString('O')
    server = [ordered]@{
        deploymentBundle = 'artifacts/local/server'
        installer = "Server/$serverInstallerFileName"
        nativeBridge = [ordered]@{
            path = 'artifacts/local/server/native-bridge/cryptopro_native_bridge.exe'
            sha256 = (Get-FileHash -LiteralPath (Join-Path $RepositoryRoot 'artifacts\local\server\native-bridge\cryptopro_native_bridge.exe') -Algorithm SHA256).Hash
            cadesSdkVersion = '2.0.15273'
        }
        bridgeSelection = 'Single Bridge build; target machine provides CryptoPro CSP and CAdES Runtime.'
        sha256 = (Get-FileHash -LiteralPath $server -Algorithm SHA256).Hash
    }
    client = [ordered]@{
        deploymentBundle = 'artifacts/local/client'
        installer = "Client/$clientInstallerFileName"
        sha256 = (Get-FileHash -LiteralPath $client -Algorithm SHA256).Hash
    }
    note = "The server builder compiles one Native Bridge against the shared CAdES SDK 2.0.15273. The server installer preflights the single Native Bridge against the target machine's CryptoPro CSP and CAdES Runtime before changing the existing service."
}
$manifestPath = Join-Path $OutputRoot 'release-manifest.json'
$manifest | ConvertTo-Json -Depth 6 | Set-Content -LiteralPath $manifestPath -Encoding UTF8

Write-Host ''
Write-Host 'FULL RELEASE CREATED.' -ForegroundColor Green
Write-Host "Server bundle: artifacts\local\server"
Write-Host "Client bundle: artifacts\local\client"
Write-Host "Server installer: $server"
Write-Host "Client installer: $client"
Write-Host "Manifest: $manifestPath"
