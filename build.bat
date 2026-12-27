@echo off
rem Builds BotMod with the Visual Studio 2022 (or 2019) x86 build tools.
cd /d "%~dp0"
set "SRC=%~1"
if "%SRC%"=="" set "SRC=botmod"
set "VS=%ProgramFiles(x86)%\Microsoft Visual Studio"
if exist "%VS%\2022\BuildTools\VC\Auxiliary\Build\vcvars32.bat" (call "%VS%\2022\BuildTools\VC\Auxiliary\Build\vcvars32.bat" >nul) else (call "%VS%\2019\BuildTools\VC\Auxiliary\Build\vcvars32.bat" >nul)
if not exist obj mkdir obj
if not exist bin mkdir bin
cl /nologo /O2 /MT /EHsc /W3 /D_CRT_SECURE_NO_WARNINGS /Foobj\ /LD src\%SRC%.cpp /Fe:bin\botmod.dll /link /IMPLIB:obj\botmod.lib user32.lib || exit /b 1
cl /nologo /O2 /MT /EHsc /W3 /DUNICODE /Foobj\ src\launcher.cpp /Fe:BotModLauncher.exe /link /SUBSYSTEM:WINDOWS user32.lib || exit /b 1
echo BUILD OK
