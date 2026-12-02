@echo off
setlocal
cd /d "%~dp0"
set SG_CHARACTER_STUDIO=1
set SG_STUDIO_KIND=-1
start "" "x64\Release\MoonlitOpenWorld.exe"
endlocal