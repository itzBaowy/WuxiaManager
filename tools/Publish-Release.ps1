param(
    [Parameter(Mandatory)][ValidatePattern('^(0|[1-9][0-9]{0,3})\.(0|[1-9][0-9]{0,3})\.(0|[1-9][0-9]{0,3})$')][string]$Version,
    [string]$PrivateKeyPath = (Join-Path $env:LOCALAPPDATA 'BatHoangManagerPublisher\release-key.xml'),
    [ValidatePattern('^[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+$')][string]$Repository = 'itzBaowy/WuxiaManager',
    [string]$WebView2Sdk,
    [string]$ReleaseDirectory,
    [switch]$Prepared
)
$ErrorActionPreference = 'Stop'
$project = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
if (!$ReleaseDirectory) { $ReleaseDirectory = Join-Path $project "dist\$Version" }
$ReleaseDirectory = [IO.Path]::GetFullPath($ReleaseDirectory)
if (!$Prepared) {
    & (Join-Path $PSScriptRoot 'Set-Version.ps1') -Version $Version
    Push-Location $project
    try {
        & npm ci --no-audit --no-fund
        if ($LASTEXITCODE -ne 0) { throw 'npm ci failed.' }
        & npm test
        if ($LASTEXITCODE -ne 0) { throw 'JavaScript tests failed.' }
    } finally { Pop-Location }
    $buildArgs = @{RunTests=$true}
    if ($WebView2Sdk) { $buildArgs.WebView2Sdk = $WebView2Sdk }
    & (Join-Path $project 'build.ps1') @buildArgs
    & (Join-Path $PSScriptRoot 'New-UpdateRelease.ps1') -Version $Version -PrivateKeyPath $PrivateKeyPath -Repository $Repository -OutputDirectory $ReleaseDirectory -Bundle
}
$names = @('BatHoangManager.exe','release.manifest','release.sig',"BatHoangManager-Setup-$Version.zip")
foreach($name in $names) { if (!(Test-Path -LiteralPath (Join-Path $ReleaseDirectory $name))) { throw "Missing release asset: $name" } }
& (Join-Path $project 'bin\UpdaterTests.exe') verify $ReleaseDirectory (Join-Path $project 'src\launcher-public-key.blob')
if ($LASTEXITCODE -ne 0) { throw 'Release verification failed. Nothing published.' }
# Token stays in memory; never place it in a command line, URL, log, repository or VPS.
$token = $env:GH_TOKEN
if (!$token) {
    $oldPrompt = $env:GIT_TERMINAL_PROMPT
    $oldInteractive = $env:GCM_INTERACTIVE
    try {
        $env:GIT_TERMINAL_PROMPT = '0'; $env:GCM_INTERACTIVE = 'Never'
        $credential = "protocol=https`nhost=github.com`n`n" | git credential fill 2>$null
        if ($LASTEXITCODE -eq 0) {
            foreach($line in $credential) { if ($line.StartsWith('password=')) { $token = $line.Substring(9) } }
        }
    } finally { $env:GIT_TERMINAL_PROMPT = $oldPrompt; $env:GCM_INTERACTIVE = $oldInteractive; $credential = $null }
}
if (!$token) { throw 'Sign into Git Credential Manager for github.com, or set GH_TOKEN locally with Contents:write for this repository. Never put a token in chat.' }
$headers = @{Authorization="Bearer $token"; Accept='application/vnd.github+json'; 'X-GitHub-Api-Version'='2022-11-28'; 'User-Agent'='BatHoangManager-Publisher'}
$api = "https://api.github.com/repos/$Repository/releases"
try {
    $existing = @(Invoke-RestMethod -Uri $api -Headers $headers -Method Get)
    if (@($existing | Where-Object tag_name -eq "v$Version").Count) { throw 'This release/tag already exists. Use a new version; published update assets are immutable.' }
    $body = @{
        tag_name="v$Version"; target_commitish='main'; name="Bát Hoang Manager $Version"; draft=$true; prerelease=$false
        body="Tải BatHoangManager-Setup-$Version.zip, giải nén và chạy BatHoangLauncher.exe. VPS không GPU: chạy VPS-Chay-khong-GPU.cmd. Các lần mở sau launcher tự kiểm tra cập nhật. Dữ liệu tài khoản vẫn ở LocalAppData."
    } | ConvertTo-Json
    $release = Invoke-RestMethod -Uri $api -Headers $headers -Method Post -Body ([Text.Encoding]::UTF8.GetBytes($body)) -ContentType 'application/json'
    foreach($name in $names) {
        $url = $release.upload_url.Split('{')[0] + '?name=' + [Uri]::EscapeDataString($name)
        $uploaded = Invoke-RestMethod -Uri $url -Headers $headers -Method Post -InFile (Join-Path $ReleaseDirectory $name) -ContentType 'application/octet-stream'
        if ($uploaded.state -ne 'uploaded' -or $uploaded.size -ne (Get-Item (Join-Path $ReleaseDirectory $name)).Length) { throw "Asset upload verification failed: $name" }
        Write-Host "Uploaded: $name"
    }
    # Publish only after all assets are uploaded. Startup clients cannot see a partial draft.
    $published = Invoke-RestMethod -Uri "$api/$($release.id)" -Headers $headers -Method Patch -Body '{"draft":false,"make_latest":"true"}' -ContentType 'application/json'
    Write-Host "Published: $($published.html_url)"
} finally { $token = $null; $headers = $null }
