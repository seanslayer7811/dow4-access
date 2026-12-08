@echo off
setlocal
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
cd /d "%~dp0"
if not exist build mkdir build
ml64 /nologo /c /Fobuild\proxy.obj src\proxy.asm >build\compile.log 2>&1
if errorlevel 1 (type build\compile.log & exit /b 1)
cl /nologo /std:c++17 /EHsc /utf-8 /O2 /MT /W3 /LD src\*.cpp build\proxy.obj /Fobuild\ /Febuild\version.dll /link /DEF:src\version.def user32.lib ole32.lib /IMPLIB:build\version.lib >build\compile.log 2>&1
if errorlevel 1 (type build\compile.log & exit /b 1)
echo Built build\version.dll
