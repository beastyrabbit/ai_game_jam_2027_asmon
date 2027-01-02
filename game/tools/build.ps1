# Packages the Windows game (Development, Shipping or Both), builds standalone ZIPs,
# checks Jam limits and reports sizes against the budget in _bmad-output/technik/empfehlung.md.
# Usage: build.ps1 [-Engine C:\UE\UE_5.9] [-Config Both|Development|Shipping] [-Server] [-RunTests] [-AppLocalDir <path>]
param(
    [string]$Engine = 'C:\UE\UE_5.9',
    [ValidateSet('Development', 'Shipping', 'Both')]
    [string]$Config = 'Both',
    [switch]$Server,
    [switch]$RunTests,
    [string]$AppLocalDir = '$(EngineDir)/Binaries/ThirdParty/AppLocalDependencies',
    [double]$MaxZipMB = 480.0,
    [double]$WarnZipMB = 250.0
)

$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.IO.Compression
Add-Type -AssemblyName System.IO.Compression.FileSystem

$project = (Resolve-Path "$PSScriptRoot\..\Outpost.uproject").Path
$projectDir = Split-Path $project -Parent
$outRoot = Join-Path $projectDir 'Build\Out'
$runUat = Join-Path $Engine 'Engine\Build\BatchFiles\RunUAT.bat'
$buildBat = Join-Path $Engine 'Engine\Build\BatchFiles\Build.bat'
$editorCmd = Join-Path $Engine 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'

if (-not (Test-Path $runUat)) {
    throw "RunUAT.bat not found under Engine path: $runUat"
}

if ($RunTests) {
    if (-not (Test-Path $buildBat)) {
        throw "Build.bat not found under Engine path: $buildBat"
    }
    Write-Host '=== Building OutpostEditor Win64 Development for tests ==='
    & $buildBat 'OutpostEditor' 'Win64' 'Development' "-Project=$project" '-WaitMutex' '-MaxParallelActions=14'
    if ($LASTEXITCODE -ne 0) {
        throw "OutpostEditor build failed with exit code $LASTEXITCODE"
    }
    if (-not (Test-Path $editorCmd)) {
        throw "UnrealEditor-Cmd.exe not found under Engine path after build: $editorCmd"
    }
    Write-Host '=== Running Outpost automation tests ==='
    & $editorCmd $project '-ExecCmds=Automation RunTests Outpost; Quit' '-unattended' '-nullrhi' '-log'
    if ($LASTEXITCODE -ne 0) {
        throw "Automation tests failed with exit code $LASTEXITCODE"
    }
}

$configs = if ($Config -eq 'Both') { @('Development', 'Shipping') } else { @($Config) }

# Budget limits from _bmad-output/technik/empfehlung.md ("Passt alles ins ZIP?"), in MB.
$areaBudgets = @(
    @{ Key = 'engine';   Label = 'Engine und Programm';              LimitMB = 150.0 }
    @{ Key = 'world';    Label = 'Welt: Gelaende, Pflanzen, Gebaeude'; LimitMB = 120.0 }
    @{ Key = 'enemies';  Label = '100 Gegner';                       LimitMB = 75.0 }
    @{ Key = 'bosses';   Label = 'Boss und vier Minibosse';          LimitMB = 20.0 }
    @{ Key = 'player';   Label = 'Spieler, Waffen, Begleiter';       LimitMB = 35.0 }
    @{ Key = 'audio';    Label = 'Sprache, Musik, Geraeusche';       LimitMB = 40.0 }
    @{ Key = 'ui_fx';    Label = 'Oberflaeche und Effekte';          LimitMB = 10.0 }
)

function Resolve-AppLocalPath {
    param([string]$Template, [string]$EngineRoot, [string]$ProjRoot)
    if ([string]::IsNullOrWhiteSpace($Template)) {
        return ''
    }
    # In UAT DeploymentContext.cs, $(EngineDir) resolves to <EngineRoot>\Engine.
    $engineDir = Join-Path $EngineRoot 'Engine'
    return $Template.Replace('$(EngineDir)', $engineDir).Replace('$(ProjectDir)', $ProjRoot)
}

