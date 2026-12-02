[CmdletBinding()]
param(
    [string]$Configuration = 'Release',
    [string]$Runtime = 'win-x64',
    [string]$OutputRoot = '',
    [switch]$DeferReleaseCommit,
    [switch]$SkipGitPull
)

$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest

$RepositoryRoot = (Resolve-Path (Join-Path $PSScriptRoot '..')).Path

# Synchronize with the configured upstream before reading versions or building.
if (-not $SkipGitPull) {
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
}
$VersionFile = Join-Path $RepositoryRoot 'version'
if (-not (Test-Path -LiteralPath $VersionFile -PathType Leaf)) { throw "Version file not found: $VersionFile" }
$versionLines = @(Get-Content -LiteralPath $VersionFile | Where-Object { -not [string]::IsNullOrWhiteSpace($_) })
if ($versionLines.Count -ne 2) { throw 'Version file must contain exactly two lines: s<major.minor.patch> and c<major.minor.patch>.' }
if ($versionLines[1] -notmatch '^c(?<version>\d+\.\d+\.\d+)$') { throw "Invalid client version line in $VersionFile" }
$ProductVersion = $Matches['version']
if ([string]::IsNullOrWhiteSpace($OutputRoot)) {
    $OutputRoot = Join-Path $RepositoryRoot 'artifacts\local\installers'
}
elseif (-not [System.IO.Path]::IsPathRooted($OutputRoot)) {
    $OutputRoot = Join-Path $RepositoryRoot $OutputRoot
}
$OutputRoot = [System.IO.Path]::GetFullPath($OutputRoot)

function Invoke-Checked {
    param([Parameter(Mandatory)][string]$FilePath, [Parameter(Mandatory)][string[]]$Arguments)
    & $FilePath @Arguments
    if ($LASTEXITCODE -ne 0) {
        throw "Command failed ($LASTEXITCODE): $FilePath $($Arguments -join ' ')"
    }
}

function Get-InnoCompiler {
    $command = Get-Command 'ISCC.exe' -ErrorAction SilentlyContinue
    if ($command) { return $command.Source }

    $installRoots = @(
        [Environment]::GetFolderPath([Environment+SpecialFolder]::ProgramFiles),
        [Environment]::GetFolderPath([Environment+SpecialFolder]::ProgramFilesX86),
        $env:ProgramFiles,
        ${env:ProgramFiles(x86)}
    ) | Where-Object { -not [string]::IsNullOrWhiteSpace($_) } | Select-Object -Unique

    foreach ($version in @('Inno Setup 7', 'Inno Setup 6')) {
        foreach ($root in $installRoots) {
            $candidate = Join-Path $root "$version\ISCC.exe"
            if (Test-Path -LiteralPath $candidate -PathType Leaf) { return $candidate }
        }
    }

    throw 'Inno Setup compiler (ISCC.exe) was not found. Install Inno Setup 7 or 6, or add its folder to PATH.'
}

if ([Environment]::OSVersion.Platform -ne [PlatformID]::Win32NT) {
    throw 'The client installer must be built on Windows.'
}

$BundleScript = Join-Path $PSScriptRoot 'build-client.ps1'
$BundleRoot = Join-Path $RepositoryRoot 'artifacts\local\client'
$InstallerRoot = Join-Path $OutputRoot 'Client'
$InnoScript = Join-Path $RepositoryRoot 'installer\Inno\Client.iss'
$ArtworkScript = Join-Path $RepositoryRoot 'installer\scripts\generate-wizard-assets.ps1'

foreach ($path in @($BundleScript, $InnoScript, $ArtworkScript)) {
    if (-not (Test-Path -LiteralPath $path -PathType Leaf)) { throw "Required input not found: $path" }
}

Write-Host '[1/4] Building standalone Flutter client bundle...' -ForegroundColor Cyan
Invoke-Checked -FilePath 'powershell.exe' -Arguments @('-NoProfile','-ExecutionPolicy','Bypass','-File',$BundleScript,'-Configuration',$Configuration)

if (-not (Test-Path -LiteralPath $BundleRoot -PathType Container)) {
    throw "Client bundle was not produced: $BundleRoot"
}
foreach ($relative in @('medialog_signing_client.exe','flutter_windows.dll','data\flutter_assets','README-CLIENT.txt')) {
    if (-not (Test-Path -LiteralPath (Join-Path $BundleRoot $relative))) {
        throw "Required client bundle item is missing: $relative"
    }
}

New-Item -ItemType Directory -Path $InstallerRoot -Force | Out-Null
Write-Host '[2/4] Generating installer artwork...' -ForegroundColor Cyan
Invoke-Checked -FilePath 'powershell.exe' -Arguments @('-NoProfile','-ExecutionPolicy','Bypass','-File',$ArtworkScript)

