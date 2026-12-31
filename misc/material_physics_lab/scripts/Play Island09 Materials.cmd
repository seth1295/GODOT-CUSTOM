@echo off
setlocal
set "ROOT=D:\GROK\MaterialPhysicsLab"
"%ROOT%\engine\bin\godot.windows.editor.x86_64.mono.exe" --path "%ROOT%\demo" -- --island %*
