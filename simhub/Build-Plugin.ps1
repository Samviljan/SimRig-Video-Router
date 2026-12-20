# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Samviljan
[CmdletBinding()]
param([string]$SimHubDir = "${env:ProgramFiles(x86)}\SimHub")
$ErrorActionPreference = 'Stop'
if (!(Test-Path -LiteralPath (Join-Path $SimHubDir 'SimHub.Plugins.dll'))) { throw "SimHub SDK not found in $SimHubDir. Pass -SimHubDir with your installed SimHub path." }
$msbuild = Get-Command MSBuild.exe -ErrorAction SilentlyContinue
if ($msbuild) { $exe = $msbuild.Source }
else {
    $vswhere = Join-Path "${env:ProgramFiles(x86)}" 'Microsoft Visual Studio\Installer\vswhere.exe'
    if (!(Test-Path $vswhere)) { throw 'MSBuild is required. Install Visual Studio with .NET desktop development and the .NET Framework 4.8 targeting pack.' }
    $exe = & $vswhere -latest -products '*' -requires Microsoft.Component.MSBuild -find 'MSBuild\**\Bin\MSBuild.exe' | Select-Object -First 1
}
if (!$exe) { throw 'MSBuild.exe was not found.' }
& $exe (Join-Path $PSScriptRoot 'SimRigVideoRouter.SimHub.csproj') /t:Rebuild /p:Configuration=Release "/p:SimHubDir=$SimHubDir" /verbosity:minimal
if ($LASTEXITCODE -ne 0) { throw "Plugin build failed ($LASTEXITCODE)." }
$dll = Join-Path $PSScriptRoot 'bin\Release\SimRigVideoRouter.SimHub.dll'
if (!(Test-Path $dll)) { throw 'Plugin output missing.' }
$dist = Join-Path (Split-Path $PSScriptRoot) 'dist'
New-Item -ItemType Directory -Force $dist | Out-Null
$zip = Join-Path $dist 'SimRigVideoRouter_v1.1.0_SimHubPlugin_preview.zip'
if (Test-Path $zip) { Remove-Item -LiteralPath $zip -Force }
Compress-Archive -LiteralPath @($dll,(Join-Path $PSScriptRoot 'README.md'),(Join-Path (Split-Path $PSScriptRoot) 'LICENSE')) -DestinationPath $zip
Write-Host "Built: $dll"
Write-Host "Packaged: $zip"
Write-Host 'No SimHub SDK DLLs or user configuration were copied into the package.'
