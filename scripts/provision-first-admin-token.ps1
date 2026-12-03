[CmdletBinding()]
param(
    [Parameter(Mandatory = $true)]
    [string]$TokenPath,

    [Parameter(Mandatory = $true)]
    [string]$ServiceAccount,

    [switch]$Regenerate
)

$ErrorActionPreference = 'Stop'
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

$identity = New-Object -TypeName System.Security.Principal.NTAccount -ArgumentList $ServiceAccount
$sid = $identity.Translate([System.Security.Principal.SecurityIdentifier])
$acl = New-Object System.Security.AccessControl.FileSecurity
$acl.SetAccessRuleProtection($true, $false)
$inheritance = [System.Security.AccessControl.InheritanceFlags]::None
$propagation = [System.Security.AccessControl.PropagationFlags]::None
$allow = [System.Security.AccessControl.AccessControlType]::Allow
$full = [System.Security.AccessControl.FileSystemRights]::FullControl
$read = [System.Security.AccessControl.FileSystemRights]::Read
$acl.AddAccessRule([System.Security.AccessControl.FileSystemAccessRule]::new(
    'NT AUTHORITY\SYSTEM', $full, $inheritance, $propagation, $allow))
$acl.AddAccessRule([System.Security.AccessControl.FileSystemAccessRule]::new(
    'BUILTIN\Administrators', $full, $inheritance, $propagation, $allow))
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
[System.IO.File]::SetAccessControl($fullPath, $acl)

Write-Output 'First-administrator bootstrap token is provisioned with a restricted ACL.'
