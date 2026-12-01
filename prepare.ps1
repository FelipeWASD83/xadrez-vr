# Gets Xadrez VR ready to play: generates the textures and sounds, compiles the C++ and imports
# the pieces, textures and sounds and creates the materials and the map inside Unreal.
# Run after cloning and after changing the C++.
# Usage: powershell -ExecutionPolicy Bypass -File .\prepare.ps1
param(
	[string]$Engine = "C:\Program Files\Epic Games\UE_5.8"
)

$ErrorActionPreference = "Stop"
$project = $PSScriptRoot
$uproject = Join-Path $project "ChessVR.uproject"

if (-not (Test-Path (Join-Path $Engine "Engine\Binaries\Win64\UnrealEditor.exe"))) {
	Write-Error "Unreal 5.8 not found at $Engine (pass -Engine <folder>)."
}

Write-Host "Generating textures and sounds..."
python (Join-Path $project "Tools\make_assets.py")
if ($LASTEXITCODE -ne 0) { Write-Error "make_assets.py failed ($LASTEXITCODE)." }

Write-Host "Compiling the C++..."
& (Join-Path $Engine "Engine\Build\BatchFiles\Build.bat") ChessVREditor Win64 Development "-Project=$uproject" -WaitMutex -NoHotReload
if ($LASTEXITCODE -ne 0) { Write-Error "Build failed ($LASTEXITCODE)." }

Write-Host "Importing assets..."
# Forward slashes: Unreal reads "\x" in "\xadrez-vr" as a hex escape.
$script = (Join-Path $project "Tools\create_content.py").Replace("\", "/")
$cmd = Join-Path $Engine "Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
& $cmd $uproject -run=pythonscript "-script=$script" -unattended -nosplash -nopause -nullrhi -stdout -FullStdOutLogOutput | Select-String "CHESSVR:|Error" | ForEach-Object { $_.Line }
if ($LASTEXITCODE -ne 0) { Write-Error "create_content.py failed ($LASTEXITCODE)." }

Write-Host "Ready. To play: play.bat"
