[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [string]$TokenPath,

    [Parameter(Mandatory = $true)]
    [string]$ServiceAccount,

    [switch]$Regenerate
)

$ErrorActionPreference = 'Stop'

# Resolve the service identity before creating or replacing the bootstrap token.
# Virtual service accounts are not reliably resolvable through NTAccount.Translate
# on all Windows installations. Ask the Service Control Manager for the service SID.
$sid = $null
if ($ServiceAccount -match '^NT SERVICE\\(?<ServiceName>.+)$') {
    $serviceName = $Matches.ServiceName
    $scExe = Join-Path $env:SystemRoot 'System32\sc.exe'
    $scOutput = & $scExe showsid $serviceName 2>&1
    $scExitCode = $LASTEXITCODE
    $scText = $scOutput -join [Environment]::NewLine

    if ($scExitCode -ne 0) {
        throw "Unable to obtain the SID for service '$serviceName' using sc.exe showsid. Exit code: $scExitCode. Output: $scText"
    }

    $sidMatch = [regex]::Match($scText, 'S-1-5-80(?:-\d+){5}', [System.Text.RegularExpressions.RegexOptions]::IgnoreCase)
    if (-not $sidMatch.Success) {
        throw "sc.exe showsid did not return a valid service SID for '$serviceName'. Output: $scText"
    }

    $sid = [System.Security.Principal.SecurityIdentifier]::new($sidMatch.Value)
}
else {
    $identity = New-Object -TypeName System.Security.Principal.NTAccount -ArgumentList $ServiceAccount
    $sid = $identity.Translate([System.Security.Principal.SecurityIdentifier])
}

$fullPath = [System.IO.Path]::GetFullPath($TokenPath)
$directory = [System.IO.Path]::GetDirectoryName($fullPath)
[System.IO.Directory]::CreateDirectory($directory) | Out-Null

if ($Regenerate -or -not [System.IO.File]::Exists($fullPath)) {
    $bytes = New-Object byte[] 32
    $rng = [System.Security.Cryptography.RandomNumberGenerator]::Create()
    try { $rng.GetBytes($bytes) } finally { $rng.Dispose() }
    $token = [Convert]::ToBase64String($bytes).TrimEnd('=').Replace('+', '-').Replace('/', '_')
    [System.IO.File]::WriteAllText($fullPath, $token, [System.Text.Encoding]::ASCII)
    [Array]::Clear($bytes, 0, $bytes.Length)
}
else {
    $token = [System.IO.File]::ReadAllText($fullPath, [System.Text.Encoding]::ASCII).Trim()
    if ($token.Length -lt 40 -or $token.Length -gt 128) {
        throw 'Existing first-administrator bootstrap token has an invalid length.'
    }
}

$installerUserSid = [System.Security.Principal.WindowsIdentity]::GetCurrent().User
if ($null -eq $installerUserSid) {
    throw 'Unable to resolve the Windows SID of the installer account.'
}

# Build the DACL directly as SDDL. FileSystemAccessRule.AddAccessRule can still
# trigger account-name translation on some Windows/PowerShell combinations,
# even when its constructor receives SecurityIdentifier instances.
# SDDL uses well-known aliases for SYSTEM/Administrators and literal SIDs for
# the installer and service identities, so no account-name lookup is required.
$sddl = "D:P(A;;FA;;;SY)(A;;FA;;;BA)(A;;FR;;;$($installerUserSid.Value))(A;;FR;;;$($sid.Value))"
$acl = New-Object System.Security.AccessControl.FileSecurity
$acl.SetSecurityDescriptorSddlForm(
    $sddl,
    [System.Security.AccessControl.AccessControlSections]::Access
)

Set-Acl -LiteralPath $fullPath -AclObject $acl

Write-Output 'First-administrator bootstrap token is provisioned with a restricted ACL.'
