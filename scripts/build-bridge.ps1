$ErrorActionPreference = 'Stop'

$ProjectRoot = Split-Path -Parent $PSScriptRoot
$NativeDir = Join-Path $ProjectRoot 'native'
$SdkRoot = 'C:\Program Files (x86)\Crypto Pro\SDK'
$BuildDir = Join-Path $NativeDir 'build-x64'
$CMake = Get-Command cmake -ErrorAction SilentlyContinue

if (-not $CMake) {
    throw 'CMake was not found. Install CMake 3.24 or newer and add it to PATH.'
}

$Header = Join-Path $SdkRoot 'include\cades.h'
$Library = Join-Path $SdkRoot 'lib\amd64\cades.lib'

if (-not (Test-Path -LiteralPath $Header)) {
    throw "CryptoPro SDK header was not found: $Header"
}
if (-not (Test-Path -LiteralPath $Library)) {
    throw "CryptoPro x64 import library was not found: $Library"
}

Write-Host 'Configuring Native Bridge (x64)...' -ForegroundColor Cyan
& $CMake.Source -S $NativeDir -B $BuildDir -A x64 "-DCRYPTOPRO_SDK_ROOT=$SdkRoot"
if ($LASTEXITCODE -ne 0) {
    throw "CMake configure failed with exit code $LASTEXITCODE."
}

Write-Host 'Building Native Bridge (Release)...' -ForegroundColor Cyan
& $CMake.Source --build $BuildDir --config Release --parallel
if ($LASTEXITCODE -ne 0) {
    throw "Native Bridge build failed with exit code $LASTEXITCODE."
}

$Exe = Join-Path $BuildDir 'Release\cryptopro_native_bridge.exe'
if (-not (Test-Path -LiteralPath $Exe)) {
    throw "Build finished but the expected executable was not found: $Exe"
}

Write-Host 'Native Bridge build completed successfully.' -ForegroundColor Green
Write-Host $Exe -ForegroundColor Green
