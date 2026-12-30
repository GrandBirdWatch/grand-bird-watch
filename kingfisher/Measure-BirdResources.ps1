# Read-only sampling of one VODKA or native LMB process. Send output to Export-Csv in the
# workspace if needed. Never launch anything or change the runner.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$Runner,
    [ValidateRange(1, 7200)][int]$Samples = 120,
    [ValidateRange(1, 60)][int]$IntervalSeconds = 5
)
$ErrorActionPreference = 'Stop'
$directory = (Resolve-Path -LiteralPath $Runner).ProviderPath
$targets = @('vodka.exe','larp.exe' | ForEach-Object { Join-Path $directory $_ } |
    Where-Object { Test-Path -LiteralPath $_ -PathType Leaf })
if ($targets.Count -ne 1) { throw 'Select one VODKA or LMB runner directory.' }
$target = $targets[0]
$running = @(Get-Process -Name ([IO.Path]::GetFileNameWithoutExtension($target)) -ErrorAction SilentlyContinue |
    Where-Object { $_.Path -eq $target })
if ($running.Count -ne 1) { throw "Expected one live process for $target." }
$session = $running[0]
$processId = $session.Id
$log = Get-Item -LiteralPath (Join-Path $directory 'vise.log')
if ($log.LastWriteTimeUtc -lt $session.StartTime.ToUniversalTime()) { throw 'Stale VISE log.' }
$stream = [IO.File]::Open($log.FullName, 'Open', 'Read', [IO.FileShare]::ReadWrite -bor [IO.FileShare]::Delete)
try {
    # Record only new events to avoid repeating an old cleanup for every sample.
    $stream.Position = $stream.Length
    $reader = [IO.StreamReader]::new($stream, [Text.Encoding]::UTF8)
    $partial = ''
    $generation = 0
    for ($index = 0; $index -lt $Samples; $index++) {
        if ($index) { Start-Sleep -Seconds $IntervalSeconds }
        if ($session.HasExited) { break }
        $memory = @(Get-CimInstance -ClassName Win32_PerfFormattedData_GPUPerformanceCounters_GPUProcessMemory |
            Where-Object { $_.Name -like "pid_${processId}_luid_*" })
        if ($session.HasExited) { break }
        if (!$memory.Count) { throw "No WDDM counters for $target." }
        $lines = ($partial + $reader.ReadToEnd()) -split "\n"
        $partial = $lines[-1]
        $latest = $null
        for ($i = 0; $i -lt $lines.Length - 1; $i++) {
            if ($lines[$i] -match "Kingfisher: resources pid=$processId (preview=\d+ .+pendingProps=\d+)") {
                $latest = $Matches[1]
                $generation++
            }
        }
        [pscustomobject]@{
            Timestamp = [DateTimeOffset]::Now.ToString('o')
            ProcessId = $processId
            DedicatedMiB = [math]::Round(($memory | Measure-Object DedicatedUsage -Sum).Sum / 1MB, 2)
            SharedMiB = [math]::Round(($memory | Measure-Object SharedUsage -Sum).Sum / 1MB, 2)
            ReportsSeen = $generation
            LatestNewReport = $latest
        }
    }
} finally {
    if ($reader) { $reader.Dispose() }
    $stream.Dispose()
}
