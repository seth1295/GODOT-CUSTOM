@echo off
setlocal
cd /d "%~dp0..\..\.."
set "godot=bin\godot.windows.template_debug.x86_64.exe"
if not exist "%godot%" exit /b 2
"%godot%" --headless --path modules\minamo\demo --script headless.gd > ..\native-test.log 2>&1
if errorlevel 1 exit /b 3
"%godot%" --rendering-driver vulkan --audio-driver Dummy --resolution 480x270 --path modules\minamo\demo --script native_checks.gd > ..\native-grid.log 2>&1
if errorlevel 1 exit /b 4
"%godot%" --path modules\minamo\demo --rendering-driver vulkan --audio-driver Dummy --resolution 960x540 --quit-after 200 -- --review > ..\native-review.log 2>&1
if errorlevel 1 exit /b 5
"%godot%" --path modules\minamo\demo --rendering-driver vulkan --audio-driver Dummy --resolution 960x540 --quit-after 500 -- --weather --extended --checks > ..\native-weather.log 2>&1
if errorlevel 1 exit /b 6
findstr /C:"PASS weather" ..\native-weather.log > nul || exit /b 7
echo PASS native acceptance
