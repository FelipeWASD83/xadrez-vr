# Builds and runs the chess rules tests (perft, SAN, endings) with MSVC, outside Unreal.
# Usage: powershell -ExecutionPolicy Bypass -File .\Tools\test-rules.ps1
$ErrorActionPreference = "Stop"
$project = Split-Path $PSScriptRoot -Parent
$out = Join-Path $project "Saved\rules-test"
New-Item -ItemType Directory -Force $out | Out-Null

$vcvars = "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
$sources = "`"$project\Tests\rules_test.cpp`" `"$project\Source\ChessVR\Private\Chess\ChessRules.cpp`""
$exe = Join-Path $out "rules_test.exe"

cmd /c "`"$vcvars`" >nul && cl /nologo /std:c++17 /O2 /EHsc /W4 /WX $sources /Fe`"$exe`" /Fo`"$out\\`""
if ($LASTEXITCODE -ne 0) { Write-Error "Build failed ($LASTEXITCODE)." }
& $exe
exit $LASTEXITCODE
