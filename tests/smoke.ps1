$ErrorActionPreference = 'Stop'
$profileRoot = Join-Path $env:TEMP ("VoltPerch-" + [guid]::NewGuid())
New-Item -ItemType Directory -Path $profileRoot | Out-Null
$env:APPDATA = $profileRoot
$env:LOCALAPPDATA = $profileRoot
function Assert-NoSocket([int] $ProcessId) {
    $tcp = Get-NetTCPConnection -ErrorAction Stop | Where-Object OwningProcess -EQ $ProcessId
    $udp = Get-NetUDPEndpoint -ErrorAction Stop | Where-Object OwningProcess -EQ $ProcessId
    if ($tcp -or $udp) { throw 'Socket observed during smoke test' }
}
# Load the networking cmdlets before the short UI exercise.
Assert-NoSocket -ProcessId ([int]::MaxValue)
$ui = Start-Process .\build\test_ui.exe -NoNewWindow -PassThru
$uiSamples = 0
while (!$ui.HasExited -and $uiSamples -lt 12) {
    Assert-NoSocket -ProcessId $ui.Id
    ++$uiSamples
    Start-Sleep -Milliseconds 130
}
Write-Host "UI exercise TCP/UDP samples $uiSamples"
if (!$uiSamples -or !$ui.WaitForExit(20000) -or $ui.ExitCode -ne 0) { throw "UI exercise failed ($($ui.ExitCode))" }
$cli = & .\build\voltperch-cli.exe --json | ConvertFrom-Json
if ($LASTEXITCODE -or $null -eq $cli.count -or $cli.count -ne @($cli.devices).Count) { throw 'CLI snapshot failed' }
$p = Start-Process .\build\VoltPerch.exe -ArgumentList '--silent --smoke 24000' -WindowStyle Hidden -PassThru
Assert-NoSocket -ProcessId $p.Id
Start-Sleep -Seconds 5
$p.Refresh()
if ($p.HasExited) { throw 'Premature exit' }
$timer = [Diagnostics.Stopwatch]::StartNew()
$cpu = $p.TotalProcessorTime
$samples = @()
for ($i = 0; $i -lt 6; ++$i) {
    Start-Sleep -Milliseconds 1200
    $p.Refresh()
    if ($p.HasExited) { throw 'Exited during idle sampling' }
    $samples += $p.PrivateMemorySize64
    Assert-NoSocket -ProcessId $p.Id
}
$p.Refresh()
$percent = ($p.TotalProcessorTime - $cpu).TotalSeconds * 100 / $timer.Elapsed.TotalSeconds / [Environment]::ProcessorCount
$ws = Get-CimInstance Win32_PerfFormattedData_PerfProc_Process -Filter "IDProcess=$($p.Id)"
Write-Host "Idle CPU $percent percent, private working set $($ws.WorkingSetPrivate), mean private commit $(($samples | Measure-Object -Average).Average)"
if (!$p.WaitForExit(30000) -or $p.ExitCode -ne 0) { throw 'GUI did not exit cleanly' }
Write-Host 'GUI smoke passed. Startup and six idle socket snapshots passed.'
