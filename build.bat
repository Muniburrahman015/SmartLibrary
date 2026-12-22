@echo off
cd /d "%~dp0"
if not exist third_party\httplib.h goto nolibs
if not exist third_party\nlohmann\json.hpp goto nolibs
for /f "delims=" %%T in ('g++ -dumpmachine 2^>NUL') do set COMPILER_TARGET=%%T
for /f "tokens=3" %%T in ('g++ -v 2^>^&1 ^| findstr /C:"Thread model:"') do set THREAD_MODEL=%%T
if /I not "%COMPILER_TARGET%"=="x86_64-w64-mingw32" goto badcompiler
if /I not "%THREAD_MODEL%"=="posix" goto badcompiler
echo Compiling (this can take a minute)...
g++ -std=c++17 -O2 -Wall -D_WIN32_WINNT=0x0A00 -Ithird_party -Ibackend backend\main.cpp -o smartlibrary.exe -lws2_32 -static
if errorlevel 1 goto failed
echo Built smartlibrary.exe. Now run run.bat
pause
exit /b 0
:nolibs
echo Libraries missing. Run setup-libs.bat first.
pause
exit /b 1
:badcompiler
echo This project requires 64-bit MinGW-w64 with the POSIX thread model.
echo Install the MSYS2 UCRT64 GCC package and add its bin folder to PATH.
pause
exit /b 1
:failed
echo Compilation failed. See the messages above.
pause
exit /b 1
