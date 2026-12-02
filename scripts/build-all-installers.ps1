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

$serverInstallerFileName = "Medialog-Server-Setup-$ProductVersion.exe"
$server = Join-Path $OutputRoot "Server\$serverInstallerFileName"
$clientInstallerFileName = "Medialog-Client-Setup-$ClientVersion.exe"
$client = Join-Path $OutputRoot "Client\$clientInstallerFileName"
foreach ($path in @($server,$client)) { if (-not (Test-Path -LiteralPath $path -PathType Leaf)) { throw "Release artifact missing: $path" } }

$manifestPath = Join-Path $OutputRoot 'release-manifest.json'
$buildRecord = [ordered]@{
    createdAtUtc = [DateTime]::UtcNow.ToString('O')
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

$builds = @()
if (Test-Path -LiteralPath $manifestPath -PathType Leaf) {
    $existingManifest = Get-Content -LiteralPath $manifestPath -Raw | ConvertFrom-Json
    if ($existingManifest.PSObject.Properties.Name -contains 'builds') {
        $builds = @($existingManifest.builds)
    } else {
        # Preserve the previous single-build manifest as the first history entry.
        $builds += $existingManifest
    }
}
$builds += [pscustomobject]$buildRecord

$manifest = [ordered]@{
    product = 'Medialog Sign CryptoPro'
    installerGeneration = '2.0'
    installerTechnology = 'Inno Setup (ISCC)'
    builds = @($builds)
}
$manifest | ConvertTo-Json -Depth 10 | Set-Content -LiteralPath $manifestPath -Encoding UTF8

Write-Host ''
Write-Host 'FULL RELEASE CREATED.' -ForegroundColor Green
Write-Host "Server bundle: artifacts\local\server"
Write-Host "Client bundle: artifacts\local\client"
Write-Host "Server installer: $server"
Write-Host "Client installer: $client"
Write-Host "Manifest: $manifestPath"
Write-Host "Build history entries: $($builds.Count)"

# Commit only the release version, the two installers and the cumulative manifest.
# A temporary Git index prevents unrelated staged changes from entering this commit.
$repositoryPrefix = $RepositoryRoot.TrimEnd('\','/') + [System.IO.Path]::DirectorySeparatorChar
if (-not $OutputRoot.StartsWith($repositoryPrefix, [System.StringComparison]::OrdinalIgnoreCase)) {
    throw "OutputRoot must be inside the repository to commit release artifacts: $OutputRoot"
}
$relativeOutputRoot = $OutputRoot.Substring($repositoryPrefix.Length).TrimEnd('\','/').Replace('\','/')
$gitIndexPath = Join-Path ([System.IO.Path]::GetTempPath()) ("medialog-release-index-" + [Guid]::NewGuid().ToString('N'))
$previousGitIndex = $env:GIT_INDEX_FILE
try {
    $env:GIT_INDEX_FILE = $gitIndexPath
    Invoke-GitChecked -Arguments @('read-tree','HEAD')
    Invoke-GitChecked -Arguments @('add','--force','--','version',"$relativeOutputRoot/Server/$serverInstallerFileName","$relativeOutputRoot/Client/$clientInstallerFileName","$relativeOutputRoot/release-manifest.json")
    Invoke-GitChecked -Arguments @('commit','-m',"Build release: server $ProductVersion, client $ClientVersion")
    Write-Host 'Release artifacts and manifest committed successfully.' -ForegroundColor Green
} finally {
    if ($null -eq $previousGitIndex) { Remove-Item Env:\GIT_INDEX_FILE -ErrorAction SilentlyContinue }
    else { $env:GIT_INDEX_FILE = $previousGitIndex }
    if (Test-Path -LiteralPath $gitIndexPath) { Remove-Item -LiteralPath $gitIndexPath -Force -ErrorAction SilentlyContinue }
    if (Test-Path -LiteralPath ($gitIndexPath + '.lock')) { Remove-Item -LiteralPath ($gitIndexPath + '.lock') -Force -ErrorAction SilentlyContinue }
}


# The release commit used a temporary index; refresh the user's normal index to the new HEAD.
Invoke-GitChecked -Arguments @('reset','--mixed','HEAD')