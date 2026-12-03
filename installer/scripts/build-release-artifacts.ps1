[CmdletBinding()]
param(
    [string]$Configuration = 'Release',
    [string]$Runtime = 'win-x64',
    [string]$OutputRoot = ''
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

# Backward-compatible entry point. The canonical bundle builders remain:
#   scripts/build-server.ps1
#   scripts/build-client.ps1
# This legacy release entry point delegates to the new orchestration script.
$RepositoryRoot = (Resolve-Path (Join-Path $PSScriptRoot '..\..')).Path
$Orchestrator = Join-Path $RepositoryRoot 'scripts\build-all-installers.ps1'
if (-not (Test-Path -LiteralPath $Orchestrator -PathType Leaf)) {
    throw "Release orchestrator not found: $Orchestrator"
}

$arguments = @('-Configuration',$Configuration,'-Runtime',$Runtime)
if (-not [string]::IsNullOrWhiteSpace($OutputRoot)) {
    $arguments += @('-OutputRoot',$OutputRoot)
}

& powershell.exe -NoProfile -ExecutionPolicy Bypass -File $Orchestrator @arguments
if ($LASTEXITCODE -ne 0) {
    throw "Full release build failed with exit code $LASTEXITCODE."
}
