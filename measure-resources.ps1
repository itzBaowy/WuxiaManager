param([int]$Samples=30,[int]$IntervalSeconds=2,[string]$ReportPath,[int]$ExtrapolateAccounts=6,[string]$Scenario='Current scene')
$ErrorActionPreference='Stop'
$sys=Get-CimInstance Win32_ComputerSystem
$logical=[int]$sys.NumberOfLogicalProcessors
$memory=[double]$sys.TotalPhysicalMemory
$initial=@(Get-CimInstance Win32_Process)
$managers=@($initial|Where-Object Name -eq 'BatHoangManager.exe')
$managerIds=@($managers.ProcessId)
$roots=@($managers|Where-Object {$_.ParentProcessId -notin $managerIds})
if($roots.Count -ne 1){throw 'Expected exactly one running Manager root.'}
$rootId=[int]$roots[0].ProcessId
$groups=@{}
foreach($m in $managers){$card='Manager';if($m.CommandLine -match '--game-card\s+"?([^"\s]+)'){$card=$matches[1]};$groups[[int]$m.ProcessId]=$card}
$rows=[Collections.Generic.List[object]]::new()
$previous=@{}
$clock=[Diagnostics.Stopwatch]::StartNew()
$lastTime=0.0
for($sample=0;$sample -le $Samples;$sample++){
    $all=@(Get-CimInstance Win32_Process)
    $owned=@{};$owned[$rootId]='Manager'
    do{$added=$false;foreach($p in $all){$id=[int]$p.ProcessId;if(!$owned.ContainsKey($id) -and $owned.ContainsKey([int]$p.ParentProcessId)){$owned[$id]=if($groups.ContainsKey($id)){$groups[$id]}else{$owned[[int]$p.ParentProcessId]};$added=$true}}}while($added)
    $cpuTimes=@{};foreach($proc in Get-Process){if($owned.ContainsKey($proc.Id)){try{$cpuTimes[$proc.Id]=$proc.TotalProcessorTime.TotalSeconds}catch{}}}
    $time=$clock.Elapsed.TotalSeconds;$elapsed=$time-$lastTime
    $perf=@{};foreach($p in Get-CimInstance Win32_PerfFormattedData_PerfProc_Process){$perf[[int]$p.IDProcess]=$p}
    $cpuSeconds=0.0;$workingSet=0.0;$privateWorkingSet=0.0;$commit=0.0;$current=@{};$groupStats=@{}
    foreach($p in $all){
        $id=[int]$p.ProcessId;if(!$owned.ContainsKey($id)){continue}
        $key="$id/$($p.CreationDate.Ticks)";if(!$cpuTimes.ContainsKey($id)){continue};$total=[double]$cpuTimes[$id]
        $current[$key]=$total;$delta=0.0;if($previous.ContainsKey($key)){$delta=[Math]::Max([double]0,[double]($total-$previous[$key]));$cpuSeconds+=$delta}
        $ws=[double]$p.WorkingSetSize;$privateWs=0.0;$privateBytes=0.0
        if($perf.ContainsKey($id)){$privateWs=[double]$perf[$id].WorkingSetPrivate;$privateBytes=[double]$perf[$id].PrivateBytes}
        $workingSet+=$ws;$privateWorkingSet+=$privateWs;$commit+=$privateBytes
        $name=$owned[$id];if(!$groupStats.ContainsKey($name)){$groupStats[$name]=@{cpuSeconds=0.0;privateWorkingSetGiB=0.0;privateCommitGiB=0.0;processes=0}}
        $groupStats[$name].cpuSeconds+=$delta;$groupStats[$name].privateWorkingSetGiB+=$privateWs/1GB;$groupStats[$name].privateCommitGiB+=$privateBytes/1GB;$groupStats[$name].processes++
    }
    if($sample -gt 0){
        $os=Get-CimInstance Win32_OperatingSystem
        $rows.Add([ordered]@{sample=$sample;elapsedSeconds=$time;intervalSeconds=$elapsed;appCpuHostPercent=100*$cpuSeconds/$elapsed/$logical;appLogicalCpuEquivalent=$cpuSeconds/$elapsed;appPrivateWorkingSetGiB=$privateWorkingSet/1GB;appPrivateWorkingSetPercentPhysical=100*$privateWorkingSet/$memory;appPrivateCommitGiB=$commit/1GB;appSummedWorkingSetGiB=$workingSet/1GB;processes=$current.Count;systemAvailableRamGiB=[double]$os.FreePhysicalMemory*1KB/1GB;groups=$groupStats})
    }
    $previous=$current;$lastTime=$time
    if($sample -lt $Samples){Start-Sleep -Seconds $IntervalSeconds}
}
$cpu=Get-CimInstance Win32_Processor
function SummarizeValues($values){
    $sorted=@($values|Sort-Object)
    if(!$sorted.Count){return $null}
    [ordered]@{average=($sorted|Measure-Object -Average).Average;peak=$sorted[-1];p95=$sorted[[Math]::Max(0,[Math]::Ceiling($sorted.Count*.95)-1)]}
}
$accountCount=($groups.Values|Where-Object {$_ -ne 'Manager'}|Measure-Object).Count
$projection=[Collections.Generic.List[object]]::new()
if($accountCount -gt 0 -and $ExtrapolateAccounts -gt 0){
    foreach($row in $rows){
        $manager=$row.groups['Manager'];$factor=[double]$ExtrapolateAccounts/$accountCount
        $managerCpu=[double]$manager.cpuSeconds/$row.intervalSeconds
        $managerRam=[double]$manager.privateWorkingSetGiB;$managerCommit=[double]$manager.privateCommitGiB
        $cpuEstimate=$managerCpu+$factor*($row.appLogicalCpuEquivalent-$managerCpu)
        $projection.Add([ordered]@{cpuHostPercent=100*$cpuEstimate/$logical;logicalCpuEquivalent=$cpuEstimate;
            privateResidentGiB=$managerRam+$factor*($row.appPrivateWorkingSetGiB-$managerRam);
            privateCommitGiB=$managerCommit+$factor*($row.appPrivateCommitGiB-$managerCommit)})
    }
}
$summary=[ordered]@{cpuHostPercent=(SummarizeValues $rows.appCpuHostPercent);logicalCpuEquivalent=(SummarizeValues $rows.appLogicalCpuEquivalent);
    privateResidentGiB=(SummarizeValues $rows.appPrivateWorkingSetGiB);privateCommitGiB=(SummarizeValues $rows.appPrivateCommitGiB)}
