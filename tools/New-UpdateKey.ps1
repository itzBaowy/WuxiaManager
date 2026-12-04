param(
    [Parameter(Mandatory)][string]$PrivateKeyPath,
    [Parameter(Mandatory)][string]$PublicKeyPath
)
$ErrorActionPreference = 'Stop'
$PrivateKeyPath = [IO.Path]::GetFullPath($PrivateKeyPath)
$PublicKeyPath = [IO.Path]::GetFullPath($PublicKeyPath)
if ((Test-Path -LiteralPath $PrivateKeyPath) -or (Test-Path -LiteralPath $PublicKeyPath)) { throw 'Key already exists. Do not replace the trusted release key.' }
$project = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..')).TrimEnd('\') + '\'
if ($PrivateKeyPath.StartsWith($project,[StringComparison]::OrdinalIgnoreCase)) { throw 'Private signing key must be outside the project/repository.' }
New-Item -ItemType Directory -Force -Path ([IO.Path]::GetDirectoryName($PrivateKeyPath)),([IO.Path]::GetDirectoryName($PublicKeyPath)) | Out-Null
$rsa = [Security.Cryptography.RSA]::Create(3072)
try {
    [IO.File]::WriteAllText($PrivateKeyPath,$rsa.ToXmlString($true),[Text.UTF8Encoding]::new($false))
    # Private key belongs only to the current Windows user. Never upload this file.
    $acl = [Security.AccessControl.FileSecurity]::new()
    $acl.SetAccessRuleProtection($true,$false)
    $sid = [Security.Principal.WindowsIdentity]::GetCurrent().User
    $acl.SetOwner($sid)
    $acl.AddAccessRule([Security.AccessControl.FileSystemAccessRule]::new($sid,'FullControl','Allow'))
    Set-Acl -LiteralPath $PrivateKeyPath -AclObject $acl
    $p = $rsa.ExportParameters($false)
    $stream = [IO.MemoryStream]::new()
    $writer = [IO.BinaryWriter]::new($stream)
    foreach($number in @(0x31415352,3072,$p.Exponent.Length,$p.Modulus.Length,0,0)) { $writer.Write([uint32]$number) }
    $writer.Write($p.Exponent); $writer.Write($p.Modulus); $writer.Flush()
    [IO.File]::WriteAllBytes($PublicKeyPath,$stream.ToArray())
    $writer.Dispose(); $stream.Dispose()
} finally { $rsa.Dispose() }
Write-Host "Created release key. Keep the private key outside Git and back it up securely."
