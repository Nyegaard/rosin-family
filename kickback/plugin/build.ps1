# SPDX-License-Identifier: AGPL-3.0-or-later
# Builds Kickback (VST3 + Standalone) in Release.
# Output: build\Kickback_artefacts\Release\VST3\Kickback.vst3, plus a flat copy in fl-vst3\
$ErrorActionPreference = 'Stop'
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vs = & $vswhere -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath
$cmake = (Get-Command cmake -ErrorAction SilentlyContinue).Source
if (-not $cmake) { $cmake = Join-Path $vs 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe' }

# a JUCE checkout that is already here (this family's, or the Portamancer family's next door), instead of downloading it again
$extra = @()
foreach ($juce in "$PSScriptRoot\..\..\JUCE", "$PSScriptRoot\..\..\..\portamancer-family\JUCE") {
    if (Test-Path $juce) { $extra += "-DFETCHCONTENT_SOURCE_DIR_JUCE=$((Resolve-Path $juce).Path)"; break }
}

& $cmake -S $PSScriptRoot -B "$PSScriptRoot\build" -G "Visual Studio 17 2022" -A x64 @extra
if ($LASTEXITCODE) { exit $LASTEXITCODE }
& $cmake --build "$PSScriptRoot\build" --config Release --parallel
if ($LASTEXITCODE) { exit $LASTEXITCODE }

$flat = "$PSScriptRoot\fl-vst3"
New-Item -ItemType Directory -Force $flat | Out-Null
Copy-Item "$PSScriptRoot\build\Kickback_artefacts\Release\VST3\Kickback.vst3\Contents\x86_64-win\Kickback.vst3" "$flat\Kickback.vst3" -Force
Write-Host "Flat VST3 copied to $flat"
exit 0
