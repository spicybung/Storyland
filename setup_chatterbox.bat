@echo off
setlocal
set "STORYLAND_VOICE_SETUP_EXIT=1"
where powershell.exe >nul 2>nul
if errorlevel 1 goto missing_powershell
powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File "%~dp0setup_chatterbox.ps1" %*
set "STORYLAND_VOICE_SETUP_EXIT=%ERRORLEVEL%"
goto finished

:missing_powershell
echo ERROR: Windows PowerShell is required to open Chatterbox setup.

:finished
echo.
if not "%STORYLAND_VOICE_SETUP_EXIT%"=="0" echo Chatterbox setup did not finish. Read the error above.
pause
exit /b %STORYLAND_VOICE_SETUP_EXIT%
