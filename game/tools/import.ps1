# Headless asset import and Soll/Ist verification for Unreal Engine 5.9 (Order 6a & W1).
# Stages source exports from Git commits via import_models.py --stage-only --resolve-lfs,
# runs import_models.py inside UnrealEditor-Cmd.exe with -RenderOffscreen (required for shader/material compilation),
# and verifies idempotency on a second pass.
# Usage: import.ps1 [-Engine C:\UE\UE_5.9] [-Entry all|beetle_runner|world_assets|world_plants|schirmbaum_1800_whole|schirmbaum_1800_kit] [-StagingDir <path>] [-SkipStage] [-Force] [-SkipIdempotencyCheck]
param(
    [string]$Engine = 'C:\UE\UE_5.9',
    [string]$Manifest = '',
    [string]$Entry = 'all',
    [string]$Report = '',
    [string]$StagingDir = '',
    [switch]$SkipStage,
    [switch]$Force,
    [switch]$SkipIdempotencyCheck
)

$ErrorActionPreference = 'Stop'
try { (Get-Process -Id $PID).PriorityClass = 'BelowNormal' } catch {}

$scriptDir = $PSScriptRoot
$project = (Resolve-Path (Join-Path $scriptDir '..\Outpost.uproject')).Path
$projectDir = Split-Path $project -Parent
$repoRoot = Split-Path $projectDir -Parent
$manifestPath = if ([string]::IsNullOrWhiteSpace($Manifest)) { Join-Path $scriptDir 'import_manifest.json' } else { (Resolve-Path $Manifest).Path }
$reportPath = if ([string]::IsNullOrWhiteSpace($Report)) { Join-Path $repoRoot '_bmad-output\technik\importtest.md' } else { $Report }
$stagingRoot = if ([string]::IsNullOrWhiteSpace($StagingDir)) { Join-Path $projectDir 'Intermediate\ImportStaging' } else { $StagingDir }
$pyScript = Join-Path $scriptDir 'import_models.py'
$editorCmd = Join-Path $Engine 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'

if (-not (Test-Path $editorCmd)) {
    throw "UnrealEditor-Cmd.exe not found under Engine path: $editorCmd"
}
if (-not (Test-Path $manifestPath)) {
    throw "Import manifest not found: $manifestPath"
}

function Resolve-PythonCommand {
    $py3 = Get-Command python -ErrorAction SilentlyContinue
    if ($py3) { return @($py3.Source) }
    $pyLauncher = Get-Command py -ErrorAction SilentlyContinue
    if ($pyLauncher) { return @($pyLauncher.Source, '-3') }
    $uePython313 = Join-Path $Engine 'Engine\Binaries\ThirdParty\Python3\3.13\Win64\python.exe'
    if (Test-Path $uePython313) { return @($uePython313) }
    $uePython = Join-Path $Engine 'Engine\Binaries\ThirdParty\Python3\Win64\python.exe'
    if (Test-Path $uePython) { return @($uePython) }
    throw 'No Python 3 interpreter found (checked python, py -3, and Engine Python3).'
}

$pythonCmd = @(Resolve-PythonCommand)
$pythonExe = $pythonCmd[0]
$pythonBaseArgs = if ($pythonCmd.Length -gt 1) { @($pythonCmd[1..($pythonCmd.Length - 1)]) } else { @() }
if (-not (Test-Path $pythonExe)) {
    throw "Resolved Python executable does not exist: $pythonExe"
}

if (-not $SkipStage) {
    $pythonArgs = @($pythonBaseArgs) + @(
        $pyScript,
        '--stage-only',
        '--resolve-lfs',
        '--manifest', $manifestPath,
        '--staging', $stagingRoot,
        '--entry', $Entry
    )
    Write-Host ("=== Staging source assets via import_models.py (entry={0}, python={1}) ===" -f $Entry, $pythonExe)
    & $pythonExe @pythonArgs
    if ($LASTEXITCODE -ne 0) {
        throw "Staging via import_models.py failed with exit code $LASTEXITCODE"
    }
} else {
    Write-Host ("Using pre-staged assets from {0}" -f $stagingRoot)
}

function Invoke-UnrealImport {
    param([bool]$ForceRun)
    $env:OUTPOST_IMPORT_MANIFEST = $manifestPath
    $env:OUTPOST_IMPORT_STAGING = $stagingRoot
    $env:OUTPOST_IMPORT_REPORT = $reportPath
    $env:OUTPOST_IMPORT_ENTRY = $Entry
    $env:OUTPOST_IMPORT_FORCE = if ($ForceRun) { '1' } else { '0' }
    $env:OUTPOST_PYTHON_EXE = $pythonExe
    $env:OUTPOST_PYTHON_ARGS = ($pythonBaseArgs -join ' ')

    # -RenderOffscreen (instead of -nullrhi) is mandatory in UE 5.9 so MaterialEditingLibrary::RecompileMaterial can compile shaders.
    $argLine = "`"$project`" -ExecutePythonScript=`"$pyScript`" -unattended -RenderOffscreen -nosound -nop4 -nosplash -log"
    $proc = Start-Process -FilePath $editorCmd -ArgumentList $argLine -PassThru -WindowStyle Hidden
    try { $proc.PriorityClass = 'BelowNormal' } catch {}
    $proc.WaitForExit()
    if ($proc.ExitCode -ne 0) {
        throw "UnrealEditor-Cmd headless import failed with exit code $($proc.ExitCode)"
    }
}

Write-Host '=== Running Unreal 5.9 headless import (pass 1) ==='
Invoke-UnrealImport -ForceRun:$Force.IsPresent

if (-not $SkipIdempotencyCheck) {
    Write-Host '=== Verifying idempotency (pass 2, must change 0 assets) ==='
    Invoke-UnrealImport -ForceRun:$false
    $reportJsonPath = [System.IO.Path]::ChangeExtension($reportPath, '.json')
    if (Test-Path $reportJsonPath) {
        $jsonReport = Get-Content -Raw -Encoding UTF8 $reportJsonPath | ConvertFrom-Json
        $changedOnSecondPass = 0
        foreach ($r in $jsonReport.results) {
            $changedOnSecondPass += [int]$r.changed_assets
        }
        if ($changedOnSecondPass -ne 0) {
            throw "Idempotency check failed: second import pass modified $changedOnSecondPass assets (expected 0)."
        }
        Write-Host 'Idempotency check OK: second pass changed 0 assets.'
    }
}

Write-Host ("Import finished. Report: {0}" -f $reportPath)
