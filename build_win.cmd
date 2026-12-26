@echo off
rem Desktop preview and tests. Usage: build_win.cmd [test]  then tools/test.sh runs the checks
setlocal
cd /d "%~dp0"
if not defined VSCMD_VER call "C:\Program Files (x86)\Microsoft Visual Studio\2019\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
if not exist build mkdir build
if "%1"=="test" (
  cl /nologo /std:c++17 /O2 /fp:fast /EHsc /utf-8 /W3 /wd4244 /wd4267 /wd4305 /Fobuild\test_ /Fe:build\test_sim.exe test\test_sim.cpp || exit /b 1
  exit /b 0
)
cl /nologo /std:c++17 /O2 /fp:fast /EHsc /utf-8 /W3 /wd4244 /wd4267 /wd4305 /wd4996 /Fobuild\win_ /Fe:build\preview.exe src\main_win.cpp user32.lib gdi32.lib opengl32.lib
