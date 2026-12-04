param([Parameter(Mandatory)][ValidatePattern('^(0|[1-9][0-9]{0,3})\.(0|[1-9][0-9]{0,3})\.(0|[1-9][0-9]{0,3})$')][string]$Version)
$ErrorActionPreference = 'Stop'
$project = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$versionPath = Join-Path $project 'VERSION'
$old = [IO.File]::ReadAllText($versionPath).Trim()
if ($old -notmatch '^\d+\.\d+\.\d+$') { throw 'Invalid current VERSION.' }
$files = @(Get-ChildItem -LiteralPath (Join-Path $project 'src') -File | Where-Object { $_.Extension -in '.cpp','.inc','.h','.manifest' })
$files += Get-Item -LiteralPath (Join-Path $project 'package.json'),(Join-Path $project 'package-lock.json')
foreach($file in $files) {
    $text = [IO.File]::ReadAllText($file.FullName)
    # Version appears only in application metadata/reports, not game build identifiers.
    $text = $text.Replace($old,$Version)
    [IO.File]::WriteAllText($file.FullName,$text,[Text.UTF8Encoding]::new($false))
}
[IO.File]::WriteAllText($versionPath,"$Version`n",[Text.UTF8Encoding]::new($false))
Write-Host "Version: $Version"
