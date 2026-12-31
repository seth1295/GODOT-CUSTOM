@echo off
setlocal
echo Launch requested by PCMCP on %DATE% at %TIME% > "D:\GROK\MaterialPhysicsLab\qa\bridge-launch.txt"
start "MaterialPhysicsLab verification" powershell.exe -NoProfile -NoExit -File "D:\GROK\MaterialPhysicsLab\staging\scripts\integrate_after_baseline.ps1" -WaitForBaseline
exit /b %errorlevel%