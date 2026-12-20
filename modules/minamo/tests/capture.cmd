@echo off
setlocal
cd /d "%~dp0..\..\.."
set "godot=bin\godot.windows.template_debug.x86_64.exe"
if not exist "%godot%" exit /b 2
if exist "..\frames\0000.png" (
 echo Existing capture directory contains frames. Choose a fresh output location.
 exit /b 3
)
"%godot%" --path modules\minamo\demo --rendering-driver vulkan --audio-driver Dummy --resolution 960x540 --fixed-fps 30 --quit-after 1400 -- --capture > ..\capture.log 2>&1
if errorlevel 1 exit /b 4
if not exist "..\frames\1109.png" exit /b 5
for /f "delims=" %%i in ('python -c "import imageio_ffmpeg as f; print(f.get_ffmpeg_exe())"') do set "ffmpeg=%%i"
"%ffmpeg%" -loglevel error -n -framerate 30 -start_number 0 -i "..\frames\%%04d.png" -frames:v 1110 -c:v libx264 -threads 3 -preset veryfast -crf 16 -pix_fmt yuv420p -movflags +faststart "..\Minamo-native.mp4"
if errorlevel 1 exit /b 6
"%ffmpeg%" -loglevel error -i "..\Minamo-native.mp4" -f null -