$estimate=[ordered]@{estimatedOnly=$true;accounts=$ExtrapolateAccounts;measuredAccounts=$accountCount;
    assumption='Keep one Manager; scale measured account processes by target/measured account count. Same scene and per-account consumption assumed; no VPS or boss-load verification.';
    cpuHostPercent=(SummarizeValues $projection.cpuHostPercent);logicalCpuEquivalent=(SummarizeValues $projection.logicalCpuEquivalent);
    privateResidentGiB=(SummarizeValues $projection.privateResidentGiB);privateCommitGiB=(SummarizeValues $projection.privateCommitGiB)}
$result=[ordered]@{measuredAtUtc=[DateTime]::UtcNow.ToString('o');scenario=$Scenario;managerRootPid=$rootId;managerExe=$roots[0].ExecutablePath;accountCount=$accountCount;cpu=@($cpu|Select-Object Name,NumberOfCores,NumberOfLogicalProcessors);logicalProcessors=$logical;physicalMemoryGiB=$memory/1GB;durationSeconds=$clock.Elapsed.TotalSeconds;sampleCount=$rows.Count;notes=@('CPU host percent is normalized to all logical processors; logical CPU equivalent is aggregate CPU seconds per wall second.','Private working set excludes shared pages and is resident RAM; private commit may include paged-out memory. Summed working sets double-count shared pages.','New/terminated processes between snapshots may slightly undercount CPU; no game interaction or setting changes.','Peak means highest sampled interval, not an instantaneous peak; boss peak is unverified unless actually observed.');summary=$summary;extrapolation=$estimate;samples=$rows}
$result|ConvertTo-Json -Depth 8|Set-Content -LiteralPath $ReportPath -Encoding utf8
[ordered]@{report=$ReportPath;accounts=$result.accountCount;durationSeconds=$result.durationSeconds;measured=$summary;estimated=$estimate}|ConvertTo-Json -Depth 6
