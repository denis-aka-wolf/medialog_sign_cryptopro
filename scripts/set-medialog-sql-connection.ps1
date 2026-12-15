[CmdletBinding()]
param(
    [string]$OutputPath = "$env:ProgramData\Medialog\SigningService\data\medialog-sql.connection",
    [Parameter(Mandatory = $true)]
    [string]$ServiceAccount
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version Latest

try { Add-Type -AssemblyName System.Security.Cryptography.ProtectedData -ErrorAction Stop } catch { Add-Type -AssemblyName System.Security }

$secureConnectionString = Read-Host "Введите SQL Server connection string" -AsSecureString
if ($secureConnectionString.Length -eq 0) {
    throw "Connection string is empty."
}

$pointer = [IntPtr]::Zero
$plainBytes = $null
$protectedBytes = $null
$tempPath = "$OutputPath.tmp"

try {
    $pointer = [Runtime.InteropServices.Marshal]::SecureStringToBSTR($secureConnectionString)
    $plainText = [Runtime.InteropServices.Marshal]::PtrToStringBSTR($pointer)
    $plainBytes = [Text.Encoding]::UTF8.GetBytes($plainText)

    $protectedBytes = [System.Security.Cryptography.ProtectedData]::Protect(
        $plainBytes,
        $null,
        [System.Security.Cryptography.DataProtectionScope]::LocalMachine
    )

    $directory = Split-Path -Parent $OutputPath
    New-Item -ItemType Directory -Path $directory -Force | Out-Null
    # Create and ACL the temporary file before writing the protected secret.
    [IO.File]::WriteAllBytes($tempPath, [byte[]]@())
    & icacls.exe $tempPath /inheritance:r /grant:r "*S-1-5-18:(R)" "*S-1-5-32-544:(F)" "$($ServiceAccount):(R)" | Out-Null
    if ($LASTEXITCODE -ne 0) {
        throw "Failed to restrict ACL on the temporary protected connection file."
    }
    [IO.File]::WriteAllBytes($tempPath, $protectedBytes)
    Move-Item -LiteralPath $tempPath -Destination $OutputPath -Force

    Write-Host "DPAPI-protected SQL connection file created:" -ForegroundColor Green
    Write-Host $OutputPath
    Write-Host "Allowed service identity: $ServiceAccount"
}
finally {
    if ($pointer -ne [IntPtr]::Zero) {
        [Runtime.InteropServices.Marshal]::ZeroFreeBSTR($pointer)
    }
    if ($null -ne $plainBytes) {
        [Array]::Clear($plainBytes, 0, $plainBytes.Length)
    }
    if ($null -ne $protectedBytes) {
        [Array]::Clear($protectedBytes, 0, $protectedBytes.Length)
    }
    Remove-Item -LiteralPath $tempPath -Force -ErrorAction SilentlyContinue
    $secureConnectionString.Dispose()
}
