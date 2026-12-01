# Runs the hidden test scenes of Xadrez VR (-RenderOffscreen, no window, no headset).
# Screenshots and fps.txt go to Saved\ChessTest\<resolution>\.
# Usage: powershell -ExecutionPolicy Bypass -File .\Tools\test.ps1 [-Scenes board,select,promo,black,game,fps] [-Resolution 3440x1440]
param(
	[string[]]$Scenes = @("board", "select", "promo", "black", "game", "fps"),
	[string]$Resolution = "3440x1440",
	[string]$Engine = "C:\Program Files\Epic Games\UE_5.8",
	[string]$Extra = ""
)

$Scenes = $Scenes | ForEach-Object { $_ -split "," } | Where-Object { $_ }
$project = Split-Path $PSScriptRoot -Parent
$uproject = Join-Path $project "ChessVR.uproject"
$editor = Join-Path $Engine "Engine\Binaries\Win64\UnrealEditor.exe"
$width, $height = $Resolution.Split("x")
$out = Join-Path $project "Saved\ChessTest"
$dest = Join-Path $out $Resolution
New-Item -ItemType Directory -Force $dest | Out-Null

$failed = $false
foreach ($scene in $Scenes) {
	$log = "test-$scene-$Resolution-$(Get-Date -Format HHmmss).log"
	$args = @("`"$uproject`"", "-game", "-nohmd", "-RenderOffscreen", "-windowed", "-ForceRes", "-ResX=$width", "-ResY=$height",
		"-ChessTest=$scene", "-unattended", "-nosplash", "-nosound", "-log=$log")
	if ($Extra) { $args += $Extra.Split(" ") }
	$proc = Start-Process $editor -ArgumentList $args -PassThru -Wait
	Write-Host "== $scene ($Resolution): exit $($proc.ExitCode)"
	$lines = Select-String -Path (Join-Path $project "Saved\Logs\$log") -Pattern "CHESSVR:|Fatal error|Ensure condition|Error: " |
		Where-Object { $_.Line -notmatch "CHESSVR: ply" -or $scene -ne "fps" }
	$lines | ForEach-Object { "   " + ($_.Line -replace "^\[[^\]]*\]\[[^\]]*\]", "") }
	if ($proc.ExitCode -ne 0) { $failed = $true }
	Get-ChildItem $out -File | Move-Item -Destination $dest -Force
}
if ($failed) { exit 1 }
