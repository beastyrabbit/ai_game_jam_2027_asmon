# Automated dedicated-server loadtest harness for Order 5.
# Builds standalone OutpostServer and Outpost client (Win64 Development), runs the matrix of
# bots (10, 50, 100, 150) x awake enemies (200, 300) x layouts (distributed, clustered),
# parses raw OUTPOST_LOAD_STAT lines from the server log and writes unedited numbers to
# _bmad-output/technik/lasttest.md.
#
# Usage:
#   loadtest.ps1 -Engine C:\UE\UE_5.9 [-Room range|graybox] [-Label baseline|mass_characters]
#                [-BotCounts 10,50,100,150] [-EnemyCounts 200,300] [-Layouts distributed,clustered]
#                [-WarmupSeconds 15] [-MeasureSeconds 45] [-SkipBuild]
param(
    [string]$Engine = 'C:\UE\UE_5.9',
    [ValidateSet('range', 'graybox')]
    [string]$Room = 'range',
    [string]$Label = 'baseline',
    [int[]]$BotCounts = @(10, 50, 100, 150),
    [int[]]$EnemyCounts = @(200, 300),
    [string[]]$Layouts = @('distributed', 'clustered'),
    [int]$WarmupSeconds = 15,
    [int]$MeasureSeconds = 45,
    [int]$Port = 7777,
    [int]$BotsPerBatch = 5,
    [switch]$SkipBuild,
    [string]$Report = ''
)

$ErrorActionPreference = 'Stop'
try { (Get-Process -Id $PID).PriorityClass = 'BelowNormal' } catch {}

$scriptDir = $PSScriptRoot
$project = (Resolve-Path (Join-Path $scriptDir '..\Outpost.uproject')).Path
$projectDir = Split-Path $project -Parent
$repoRoot = Split-Path $projectDir -Parent
$loadRoot = Join-Path $projectDir 'Build\Loadtest'
$logDir = Join-Path $loadRoot 'Logs'
$reportPath = if ([string]::IsNullOrWhiteSpace($Report)) { Join-Path $repoRoot '_bmad-output\technik\lasttest.md' } else { $Report }
$runUat = Join-Path $Engine 'Engine\Build\BatchFiles\RunUAT.bat'

if (-not (Test-Path $runUat)) {
    throw "RunUAT.bat not found under Engine path: $runUat"
}

New-Item -ItemType Directory -Path $logDir -Force | Out-Null

if (-not $SkipBuild) {
    Write-Host '=== Building and staging standalone OutpostServer + Outpost client (Win64 Development) ==='
    $uat = @(
        'BuildCookRun',
        "-project=$project",
        '-noP4',
        '-utf8output',
        '-unattended',
        '-platform=Win64',
        '-clientconfig=Development',
        '-server',
        '-serverplatform=Win64',
        '-serverconfig=Development',
        '-build',
        '-cook',
        '-stage',
        '-pak',
        '-iostore',
        '-ubtargs=-MaxParallelActions=14',
        '-archive',
        "-archivedirectory=$loadRoot"
    )
    & $runUat @uat
    if ($LASTEXITCODE -ne 0) {
        throw "Standalone server/client build failed with exit code $LASTEXITCODE"
    }
}

function Resolve-DirectBinary {
    param([string]$Root, [string[]]$RelativeCandidates)
    foreach ($rel in $RelativeCandidates) {
        $candidate = Join-Path $Root $rel
        if (Test-Path -LiteralPath $candidate -PathType Leaf) {
            return (Resolve-Path -LiteralPath $candidate).Path
        }
    }
    return $null
}

