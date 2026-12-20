# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Samviljan
[CmdletBinding()]
param([string]$ExpectedVersion = '')
$ErrorActionPreference = 'Stop'
Set-StrictMode -Version Latest
$root = $PSScriptRoot
$exe = Join-Path $root 'bin\SimRigVideoRouter.exe'
if (-not (Test-Path -LiteralPath $exe -PathType Leaf)) { throw 'Build the program using Build.cmd before packaging.' }
$version = ([System.Diagnostics.FileVersionInfo]::GetVersionInfo($exe).ProductVersion).Trim()
if ($version -notmatch '^\d+\.\d+\.\d+$') { throw "Invalid executable product version: $version" }
if ($ExpectedVersion -and $ExpectedVersion -ne $version) { throw "Release version $ExpectedVersion does not match executable product version $version" }
$dist = Join-Path $root 'dist'
New-Item -ItemType Directory -Force -Path $dist | Out-Null
$portable = Join-Path $dist "SimRigVideoRouter_v${version}_Win64.zip"
$source = Join-Path $dist "SimRigVideoRouter_v${version}_Source.zip"
$checksums = Join-Path $dist 'SHA256SUMS.txt'
$work = Join-Path ([System.IO.Path]::GetTempPath()) ('svr-release-' + [Guid]::NewGuid().ToString('N'))
$binaryStage = Join-Path $work 'Portable'
$sourceStage = Join-Path $work 'SimRigVideoRouter'
try {
    New-Item -ItemType Directory -Path $binaryStage,$sourceStage -Force | Out-Null
    Copy-Item -LiteralPath $exe -Destination $binaryStage
    foreach ($file in @('README-PORTABLE.txt','LICENSE','CHANGELOG.md')) {
        Copy-Item -LiteralPath (Join-Path $root $file) -Destination $binaryStage
    }
    # The corresponding source archive includes build, test and release scripts.
    # Profiles and any private working files are intentionally outside these directories.
    foreach ($file in @('.gitignore','Build.cmd','Build-and-Run.cmd','Create-Release.cmd','Package-Release.ps1','README.md','README-PORTABLE.txt','RELEASING.md','CHANGELOG.md','LICENSE','CMakeLists.txt')) {
        Copy-Item -LiteralPath (Join-Path $root $file) -Destination $sourceStage
    }
    foreach ($dir in @('src','tests','.github')) {
        Copy-Item -LiteralPath (Join-Path $root $dir) -Destination $sourceStage -Recurse
    }
    $pluginSource = Join-Path $sourceStage 'simhub'
    New-Item -ItemType Directory -Path $pluginSource -Force | Out-Null
    foreach ($file in (Get-ChildItem -LiteralPath (Join-Path $root 'simhub') -File)) {
        if ($file.Extension -in @('.cs','.csproj','.ps1','.md','.cmd')) { Copy-Item -LiteralPath $file.FullName -Destination $pluginSource }
    }
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $compression = [System.IO.Compression.CompressionLevel]::Optimal
    foreach ($file in @($portable,$source,$checksums)) { if (Test-Path -LiteralPath $file) { Remove-Item -LiteralPath $file -Force } }
    [System.IO.Compression.ZipFile]::CreateFromDirectory($binaryStage,$portable,$compression,$false)
    [System.IO.Compression.ZipFile]::CreateFromDirectory($sourceStage,$source,$compression,$true)
    $hashLines = foreach ($file in @($portable,$source)) {
        $hash = (Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash.ToLowerInvariant()
        "$hash  $([System.IO.Path]::GetFileName($file))"
    }
    Set-Content -LiteralPath $checksums -Value $hashLines -Encoding ASCII
    Write-Host "Release $version packaged in $dist"
    Write-Host $portable
    Write-Host $source
    Write-Host $checksums
} finally {
    if (Test-Path -LiteralPath $work) { Remove-Item -LiteralPath $work -Recurse -Force }
}
