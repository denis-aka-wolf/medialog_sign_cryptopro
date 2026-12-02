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

# Pull once at the top of a full release, before reading version numbers.
$branchName = & git -C $RepositoryRoot branch --show-current
if ($LASTEXITCODE -ne 0 -or [string]::IsNullOrWhiteSpace(($branchName -join '').Trim())) {
    throw 'Cannot determine the current Git branch. Check that HEAD is not detached.'
}
$workingTree = @(& git -C $RepositoryRoot status --porcelain)
if ($LASTEXITCODE -ne 0) { throw 'Cannot inspect Git working tree.' }
if ($workingTree.Count -gt 0) {
    throw 'Git pull was not started because the working tree contains local changes. Commit, stash, or discard them first.'
}
Write-Host "Pulling latest changes for branch $($branchName.Trim())..." -ForegroundColor Cyan
& git -C $RepositoryRoot pull --ff-only
if ($LASTEXITCODE -ne 0) { throw 'git pull --ff-only failed. Resolve the branch/upstream issue before building.' }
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

function Invoke-GitChecked {
    param([Parameter(Mandatory)][string[]]$Arguments)
    & git -C $RepositoryRoot @Arguments
    if ($LASTEXITCODE -ne 0) { throw "Git command failed ($LASTEXITCODE): git $($Arguments -join ' ')" }
}

$ServerInstallerScript = Join-Path $PSScriptRoot 'build-server-installer.ps1'
$ClientInstallerScript = Join-Path $PSScriptRoot 'build-client-installer.ps1'

Write-Host '=== MEDIALOG SIGN CRYPTOPRO: FULL WINDOWS RELEASE ===' -ForegroundColor Cyan
Invoke-Checked -ScriptPath $ServerInstallerScript -Arguments @('-Configuration',$Configuration,'-Runtime',$Runtime,'-OutputRoot',$OutputRoot,'-ProductVersion',$ProductVersion,'-DeferReleaseCommit','-SkipGitPull')
Invoke-Checked -ScriptPath $ClientInstallerScript -Arguments @('-Configuration',$Configuration,'-Runtime',$Runtime,'-OutputRoot',$OutputRoot,'-DeferReleaseCommit','-SkipGitPull')

$serverInstallerFileName = "medialog_sign_cryptopro_server_$ProductVersion.exe"
$server = Join-Path $OutputRoot "Server\$serverInstallerFileName"
$clientInstallerFileName = "medialog_sign_cryptopro_client_$ClientVersion.exe"
$client = Join-Path $OutputRoot "Client\$clientInstallerFileName"
foreach ($path in @($server,$client)) { if (-not (Test-Path -LiteralPath $path -PathType Leaf)) { throw "Release artifact missing: $path" } }

$buildRecord = [ordered]@{
    createdAtUtc = [DateTime]::UtcNow.ToString('O')
    buildType = 'full'
    architecture = $Runtime
    configuration = $Configuration
    serverVersion = $ProductVersion
    clientVersion = $ClientVersion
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

$manifestScript = Join-Path $PSScriptRoot 'update-release-manifest.ps1'
if (-not (Test-Path -LiteralPath $manifestScript -PathType Leaf)) {
    throw "Release manifest helper not found: $manifestScript"
}
$manifestResult = & $manifestScript -Record $buildRecord -RepositoryRoot $RepositoryRoot -OutputRoot $OutputRoot

# Advance both component versions only after both installers and the full manifest are ready.
$serverParts = $ProductVersion.Split('.')
$nextServerVersion = "$($serverParts[0]).$($serverParts[1]).$([int]$serverParts[2] + 1)"
$clientParts = $ClientVersion.Split('.')
$nextClientVersion = "$($clientParts[0]).$($clientParts[1]).$([int]$clientParts[2] + 1)"
$updatedVersionContent = "s$nextServerVersion`r`nc$nextClientVersion`r`n"
[System.IO.File]::WriteAllText($VersionFile, $updatedVersionContent, (New-Object System.Text.UTF8Encoding($false)))
Write-Host "Next server version: $nextServerVersion" -ForegroundColor Green
Write-Host "Next client version: $nextClientVersion" -ForegroundColor Green

Write-Host ''
Write-Host 'FULL RELEASE CREATED.' -ForegroundColor Green
Write-Host "Server bundle: artifacts\local\server"
Write-Host "Client bundle: artifacts\local\client"
Write-Host "Server installer: $server"
Write-Host "Client installer: $client"
Write-Host "Manifest: $($manifestResult.Path)"
Write-Host "Build history entries: $($manifestResult.BuildCount)"

# Commit only the updated version file. The cumulative release manifest, installer
# binaries and deployment bundles remain local under the ignored artifacts/ directory.
Invoke-GitChecked -Arguments @('add','--force','--','version')
Invoke-GitChecked -Arguments @('commit','-m',"Build release: server $ProductVersion, client $ClientVersion; next versions: server $nextServerVersion, client $nextClientVersion")
Invoke-GitChecked -Arguments @('push')
Write-Host "Full release commit pushed to origin/$($branchName.Trim())." -ForegroundColor Green
