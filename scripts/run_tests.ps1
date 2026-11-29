$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path -Parent $PSScriptRoot
$msysUcrtBin = 'C:\msys64\ucrt64\bin'
if (Test-Path (Join-Path $msysUcrtBin 'g++.exe')) {
  # Prefer the matching MSYS2 DLLs over similarly named copies shipped with
  # graphics/video tools or the Android NDK on PATH.
  $env:PATH = "$msysUcrtBin;$env:PATH"
}
$buildDirectory = Join-Path $projectRoot '.build'
New-Item -ItemType Directory -Force -Path $buildDirectory | Out-Null
$testExecutable = Join-Path $buildDirectory 'test_reminder.exe'

g++ -std=c++17 -Wall -Wextra -Werror `
  -I (Join-Path $projectRoot 'include') `
  (Join-Path $projectRoot 'test\test_reminder\test_main.cpp') `
  -o $testExecutable
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

& $testExecutable
exit $LASTEXITCODE
