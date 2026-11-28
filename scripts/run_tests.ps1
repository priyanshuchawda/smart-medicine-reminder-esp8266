$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path -Parent $PSScriptRoot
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
