@echo off
rem Opens Xadrez VR. With the headset connected (Virtual Desktop or Link) it starts in VR;
rem without it, it opens on the monitor and is played with the mouse.
rem play.bat dx12 uses DirectX 12 instead of Vulkan, if VR ever fails to start on Vulkan.
set RHI=-vulkan
if /I "%1"=="dx12" set RHI=-dx12
start "" "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" "%~dp0ChessVR.uproject" -game -vr %RHI% -windowed -ResX=1920 -ResY=1080
