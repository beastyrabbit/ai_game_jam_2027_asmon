# Headless asset import and Soll/Ist verification for Unreal Engine 5.9 (Order 6a).
# Stages source exports from Git commits listed in import_manifest.json into game\Intermediate\ImportStaging,
# runs import_models.py inside UnrealEditor-Cmd.exe without UI, and optionally checks idempotency on a second run.
# Usage: import.ps1 [-Engine C:\UE\UE_5.9] [-Entry all|beetle_runner|schirmbaum_1800_whole|schirmbaum_1800_kit] [-StagingDir <path>] [-SkipStage] [-Force] [-SkipIdempotencyCheck]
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

$manifestObj = Get-Content -Raw -Encoding UTF8 $manifestPath | ConvertFrom-Json
$entries = @($manifestObj.entries)
if ($Entry -ne 'all') {
    $entries = @($entries | Where-Object { $_.id -eq $Entry })
    if ($entries.Count -eq 0) {
        throw "Unknown manifest entry '$Entry'"
    }
}

function Export-GitFile {
    param([string]$Commit, [string]$RepoRelPath, [string]$DestPath)
    $destDir = Split-Path $DestPath -Parent
    if (-not (Test-Path $destDir)) {
        New-Item -ItemType Directory -Path $destDir -Force | Out-Null
    }
    $psi = New-Object System.Diagnostics.ProcessStartInfo
    $psi.FileName = 'git'
    $psi.Arguments = "show ${Commit}:${RepoRelPath}"
    $psi.WorkingDirectory = $repoRoot
    $psi.RedirectStandardOutput = $true
    $psi.RedirectStandardError = $true
    $psi.UseShellExecute = $false
    $proc = [System.Diagnostics.Process]::Start($psi)
    $ms = New-Object System.IO.MemoryStream
    try {
        $proc.StandardOutput.BaseStream.CopyTo($ms)
        $stderr = $proc.StandardError.ReadToEnd()
        $proc.WaitForExit()
        if ($proc.ExitCode -ne 0) {
            throw "git show ${Commit}:${RepoRelPath} failed: $stderr"
        }
        $bytes = $ms.ToArray()
    } finally {
        $ms.Dispose()
    }

    # Resolve Git LFS pointer blobs on demand via 'git lfs smudge' so only required assets use LFS bandwidth.
    $isLfsPointer = $false
    if ($bytes.Length -gt 0 -and $bytes.Length -lt 512) {
        $header = [System.Text.Encoding]::ASCII.GetString($bytes)
        if ($header.StartsWith('version https://git-lfs.github.com/spec/v1')) {
            $isLfsPointer = $true
        }
    }

    if ($isLfsPointer) {
        $smudgePsi = New-Object System.Diagnostics.ProcessStartInfo
        $smudgePsi.FileName = 'git'
        $smudgePsi.Arguments = 'lfs smudge'
        $smudgePsi.WorkingDirectory = $repoRoot
        $smudgePsi.RedirectStandardInput = $true
        $smudgePsi.RedirectStandardOutput = $true
        $smudgePsi.RedirectStandardError = $true
        $smudgePsi.UseShellExecute = $false
        $smudgeProc = [System.Diagnostics.Process]::Start($smudgePsi)
        $smudgeProc.StandardInput.BaseStream.Write($bytes, 0, $bytes.Length)
        $smudgeProc.StandardInput.Close()
        $fs = [System.IO.File]::Create($DestPath)
        try {
            $smudgeProc.StandardOutput.BaseStream.CopyTo($fs)
        } finally {
            $fs.Dispose()
        }
        $smudgeErr = $smudgeProc.StandardError.ReadToEnd()
        $smudgeProc.WaitForExit()
        if ($smudgeProc.ExitCode -ne 0) {
            Remove-Item -Force -ErrorAction SilentlyContinue $DestPath
            throw "git lfs smudge failed for ${Commit}:${RepoRelPath}: $smudgeErr"
        }
    } else {
        [System.IO.File]::WriteAllBytes($DestPath, $bytes)
    }
}

function Stage-EntryFiles {
    param($Item)
    $commit = $Item.sourceCommit
    $entryDir = Join-Path $stagingRoot $Item.id

    $repoPaths = New-Object System.Collections.Generic.HashSet[string]
    if ($Item.metadataJson) { [void]$repoPaths.Add([string]$Item.metadataJson) }
    if ($Item.kitJson) { [void]$repoPaths.Add([string]$Item.kitJson) }
    if ($Item.textures) {
        foreach ($tex in $Item.textures) {
            [void]$repoPaths.Add([string]$tex.sourceFile)
        }
    }

    if ($Item.type -eq 'skeletal_character') {
        $treeOut = & git -C $repoRoot ls-tree -r --name-only $commit $Item.sourceDir
        if ($LASTEXITCODE -ne 0) { throw "git ls-tree failed for ${commit}:$($Item.sourceDir)" }
        foreach ($p in $treeOut) {
            if (-not [string]::IsNullOrWhiteSpace($p)) { [void]$repoPaths.Add($p.Trim()) }
        }
    } elseif ($Item.type -eq 'static_mesh') {
        [void]$repoPaths.Add("$($Item.sourceDir)/$($Item.staticMesh)")
    } elseif ($Item.type -eq 'modular_kit') {
        # Stage kit JSON first so we know exactly which part FBX files belong to this entry.
        $kitLocal = Join-Path $entryDir ($Item.kitJson.Replace('/', '\'))
        Export-GitFile -Commit $commit -RepoRelPath $Item.kitJson -DestPath $kitLocal
        $kitObj = Get-Content -Raw -Encoding UTF8 $kitLocal | ConvertFrom-Json
        $kitSpec = $kitObj.($Item.kitEntry)
        if (-not $kitSpec) { throw "Kit entry '$($Item.kitEntry)' not found in $($Item.kitJson)" }
        $partsSubdir = if ($Item.partsSubdir) { $Item.partsSubdir } else { 'parts' }
        foreach ($part in $kitSpec.parts) {
            [void]$repoPaths.Add("$($Item.sourceDir)/$partsSubdir/$($part.mesh).fbx")
        }
        if ($Item.farMesh) {
            [void]$repoPaths.Add("$($Item.sourceDir)/$($Item.farMesh)")
        }
    }

    Write-Host ("Staging {0} ({1} files from {2})..." -f $Item.id, $repoPaths.Count, $commit)
    foreach ($rel in $repoPaths) {
        $destFile = Join-Path $entryDir ($rel.Replace('/', '\'))
        Export-GitFile -Commit $commit -RepoRelPath $rel -DestPath $destFile
    }
}

if (-not $SkipStage) {
    foreach ($item in $entries) {
        Stage-EntryFiles -Item $item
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

    $argLine = "`"$project`" -ExecutePythonScript=`"$pyScript`" -unattended -nullrhi -nosound -nop4 -nosplash -log"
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
