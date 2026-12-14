@echo off
rem Runs lotest.exe (build.bat first): the pack choice, and the search for the start option list in the real Sims.exe
rem (SIMS_EXE, else the one a folder up) if there is one.
setlocal
cd /d "%~dp0"
if not exist out\lotest.exe (echo Run build.bat first& exit /b 1)
if not defined SIMS_EXE set SIMS_EXE=..\Sims.exe
if exist "%SIMS_EXE%" goto withexe
echo No Sims.exe at %SIMS_EXE%: the search in the real game is skipped
out\lotest.exe
exit /b
:withexe
out\lotest.exe "%SIMS_EXE%"
exit /b