# Start the real Win64 binaries under Outpost\Binaries\Win64 directly (never the root stub launcher),
# so tracked Process handles own the actual server/client processes and clean termination never leaves stragglers.
$serverExe = Resolve-DirectBinary -Root (Join-Path $loadRoot 'WindowsServer') -RelativeCandidates @(
    'Outpost\Binaries\Win64\OutpostServer.exe',
    'Outpost\Binaries\Win64\OutpostServer-Win64-Development.exe'
)
$clientExe = Resolve-DirectBinary -Root (Join-Path $loadRoot 'Windows') -RelativeCandidates @(
    'Outpost\Binaries\Win64\Outpost.exe',
    'Outpost\Binaries\Win64\Outpost-Win64-Development.exe'
)
if (-not $serverExe) { throw "Dedicated server Win64 binary not found under $loadRoot\WindowsServer\Outpost\Binaries\Win64" }
if (-not $clientExe) { throw "Client Win64 binary not found under $loadRoot\Windows\Outpost\Binaries\Win64" }

Write-Host "Server: $serverExe"
Write-Host "Client: $clientExe"

function Stop-OwnedProcesses {
    param([System.Diagnostics.Process[]]$Procs)
    $ownedIds = @()
    foreach ($p in $Procs) {
        if ($null -eq $p) { continue }
        $ownedIds += $p.Id
        try {
            if (-not $p.HasExited) {
                $p.Kill()
                $p.WaitForExit(5000) | Out-Null
            }
        } catch {
            # Process already exited.
        }
    }
    # Verify only our own launched PIDs exited cleanly; never touch unrelated processes on the machine.
    foreach ($id in $ownedIds) {
        $still = Get-Process -Id $id -ErrorAction SilentlyContinue
        if ($null -ne $still) {
            try { Stop-Process -Id $id -Force -ErrorAction SilentlyContinue } catch {}
        }
    }
}

function Parse-LoadStats {
    param([string]$LogPath)
    $samples = @()
    $tickBuckets = @()
    $currentTicks = [System.Collections.Generic.List[double]]::new()
    if (-not (Test-Path $LogPath)) {
        return [PSCustomObject]@{ Samples = $samples; TickBuckets = $tickBuckets }
    }
    $statRegex = 'OUTPOST_LOAD_STAT players=(\d+) peak=(\d+) conns=(\d+) disconnects=(\d+) alive=(\d+) awake=(\d+) tick_avg_ms=([0-9.]+) tick_p99_ms=([0-9.]+) tick_max_ms=([0-9.]+) out_kbits=([0-9.]+) in_kbits=([0-9.]+) mem_mb=([0-9.]+) ping_avg_ms=([0-9.]+)'
    $tickRegex = 'OUTPOST_LOAD_TICK_MS\s+([0-9.\s]+)$'
    foreach ($line in (Get-Content -Path $LogPath -ErrorAction SilentlyContinue)) {
        if ($line -match $tickRegex) {
            foreach ($tok in ($Matches[1].Trim() -split '\s+')) {
                if ($tok -match '^[0-9.]+$') {
                    $currentTicks.Add([double]$tok)
                }
            }
        } elseif ($line -match $statRegex) {
            $samples += [PSCustomObject]@{
                Players     = [int]$Matches[1]
                PeakPlayers = [int]$Matches[2]
                Conns       = [int]$Matches[3]
                Disconnects = [int]$Matches[4]
                Alive       = [int]$Matches[5]
                Awake       = [int]$Matches[6]
                TickAvgMs   = [double]$Matches[7]
                TickP99Ms   = [double]$Matches[8]
                TickMaxMs   = [double]$Matches[9]
                OutKbits    = [double]$Matches[10]
                InKbits     = [double]$Matches[11]
                MemMB       = [double]$Matches[12]
                PingAvgMs   = [double]$Matches[13]
            }
            $tickBuckets += ,($currentTicks.ToArray())
            $currentTicks = [System.Collections.Generic.List[double]]::new()
        }
    }
    return [PSCustomObject]@{ Samples = $samples; TickBuckets = $tickBuckets }
}

$results = @()

