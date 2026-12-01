[CmdletBinding()]
param(
    [string]$Configuration = 'Release',
    [string]$Runtime = 'win-x64',
    [string]$OutputRoot = ''
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

$RepositoryRoot = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path
if ([string]::IsNullOrWhiteSpace($OutputRoot)) {
    $OutputRoot = Join-Path $RepositoryRoot 'artifacts\local\installers'
}
elseif (-not [System.IO.Path]::IsPathRooted($OutputRoot)) {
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
Invoke-Checked -ScriptPath $ServerInstallerScript -Arguments @('-Configuration',$Configuration,'-Runtime',$Runtime,'-OutputRoot',$OutputRoot)
Invoke-Checked -ScriptPath $ClientInstallerScript -Arguments @('-Configuration',$Configuration,'-Runtime',$Runtime,'-OutputRoot',$OutputRoot)

$server = Join-Path $OutputRoot 'Server\Medialog-Server-Setup.exe'
$client = Join-Path $OutputRoot 'Client\Medialog-Client-Setup.exe'
foreach ($path in @($server,$client)) {
    if (-not (Test-Path -LiteralPath $path -PathType Leaf)) { throw "Release artifact missing: $path" }
}

$manifest = [ordered]@{
    product = 'Medialog Sign CryptoPro'
    installerGeneration = '2.0'
    installerTechnology = 'Inno Setup (ISCC)'
    architecture = $Runtime
    configuration = $Configuration
    createdAtUtc = [DateTime]::UtcNow.ToString('O')
    server = [ordered]@{
        deploymentBundle = 'artifacts/local/server'
        installer = 'Server/Medialog-Server-Setup.exe'
        nativeBridgeVersions = @('5.0.11455', '5.0.12000', '5.0.13003', '5.0.13840')
        nativeBridges = @(
            foreach ($version in @('5.0.11455', '5.0.12000', '5.0.13003', '5.0.13840')) {
                $bridgePath = Join-Path $RepositoryRoot "artifacts\local\server\native-bridges\$version\cryptopro_native_bridge.exe"
                if (-not (Test-Path -LiteralPath $bridgePath -PathType Leaf)) {
                    throw "Release manifest cannot be created. Native Bridge is missing: $bridgePath"
                }
                [ordered]@{
                    cspVersion = $version
                    path = "artifacts/local/server/native-bridges/$version/cryptopro_native_bridge.exe"
                    sha256 = (Get-FileHash -LiteralPath $bridgePath -Algorithm SHA256).Hash
                }
            }
        )
        bridgeSelection = 'Exact installed CryptoPro CSP version match; only the selected Bridge is installed.'
        sha256 = (Get-FileHash -LiteralPath $server -Algorithm SHA256).Hash
    }
    client = [ordered]@{
        deploymentBundle = 'artifacts/local/client'
        installer = 'Client/Medialog-Client-Setup.exe'
        sha256 = (Get-FileHash -LiteralPath $client -Algorithm SHA256).Hash
    }
    note = 'The server builder compiles four Native Bridge variants from the versioned CryptoPro SDK archives. The server installer selects the exact CSP-matched Bridge and preflights it before changing the existing service.'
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