Write-Host '[3/4] Compiling client installer...' -ForegroundColor Cyan
$iscc = Get-InnoCompiler
Invoke-Checked -FilePath $iscc -Arguments @(
    "/DClientPayloadDir=$BundleRoot",
    "/DInstallerOutputDir=$OutputRoot",
    "/DAppVersion=$ProductVersion",
    $InnoScript
)

$installerFileName = "medialog_sign_cryptopro_client_$ProductVersion.exe"
$installer = Join-Path $OutputRoot "Installers\Client\$installerFileName"
if (-not (Test-Path -LiteralPath $installer -PathType Leaf)) { throw "Client installer was not produced: $installer" }
$destination = Join-Path $InstallerRoot $installerFileName
Copy-Item -LiteralPath $installer -Destination $destination -Force
$hash = (Get-FileHash -LiteralPath $destination -Algorithm SHA256).Hash

Write-Host '[4/4] Client installer ready.' -ForegroundColor Green
Write-Host "Client bundle: $BundleRoot"
Write-Host "Client installer: $destination"
Write-Host "SHA-256: $hash"

if (-not $DeferReleaseCommit) {
    $record = [ordered]@{
        createdAtUtc = [DateTime]::UtcNow.ToString('O')
        buildType = 'client'
        architecture = $Runtime
        configuration = $Configuration
        serverVersion = $serverVersion
        clientVersion = $ProductVersion
        client = [ordered]@{
            deploymentBundle = 'artifacts/local/client'
            installer = "Client/$installerFileName"
            sha256 = $hash
        }
    }

    $manifestScript = Join-Path $PSScriptRoot 'update-release-manifest.ps1'
    if (-not (Test-Path -LiteralPath $manifestScript -PathType Leaf)) {
        throw "Release manifest helper not found: $manifestScript"
    }
    $manifestResult = & $manifestScript -Record $record -RepositoryRoot $RepositoryRoot -OutputRoot $OutputRoot
    Write-Host "Client build history entries: $($manifestResult.BuildCount)"
    Write-Host "Client build history saved locally: $($manifestResult.Path)" -ForegroundColor Green

    # Advance the client patch version only after the installer exists and its hash is known.
$versionLines = @(Get-Content -LiteralPath $VersionFile | Where-Object { -not [string]::IsNullOrWhiteSpace($_) })
if ($versionLines.Count -ne 2) { throw 'Version file must contain exactly two lines before advancing the client version.' }
if ($versionLines[0] -notmatch '^s(?<version>\d+\.\d+\.\d+)
    $gitIndexPath = Join-Path ([System.IO.Path]::GetTempPath()) ("medialog-client-release-index-" + [Guid]::NewGuid().ToString('N'))
    $previousGitIndex = $env:GIT_INDEX_FILE
    try {
        $env:GIT_INDEX_FILE = $gitIndexPath
        & git -C $RepositoryRoot read-tree HEAD
        if ($LASTEXITCODE -ne 0) { throw 'Git read-tree failed.' }
        & git -C $RepositoryRoot add --force -- version
        if ($LASTEXITCODE -ne 0) { throw 'Git add failed for version file.' }
        & git -C $RepositoryRoot commit -m "Build client installer $ProductVersion; bump client version to $nextClientVersion"
        if ($LASTEXITCODE -ne 0) { throw 'Git commit failed for the client release.' }
    }
    finally {
        if ($null -eq $previousGitIndex) { Remove-Item Env:\GIT_INDEX_FILE -ErrorAction SilentlyContinue }
        else { $env:GIT_INDEX_FILE = $previousGitIndex }
        if (Test-Path -LiteralPath $gitIndexPath) { Remove-Item -LiteralPath $gitIndexPath -Force -ErrorAction SilentlyContinue }
        if (Test-Path -LiteralPath ($gitIndexPath + '.lock')) { Remove-Item -LiteralPath ($gitIndexPath + '.lock') -Force -ErrorAction SilentlyContinue }
    }

    & git -C $RepositoryRoot read-tree HEAD
    if ($LASTEXITCODE -ne 0) { throw 'Git index refresh failed after the client release commit.' }

    $branchName = (& git -C $RepositoryRoot branch --show-current | Out-String).Trim()
    if ($LASTEXITCODE -ne 0 -or [string]::IsNullOrWhiteSpace($branchName)) {
        throw 'Cannot determine the current branch for pushing the client release.'
    }
    & git -C $RepositoryRoot push origin "HEAD:refs/heads/$branchName"
    if ($LASTEXITCODE -ne 0) { throw "Client release was committed locally, but git push failed for branch '$branchName'." }
    Write-Host "Client release commit pushed to origin/$branchName." -ForegroundColor Green
}
) { throw 'Invalid server version line in version file.' }
$serverVersion = $Matches['version']
if ($versionLines[1] -notmatch '^c(?<version>\d+\.\d+\.\d+)
    $gitIndexPath = Join-Path ([System.IO.Path]::GetTempPath()) ("medialog-client-release-index-" + [Guid]::NewGuid().ToString('N'))
    $previousGitIndex = $env:GIT_INDEX_FILE
    try {
        $env:GIT_INDEX_FILE = $gitIndexPath
        & git -C $RepositoryRoot read-tree HEAD
        if ($LASTEXITCODE -ne 0) { throw 'Git read-tree failed.' }
        & git -C $RepositoryRoot add --force -- version
        if ($LASTEXITCODE -ne 0) { throw 'Git add failed for version file.' }
        & git -C $RepositoryRoot commit -m "Build client installer $ProductVersion; bump client version to $nextClientVersion"
        if ($LASTEXITCODE -ne 0) { throw 'Git commit failed for the client release.' }
    }
    finally {
        if ($null -eq $previousGitIndex) { Remove-Item Env:\GIT_INDEX_FILE -ErrorAction SilentlyContinue }
        else { $env:GIT_INDEX_FILE = $previousGitIndex }
        if (Test-Path -LiteralPath $gitIndexPath) { Remove-Item -LiteralPath $gitIndexPath -Force -ErrorAction SilentlyContinue }
        if (Test-Path -LiteralPath ($gitIndexPath + '.lock')) { Remove-Item -LiteralPath ($gitIndexPath + '.lock') -Force -ErrorAction SilentlyContinue }
    }

    & git -C $RepositoryRoot read-tree HEAD
    if ($LASTEXITCODE -ne 0) { throw 'Git index refresh failed after the client release commit.' }

    $branchName = (& git -C $RepositoryRoot branch --show-current | Out-String).Trim()
    if ($LASTEXITCODE -ne 0 -or [string]::IsNullOrWhiteSpace($branchName)) {
        throw 'Cannot determine the current branch for pushing the client release.'
    }
    & git -C $RepositoryRoot push origin "HEAD:refs/heads/$branchName"
    if ($LASTEXITCODE -ne 0) { throw "Client release was committed locally, but git push failed for branch '$branchName'." }
    Write-Host "Client release commit pushed to origin/$branchName." -ForegroundColor Green
}
) { throw 'Invalid client version line in version file.' }
if ($Matches['version'] -ne $ProductVersion) {
    throw "Client version changed during the build. Expected '$ProductVersion', found '$($Matches['version'])'."
}
$versionParts = $ProductVersion.Split('.')
$nextClientVersion = "$($versionParts[0]).$($versionParts[1]).$([int]$versionParts[2] + 1)"
$updatedVersionContent = "s$serverVersion`r`nc$nextClientVersion`r`n"
[System.IO.File]::WriteAllText($VersionFile, $updatedVersionContent, (New-Object System.Text.UTF8Encoding($false)))
Write-Host "Next client version: $nextClientVersion" -ForegroundColor Green


    $gitIndexPath = Join-Path ([System.IO.Path]::GetTempPath()) ("medialog-client-release-index-" + [Guid]::NewGuid().ToString('N'))
    $previousGitIndex = $env:GIT_INDEX_FILE
    try {
        $env:GIT_INDEX_FILE = $gitIndexPath
        & git -C $RepositoryRoot read-tree HEAD
        if ($LASTEXITCODE -ne 0) { throw 'Git read-tree failed.' }
        & git -C $RepositoryRoot add --force -- version
        if ($LASTEXITCODE -ne 0) { throw 'Git add failed for version file.' }
        & git -C $RepositoryRoot commit -m "Build client installer $ProductVersion; bump client version to $nextClientVersion"
        if ($LASTEXITCODE -ne 0) { throw 'Git commit failed for the client release.' }
    }
    finally {
        if ($null -eq $previousGitIndex) { Remove-Item Env:\GIT_INDEX_FILE -ErrorAction SilentlyContinue }
        else { $env:GIT_INDEX_FILE = $previousGitIndex }
        if (Test-Path -LiteralPath $gitIndexPath) { Remove-Item -LiteralPath $gitIndexPath -Force -ErrorAction SilentlyContinue }
        if (Test-Path -LiteralPath ($gitIndexPath + '.lock')) { Remove-Item -LiteralPath ($gitIndexPath + '.lock') -Force -ErrorAction SilentlyContinue }
    }

    & git -C $RepositoryRoot read-tree HEAD
    if ($LASTEXITCODE -ne 0) { throw 'Git index refresh failed after the client release commit.' }

    $branchName = (& git -C $RepositoryRoot branch --show-current | Out-String).Trim()
    if ($LASTEXITCODE -ne 0 -or [string]::IsNullOrWhiteSpace($branchName)) {
        throw 'Cannot determine the current branch for pushing the client release.'
    }
    & git -C $RepositoryRoot push origin "HEAD:refs/heads/$branchName"
    if ($LASTEXITCODE -ne 0) { throw "Client release was committed locally, but git push failed for branch '$branchName'." }
    Write-Host "Client release commit pushed to origin/$branchName." -ForegroundColor Green
}