foreach ($layout in $Layouts) {
    foreach ($enemies in $EnemyCounts) {
        foreach ($bots in $BotCounts) {
            $runId = "{0}-{1}-{2}-b{3}-e{4}" -f $Label, $Room, $layout, $bots, $enemies
            $serverLog = Join-Path $logDir ($runId + '-server.log')
            if (Test-Path $serverLog) { Remove-Item -Force $serverLog }

            Write-Host ''
            Write-Host ("=== Lauf {0}: {1} Bots, {2} Gegner, Raum={3}, Verteilung={4} ===" -f $Label, $bots, $enemies, $Room, $layout)

            $maxPlayersArg = [Math]::Max(16, $bots)
            $serverArgLine = "/Engine/Maps/Entry?room=${Room}?spread=${layout}?MaxPlayers=${maxPlayersArg} -port=${Port} -MULTIHOME=127.0.0.1 -log -abslog=`"${serverLog}`" -ExecCmds=`"outpost.Enemies ${enemies}, outpost.FastSpawn 1, outpost.LoadReportSeconds 5`""

            $serverProc = Start-Process -FilePath $serverExe -ArgumentList $serverArgLine -PassThru -WindowStyle Hidden
            try { $serverProc.PriorityClass = 'BelowNormal' } catch {}
            $botProcs = @()
            $botCrashes = 0
            $serverCrashed = $false

            try {
                # Wait up to 30 s for the server to finish initializing its map.
                $ready = $false
                for ($w = 0; $w -lt 60; $w++) {
                    if ($serverProc.HasExited) {
                        $serverCrashed = $true
                        break
                    }
                    if (Test-Path $serverLog) {
                        $content = Get-Content -Raw -Path $serverLog -ErrorAction SilentlyContinue
                        if ($content -and ($content -match 'BringUpWorld' -or $content -match 'outpost:' -or $content -match 'NetMode')) {
                            $ready = $true
                            break
                        }
                    }
                    Start-Sleep -Milliseconds 500
                }
                if ($serverCrashed) {
                    Write-Warning "Server exited prematurely before bots connected ($runId)."
                } elseif (-not $ready) {
                    Write-Warning "Server readiness marker not seen after 30 s; proceeding anyway ($runId)."
                }

                # Launch bots in staggered batches to avoid login storms.
                if (-not $serverCrashed) {
                    $botArgLine = "127.0.0.1:$Port -nullrhi -nosound -unattended -nopause -ResX=320 -ResY=240 -ExecCmds=`"outpost.Autopilot 1`""
                    for ($i = 0; $i -lt $bots; $i++) {
                        if ($serverProc.HasExited) {
                            $serverCrashed = $true
                            break
                        }
                        $bp = Start-Process -FilePath $clientExe -ArgumentList $botArgLine -PassThru -WindowStyle Hidden
                        try { $bp.PriorityClass = 'BelowNormal' } catch {}
                        $botProcs += $bp
                        if ((($i + 1) % $BotsPerBatch) -eq 0) {
                            Start-Sleep -Milliseconds 500
                        }
                    }
                }

                $totalWait = $WarmupSeconds + $MeasureSeconds
                for ($s = 0; $s -lt $totalWait; $s++) {
                    if ($serverProc.HasExited) {
                        $serverCrashed = $true
                        break
                    }
                    Start-Sleep -Seconds 1
                }

                foreach ($bp in $botProcs) {
                    if ($bp.HasExited) { $botCrashes++ }
                }
            } finally {
                $owned = @()
                $owned += $botProcs
                if ($null -ne $serverProc) { $owned += $serverProc }
                Stop-OwnedProcesses -Procs $owned
                Start-Sleep -Seconds 2
            }

            $parsed = Parse-LoadStats -LogPath $serverLog
            $allSamples = $parsed.Samples
            $allTickBuckets = $parsed.TickBuckets
            # Discard warmup samples (first floor(WarmupSeconds/5) entries) when enough steady-state samples exist.
            $skipSamples = [Math]::Floor($WarmupSeconds / 5)
            $hasSteadyWindow = $allSamples.Count -gt $skipSamples
            $measureSamples = if ($hasSteadyWindow) { $allSamples[$skipSamples..($allSamples.Count - 1)] } else { @() }
            $measureTicks = [System.Collections.Generic.List[double]]::new()
            if ($hasSteadyWindow) {
                for ($bi = $skipSamples; $bi -lt $allTickBuckets.Count; $bi++) {
                    foreach ($tval in $allTickBuckets[$bi]) { $measureTicks.Add($tval) }
                }
            }

            if ($measureSamples.Count -gt 0) {
                $avgTick = if ($measureTicks.Count -gt 0) {
                    ($measureTicks | Measure-Object -Average).Average
                } else {
                    ($measureSamples | Measure-Object -Property TickAvgMs -Average).Average
                }
                if ($measureTicks.Count -gt 0) {
                    $sortedTicks = $measureTicks.ToArray()
                    [Array]::Sort($sortedTicks)
                    $p99Idx = [Math]::Min($sortedTicks.Length - 1, [Math]::Max(0, [int][Math]::Ceiling($sortedTicks.Length * 0.99) - 1))
                    $p99Tick = $sortedTicks[$p99Idx]
                    $maxTick = $sortedTicks[$sortedTicks.Length - 1]
                } else {
                    $p99Tick = ($measureSamples | Measure-Object -Property TickP99Ms -Maximum).Maximum
                    $maxTick = ($measureSamples | Measure-Object -Property TickMaxMs -Maximum).Maximum
                }
                $avgOut = ($measureSamples | Measure-Object -Property OutKbits -Average).Average
                $avgIn = ($measureSamples | Measure-Object -Property InKbits -Average).Average
                $totKbits = $avgOut + $avgIn
                $peakMem = ($measureSamples | Measure-Object -Property MemMB -Maximum).Maximum
                $avgPing = ($measureSamples | Measure-Object -Property PingAvgMs -Average).Average
                $peakPlayers = ($measureSamples | Measure-Object -Property PeakPlayers -Maximum).Maximum
                $minPlayers = ($measureSamples | Measure-Object -Property Players -Minimum).Minimum
                $avgAwake = ($measureSamples | Measure-Object -Property Awake -Average).Average
                $minAwake = ($measureSamples | Measure-Object -Property Awake -Minimum).Minimum
                $disconnects = ($measureSamples | Measure-Object -Property Disconnects -Maximum).Maximum
            } else {
                $avgTick = -1.0; $p99Tick = -1.0; $maxTick = -1.0
                $avgOut = -1.0; $avgIn = -1.0; $totKbits = -1.0
                $peakMem = -1.0; $avgPing = -1.0; $peakPlayers = 0; $minPlayers = 0; $avgAwake = 0.0; $minAwake = 0; $disconnects = 0
            }

            $hz = if ($avgTick -gt 0.0) { 1000.0 / $avgTick } else { 0.0 }
            $reasons = @()
            if ($serverCrashed) { $reasons += 'Server-Absturz' }
            if ($measureSamples.Count -eq 0) { $reasons += 'Keine Messwerte nach Aufwaermphase' }
            if ($minPlayers -lt $bots) { $reasons += ("Nur min {0}/{1} Bots im Messfenster" -f $minPlayers, $bots) }
            if ($enemies -gt 0 -and $minAwake -lt $enemies) { $reasons += ("Nur min {0}/{1} wache Gegner im Messfenster" -f $minAwake, $enemies) }
            if ($avgTick -gt 50.0) { $reasons += ("Schrittzeit > 50 ms ({0:N1} ms)" -f $avgTick) }
            if ($totKbits -gt 150.0) { $reasons += ("Bandbreite > 150 kbit/s ({0:N1})" -f $totKbits) }
            if ($botCrashes -gt 0) { $reasons += ("{0} Bot-Abbrueche" -f $botCrashes) }
            if ($disconnects -gt 0) { $reasons += ("{0} Trennungen" -f $disconnects) }

            $status = if ($reasons.Count -eq 0) { 'OK' } else { 'VERFEHLT: ' + ($reasons -join '; ') }
            $row = [PSCustomObject]@{
                Label        = $Label
                Room         = $Room
                Layout       = $layout
                BotsTarget   = $bots
                PeakPlayers  = $peakPlayers
                EnemiesGoal  = $enemies
                AwakeAvg     = [Math]::Round($avgAwake, 1)
                TickAvgMs    = [Math]::Round($avgTick, 2)
                TickP99Ms    = [Math]::Round($p99Tick, 2)
                TickMaxMs    = [Math]::Round($maxTick, 2)
                Hz           = [Math]::Round($hz, 1)
                OutKbits     = [Math]::Round($avgOut, 1)
                InKbits      = [Math]::Round($avgIn, 1)
                TotalKbits   = [Math]::Round($totKbits, 1)
                PeakMemMB    = [Math]::Round($peakMem, 1)
                PingAvgMs    = [Math]::Round($avgPing, 1)
                Disconnects  = $disconnects
                BotCrashes   = $botCrashes
                ServerCrash  = $serverCrashed
                Samples      = $measureSamples.Count
                Status       = $status
            }
            $results += $row
            Write-Host ("  Ergebnis: {0}/{1} Bots, {2} wach, Tick avg={3:N2} ms / p99={4:N2} ms ({5:N1} Hz), Daten={6:N1} kbit/s, RAM={7:N1} MB -> {8}" -f $peakPlayers, $bots, $row.AwakeAvg, $row.TickAvgMs, $row.TickP99Ms, $row.Hz, $row.TotalKbits, $row.PeakMemMB, $status)
        }
    }
}

# Write raw JSON + append Markdown section to _bmad-output/technik/lasttest.md.
$jsonOut = Join-Path $loadRoot ("lasttest-{0}-{1}.json" -f $Label, $Room)
$results | ConvertTo-Json -Depth 4 | Set-Content -Encoding UTF8 -Path $jsonOut

$reportDir = Split-Path $reportPath -Parent
if (-not (Test-Path $reportDir)) { New-Item -ItemType Directory -Path $reportDir -Force | Out-Null }

$mdLines = @()
if (-not (Test-Path $reportPath)) {
    $mdLines += '# Server-Lasttest (Auftrag 5)'
    $mdLines += ''
    $mdLines += 'Rohdaten aus `game/tools/loadtest.ps1` (nicht geschoent). Ziel: 100 Bots bei >= 20 Schritten/s (<= 50 ms) und <= 150 kbit/s je Spieler.'
    $mdLines += ''
}
$timestamp = (Get-Date).ToUniversalTime().ToString('yyyy-MM-dd HH:mm UTC')
$mdLines += ("## Lauf `{0}` - Raum `{1}` ({2})" -f $Label, $Room, $timestamp)
$mdLines += ''
$mdLines += '| Verteilung | Bots (Ist/Soll) | Gegner wach (Soll) | Tick Mittel (ms) | Tick 99 % (ms) | Schritte/s | Daten/Spieler Out/In/Gesamt (kbit/s) | Speicher (MB) | Trennungen / Bot-Abbr. | Bewertung |'
$mdLines += '| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: | ---: | --- |'
foreach ($r in $results) {
    $mdLines += ("| `{0}` | {1}/{2} | {3:N1} ({4}) | {5:N2} | {6:N2} | {7:N1} | {8:N1} / {9:N1} / {10:N1} | {11:N1} | {12} / {13} | {14} |" -f `
        $r.Layout, $r.PeakPlayers, $r.BotsTarget, $r.AwakeAvg, $r.EnemiesGoal, `
        $r.TickAvgMs, $r.TickP99Ms, $r.Hz, $r.OutKbits, $r.InKbits, $r.TotalKbits, `
        $r.PeakMemMB, $r.Disconnects, $r.BotCrashes, $r.Status)
}
$mdLines += ''
Add-Content -Encoding UTF8 -Path $reportPath -Value ($mdLines -join "`r`n")

Write-Host ''
Write-Host ("Lasttest abgeschlossen. Rohdaten: {0} und {1}" -f $reportPath, $jsonOut)
