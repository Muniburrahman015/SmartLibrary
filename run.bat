@echo off
cd /d "%~dp0"
if not exist smartlibrary.exe (
  echo Run build.bat first.
  pause
  exit /b 1
)
start "" http://localhost:8080
smartlibrary.exe
pause
