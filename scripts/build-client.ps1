[CmdletBinding()]
param(
    [ValidateSet('Release')]
    [string]$Configuration = 'Release'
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
$ClientRoot = Join-Path $ProjectRoot 'client'
$Pubspec = Join-Path $ClientRoot 'pubspec.yaml'
$VersionFile = Join-Path $ProjectRoot 'version'
$FlutterBundle = Join-Path $ClientRoot 'build\windows\x64\runner\Release'
$OutputRoot = Join-Path $ProjectRoot 'artifacts\local\client'
$StagingRoot = Join-Path $ProjectRoot 'artifacts\local\client.building'
$ClientExeName = 'medialog_signing_client.exe'

if ([Environment]::OSVersion.Platform -ne [PlatformID]::Win32NT) {
    throw 'The Windows client bundle must be built on Windows.'
}
if (-not (Get-Command flutter -ErrorAction SilentlyContinue)) {
    throw 'Flutter SDK was not found in PATH. Install Flutter with Windows desktop support and retry.'
}
if (-not (Test-Path -LiteralPath $Pubspec -PathType Leaf)) {
    throw "Flutter client project was not found: $Pubspec"
}

if (-not (Test-Path -LiteralPath $VersionFile -PathType Leaf)) {
    throw "Product version file was not found: $VersionFile"
}
$versionLines = @(Get-Content -LiteralPath $VersionFile | Where-Object { -not [string]::IsNullOrWhiteSpace($_) })
if ($versionLines.Count -ne 2 -or -not $versionLines[1].StartsWith('c')) {
    throw "Version file must contain a client version in the second line (c<major.minor.patch>): $VersionFile"
}
$ClientVersion = $versionLines[1].Substring(1)
try {
    $parsedClientVersion = [Version]$ClientVersion
    if ($parsedClientVersion.ToString(3) -ne $ClientVersion) { throw 'Invalid version format.' }
}
catch {
    throw "Invalid client version in $VersionFile. Expected c<major.minor.patch>."
}

if (Test-Path -LiteralPath $StagingRoot) {
    Remove-Item -LiteralPath $StagingRoot -Recurse -Force
}
$null = New-Item -ItemType Directory -Force -Path $StagingRoot

try {
    Write-Host '[1/4] Resolving Flutter dependencies...' -ForegroundColor Cyan
    Push-Location $ClientRoot
    try {
        Invoke-Checked -FilePath 'flutter' -Arguments @('pub', 'get')

        Write-Host '[2/4] Building Windows x64 Release client...' -ForegroundColor Cyan
        Invoke-Checked -FilePath 'flutter' -Arguments @('build', 'windows', '--release', "--build-name=$ClientVersion", "--dart-define=CLIENT_VERSION=$ClientVersion")
    }
    finally {
        Pop-Location
    }

    if (-not (Test-Path -LiteralPath $FlutterBundle -PathType Container)) {
        throw "Flutter Windows Release bundle was not found: $FlutterBundle"
    }

    Write-Host '[3/4] Staging standalone client folder...' -ForegroundColor Cyan
    Copy-Item -Path (Join-Path $FlutterBundle '*') -Destination $StagingRoot -Recurse -Force

    Write-Host '[4/4] Checking client bundle...' -ForegroundColor Cyan
    $RequiredFiles = @(
        $ClientExeName,
        'flutter_windows.dll',
        'data\flutter_assets'
    )
    foreach ($RelativePath in $RequiredFiles) {
        $FullPath = Join-Path $StagingRoot $RelativePath
        if (-not (Test-Path -LiteralPath $FullPath)) {
            throw "Required client bundle item is missing: $RelativePath"
        }
    }

    $Readme = @'
MEDIALOG SIGN CRYPTOPRO - WINDOWS CLIENT
========================================

This is a standalone Flutter Windows x64 Release bundle.
Copy the entire folder to the target workstation. Do not copy only the EXE:
Flutter engine DLLs, application data and plugin/runtime files in this folder
are required to run the client.

Start:
  medialog_signing_client.exe

The client communicates with Medialog Signing Service over HTTPS/mTLS.
Configure the server URL and select the client certificate in the application.

TARGET MACHINE REQUIREMENTS:
- Windows x64 supported by the Flutter Windows desktop runtime.
- Microsoft Visual C++ Redistributable 2015-2022 (x64), if the required MSVC
  runtime libraries are not already present on the machine.
- A valid client certificate with an accessible private key in the current
  Windows user's Personal certificate store (CurrentUser\MY).
- The issuing CA must be trusted by Windows and the client certificate must
  be enrolled/authorized by the Medialog Signing Service.

CryptoPro CSP and CryptoPro CAdES Runtime are not required by this Flutter
client. Document signing with CryptoPro is performed by the server.

This folder is the application deployment bundle, not an installer.
No Windows service is installed or started on the client workstation.
'@
    Set-Content -LiteralPath (Join-Path $StagingRoot 'README-CLIENT.txt') -Value $Readme -Encoding UTF8

    if (Test-Path -LiteralPath $OutputRoot) {
        Remove-Item -LiteralPath $OutputRoot -Recurse -Force
    }
    Move-Item -LiteralPath $StagingRoot -Destination $OutputRoot

    Write-Host ''
    Write-Host 'CLIENT BUNDLE CREATED:' -ForegroundColor Green
    Write-Host $OutputRoot -ForegroundColor Green
    Write-Host "Executable: $(Join-Path $OutputRoot $ClientExeName)" -ForegroundColor Green
    Write-Host 'Copy the entire client folder to the target Windows x64 workstation.' -ForegroundColor Green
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
) {
    throw "Version file must contain a client version in the second line (c<major.minor.patch>): $VersionFile"
}
$ClientVersion = $Matches['version']

if (Test-Path -LiteralPath $StagingRoot) {
    Remove-Item -LiteralPath $StagingRoot -Recurse -Force
}
$null = New-Item -ItemType Directory -Force -Path $StagingRoot

try {
    Write-Host '[1/4] Resolving Flutter dependencies...' -ForegroundColor Cyan
    Push-Location $ClientRoot
    try {
        Invoke-Checked -FilePath 'flutter' -Arguments @('pub', 'get')

        Write-Host '[2/4] Building Windows x64 Release client...' -ForegroundColor Cyan
        Invoke-Checked -FilePath 'flutter' -Arguments @('build', 'windows', '--release')
    }
    finally {
        Pop-Location
    }

    if (-not (Test-Path -LiteralPath $FlutterBundle -PathType Container)) {
        throw "Flutter Windows Release bundle was not found: $FlutterBundle"
    }

    Write-Host '[3/4] Staging standalone client folder...' -ForegroundColor Cyan
    Copy-Item -Path (Join-Path $FlutterBundle '*') -Destination $StagingRoot -Recurse -Force

    Write-Host '[4/4] Checking client bundle...' -ForegroundColor Cyan
    $RequiredFiles = @(
        $ClientExeName,
        'flutter_windows.dll',
        'data\flutter_assets'
    )
    foreach ($RelativePath in $RequiredFiles) {
        $FullPath = Join-Path $StagingRoot $RelativePath
        if (-not (Test-Path -LiteralPath $FullPath)) {
            throw "Required client bundle item is missing: $RelativePath"
        }
    }

    $Readme = @'
MEDIALOG SIGN CRYPTOPRO - WINDOWS CLIENT
========================================

This is a standalone Flutter Windows x64 Release bundle.
Copy the entire folder to the target workstation. Do not copy only the EXE:
Flutter engine DLLs, application data and plugin/runtime files in this folder
are required to run the client.

Start:
  medialog_signing_client.exe

The client communicates with Medialog Signing Service over HTTPS/mTLS.
Configure the server URL and select the client certificate in the application.

TARGET MACHINE REQUIREMENTS:
- Windows x64 supported by the Flutter Windows desktop runtime.
- Microsoft Visual C++ Redistributable 2015-2022 (x64), if the required MSVC
  runtime libraries are not already present on the machine.
- A valid client certificate with an accessible private key in the current
  Windows user's Personal certificate store (CurrentUser\MY).
- The issuing CA must be trusted by Windows and the client certificate must
  be enrolled/authorized by the Medialog Signing Service.

CryptoPro CSP and CryptoPro CAdES Runtime are not required by this Flutter
client. Document signing with CryptoPro is performed by the server.

This folder is the application deployment bundle, not an installer.
No Windows service is installed or started on the client workstation.
'@
    Set-Content -LiteralPath (Join-Path $StagingRoot 'README-CLIENT.txt') -Value $Readme -Encoding UTF8

    if (Test-Path -LiteralPath $OutputRoot) {
        Remove-Item -LiteralPath $OutputRoot -Recurse -Force
    }
    Move-Item -LiteralPath $StagingRoot -Destination $OutputRoot

    Write-Host ''
    Write-Host 'CLIENT BUNDLE CREATED:' -ForegroundColor Green
    Write-Host $OutputRoot -ForegroundColor Green
    Write-Host "Executable: $(Join-Path $OutputRoot $ClientExeName)" -ForegroundColor Green
    Write-Host 'Copy the entire client folder to the target Windows x64 workstation.' -ForegroundColor Green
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
