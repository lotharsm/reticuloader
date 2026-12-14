@echo off
rem Builds into out\: reticuloader.exe (32-bit) and lotest.exe (its test), with MSVC. Hybrid CRT: the VC runtime
rem linked in (/MT) and the C runtime library from Windows' ucrtbase.dll (Windows 10 and later, Wine/Proton built
rem in), so nothing has to be installed.
rem Needs Visual Studio 2017 or newer (any edition, or the Build Tools) with the C++ x86 build tools, found with
rem vswhere. Run it from anywhere, or from an x86 developer command prompt.
setlocal
cd /d "%~dp0"

if /i "%VSCMD_ARG_TGT_ARCH%"=="x86" goto build
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" goto novs
set "VSDIR="
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSDIR=%%i"
if not defined VSDIR goto novs
rem vcvars32.bat looks for vswhere.exe on PATH
set "PATH=%PATH%;%ProgramFiles(x86)%\Microsoft Visual Studio\Installer"
call "%VSDIR%\VC\Auxiliary\Build\vcvars32.bat" >nul || exit /b 1

:build
if not exist out mkdir out
cl /nologo /O2 /MT /EHsc /std:c++17 /W3 /DUNICODE /D_UNICODE reticuloader.cpp /Fo:out\ /Fe:out\reticuloader.exe user32.lib gdi32.lib comctl32.lib shell32.lib /link /SUBSYSTEM:WINDOWS /MANIFEST:EMBED /NODEFAULTLIB:libucrt.lib ucrt.lib || exit /b 1
cl /nologo /O2 /MT /EHsc /std:c++17 /W3 /DUNICODE /D_UNICODE lotest.cpp /Fo:out\ /Fe:out\lotest.exe || exit /b 1
exit /b 0

:novs
echo Visual Studio with the C++ x86 build tools was not found.
exit /b 1
