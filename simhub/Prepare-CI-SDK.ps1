# SPDX-License-Identifier: GPL-3.0-only
# Copyright (C) 2026 Samviljan
# CI-only: obtain the exact official public SimHub installer in an ephemeral
# Windows runner. Never upload the installer, its SDK DLLs or configuration.
[CmdletBinding()]
param([Parameter(Mandatory)][string]$Destination)
$ErrorActionPreference = 'Stop'
if ($env:GITHUB_ACTIONS -ne 'true') { throw 'This script is for a disposable GitHub Actions runner only. Use your existing SimHub installation locally.' }
$version = '9.13.13'
$name = "SimHub.$version.zip"
$release = Invoke-RestMethod -Uri "https://api.github.com/repos/SHWotever/SimHub/releases/tags/$version"
$asset = @($release.assets | Where-Object { $_.name -eq $name })
if ($asset.Count -ne 1) { throw "Official release asset $name not found." }
$expected = "https://github.com/SHWotever/SimHub/releases/download/$version/$name"
if ($asset[0].browser_download_url -ne $expected) { throw 'Unexpected installer origin.' }
if ($asset[0].digest -notmatch '^sha256:[0-9a-f]{64}$') { throw 'No official release SHA-256 digest; refusing unattended installation.' }
$work = Join-Path $env:RUNNER_TEMP 'svr-official-simhub'
New-Item -ItemType Directory -Force $work | Out-Null
$zip = Join-Path $work $name
Invoke-WebRequest -Uri $expected -OutFile $zip
$actual = (Get-FileHash -LiteralPath $zip -Algorithm SHA256).Hash.ToLowerInvariant()
if ("sha256:$actual" -ne $asset[0].digest) { throw 'Official installer archive digest mismatch.' }
$unpacked = Join-Path $work 'unpacked'
Expand-Archive -LiteralPath $zip -DestinationPath $unpacked -Force
$setup = @(Get-ChildItem -LiteralPath $unpacked -Filter '*.exe' -Recurse | Where-Object { $_.Name -match '(?i)setup' })
if ($setup.Count -ne 1) { throw 'Expected a single SimHub setup executable.' }
Write-Host "Installing verified official SimHub $version into the disposable runner."
$process = Start-Process -FilePath $setup[0].FullName -ArgumentList @('/VERYSILENT','/SUPPRESSMSGBOXES','/NORESTART','/SP-','/NOICONS',"/DIR=`"$Destination`"") -PassThru -Wait
if ($process.ExitCode -ne 0) { throw "Installer exit code: $($process.ExitCode)" }
if (!(Test-Path (Join-Path $Destination 'SimHub.Plugins.dll'))) { throw 'Missing SDK DLL after installation.' }
