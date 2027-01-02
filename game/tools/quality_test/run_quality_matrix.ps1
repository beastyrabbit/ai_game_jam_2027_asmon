# End-to-end runner for the separate 'Qualitaet' test map (/Game/QualityTest/L_QualityTest).
# Runs ONLY after PC is free (enforces C:\UE\check-pc-free.ps1), stages RunnerUE03 + Ovid 2048 ONLY
# (never 4096/, .blend, or breach_ue), imports & builds JSON materials, builds L_QualityTest with
# 3 stands side by side + identical lights, and runs the 4-cell Lumen x Nanite matrix with -RenderOffscreen.
param(
    [string]$Engine = 'C:\UE\UE_5.9',
    [string]$OutDir = 'C:\UE\log\vorschau-spiel\qualitaet',
    [string]$CheckFreeScript = 'C:\UE\check-pc-free.ps1',
    [switch]$SkipImport,
    [switch]$SkipMapBuild,
    [switch]$Force
)

$ErrorActionPreference = 'Stop'
try { (Get-Process -Id $PID).PriorityClass = 'BelowNormal' } catch {}

# 1. Hard PC-free guard (never bypass!)
if (Test-Path $CheckFreeScript) {
    & $CheckFreeScript
    if ($LASTEXITCODE -ne 0) {
        throw "PC ist belegt ($CheckFreeScript meldete Exit $LASTEXITCODE). Qualitaetstest wird nicht gestartet."
    }
}

$here = $PSScriptRoot
$project = (Resolve-Path (Join-Path $here '..\..\Outpost.uproject')).Path
$projectDir = Split-Path $project -Parent
$repoRoot = Split-Path $projectDir -Parent
$manifestPath = Join-Path $here 'quality_manifest.json'
$stagingRoot = Join-Path $projectDir 'Intermediate\QualityTestStaging'
$reportPath = Join-Path $repoRoot '_bmad-output\technik\qualitaet-testbericht.md'
$editorCmd = Join-Path $Engine 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'

$pyExe = @(
    (Join-Path $Engine 'Engine\Binaries\ThirdParty\Python3\3.13\Win64\python.exe'),
    (Join-Path $Engine 'Engine\Binaries\ThirdParty\Python3\Win64\python.exe')
) | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $pyExe) { throw 'UE Python 3 nicht gefunden.' }
if (-not (Test-Path $editorCmd)) { throw "UnrealEditor-Cmd.exe nicht gefunden: $editorCmd" }

function Invoke-UEPython {
    param([string]$ScriptPath, [string]$Label)
    Write-Host ("=== UE 5.9 QualityTest: {0} ===" -f $Label)
    $argLine = "`"$project`" -ExecutePythonScript=`"$ScriptPath`" -unattended -RenderOffscreen -nosound -nop4 -nosplash -log"
    $proc = Start-Process -FilePath $editorCmd -ArgumentList $argLine -PassThru -WindowStyle Hidden
    try { $proc.PriorityClass = 'BelowNormal' } catch {}
    $proc.WaitForExit()
    if ($proc.ExitCode -ne 0) {
        throw "UE QualityTest Schritt '$Label' fehlgeschlagen (Exit $($proc.ExitCode))"
    }
}

$env:QT_MANIFEST = $manifestPath
$env:QT_STAGING = $stagingRoot
$env:QT_OUT_DIR = $OutDir
$env:QT_FORCE = if ($Force.IsPresent) { '1' } else { '0' }

if (-not $SkipImport) {
    Write-Host '=== Selektives Staging (RunnerUE03 + Ovid 2048 ONLY, kein 4096/, kein .blend) ==='
    & $pyExe (Join-Path $here 'import_quality_assets.py') --stage-only --resolve-lfs --manifest $manifestPath --staging $stagingRoot
    if ($LASTEXITCODE -ne 0) { throw "Quality-Staging fehlgeschlagen (Exit $LASTEXITCODE)" }
    Invoke-UEPython -ScriptPath (Join-Path $here 'import_quality_assets.py') -Label 'Import + JSON-Materialien'
}

if (-not $SkipMapBuild) {
    Invoke-UEPython -ScriptPath (Join-Path $here 'build_quality_map.py') -Label 'Testkarte L_QualityTest bauen'
}

$presets = @('lumen_on_nanite_on', 'lumen_on_nanite_off', 'lumen_off_nanite_on', 'lumen_off_nanite_off')
foreach ($preset in $presets) {
    if (Test-Path $CheckFreeScript) {
        & $CheckFreeScript
        if ($LASTEXITCODE -ne 0) { throw "PC waehrend der Matrix belegt - Abbruch vor $preset." }
    }
    $env:QT_PRESET = $preset
    Invoke-UEPython -ScriptPath (Join-Path $here 'measure_quality_map.py') -Label ("Matrix $preset")
}

& $pyExe (Join-Path $here 'measure_quality_map.py') --aggregate --manifest $manifestPath --out-dir $OutDir --report $reportPath
if ($LASTEXITCODE -ne 0) { throw "Aggregation fehlgeschlagen (Exit $LASTEXITCODE)" }

Write-Host ("Qualitaetstest abgeschlossen. Bilder: {0} | Bericht: {1}" -f $OutDir, $reportPath)