function Get-CookedAreaKey {
    param([string]$RelativePath)
    $norm = $RelativePath.Replace('\', '/').ToLowerInvariant()
    if ($norm -like 'world/plants/*' -or $norm -like 'plants/*' -or $norm -like 'data/plants/*') { return 'plants' }
    if ($norm -like 'world/*' -or $norm -like 'data/*') { return 'world' }
    if ($norm -like 'bosses/*' -or $norm -like 'enemies/*boss*' -or $norm -like 'enemies/*broodmother*' -or $norm -like 'enemies/*porter*') { return 'bosses' }
    if ($norm -like 'enemies/*') { return 'enemies' }
    if ($norm -like 'core/*' -or $norm -like 'weapons/*' -or $norm -like 'companions/*') { return 'player' }
    if ($norm -like 'audio/*' -or $norm -like 'sounds/*') { return 'audio' }
    if ($norm -like 'ui/*' -or $norm -like 'fx/*') { return 'ui_fx' }
    return 'engine'
}

function Get-PlatzSparenBucket {
    param([string]$CookedAreaKey)
    switch ($CookedAreaKey) {
        'world'   { return 'Welt' }
        'plants'  { return 'Pflanzen' }
        'enemies' { return 'Figuren' }
        'bosses'  { return 'Figuren' }
        'player'  { return 'Figuren' }
        'audio'   { return 'Ton' }
        default   { return 'Programm' }
    }
}

function Get-ZipBucketKey {
    param([string]$EntryFullName)
    $norm = $EntryFullName.Replace('\', '/').ToLowerInvariant()
    if ($norm -like '*/content/paks/*') { return 'paks' }
    if ($norm -like '*/content/sounds/*' -or $norm -like '*/content/audio/*') { return 'audio' }
    if ($norm -like '*/content/data/*') { return 'data' }
    if ($norm -like 'engine/*' -or $norm -like '*/binaries/*' -or $norm -notlike '*/*') { return 'engine' }
    return 'other'
}

$expandedAppLocal = Resolve-AppLocalPath -Template $AppLocalDir -EngineRoot $Engine -ProjRoot $projectDir
$useAppLocalArg = -not [string]::IsNullOrWhiteSpace($expandedAppLocal) -and (Test-Path $expandedAppLocal)
if (-not $useAppLocalArg) {
    throw "App-local prerequisites directory not found at '$expandedAppLocal'. Provide -AppLocalDir with Win64 VC++ runtime DLLs so the build runs on clean Windows without Visual C++ installed."
}

$forbiddenExtensions = @('.zip', '.7z', '.rar', '.tar', '.gz', '.bz2', '.xz', '.iso', '.img', '.cab', '.msi')
$forbiddenInstallers = @('vc_redist.x64.exe', 'vc_redist.x86.exe', 'ueprereqsetup_x64.exe', 'ueprereqsetup_x86.exe')

# Verify merged K1 core scene data (World/core.json generated by core_install.py) before packaging.
$coreJsonPath = Join-Path $projectDir 'Content\Data\World\core.json'
if (-not (Test-Path $coreJsonPath)) {
    throw "FEHLER vor dem Packen: '$coreJsonPath' fehlt. Bitte zuerst den Welt-Import inkl. core_install.py ausfuehren, damit die zusammengefuehrte Szene und World/core.json erzeugt werden."
}
try {
    $coreDoc = Get-Content -Path $coreJsonPath -Raw -Encoding UTF8 | ConvertFrom-Json
    if (-not $coreDoc.events -or -not $coreDoc.events.h8_brood_release) {
        throw "events.h8_brood_release fehlt in World/core.json"
    }
    if (-not $coreDoc.props) {
        throw "props-Abschnitt fehlt in World/core.json"
    }
} catch {
    throw "FEHLER vor dem Packen: '$coreJsonPath' ist unvollstaendig oder ungueltig: $_"
}
$bastionScenePath = Join-Path $projectDir 'Content\Data\World\bastion\szene.json'
if (-not (Test-Path $bastionScenePath)) {
    throw "FEHLER vor dem Packen: '$bastionScenePath' fehlt."
}
Write-Host ("Pre-Package-Check OK: World/core.json verifiziert ({0})" -f $coreJsonPath)

$summaryRows = @()

foreach ($cfg in $configs) {
    $timer = [System.Diagnostics.Stopwatch]::StartNew()
    $cfgOut = Join-Path $outRoot $cfg
    $zipPath = Join-Path $outRoot ("Outpost-Win64-{0}.zip" -f $cfg)

    if (Test-Path $cfgOut) { Remove-Item -Recurse -Force $cfgOut }
    if (Test-Path $zipPath) { Remove-Item -Force $zipPath }
    New-Item -ItemType Directory -Path $cfgOut -Force | Out-Null

    Write-Host ("=== Packaging Win64 ({0}) ===" -f $cfg)
    $uat = @(
        'BuildCookRun',
        "-project=$project",
        '-noP4',
        '-utf8output',
        '-unattended',
        '-platform=Win64',
        "-clientconfig=$cfg",
        '-build',
        '-cook',
        '-stage',
        '-pak',
        '-iostore',
        '-compressed',
        '-nodebuginfo',
        '-ubtargs=-MaxParallelActions=14',
        '-archive',
        "-archivedirectory=$cfgOut"
    )
    if ($useAppLocalArg) {
        $uat += "-applocaldirectory=$AppLocalDir"
    }
    if ($Server) {
        $uat += @('-server', '-serverplatform=Win64', "-serverconfig=$cfg")
    }

    & $runUat @uat
    if ($LASTEXITCODE -ne 0) {
        throw "BuildCookRun ($cfg) failed with exit code $LASTEXITCODE"
    }

    $windowsDir = Join-Path $cfgOut 'Windows'
    if (-not (Test-Path $windowsDir)) {
        $altDir = Join-Path $cfgOut 'WindowsNoEditor'
        if (Test-Path $altDir) {
            $windowsDir = $altDir
        } else {
            throw "Packaged Windows directory not found under $cfgOut"
        }
    }

    # Validate staged files against Jam rules before zipping.
    $allItems = Get-ChildItem -Path $windowsDir -Recurse -Force
    $reparse = $allItems | Where-Object { $_.Attributes -band [System.IO.FileAttributes]::ReparsePoint }
    if ($reparse) {
        $names = ($reparse | Select-Object -First 5 -ExpandProperty FullName) -join ', '
        throw "Packaged output contains symbolic links or junctions (forbidden by Jam rules): $names"
    }

    $allFiles = $allItems | Where-Object { -not $_.PSIsContainer }
    foreach ($file in $allFiles) {
        $ext = $file.Extension.ToLowerInvariant()
        $lowerName = $file.Name.ToLowerInvariant()
        if ($forbiddenExtensions -contains $ext) {
            throw "Packaged output contains nested archive (forbidden by Jam rules): $($file.FullName)"
        }
        if ($forbiddenInstallers -contains $lowerName) {
            throw "Packaged output contains bundled prerequisite installer (forbidden by Jam rules): $($file.FullName)"
        }
    }

    $gameBinDir = Join-Path $windowsDir 'Outpost\Binaries\Win64'
    $gameExe = if (Test-Path $gameBinDir) {
        Get-ChildItem -Path $gameBinDir -Filter 'Outpost*.exe' -File -ErrorAction SilentlyContinue | Select-Object -First 1
    } else { $null }
    if (-not $gameExe) {
        throw "FEHLER: Spiel-EXE fehlt im Paketordner '$gameBinDir'."
    }
    $exeDir = $gameExe.DirectoryName
    $requiredVcDlls = @('vcruntime140.dll', 'vcruntime140_1.dll', 'msvcp140.dll')
    $allVcDlls = @(
        'vcruntime140.dll',
        'vcruntime140_1.dll',
        'msvcp140.dll',
        'msvcp140_1.dll',
        'msvcp140_2.dll',
        'msvcp140_atomic_wait.dll',
        'concrt140.dll'
    )

    # Copy Visual C++ CRT runtime DLLs next to both the game EXE and root launcher EXE
    # if UAT IncludeAppLocalPrerequisites did not bundle them.
    $needsVcCopy = $false
    foreach ($dll in $requiredVcDlls) {
        if (-not (Test-Path (Join-Path $exeDir $dll))) {
            $needsVcCopy = $true
            break
        }
    }
    if ($needsVcCopy) {
        $vcRedistDir = $null
        $vsBaseRoots = @(
            "${env:ProgramFiles}\Microsoft Visual Studio",
            "${env:ProgramFiles(x86)}\Microsoft Visual Studio"
        )
        foreach ($vsRoot in $vsBaseRoots) {
            if (-not $vsRoot -or -not (Test-Path $vsRoot)) { continue }
            $found = Get-ChildItem -Path $vsRoot -Directory -Recurse -Filter 'Microsoft.VC143.CRT' -ErrorAction SilentlyContinue |
                Where-Object { $_.FullName -match '\\x64\\Microsoft\.VC143\.CRT$' -and (Test-Path (Join-Path $_.FullName 'vcruntime140.dll')) } |
                Sort-Object FullName -Descending |
                Select-Object -First 1
            if ($found) {
                $vcRedistDir = $found.FullName
                break
            }
        }
        if ($vcRedistDir) {
            foreach ($dll in $allVcDlls) {
                $srcDll = Join-Path $vcRedistDir $dll
                if (Test-Path $srcDll) {
                    Copy-Item -Path $srcDll -Destination (Join-Path $exeDir $dll) -Force
                }
            }
            # Also place core CRT DLLs next to the root Outpost.exe launcher stub if present.
            $rootLauncher = Join-Path $windowsDir 'Outpost.exe'
            if (Test-Path $rootLauncher) {
                foreach ($dll in $requiredVcDlls) {
                    $srcDll = Join-Path $vcRedistDir $dll
                    if (Test-Path $srcDll) {
                        Copy-Item -Path $srcDll -Destination (Join-Path $windowsDir $dll) -Force
                    }
                }
            }
            Write-Host ("Copied Visual C++ CRT DLLs from '{0}' into package." -f $vcRedistDir)
        }
    }

    $missingVcDlls = @()
    foreach ($dll in $requiredVcDlls) {
        if (-not (Test-Path (Join-Path $exeDir $dll))) {
            $missingVcDlls += $dll
        }
    }
    $hasRequiredVcRuntime = ($missingVcDlls.Count -eq 0)
    if ($hasRequiredVcRuntime) {
        Write-Host ("App-local Visual C++ runtime DLLs next to {0}: present ({1})" -f $gameExe.Name, ($requiredVcDlls -join ', '))
    } else {
        throw ("FEHLER: Erforderliche Visual C++ Laufzeit-DLLs neben '{0}' fehlen: {1}. Ein Start auf frischem Windows ohne VC++-Installation ist nicht gesichert." -f $gameExe.FullName, ($missingVcDlls -join ', '))
    }

    # Create standalone Deflate ZIP (no password).
    [System.IO.Compression.ZipFile]::CreateFromDirectory(
        $windowsDir,
        $zipPath,
        [System.IO.Compression.CompressionLevel]::Optimal,
        $false
    )

    $zipInfo = Get-Item $zipPath
    $zipMB = $zipInfo.Length / 1MB

    $entryCount = 0
    $unpackedBytes = [int64]0
    $largestFileBytes = [int64]0
    $largestFileName = ''
    $maxExpansionRatio = 0.0
    $maxExpansionName = ''

    $zipBuckets = @{
        engine = @{ Comp = [int64]0; Raw = [int64]0 }
        paks   = @{ Comp = [int64]0; Raw = [int64]0 }
        audio  = @{ Comp = [int64]0; Raw = [int64]0 }
        data   = @{ Comp = [int64]0; Raw = [int64]0 }
        other  = @{ Comp = [int64]0; Raw = [int64]0 }
    }

    $zipEntriesList = [System.Collections.Generic.List[object]]::new()
    $archive = [System.IO.Compression.ZipFile]::OpenRead($zipPath)
    try {
        foreach ($entry in $archive.Entries) {
            $entryCount++
            $raw = [int64]$entry.Length
            $comp = [int64]$entry.CompressedLength
            $unpackedBytes += $raw
            $zipEntriesList.Add([PSCustomObject]@{
                Path = $entry.FullName
                Comp = $comp
                Raw  = $raw
            })
            if ($raw -gt $largestFileBytes) {
                $largestFileBytes = $raw
                $largestFileName = $entry.FullName
            }
            if ($raw -ge 1024 -and $comp -gt 0) {
                $ratio = [double]$raw / [double]$comp
                if ($ratio -gt $maxExpansionRatio) {
                    $maxExpansionRatio = $ratio
                    $maxExpansionName = $entry.FullName
                }
            }
            $bucket = Get-ZipBucketKey -EntryFullName $entry.FullName
            $zipBuckets[$bucket].Comp += $comp
            $zipBuckets[$bucket].Raw += $raw
        }
    } finally {
        $archive.Dispose()
    }

    $unpackedMB = $unpackedBytes / 1MB
    $largestFileMB = $largestFileBytes / 1MB
    $overallRatio = if ($zipInfo.Length -gt 0) { [double]$unpackedBytes / [double]$zipInfo.Length } else { 0.0 }

    # Per-area breakdown: packaged Engine/Binaries + cooked Content folders (Saved\Cooked\Windows\Outpost\Content).
    $areaBytes = @{}
    foreach ($b in $areaBudgets) { $areaBytes[$b.Key] = [int64]0 }
    $areaBytes['plants'] = [int64]0
    $areaBytes['engine'] = $zipBuckets['engine'].Comp + $zipBuckets['other'].Comp
    $areaBytes['audio'] += $zipBuckets['audio'].Comp
    $areaBytes['world'] += $zipBuckets['data'].Comp

    $platzBuckets = [ordered]@{
        'Welt'     = [int64]$zipBuckets['data'].Comp
        'Pflanzen' = [int64]0
        'Figuren'  = [int64]0
        'Ton'      = [int64]$zipBuckets['audio'].Comp
        'Programm' = [int64]($zipBuckets['engine'].Comp + $zipBuckets['other'].Comp)
    }
    $cookedAssetsList = [System.Collections.Generic.List[object]]::new()

    $cookedContentDir = Join-Path $projectDir 'Saved\Cooked\Windows\Outpost\Content'
    $cookedProjectBytes = [int64]0
    if (Test-Path $cookedContentDir) {
        $prefixLen = $cookedContentDir.Length + 1
        foreach ($cf in (Get-ChildItem -Path $cookedContentDir -Recurse -File)) {
            $rel = $cf.FullName.Substring($prefixLen).Replace('\', '/')
            $key = Get-CookedAreaKey -RelativePath $rel
            if ($key -eq 'plants') {
                $areaBytes['world'] += $cf.Length
                $areaBytes['plants'] += $cf.Length
            } else {
                $areaBytes[$key] += $cf.Length
            }
            $pb = Get-PlatzSparenBucket -CookedAreaKey $key
            $platzBuckets[$pb] += $cf.Length
            $cookedProjectBytes += $cf.Length
            $cookedAssetsList.Add([PSCustomObject]@{
                Path   = $rel
                Area   = $pb
                Bytes  = [int64]$cf.Length
            })
        }
    }
    # Attribute remaining pak/iostore bytes (mostly Engine shaders and base shapes) to Engine und Programm.
    $enginePakShare = [Math]::Max([int64]0, $zipBuckets['paks'].Comp - $cookedProjectBytes)
    $areaBytes['engine'] += $enginePakShare
    $platzBuckets['Programm'] += $enginePakShare

    $timer.Stop()

    Write-Host ''
    Write-Host ("=== Groessenbericht {0} (Dauer: {1:hh\:mm\:ss}) ===" -f $cfg, $timer.Elapsed)
    Write-Host ("ZIP:            {0:N1} MB  (Ziel <= {1:N0} MB, Abbruch > {2:N0} MB, Jam-Limit 512 MiB)" -f $zipMB, $WarnZipMB, $MaxZipMB)
    Write-Host ("Entpackt:       {0:N1} MB  (Jam-Limit 2048 MiB)" -f $unpackedMB)
    Write-Host ("Dateien im ZIP: {0}  (Jam-Limit 10000)" -f $entryCount)
    Write-Host ("Groesste Datei: {0:N1} MB ({1})  (Jam-Limit 512 MiB)" -f $largestFileMB, $largestFileName)
    Write-Host ("Faktor gesamt:  {0:N2}x, max je Datei: {1:N2}x ({2})  (Jam-Limit 200x)" -f $overallRatio, $maxExpansionRatio, $maxExpansionName)
    Write-Host ''
    Write-Host 'ZIP-Inhalt nach Paketgruppe (gepackt / entpackt):'
    Write-Host ("  Engine + Programme: {0,7:N1} MB / {1,7:N1} MB" -f ($zipBuckets['engine'].Comp / 1MB), ($zipBuckets['engine'].Raw / 1MB))
    Write-Host ("  Paks + IoStore:     {0,7:N1} MB / {1,7:N1} MB" -f ($zipBuckets['paks'].Comp / 1MB), ($zipBuckets['paks'].Raw / 1MB))
    Write-Host ("  Ton (Sounds/Audio): {0,7:N1} MB / {1,7:N1} MB" -f ($zipBuckets['audio'].Comp / 1MB), ($zipBuckets['audio'].Raw / 1MB))
    Write-Host ("  Daten (Data/*.json):{0,7:N1} MB / {1,7:N1} MB" -f ($zipBuckets['data'].Comp / 1MB), ($zipBuckets['data'].Raw / 1MB))
    Write-Host ("  Sonstiges:          {0,7:N1} MB / {1,7:N1} MB" -f ($zipBuckets['other'].Comp / 1MB), ($zipBuckets['other'].Raw / 1MB))
    Write-Host ''
    Write-Host 'Budget je Bereich (Engine/Audio/Daten gepackt, Spielinhalte aus Cooked):'
    $overBudgetAreas = @()
    foreach ($b in $areaBudgets) {
        $mb = $areaBytes[$b.Key] / 1MB
        $status = if ($mb -gt $b.LimitMB) { 'UEBER BUDGET' } else { 'OK' }
        if ($mb -gt $b.LimitMB) { $overBudgetAreas += $b.Label }
        Write-Host ("  {0,-36} {1,7:N1} MB / {2,5:N0} MB  [{3}]" -f $b.Label, $mb, $b.LimitMB, $status)
    }

    Write-Host ''
    Write-Host 'Bereiche nach platz-sparen.md (Welt, Pflanzen, Figuren, Ton, Programm):'
    foreach ($pk in $platzBuckets.Keys) {
        Write-Host ("  {0,-12} {1,7:N1} MB" -f $pk, ($platzBuckets[$pk] / 1MB))
    }

    $topZip = $zipEntriesList | Sort-Object -Property Comp -Descending | Select-Object -First 20
    Write-Host ''
    Write-Host 'Die 20 groessten Dateien im Paket (ZIP, gepackt / entpackt):'
    $rank = 1
    foreach ($z in $topZip) {
        Write-Host ("  {0,2}. {1,7:N2} MB / {2,7:N2} MB  {3}" -f $rank, ($z.Comp / 1MB), ($z.Raw / 1MB), $z.Path)
        $rank++
    }

    $topCooked = $cookedAssetsList | Sort-Object -Property Bytes -Descending | Select-Object -First 20
    if ($topCooked) {
        Write-Host ''
        Write-Host 'Die 20 groessten gekochten Spiel-Assets (Saved/Cooked):'
        $rank = 1
        foreach ($c in $topCooked) {
            Write-Host ("  {0,2}. {1,7:N2} MB  [{2,-8}] {3}" -f $rank, ($c.Bytes / 1MB), $c.Area, $c.Path)
            $rank++
        }
    }

    $reportMdPath = Join-Path $outRoot ("messbericht-{0}.md" -f $cfg)
    $mdLines = [System.Collections.Generic.List[string]]::new()
    $mdLines.Add("# Paket-Messbericht ($cfg)")
    $mdLines.Add("")
    $mdLines.Add(("- ZIP: **{0:N1} MB** (Entpackt: {1:N1} MB, Dateien: {2})" -f $zipMB, $unpackedMB, $entryCount))
    $mdLines.Add("")
    $mdLines.Add("## Groesse je Bereich")
    $mdLines.Add("")
    $mdLines.Add("| Bereich | Groesse (MB) |")
    $mdLines.Add("| --- | ---: |")
    foreach ($pk in $platzBuckets.Keys) {
        $mdLines.Add(("| {0} | {1:N2} |" -f $pk, ($platzBuckets[$pk] / 1MB)))
    }
    $mdLines.Add("")
    $mdLines.Add("## Die 20 groessten Dateien im Paket (ZIP)")
    $mdLines.Add("")
    $mdLines.Add("| # | Gepackt (MB) | Entpackt (MB) | Datei |")
    $mdLines.Add("| ---: | ---: | ---: | --- |")
    $rank = 1
    foreach ($z in $topZip) {
        $mdLines.Add(("| {0} | {1:N2} | {2:N2} | ``{3}`` |" -f $rank, ($z.Comp / 1MB), ($z.Raw / 1MB), $z.Path))
        $rank++
    }
    if ($topCooked) {
        $mdLines.Add("")
        $mdLines.Add("## Die 20 groessten gekochten Spiel-Assets (Content)")
        $mdLines.Add("")
        $mdLines.Add("| # | Groesse (MB) | Bereich | Asset |")
        $mdLines.Add("| ---: | ---: | --- | --- |")
        $rank = 1
        foreach ($c in $topCooked) {
            $mdLines.Add(("| {0} | {1:N2} | {2} | ``{3}`` |" -f $rank, ($c.Bytes / 1MB), $c.Area, $c.Path))
            $rank++
        }
    }
    Set-Content -Path $reportMdPath -Value ($mdLines -join "`n") -Encoding UTF8
    Write-Host ("Messbericht gespeichert: {0}" -f $reportMdPath)

    if ($overBudgetAreas.Count -gt 0) {
        Write-Warning ("Bereiche ueber Budget ({0}): {1}" -f $cfg, ($overBudgetAreas -join ', '))
    }
    if ($zipMB -gt $WarnZipMB) {
        Write-Warning ("ZIP ({0}) liegt mit {1:N1} MB ueber dem Meilenstein-Ziel von {2:N0} MB." -f $cfg, $zipMB, $WarnZipMB)
    }

    if ($zipInfo.Length -gt 512 * 1MB) {
        throw ("FEHLER: ZIP ({0}) ist {1:N1} MiB gross und ueberschreitet das feste Jam-Limit von 512 MiB." -f $cfg, $zipMB)
    }
    if ($zipMB -gt $MaxZipMB) {
        throw ("FEHLER: ZIP ({0}) ist {1:N1} MB gross und ueberschreitet die Abbruchgrenze von {2:N0} MB." -f $cfg, $zipMB, $MaxZipMB)
    }
    if ($unpackedMB -gt 2048.0) {
        throw ("FEHLER: Entpackte Groesse ({0}) ist {1:N1} MB (> 2048 MiB Jam-Limit)." -f $cfg, $unpackedMB)
    }
    if ($entryCount -gt 10000) {
        throw ("FEHLER: ZIP ({0}) enthaelt {1} Eintraege (> 10000 Jam-Limit)." -f $cfg, $entryCount)
    }
    if ($largestFileMB -gt 512.0) {
        throw ("FEHLER: Groesste Einzeldatei ({0}) ist {1:N1} MB (> 512 MiB Jam-Limit)." -f $largestFileName, $largestFileMB)
    }
    if ($overallRatio -gt 200.0 -or $maxExpansionRatio -gt 200.0) {
        throw ("FEHLER: Kompressionsfaktor ueberschreitet das Jam-Limit von 200x (gesamt {0:N1}x, max {1:N1}x)." -f $overallRatio, $maxExpansionRatio)
    }

    $summaryRows += [PSCustomObject]@{
        Config      = $cfg
        ZipPath     = $zipPath
        ZipMB       = [Math]::Round($zipMB, 1)
        UnpackedMB  = [Math]::Round($unpackedMB, 1)
        Entries     = $entryCount
        VcRuntime   = $hasRequiredVcRuntime
        Duration    = $timer.Elapsed.ToString('hh\:mm\:ss')
    }
}

Write-Host ''
Write-Host '=== Zusammenfassung ==='
$summaryRows | Format-Table -AutoSize
