param(
    [Parameter(Mandatory)][ValidatePattern('^(0|[1-9][0-9]{0,3})\.(0|[1-9][0-9]{0,3})\.(0|[1-9][0-9]{0,3})$')][string]$Version,
    [Parameter(Mandatory)][string]$PrivateKeyPath,
    [string]$Executable = (Join-Path $PSScriptRoot '..\bin\BatHoangManager.exe'),
    [string]$OutputDirectory = (Join-Path $PSScriptRoot '..\dist'),
    [string]$DownloadUrl,
    [string]$Repository = 'itzBaowy/WuxiaManager',
    [string]$PublicKeyPath = (Join-Path $PSScriptRoot '..\src\launcher-public-key.blob'),
    [switch]$Bundle,
    [switch]$AllowLoopbackTest
)
$ErrorActionPreference = 'Stop'
if (!$DownloadUrl) { $DownloadUrl = "https://github.com/$Repository/releases/download/v$Version/BatHoangManager.exe" }
$uri = [Uri]$DownloadUrl
if ($uri.Scheme -ne 'https' -and !($AllowLoopbackTest -and $uri.Scheme -eq 'http' -and $uri.Host -eq '127.0.0.1')) { throw 'Payload URL must use HTTPS.' }
if ($DownloadUrl -notmatch '^[\x20-\x7e]+$' -or $DownloadUrl.Contains('#') -or $uri.UserInfo) { throw 'Invalid download URL.' }
$Executable = [IO.Path]::GetFullPath($Executable)
$OutputDirectory = [IO.Path]::GetFullPath($OutputDirectory)
if (Test-Path -LiteralPath (Join-Path $OutputDirectory 'release.manifest')) { throw 'Output release already exists. Use a new version/output directory.' }
$size = (Get-Item -LiteralPath $Executable).Length
if ($size -lt 1024 -or $size -gt 128MB) { throw 'Executable size out of range.' }
$sha256 = (Get-FileHash -LiteralPath $Executable -Algorithm SHA256).Hash
$text = "BHL-UPDATES-1`nversion=$Version`nurl=$DownloadUrl`nsize=$size`nsha256=$sha256`nminLauncher=1`nchannel=stable`n"
$bytes = [Text.Encoding]::ASCII.GetBytes($text)
$rsa = [Security.Cryptography.RSA]::Create()
try {
    $rsa.FromXmlString([IO.File]::ReadAllText([IO.Path]::GetFullPath($PrivateKeyPath)))
    if ($rsa.KeySize -ne 3072) { throw 'Expected the existing RSA3072 release key.' }
    $p = $rsa.ExportParameters($false)
    $stream = [IO.MemoryStream]::new(); $writer = [IO.BinaryWriter]::new($stream)
    foreach($n in @(0x31415352,3072,$p.Exponent.Length,$p.Modulus.Length,0,0)) { $writer.Write([uint32]$n) }
    $writer.Write($p.Exponent); $writer.Write($p.Modulus); $writer.Flush()
    $expected = [IO.File]::ReadAllBytes([IO.Path]::GetFullPath($PublicKeyPath))
    if ([Convert]::ToBase64String($expected) -ne [Convert]::ToBase64String($stream.ToArray())) { throw 'Private key does not match the public key embedded in the launcher.' }
    $writer.Dispose(); $stream.Dispose()
    $signature = $rsa.SignData($bytes,[Security.Cryptography.HashAlgorithmName]::SHA256,[Security.Cryptography.RSASignaturePadding]::Pkcs1)
} finally { $rsa.Dispose() }
New-Item -ItemType Directory -Force -Path $OutputDirectory | Out-Null
Copy-Item -LiteralPath $Executable -Destination (Join-Path $OutputDirectory 'BatHoangManager.exe')
[IO.File]::WriteAllBytes((Join-Path $OutputDirectory 'release.manifest'),$bytes)
[IO.File]::WriteAllBytes((Join-Path $OutputDirectory 'release.sig'),$signature)
if ($Bundle) {
    $project = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
    $bundleRoot = Join-Path $project 'bundled'
    New-Item -ItemType Directory -Force -Path $bundleRoot | Out-Null
    Copy-Item -Path (Join-Path $OutputDirectory '*') -Destination $bundleRoot -Force
    $portable = Join-Path $OutputDirectory 'portable'
    New-Item -ItemType Directory -Force -Path $portable | Out-Null
    Copy-Item -LiteralPath (Join-Path $project 'BatHoangLauncher.exe'),(Join-Path $project 'updater.ini'),(Join-Path $project 'VPS-Chay-khong-GPU.cmd') -Destination $portable
    foreach($doc in @('README.md','WEBVIEW2-LICENSE.txt','WEBVIEW2-NOTICE.txt')) { if(Test-Path (Join-Path $project $doc)) { Copy-Item (Join-Path $project $doc) $portable } }
    Copy-Item -LiteralPath $bundleRoot -Destination $portable -Recurse
    Compress-Archive -Path (Join-Path $portable '*') -DestinationPath (Join-Path $OutputDirectory "BatHoangManager-Setup-$Version.zip")
}
Write-Host "Signed release ready: $OutputDirectory"
