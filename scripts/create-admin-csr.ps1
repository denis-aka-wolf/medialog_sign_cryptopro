[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [string]$OutputDirectory,

    [Parameter(Mandatory = $true)]
    [string]$DisplayName
)

$ErrorActionPreference = "Stop"

$certreq = Join-Path $env:WINDIR "System32\\certreq.exe"
if (-not (Test-Path -LiteralPath $certreq)) {
    throw "certreq.exe was not found."
}

$safeName = ($DisplayName -replace '[^A-Za-z0-9 ._-]', '').Trim()
if ([string]::IsNullOrWhiteSpace($safeName)) {
    throw "DisplayName must contain at least one basic Latin letter or digit."
}
if ($safeName.Length -gt 100) {
    $safeName = $safeName.Substring(0, 100)
}

$directory = [System.IO.Path]::GetFullPath($OutputDirectory)
New-Item -ItemType Directory -Path $directory -Force | Out-Null

$baseName = "medialog-admin"
$infPath = Join-Path $directory ($baseName + ".inf")
$csrPath = Join-Path $directory ($baseName + ".csr")

if ((Test-Path -LiteralPath $infPath) -or (Test-Path -LiteralPath $csrPath)) {
    throw "Output files already exist. Choose an empty output directory or move the previous files."
}

$inf = @"
[Version]
Signature="`$Windows NT`$"

[NewRequest]
Subject = "CN=$safeName"
KeyAlgorithm = RSA
KeyLength = 3072
HashAlgorithm = sha256
ProviderName = "Microsoft Software Key Storage Provider"
KeySpec = 0
KeyUsage = 0x80
MachineKeySet = FALSE
Exportable = FALSE
RequestType = PKCS10
"@

[System.IO.File]::WriteAllText($infPath, $inf, [System.Text.Encoding]::ASCII)

& $certreq -new $infPath $csrPath
if ($LASTEXITCODE -ne 0) {
    throw "certreq -new failed with exit code $LASTEXITCODE."
}

Write-Host "Administrator CNG key and CSR created."
Write-Host "CSR: $csrPath"
Write-Host "The private key remains non-exportable in the current user's Windows CNG key store."
Write-Host "Copy only the CSR to the Signing Service host. Do not copy private key material."
Write-Host "After the server issues the certificate, copy the public .cer file back and run:"
Write-Host "certreq.exe -accept -user <path-to-issued-admin.cer>"
