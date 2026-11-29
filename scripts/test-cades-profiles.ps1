param(
    [Parameter(Mandatory = $true)]
    [string]$Thumbprint,

    [Parameter(Mandatory = $false)]
    [string]$BridgeExe = (Join-Path (Split-Path -Parent $PSScriptRoot) 'native\build-x64\Release\cryptopro_native_bridge.exe'),

    [Parameter(Mandatory = $false)]
    [string]$TspUrl = '',

    [Parameter(Mandatory = $false)]
    [ValidateRange(10, 1800)]
    [int]$TimeoutSeconds = 180,

    [Parameter(Mandatory = $false)]
    [switch]$RequireAll
)

$ErrorActionPreference = 'Stop'

if (-not (Test-Path -LiteralPath $BridgeExe)) {
    throw "Bridge executable was not found: $BridgeExe. Run scripts\build-bridge.ps1 first."
}

$normalizedThumbprint = ($Thumbprint -replace '[^0-9A-Fa-f]', '').ToUpperInvariant()
if ($normalizedThumbprint.Length -lt 40) {
    throw 'Thumbprint must contain a complete SHA-1 certificate thumbprint.'
}

$testRoot = Join-Path $env:TEMP ("Medialog-CAdES-" + [Guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $testRoot -Force | Out-Null

$results = New-Object System.Collections.Generic.List[object]

function Invoke-Bridge([hashtable]$Request) {
    $startInfo = New-Object System.Diagnostics.ProcessStartInfo
    $startInfo.FileName = (Resolve-Path -LiteralPath $BridgeExe).Path
    $startInfo.WorkingDirectory = Split-Path -Parent $startInfo.FileName
    $startInfo.UseShellExecute = $false
    $startInfo.CreateNoWindow = $true
    $startInfo.RedirectStandardInput = $true
    $startInfo.RedirectStandardOutput = $true
    $startInfo.RedirectStandardError = $true
    $startInfo.StandardInputEncoding = [System.Text.UTF8Encoding]::new($false)
    $startInfo.StandardOutputEncoding = [System.Text.UTF8Encoding]::new($false)
    $startInfo.StandardErrorEncoding = [System.Text.UTF8Encoding]::new($false)

    $process = New-Object System.Diagnostics.Process
    $process.StartInfo = $startInfo
    if (-not $process.Start()) {
        throw 'Unable to start Native Bridge.'
    }

    $stdoutTask = $process.StandardOutput.ReadToEndAsync()
    $stderrTask = $process.StandardError.ReadToEndAsync()

    $json = $Request | ConvertTo-Json -Compress -Depth 10
    $process.StandardInput.WriteLine($json)
    $process.StandardInput.Close()

    if (-not $process.WaitForExit($TimeoutSeconds * 1000)) {
        try { $process.Kill() } catch { }
        throw "Native Bridge timed out after $TimeoutSeconds seconds."
    }

    $stdout = $stdoutTask.Result
    $stderr = $stderrTask.Result

    if ([string]::IsNullOrWhiteSpace($stdout)) {
        throw "Bridge returned empty stdout. ExitCode=$($process.ExitCode); stderr=$stderr"
    }

    try {
        $response = $stdout | ConvertFrom-Json
    }
    catch {
        throw "Bridge returned invalid JSON. ExitCode=$($process.ExitCode); stderr=$stderr; stdout=$stdout"
    }

    if ($response.ok -ne $true) {
        throw "$($response.error.code): $($response.error.message)"
    }

    return $response.data
}

function Invoke-Check([string]$Name, [scriptblock]$Action) {
    Write-Host "[$Name] " -NoNewline -ForegroundColor Cyan
    try {
        & $Action
        $results.Add([pscustomobject]@{ test = $Name; status = 'passed'; error = $null })
        Write-Host 'PASSED' -ForegroundColor Green
    }
    catch {
        $results.Add([pscustomobject]@{ test = $Name; status = 'failed'; error = $_.Exception.Message })
        Write-Host "FAILED: $($_.Exception.Message)" -ForegroundColor Red
    }
}

function Assert-Valid($Result, [string]$Context) {
    if ($Result.valid -ne $true -or $Result.apiSucceeded -ne $true) {
        throw "$Context verification failed: status=$($Result.status); statusCode=$($Result.statusCode)"
    }
}

$sourcePath = Join-Path $testRoot 'document.txt'
$signaturePath = Join-Path $testRoot 'document.p7s'
$attachedPath = Join-Path $testRoot 'document-attached.p7m'
$upgradeTPath = Join-Path $testRoot 'document-upgraded-t.p7s'
$upgradeXlt1Path = Join-Path $testRoot 'document-upgraded-xlt1.p7s'

Set-Content -LiteralPath $sourcePath -Encoding UTF8 -Value @(
    'Medialog Sign CryptoPro CAdES integration test'
    ('Created: ' + [DateTime]::UtcNow.ToString('o'))
)

$profiles = @(
    @{ Name = 'CAdES-BES'; Key = 'BES' },
    @{ Name = 'CAdES-T'; Key = 'T' },
    @{ Name = 'CAdES-X Long Type 1'; Key = 'XLT1' }
)

foreach ($profile in $profiles) {
    $name = $profile.Name
    $key = $profile.Key
    $detachedOutput = Join-Path $testRoot ($key + '-detached.p7s')
    $attachedOutput = Join-Path $testRoot ($key + '-attached.p7m')

    Invoke-Check "$key detached sign + verify" {
        $request = @{
            action = 'sign-detached'
            inputPath = $sourcePath
            outputPath = $detachedOutput
            thumbprint = $normalizedThumbprint
            profile = $name
        }
        if ($TspUrl) { $request.tspUrl = $TspUrl }
        [void](Invoke-Bridge $request)

        $verification = Invoke-Bridge @{
            action = 'verify-detached'
            inputPath = $sourcePath
            signaturePath = $detachedOutput
            profile = $name
        }
        Assert-Valid $verification "$name detached"
    }

    Invoke-Check "$key attached sign + verify" {
        $request = @{
            action = 'sign-attached'
            inputPath = $sourcePath
            outputPath = $attachedOutput
            thumbprint = $normalizedThumbprint
            profile = $name
        }
        if ($TspUrl) { $request.tspUrl = $TspUrl }
        [void](Invoke-Bridge $request)

        $verification = Invoke-Bridge @{
            action = 'verify-attached'
            inputPath = $attachedOutput
            profile = $name
        }
        Assert-Valid $verification "$name attached"
    }
}

foreach ($upgrade in @(
    @{ Name = 'CAdES-T'; Output = $upgradeTPath; Key = 'BES to T' },
    @{ Name = 'CAdES-X Long Type 1'; Output = $upgradeXlt1Path; Key = 'BES to X Long Type 1' }
)) {
    Invoke-Check "upgrade $($upgrade.Key) + verify" {
        $besPath = Join-Path $testRoot 'upgrade-source-bes.p7s'
        [void](Invoke-Bridge @{
            action = 'sign-detached'
            inputPath = $sourcePath
            outputPath = $besPath
            thumbprint = $normalizedThumbprint
            profile = 'CAdES-BES'
        })

        $request = @{
            action = 'upgrade-signature'
            inputPath = $besPath
            outputPath = $upgrade.Output
            profile = $upgrade.Name
            signerIndex = '0'
        }
        if ($TspUrl) { $request.tspUrl = $TspUrl }
        [void](Invoke-Bridge $request)

        $verification = Invoke-Bridge @{
            action = 'verify-detached'
            inputPath = $sourcePath
            signaturePath = $upgrade.Output
            profile = $upgrade.Name
        }
        Assert-Valid $verification $upgrade.Key

        if (-not (Test-Path -LiteralPath $besPath)) {
            throw 'Upgrade operation unexpectedly removed the original BES signature.'
        }
    }
}

Write-Host ''
Write-Host '=== CAdES integration test summary ===' -ForegroundColor Cyan
$results | Format-Table -AutoSize
$summaryPath = Join-Path $testRoot 'results.json'
$results | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath $summaryPath -Encoding UTF8
Write-Host "Test artifacts: $testRoot"
Write-Host "Summary: $summaryPath"

$failed = @($results | Where-Object { $_.status -ne 'passed' })
if ($RequireAll -and $failed.Count -gt 0) {
    exit 1
}
