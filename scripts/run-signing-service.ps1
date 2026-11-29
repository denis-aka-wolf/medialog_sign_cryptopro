[CmdletBinding()]
param(
    [switch]$BuildOnly,
    [switch]$SkipBridgeBuild
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

$ProjectRoot = Split-Path -Parent $PSScriptRoot
$ServiceProject = Join-Path $ProjectRoot 'service\Medialog.SigningService\Medialog.SigningService.csproj'
$AdminBootstrapProject = Join-Path $ProjectRoot 'service\Medialog.SigningService.AdminBootstrap\Medialog.SigningService.AdminBootstrap.csproj'
$BridgeBuildScript = Join-Path $PSScriptRoot 'build-bridge.ps1'
$BridgeSource = Join-Path $ProjectRoot 'native\build-x64\Release\cryptopro_native_bridge.exe'
$OutputRoot = Join-Path $ProjectRoot 'artifacts\local'
$ServerOutput = Join-Path $OutputRoot 'Server'
$DocumentationOutput = Join-Path $OutputRoot 'Documentation'

function Assert-LastExitCode {
    param([string]$Operation)
    if ($LASTEXITCODE -ne 0) {
        throw "$Operation failed with exit code $LASTEXITCODE."
    }
}

Write-Host '=== Medialog Signing Service: local build ===' -ForegroundColor Cyan

if ($env:OS -ne 'Windows_NT') {
    throw 'This build and launch script must run on Windows.'
}

$Dotnet = Get-Command dotnet -ErrorAction SilentlyContinue
if (-not $Dotnet) {
    throw '.NET 10 SDK was not found. Install the .NET 10 SDK and reopen PowerShell.'
}

$SdkVersion = (& dotnet --version).Trim()
Assert-LastExitCode '.NET SDK detection'
if ([int]($SdkVersion.Split('.')[0]) -lt 10) {
    throw ".NET 10 SDK or newer is required. Detected: $SdkVersion"
}

if (-not (Test-Path -LiteralPath $ServiceProject)) {
    throw "Signing Service project was not found: $ServiceProject"
}

if (-not $SkipBridgeBuild) {
    if (-not (Test-Path -LiteralPath $BridgeBuildScript)) {
        throw "Native Bridge build script was not found: $BridgeBuildScript"
    }

    Write-Host ([Environment]::NewLine + '[1/6] Building Native Bridge x64...') -ForegroundColor Cyan
    & $BridgeBuildScript
    Assert-LastExitCode 'Native Bridge build'
}
else {
    Write-Host ([Environment]::NewLine + '[1/6] Skipping Native Bridge build by request.') -ForegroundColor Yellow
}

if (-not (Test-Path -LiteralPath $BridgeSource)) {
    throw "Native Bridge executable is missing: $BridgeSource"
}

Write-Host ([Environment]::NewLine + '[2/6] Preparing unified output directory...') -ForegroundColor Cyan
New-Item -ItemType Directory -Path $OutputRoot -Force | Out-Null

# Only generated output is cleaned. PKI keys, certificates, SQLite data and logs
# under ProgramData or user certificate stores are never touched.
if (Test-Path -LiteralPath $ServerOutput) {
    Remove-Item -LiteralPath $ServerOutput -Recurse -Force
}
New-Item -ItemType Directory -Path $ServerOutput -Force | Out-Null

Write-Host ([Environment]::NewLine + '[3/6] Publishing Signing Service...') -ForegroundColor Cyan
& dotnet publish $ServiceProject --configuration Release --output $ServerOutput
Assert-LastExitCode 'Signing Service publish'

if (-not (Test-Path -LiteralPath $AdminBootstrapProject)) {
    throw "AdminBootstrap project was not found: $AdminBootstrapProject"
}
$AdminBootstrapOutput = Join-Path $ServerOutput 'AdminBootstrap'
Write-Host ([Environment]::NewLine + 'Publishing local administrator bootstrap utility...') -ForegroundColor Cyan
& dotnet publish $AdminBootstrapProject --configuration Release --output $AdminBootstrapOutput
Assert-LastExitCode 'AdminBootstrap publish'
if (-not (Test-Path -LiteralPath (Join-Path $AdminBootstrapOutput 'Medialog.SigningService.AdminBootstrap.dll'))) {
    throw 'Published AdminBootstrap assembly was not found.'
}

$ServiceDll = Join-Path $ServerOutput 'Medialog.SigningService.dll'
$ServiceConfig = Join-Path $ServerOutput 'appsettings.json'
if (-not (Test-Path -LiteralPath $ServiceDll)) {
    throw "Published service assembly was not found: $ServiceDll"
}
if (-not (Test-Path -LiteralPath $ServiceConfig)) {
    throw "Published appsettings.json was not found: $ServiceConfig"
}

Write-Host ([Environment]::NewLine + '[4/6] Placing Native Bridge beside Signing Service...') -ForegroundColor Cyan
$BridgeDestination = Join-Path $ServerOutput 'cryptopro_native_bridge.exe'
Copy-Item -LiteralPath $BridgeSource -Destination $BridgeDestination -Force

$config = Get-Content -LiteralPath $ServiceConfig -Raw | ConvertFrom-Json
$configuredBridgePath = [string]$config.SigningService.Bridge.ExecutablePath
if ([string]::IsNullOrWhiteSpace($configuredBridgePath)) {
    throw 'SigningService:Bridge:ExecutablePath is empty in the published appsettings.json.'
}
if ([System.IO.Path]::IsPathRooted($configuredBridgePath)) {
    throw "The published Bridge path must be relative, but is rooted: $configuredBridgePath"
}
if ([System.IO.Path]::GetFileName($configuredBridgePath) -ne 'cryptopro_native_bridge.exe') {
    throw "Expected SigningService:Bridge:ExecutablePath to resolve to cryptopro_native_bridge.exe, got: $configuredBridgePath"
}

$resolvedBridgePath = [System.IO.Path]::GetFullPath(
    (Join-Path $ServerOutput $configuredBridgePath))
if (-not (Test-Path -LiteralPath $resolvedBridgePath)) {
    throw "Configured Native Bridge path does not exist in the unified output: $resolvedBridgePath"
}

Write-Host ([Environment]::NewLine + '[5/6] Testing the published Native Bridge...') -ForegroundColor Cyan
$bridgeOutput = '{"action":"status"}' | & $resolvedBridgePath
Assert-LastExitCode 'Published Native Bridge status probe'
$bridgeJson = ($bridgeOutput -join [Environment]::NewLine) | ConvertFrom-Json
if (-not $bridgeJson.ok -or -not $bridgeJson.data.cadesDllLoaded) {
    throw 'Published Native Bridge status probe failed or CAdES Runtime could not be loaded.'
}

if (Test-Path -LiteralPath $DocumentationOutput) {
    Remove-Item -LiteralPath $DocumentationOutput -Recurse -Force
}
New-Item -ItemType Directory -Path $DocumentationOutput -Force | Out-Null
$documentationFiles = @(
    'README.md',
    'service\README.md',
    'docs\INDEX.md',
    'docs\SERVICE_SECURITY_DESIGN.md',
    'docs\WINDOWS_SERVER.md',
    'docs\SECURITY.md',
    'docs\ROADMAP.md'
)
foreach ($relativePath in $documentationFiles) {
    $sourcePath = Join-Path $ProjectRoot $relativePath
    if (Test-Path -LiteralPath $sourcePath) {
        $destinationName = ($relativePath -replace '[\\/]', '_')
        Copy-Item -LiteralPath $sourcePath -Destination (Join-Path $DocumentationOutput $destinationName)
    }
}

$gitCommit = $null
$gitBranch = $null
$gitCommand = Get-Command git -ErrorAction SilentlyContinue
if ($gitCommand) {
    Push-Location $ProjectRoot
    try {
        $gitCommit = (& git rev-parse HEAD 2>$null)
        $gitBranch = (& git branch --show-current 2>$null)
    }
    finally {
        Pop-Location
    }
}

$manifest = [ordered]@{
    product = 'Medialog Sign CryptoPro'
    component = 'SigningService'
    configuration = 'Release'
    builtAt = (Get-Date).ToString('o')
    source = [ordered]@{
        branch = $gitBranch
        commit = $gitCommit
    }
    toolchain = [ordered]@{
        dotnetSdk = $SdkVersion
        architecture = 'x64'
    }
    outputs = [ordered]@{
        serverDirectory = 'Server'
        serviceAssembly = 'Server/Medialog.SigningService.dll'
        serviceConfig = 'Server/appsettings.json'
        adminBootstrap = 'Server/AdminBootstrap/Medialog.SigningService.AdminBootstrap.dll'
        nativeBridge = 'Server/cryptopro_native_bridge.exe'
        documentationDirectory = 'Documentation'
    }
    nativeBridge = [ordered]@{
        version = $bridgeJson.data.bridgeVersion
        architecture = $bridgeJson.data.architecture
        cadesDllLoaded = $bridgeJson.data.cadesDllLoaded
        cryptoProProviderCount = $bridgeJson.data.cryptoProProviderCount
    }
    runtimeRequirements = @(
        'Windows x64',
        '.NET 10 runtime',
        'CryptoPro CSP',
        'CryptoPro CAdES Runtime x64'
    )
}
$manifestPath = Join-Path $OutputRoot 'manifest.json'
$manifest | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $manifestPath -Encoding UTF8

Write-Host ([Environment]::NewLine + '[6/6] Local build completed.') -ForegroundColor Green
Write-Host "Server output: $ServerOutput" -ForegroundColor Green
Write-Host "Documentation: $DocumentationOutput" -ForegroundColor Green
Write-Host "Manifest:      $manifestPath" -ForegroundColor Green
Write-Host "Bridge probe:  ok=$($bridgeJson.ok), CAdES=$($bridgeJson.data.cadesDllLoaded)" -ForegroundColor Green

if ($BuildOnly) {
    Write-Host 'BuildOnly specified. Signing Service was not started.' -ForegroundColor Yellow
    return
}

Write-Host ([Environment]::NewLine + 'Starting Signing Service in the unified output directory...') -ForegroundColor Cyan
Write-Host 'Press Ctrl+C in this window to stop the service.' -ForegroundColor Yellow
Push-Location $ServerOutput
try {
    & dotnet '.\Medialog.SigningService.dll'
    $serviceExitCode = $LASTEXITCODE
    if ($serviceExitCode -ne 0) {
        throw "Signing Service exited with code $serviceExitCode."
    }
}
finally {
    Pop-Location
}
