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
else {
    if (-not [System.IO.Path]::IsPathRooted($OutputDirectory)) {
        $OutputDirectory = Join-Path $RepositoryRoot $OutputDirectory
    }
}

$ServiceProject = Join-Path $RepositoryRoot 'service\Medialog.SigningService\Medialog.SigningService.csproj'
$ClientDirectory = Join-Path $RepositoryRoot 'client'
$BridgeExecutable = Join-Path $RepositoryRoot 'native\build-x64\Release\cryptopro_native_bridge.exe'

function Require-Command([string]$Name, [string]$Hint) {
    if (-not (Get-Command $Name -ErrorAction SilentlyContinue)) {
        throw "$Name was not found. $Hint"
    }
}

Require-Command 'dotnet' 'Install the .NET 10 SDK.'
Require-Command 'flutter' 'Install Flutter SDK and add flutter to PATH.'

if (-not (Test-Path -LiteralPath $ServiceProject)) {
    throw "Signing Service project not found: $ServiceProject"
}
if (-not (Test-Path -LiteralPath (Join-Path $ClientDirectory 'pubspec.yaml'))) {
    throw "Flutter client project not found: $ClientDirectory"
}
if (-not (Test-Path -LiteralPath $BridgeExecutable)) {
    throw "Native Bridge not found: $BridgeExecutable. Build it first with .\scripts\build-bridge.ps1."
}

$ServiceOutput = Join-Path $OutputDirectory 'Server\Service'
$ClientOutput = Join-Path $OutputDirectory 'Client\Application'

Write-Host 'Publishing Signing Service (self-contained win-x64)...' -ForegroundColor Cyan
& dotnet publish $ServiceProject --configuration $Configuration --runtime $Runtime --self-contained true --output $ServiceOutput
if ($LASTEXITCODE -ne 0) {
    throw "Signing Service publish failed with exit code $LASTEXITCODE."
}

Write-Host 'Building Flutter Windows client...' -ForegroundColor Cyan
Push-Location $ClientDirectory
try {
    & flutter pub get
    if ($LASTEXITCODE -ne 0) {
        throw "flutter pub get failed with exit code $LASTEXITCODE."
    }

    & flutter build windows --release
    if ($LASTEXITCODE -ne 0) {
        throw "Flutter Windows Release build failed with exit code $LASTEXITCODE."
    }
}
finally {
    Pop-Location
}

$FlutterBundle = Join-Path $ClientDirectory 'build\windows\x64\runner\Release'
if (-not (Test-Path -LiteralPath $FlutterBundle)) {
    throw "Flutter Windows bundle was not found: $FlutterBundle"
}

New-Item -ItemType Directory -Path $ClientOutput -Force | Out-Null
Copy-Item -Path (Join-Path $FlutterBundle '*') -Destination $ClientOutput -Recurse -Force
Copy-Item -LiteralPath $BridgeExecutable -Destination (Join-Path $ServiceOutput 'cryptopro_native_bridge.exe') -Force

$RequiredServiceFiles = @(
    'Medialog.SigningService.exe',
    'Medialog.SigningService.dll',
    'appsettings.json',
    'cryptopro_native_bridge.exe'
)
foreach ($File in $RequiredServiceFiles) {
    if (-not (Test-Path -LiteralPath (Join-Path $ServiceOutput $File))) {
        throw "Required server artifact is missing: $File"
    }
}

$ClientExecutable = Join-Path $ClientOutput 'medialog_signing_client.exe'
if (-not (Test-Path -LiteralPath $ClientExecutable)) {
    throw "Flutter client executable is missing: $ClientExecutable"
}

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
    }
    client = [ordered]@{
        executable = 'Client/Application/medialog_signing_client.exe'
        supportedScopes = @('per-user', 'per-machine')
        serverSetupDefaultScope = 'per-user'
    }
    prerequisites = @(
        'CryptoPro CSP x64 (vendor installer; not bundled)',
        'CryptoPro CAdES Runtime x64 (vendor installer; not bundled)'
    )
    note = 'Staging artifacts only. Not an installer and not code-signed.'
}
$ManifestPath = Join-Path $OutputDirectory 'release-manifest.json'
$Manifest | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $ManifestPath -Encoding UTF8

Write-Host ''
Write-Host 'Release artifacts staged successfully.' -ForegroundColor Green
Write-Host "Output: $OutputDirectory"
Write-Host "Manifest: $ManifestPath"
Write-Host 'These files are staging output only; no MSI/EXE installer has been produced.'
