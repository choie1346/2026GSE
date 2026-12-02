@echo off
cd /d "%~dp0"
if not exist "x64\Release\MoonlitOpenWorld.exe" (
    powershell.exe -NoProfile -ExecutionPolicy Bypass -File "%~dp0Build.ps1"
    if errorlevel 1 (
        pause
        exit /b 1
    )
)
start "" "x64\Release\MoonlitOpenWorld.exe"
