@echo off
setlocal
powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%~dp0scripts\powershell\build.ps1"
set "taskExitCode=%ERRORLEVEL%"
if not "%taskExitCode%"=="0" echo STELLAR build failed. See the error above.
if /I not "%~1"=="--no-pause" pause
exit /b %taskExitCode%
