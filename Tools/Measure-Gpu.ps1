# Supplemental, capped GPU counters for a locally built Win64 Development sample.
# Pass the game binary, not the bootstrap executable in the archive root.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Game,
    [Parameter(Mandatory)][string]$UserRoot
)

$ErrorActionPreference = 'Stop'
$gamePath = (Resolve-Path -LiteralPath $Game).Path
if ($gamePath -notmatch '[\\/]WorldMemoLab[\\/]Binaries[\\/]Win64[\\/]WorldMemoLab\.exe$') {
    throw "Select the sample's inner Development executable"
}
if (-not (Get-Command Get-Counter -ErrorAction SilentlyContinue)) { throw 'Get-Counter is unavailable' }
$parentPath = (Resolve-Path -LiteralPath $UserRoot).Path
$drive = [System.IO.DriveInfo]::new([System.IO.Path]::GetPathRoot($parentPath))
if ($drive.AvailableFreeSpace -lt $drive.TotalSize * 0.1 + 1GB) { throw 'Insufficient free space' }
$runId = [guid]::NewGuid().ToString('N')
$local = Join-Path $parentPath "WorldMemoGpu-$runId"
$null = New-Item -Path $local -ItemType Directory
$argsGame = @(
    '-unattended', '-nop4', '-nosound', '-NoLiveCoding', '-nosplash', '-NoAnalytics',
    '-NoSteam', '-NoEOS', '-NoCrashDialog', '-NoLogWindow', '-NoScreenMessages',
    '-RenderOffscreen', '-dx11', '-windowed', '-ResX=1280', '-ResY=720', '-ForceRes', '-NoVSync',
    '-WorldMemoLab=gpu', "-WorldMemoRun=$runId", ('"-UserDir=' + $local + '"'), '"-ExecCmds=t.MaxFPS 60"'
)
$proc = Start-Process -FilePath $gamePath -ArgumentList $argsGame -WorkingDirectory (Split-Path -Parent $gamePath) -PassThru -WindowStyle Hidden
$readings = [System.Collections.Generic.List[object]]::new()
try {
    $prefix = '\(pid_' + $proc.Id + '_'
    $deadline = [datetime]::UtcNow.AddSeconds(35)
    do {
        if ($proc.WaitForExit(750)) { throw 'Sample exited before counter discovery' }
        $engines = @((Get-Counter -ListSet 'GPU Engine').PathsWithInstances |
            Where-Object { $_ -match $prefix -and $_ -match 'engtype_3D\)\\Utilization Percentage$' })
        $memory = @((Get-Counter -ListSet 'GPU Process Memory').PathsWithInstances |
            Where-Object { $_ -match $prefix -and $_ -match '\)\\Dedicated Usage$' })
    } until (($engines.Count -gt 0 -and $memory.Count -gt 0) -or [datetime]::UtcNow -gt $deadline)
    if (!$engines.Count -or !$memory.Count) { throw 'Local GPU counter names or instances unavailable' }

    # These exact paths include only this process. Do not store machine or instance names.
    $last = 0L
    # A process can vanish between two polls. If every requested counter is then
    # invalid, Get-Counter stops emitting objects and we cannot see HasExited.
    # A clock counter keeps samples flowing. No clock value enters the results.
    $pollPaths = $engines + $memory + @('\System\System Up Time')
    do {
        Get-Counter -Counter $pollPaths -SampleInterval 1 -MaxSamples 350 -ErrorAction SilentlyContinue |
            ForEach-Object {
                if ($proc.HasExited) { break }
                $now = $_.Timestamp.ToUniversalTime().Ticks
                if ([math]::Abs($now - [datetime]::UtcNow.Ticks) -gt 5e7) { throw 'Clock mismatch' }
                $good = @($_.CounterSamples | Where-Object { $_.Status -in 0,1 })
                $usage = @($good | Where-Object { $_.Path -match '\\utilization percentage$' })
                $bytes = @($good | Where-Object { $_.Path -match '\\dedicated usage$' })
                if ($last -gt 0 -and $usage.Count -eq $engines.Count -and $bytes.Count -eq $memory.Count) {
                    $busy = ($usage | Measure-Object CookedValue -Maximum).Maximum
                    $mib = ($bytes | Measure-Object CookedValue -Sum).Sum / 1MB
                    if ($busy -ge 0 -and $busy -le 100 -and $mib -gt 0 -and ($now-$last) -gt 0 -and ($now-$last) -lt 2e7) {
                        $readings.Add([pscustomobject]@{ Start=$last; End=$now; Busy=$busy; MiB=$mib })
                    }
                }
                $last = $now
            }
    } while ($false)
} finally {
    $proc.WaitForExit()
}
if ($proc.ExitCode -ne 0) { throw 'Game exit failed' }
$dir = Join-Path $local "Saved\Automation\Lab\$runId\gpu"
$report = Get-Content -LiteralPath (Join-Path $dir 'result.txt') -Encoding UTF8
if ('PASS benchmark' -notin $report -or 'PASS sample windows' -notin $report -or ($report -match '^FAIL ')) {
    throw 'Incomplete GPU benchmark'
}
$frames = @(Import-Csv -LiteralPath (Join-Path $dir 'timings.csv'))
$windows = @(Import-Csv -LiteralPath (Join-Path $dir 'windows.csv'))
if ($windows.Count -ne 9 -or $frames.Count -ne 9) { throw 'Missing benchmark phases' }

$invariant = [cultureinfo]::InvariantCulture
$index = 0
$rows = foreach ($n in 100,1000,10000) {
    foreach ($phase in 'idle','notebook','markers') {
        $span = $windows[$index]
        $frame = $frames[$index]
        $index++
        if ($span.count -ne "$n" -or $span.phase -ne $phase -or $frame.count -ne "$n" -or $frame.phase -ne $phase -or $frame.frames -ne '600') {
            throw 'Unexpected benchmark order'
        }
        # Exclude samples crossing phase boundaries, with 100 ms extra margin per end.
        $values = @($readings | Where-Object { $_.Start -ge [long]$span.start_ticks + 1000000L -and $_.End -le [long]$span.end_ticks - 1000000L })
        if ($values.Count -lt 5) { throw "Too few complete intervals for $n $phase" }
        [pscustomobject]@{
            count = $n
            phase = $phase
            intervals = $values.Count
            gpu_3d_percent = ($values | Measure-Object Busy -Average).Average.ToString('F3',$invariant)
            dedicated_mib = ($values | Measure-Object MiB -Average).Average.ToString('F3',$invariant)
            frame_mean_ms = $frame.frame_mean_ms
        }
    }
}
$out = Join-Path $dir 'gpu.csv'
$options = @{}
if ($PSVersionTable.PSVersion.Major -lt 6) { $options.NoTypeInformation = $true }
$rows | Export-Csv -LiteralPath $out @options -Encoding Ascii -NoClobber
$rows | Format-Table
Write-Output $out
