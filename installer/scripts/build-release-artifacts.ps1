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

$ServiceProject = Join-Path $RepositoryRoot 'service\Medialog.SigningService\Medialog.SigningService.csproj'
$ClientDirectory = Join-Path $RepositoryRoot 'client'
$ClientSetupProject = Join-Path $RepositoryRoot 'installer\Client\Setup\Medialog.ClientSetup.csproj'
$ServerSetupProject = Join-Path $RepositoryRoot 'installer\Server\Setup\Medialog.ServerSetup.csproj'
$BridgeExecutable = Join-Path $RepositoryRoot 'native\build-x64\Release\cryptopro_native_bridge.exe'

function Require-Command([string]$Name, [string]$Hint) {
    if (-not (Get-Command $Name -ErrorAction SilentlyContinue)) {
        throw "$Name was not found. $Hint"
    }
}

Require-Command 'dotnet' 'Install the .NET 10 SDK.'
Require-Command 'flutter' 'Install Flutter SDK and add flutter to PATH.'

foreach ($Path in @($ServiceProject, (Join-Path $ClientDirectory 'pubspec.yaml'), $ClientSetupProject, $ServerSetupProject, $BridgeExecutable)) {
    if (-not (Test-Path -LiteralPath $Path)) {
        throw "Required input not found: $Path"
    }
}

$ServiceOutput = Join-Path $OutputDirectory 'Server\Service'
$ClientOutput = Join-Path $OutputDirectory 'Client\Application'
$InstallerOutput = Join-Path $OutputDirectory 'Installers\Client'
$ServerInstallerOutput = Join-Path $OutputDirectory 'Installers\Server'
$PayloadZip = Join-Path $OutputDirectory 'Client\client-payload.zip'
$ServerPayloadZip = Join-Path $OutputDirectory 'Server\server-payload.zip'

Write-Host 'Publishing Signing Service (self-contained win-x64)...' -ForegroundColor Cyan
& dotnet publish $ServiceProject --configuration $Configuration --runtime $Runtime --self-contained true --output $ServiceOutput
if ($LASTEXITCODE -ne 0) { throw "Signing Service publish failed with exit code $LASTEXITCODE." }

Write-Host 'Building Flutter Windows client...' -ForegroundColor Cyan
Push-Location $ClientDirectory
try {
    & flutter pub get
    if ($LASTEXITCODE -ne 0) { throw "flutter pub get failed with exit code $LASTEXITCODE." }
    & flutter build windows --release
    if ($LASTEXITCODE -ne 0) { throw "Flutter Windows Release build failed with exit code $LASTEXITCODE." }
}
finally { Pop-Location }

$FlutterBundle = Join-Path $ClientDirectory 'build\windows\x64\runner\Release'
if (-not (Test-Path -LiteralPath $FlutterBundle)) { throw "Flutter Windows bundle was not found: $FlutterBundle" }

New-Item -ItemType Directory -Path $ClientOutput -Force | Out-Null
Copy-Item -Path (Join-Path $FlutterBundle '*') -Destination $ClientOutput -Recurse -Force
Copy-Item -LiteralPath $BridgeExecutable -Destination (Join-Path $ServiceOutput 'cryptopro_native_bridge.exe') -Force

foreach ($File in @('Medialog.SigningService.exe','Medialog.SigningService.dll','appsettings.json','cryptopro_native_bridge.exe')) {
    if (-not (Test-Path -LiteralPath (Join-Path $ServiceOutput $File))) { throw "Required server artifact is missing: $File" }
}
if (-not (Test-Path -LiteralPath (Join-Path $ClientOutput 'medialog_signing_client.exe'))) {
    throw 'Flutter client executable is missing from the staged bundle.'
}

Write-Host 'Packaging Server Setup payload...' -ForegroundColor Cyan
New-Item -ItemType Directory -Path (Split-Path -Parent $ServerPayloadZip) -Force | Out-Null
if (Test-Path -LiteralPath $ServerPayloadZip) { Remove-Item -LiteralPath $ServerPayloadZip -Force }
Compress-Archive -Path (Join-Path $ServiceOutput '*') -DestinationPath $ServerPayloadZip -CompressionLevel Optimal

