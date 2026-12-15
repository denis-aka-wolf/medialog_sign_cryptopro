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
    [IO.File]::WriteAllBytes($tempPath, $protectedBytes)
    Move-Item -LiteralPath $tempPath -Destination $OutputPath -Force

    & icacls.exe $OutputPath /inheritance:r /grant:r "SYSTEM:(R)" "BUILTIN\Administrators:(F)" "$($ServiceAccount):(R)" | Out-Null
    if ($LASTEXITCODE -ne 0) {
        Remove-Item -LiteralPath $OutputPath -Force -ErrorAction SilentlyContinue
        throw "Failed to restrict ACL on the protected connection file. The file was removed."
    }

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
