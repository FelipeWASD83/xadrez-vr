# Compiles the editor module only (no asset import). Usage: powershell -ExecutionPolicy Bypass -File .\Tools\build.ps1
param([string]$Engine = "C:\Program Files\Epic Games\UE_5.8")
$project = Split-Path $PSScriptRoot -Parent
& (Join-Path $Engine "Engine\Build\BatchFiles\Build.bat") ChessVREditor Win64 Development "-Project=$(Join-Path $project 'ChessVR.uproject')" -WaitMutex -NoHotReload
exit $LASTEXITCODE