Write-Host 'Publishing Medialog Server Setup (self-contained win-x64)...' -ForegroundColor Cyan
New-Item -ItemType Directory -Path $ServerInstallerOutput -Force | Out-Null
& dotnet publish $ServerSetupProject --configuration $Configuration --runtime $Runtime --self-contained true `
    -p:PublishSingleFile=true -p:IncludeNativeLibrariesForSelfExtract=true "-p:ServerPayloadPath=$ServerPayloadZip" `
    --output $ServerInstallerOutput
if ($LASTEXITCODE -ne 0) { throw "Server Setup publish failed with exit code $LASTEXITCODE." }
$ServerSetupExe = Join-Path $ServerInstallerOutput 'Medialog-Server-Setup.exe'
if (-not (Test-Path -LiteralPath $ServerSetupExe)) { throw "Server Setup executable was not produced: $ServerSetupExe" }

Write-Host 'Packaging Client Setup payload...' -ForegroundColor Cyan
New-Item -ItemType Directory -Path (Split-Path -Parent $PayloadZip) -Force | Out-Null
if (Test-Path -LiteralPath $PayloadZip) { Remove-Item -LiteralPath $PayloadZip -Force }
Compress-Archive -Path (Join-Path $ClientOutput '*') -DestinationPath $PayloadZip -CompressionLevel Optimal

Write-Host 'Publishing Medialog Client Setup (self-contained win-x64)...' -ForegroundColor Cyan
New-Item -ItemType Directory -Path $InstallerOutput -Force | Out-Null
& dotnet publish $ClientSetupProject --configuration $Configuration --runtime $Runtime --self-contained true `
    -p:PublishSingleFile=true -p:IncludeNativeLibrariesForSelfExtract=true "-p:ClientPayloadPath=$PayloadZip" `
    --output $InstallerOutput
if ($LASTEXITCODE -ne 0) { throw "Client Setup publish failed with exit code $LASTEXITCODE." }

$ClientSetupExe = Join-Path $InstallerOutput 'Medialog-Client-Setup.exe'
if (-not (Test-Path -LiteralPath $ClientSetupExe)) { throw "Client Setup executable was not produced: $ClientSetupExe" }

$Manifest = [ordered]@{
    product = 'Medialog Sign CryptoPro'
    architecture = 'win-x64'
    configuration = $Configuration
    runtime = $Runtime
    stagedAtUtc = [DateTime]::UtcNow.ToString('O')
    service = [ordered]@{
        executable = 'Server/Service/Medialog.SigningService.exe'
        selfContained = $true
        serviceIdentityPolicy = 'non-system-user-required'
        localSystemAllowed = $false
        installer = 'Installers/Server/Medialog-Server-Setup.exe'
        installerStatus = 'packaged-not-acceptance-tested'
    }
    client = [ordered]@{
        executable = 'Client/Application/medialog_signing_client.exe'
        installer = 'Installers/Client/Medialog-Client-Setup.exe'
        supportedScopes = @('per-user', 'per-machine')
        serverSetupDefaultScope = 'per-user'
    }
    prerequisites = @(
        'CryptoPro CSP x64 (vendor installer; not bundled)',
        'CryptoPro CAdES Runtime x64 (vendor installer; not bundled)'
    )
    note = 'Server and Client Setup packages are staged but not yet acceptance-tested or code-signed. Server Setup does not yet perform CryptoPro signing validation or launch Client Setup.'
}
$ManifestPath = Join-Path $OutputDirectory 'release-manifest.json'
$Manifest | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $ManifestPath -Encoding UTF8

Write-Host ''
Write-Host 'Release artifacts staged. Server Setup and Client Setup packaged.' -ForegroundColor Green
Write-Host "Server Setup: $ServerSetupExe"
Write-Host "Client Setup: $ClientSetupExe"
Write-Host "Output: $OutputDirectory"
Write-Host "Manifest: $ManifestPath"
Write-Host 'Packages are not code-signed and have not yet passed Windows installation acceptance tests.'
