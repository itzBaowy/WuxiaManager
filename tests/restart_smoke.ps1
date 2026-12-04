param(
    [Parameter(Mandatory)][string]$Workspace,
    [string]$PrivateKeyPath=(Join-Path $env:LOCALAPPDATA 'BatHoangManagerPublisher\release-key.xml')
)
$ErrorActionPreference='Stop'
$project=[IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$Workspace=[IO.Path]::GetFullPath($Workspace)
if(Test-Path -LiteralPath $Workspace){throw 'Use a new restart smoke workspace.'}
New-Item -ItemType Directory -Force -Path $Workspace | Out-Null
$results=@()
foreach($scenario in @('success','rollback')){
    $case=Join-Path $Workspace $scenario
    $package=Join-Path $case 'package';$cache=Join-Path $case 'cache';$data=Join-Path $case 'data';$report=Join-Path $case 'result.json'
    $version=if($scenario -eq 'success'){'1.11.2'}else{'1.11.3'}
    $exe=if($scenario -eq 'success'){Join-Path $project 'bin\BatHoangManager.exe'}else{Join-Path $project 'bin\UpdaterFixture.exe'}
    & (Join-Path $project 'tools\New-UpdateRelease.ps1') -Version $version -PrivateKeyPath $PrivateKeyPath -Executable $exe -OutputDirectory $package
    $oldCrash=$env:BHL_FIXTURE_CRASH_VERSION
    try{
        if($scenario -eq 'rollback'){$env:BHL_FIXTURE_CRASH_VERSION='1.11.3'}
        $flags=@('--data-dir',('"'+$data+'"'),'--restart-smoke',('"'+$report+'"'),'--restart-package',('"'+$package+'"'),'--restart-test-cache',('"'+$cache+'"'),'--eco-mode','3','--software-rendering')
        $original=Start-Process -FilePath (Join-Path $project 'bin\BatHoangManager.exe') -ArgumentList $flags -WindowStyle Hidden -PassThru
        $until=[DateTime]::UtcNow.AddSeconds(60)
        while(!(Test-Path -LiteralPath $report) -and [DateTime]::UtcNow -lt $until){Start-Sleep -Milliseconds 200}
        if(!(Test-Path -LiteralPath $report)){throw "Restart smoke timed out: $scenario"}
        $r=Get-Content -LiteralPath $report -Raw | ConvertFrom-Json
        if(!$r.passed -or $r.restoredCards -ne 2 -or !$r.settingsPreserved -or !$r.newProcesses -or !$r.muted){throw "Restart smoke failed: $scenario"}
        if(!$original.WaitForExit(5000)){throw 'Original Manager stayed open.'}
        $handoffFile=Join-Path $cache 'restart-result.json'
        $until=[DateTime]::UtcNow.AddSeconds(5)
        while(!(Test-Path -LiteralPath $handoffFile) -and [DateTime]::UtcNow -lt $until){Start-Sleep -Milliseconds 100}
        $h=Get-Content -LiteralPath $handoffFile -Raw | ConvertFrom-Json
        $expected=if($scenario -eq 'success'){'updated'}else{'rollback'}
        if($h.outcome -ne $expected -or $h.waitedForGames -ne 2){throw 'Restart helper result mismatch.'}
        if($scenario -eq 'rollback' -and (Get-Content -LiteralPath (Join-Path $cache 'blocked.txt')) -ne '1.11.3'){throw 'Failed release not quarantined.'}
        $results+=@{scenario=$scenario;passed=$true;ui=$r;helper=$h}
    }finally{$env:BHL_FIXTURE_CRASH_VERSION=$oldCrash}
}
@{passed=$true;scope='Two synthetic local WebViews; no real game/login';results=$results}|ConvertTo-Json -Depth 8|Set-Content -LiteralPath (Join-Path $Workspace 'result.json') -Encoding utf8
Write-Host 'Restart smoke: success and rollback passed, two cards/settings restored.'
