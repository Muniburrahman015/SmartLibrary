@echo off
REM Downloads the two header-only libraries. Run once (needs internet).
cd /d "%~dp0"
if not exist third_party\nlohmann mkdir third_party\nlohmann
curl -L -f -o third_party\httplib.h https://raw.githubusercontent.com/yhirose/cpp-httplib/v0.18.3/httplib.h || goto failed
curl -L -f -o third_party\nlohmann\json.hpp https://github.com/nlohmann/json/releases/download/v3.11.3/json.hpp || goto failed
echo Libraries downloaded. Now run build.bat
pause
exit /b 0
:failed
echo Download failed. Check your internet connection and try again.
pause
exit /b 1
