@echo off
setlocal
set "R=%~1"
set "E=%R%\engine"
set "QA=%R%\qa"
if not exist "%QA%" mkdir "%QA%"
set "VSW=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
"%VSW%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath > "%QA%\vs.txt"
set /p "VS=" < "%QA%\vs.txt"
if not exist "%VS%\VC\Auxiliary\Build\vcvars64.bat" exit /b 91
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 92
pushd "%QA%"
cl /nologo /EHsc /std:c++17 /O2 /W4 /I"%E%\modules\material_physics" "%E%\modules\material_physics\material_domain.cpp" "%E%\modules\material_physics\material_archive.cpp" "%E%\modules\material_physics\material_pages.cpp" "%E%\modules\material_physics\material_journal.cpp" "%E%\misc\material_physics_lab\tests\mechanics.cpp" /Fe:mechanics.exe > native-compile.log 2>&1
if errorlevel 1 exit /b 93
set "CASE=%QA%\core-%RANDOM%-%RANDOM%.sqlite"
mechanics.exe "%CASE%" > native-tests.log 2>&1
if errorlevel 1 exit /b 94
mechanics.exe "%CASE%" crash >> native-tests.log 2>&1
if not "%ERRORLEVEL%"=="73" exit /b 95
mechanics.exe "%CASE%" recover >> native-tests.log 2>&1
exit /b %ERRORLEVEL%
