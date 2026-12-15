[CmdletBinding()]
param(
    [string]$PasswordFilePath = "$env:ProgramData\Medialog\SigningService\data\medialog-sql.password",
    [string]$ServiceAccount = "NT SERVICE\MedialogSign"
)

$ErrorActionPreference = "Stop"
Set-StrictMode -Version Latest

try { Add-Type -AssemblyName System.Security.Cryptography.ProtectedData -ErrorAction Stop } catch { Add-Type -AssemblyName System.Security }

$securePassword = Read-Host "Введите пароль SQL Server (пароль не будет отображаться)" -AsSecureString
if ($securePassword.Length -eq 0) {
    throw "SQL password is empty."
}

$pointer = [IntPtr]::Zero
$plainBytes = $null
$protectedBytes = $null
$tempPath = "$PasswordFilePath.tmp"

try {
    $pointer = [Runtime.InteropServices.Marshal]::SecureStringToBSTR($securePassword)
    $plainText = [Runtime.InteropServices.Marshal]::PtrToStringBSTR($pointer)
    $plainBytes = [Text.Encoding]::UTF8.GetBytes($plainText)

    $protectedBytes = [System.Security.Cryptography.ProtectedData]::Protect(
        $plainBytes,
        $null,
        [System.Security.Cryptography.DataProtectionScope]::LocalMachine
    )

    $directory = Split-Path -Parent $PasswordFilePath
    New-Item -ItemType Directory -Path $directory -Force | Out-Null

    # Create and ACL the temporary file before writing the protected secret.
    [IO.File]::WriteAllBytes($tempPath, [byte[]]@())
    & icacls.exe $tempPath /inheritance:r /grant:r "*S-1-5-18:(R)" "*S-1-5-32-544:(F)" "$($ServiceAccount):(R)" | Out-Null
    if ($LASTEXITCODE -ne 0) {
        throw "Failed to restrict ACL on the temporary protected password file."
    }

    [IO.File]::WriteAllBytes($tempPath, $protectedBytes)
    Move-Item -LiteralPath $tempPath -Destination $PasswordFilePath -Force

    Write-Host "DPAPI-protected SQL password file created:" -ForegroundColor Green
    Write-Host $PasswordFilePath
    Write-Host "Allowed service identity: $ServiceAccount"
    Write-Host "Now set AuthenticationMode=SqlServer and Username in appsettings.json."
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
    $securePassword.Dispose()
}
