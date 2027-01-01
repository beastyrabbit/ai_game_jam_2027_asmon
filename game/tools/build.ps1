# Builds the packaged Windows game. Usage: build.ps1 [-Engine C:\UE\UE_5.9] [-Config Development|Shipping] [-Server]
param([string]$Engine = 'C:\UE\UE_5.9', [string]$Config = 'Development', [switch]$Server)
$ErrorActionPreference = 'Stop'
$project = (Resolve-Path "$PSScriptRoot\..\Outpost.uproject").Path
$out = Join-Path (Split-Path $project) 'Build\Out'
$uat = @('BuildCookRun', "-project=$project", '-noP4', '-utf8output', '-unattended', '-platform=Win64', "-clientconfig=$Config",
    '-build', '-cook', '-stage', '-pak', '-iostore', '-compressed', '-nodebuginfo', '-archive', "-archivedirectory=$out")
if ($Server) { $uat += @('-server', '-serverplatform=Win64', "-serverconfig=$Config") }
& "$Engine\Engine\Build\BatchFiles\RunUAT.bat" @uat
if ($LASTEXITCODE) { throw "Build failed with code $LASTEXITCODE" }
Get-ChildItem $out -Directory | ForEach-Object {
    $mb = (Get-ChildItem $_.FullName -Recurse -File | Measure-Object Length -Sum).Sum / 1MB
    '{0}: {1:N0} MB unpacked' -f $_.Name, $mb
}
