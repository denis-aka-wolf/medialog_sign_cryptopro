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

$acl = New-Object System.Security.AccessControl.FileSecurity
$acl.SetAccessRuleProtection($true, $false)
$inheritance = [System.Security.AccessControl.InheritanceFlags]::None
$propagation = [System.Security.AccessControl.PropagationFlags]::None
$allow = [System.Security.AccessControl.AccessControlType]::Allow
$full = [System.Security.AccessControl.FileSystemRights]::FullControl
$read = [System.Security.AccessControl.FileSystemRights]::Read

# Use well-known SIDs instead of localized account names. This avoids
# NTAccount-to-SID translation failures on localized Windows installations.
$systemSid = [System.Security.Principal.SecurityIdentifier]::new('S-1-5-18')
$administratorsSid = [System.Security.Principal.SecurityIdentifier]::new('S-1-5-32-544')
$acl.AddAccessRule([System.Security.AccessControl.FileSystemAccessRule]::new(
    $systemSid, $full, $inheritance, $propagation, $allow))
$acl.AddAccessRule([System.Security.AccessControl.FileSystemAccessRule]::new(
    $administratorsSid, $full, $inheritance, $propagation, $allow))

# Allow the interactive account that ran the elevated installer to read the token
# from the local client. Do not grant read access to all local users.
$installerUserSid = [System.Security.Principal.WindowsIdentity]::GetCurrent().User
if ($null -eq $installerUserSid) {
    throw 'Unable to resolve the Windows SID of the installer account.'
}
$acl.AddAccessRule([System.Security.AccessControl.FileSystemAccessRule]::new(
    $installerUserSid, $read, $inheritance, $propagation, $allow))
$acl.AddAccessRule([System.Security.AccessControl.FileSystemAccessRule]::new(
    $sid, $read, $inheritance, $propagation, $allow))

Set-Acl -LiteralPath $fullPath -AclObject $acl

Write-Output 'First-administrator bootstrap token is provisioned with a restricted ACL.'
