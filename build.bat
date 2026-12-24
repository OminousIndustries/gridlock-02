@echo off
setlocal enabledelayedexpansion

set "CXX="
where clang++ >nul 2>&1
if not errorlevel 1 (
  for /f "delims=" %%T in ('clang++ -dumpmachine 2^>nul') do (
    echo %%T | findstr /i "mingw" >nul 2>&1
    if not errorlevel 1 if not defined CXX set "CXX=clang++"
  )
)

if not defined CXX (
  for /d %%D in ("%LOCALAPPDATA%\Microsoft\WinGet\Packages\MartinStorsjo.LLVM-MinGW.UCRT_*") do (
    for /f "delims=" %%F in ('dir /b /s "%%D\clang++.exe" 2^>nul') do (
      if not defined CXX (
        set "CXX=%%F"
        set "PATH=%%~dpF;!PATH!"
      )
    )
  )
)

if not defined CXX (
  where g++ >nul 2>&1
  if not errorlevel 1 (
    for /f "delims=" %%T in ('g++ -dumpmachine 2^>nul') do (
      echo %%T | findstr /i "mingw" >nul 2>&1
      if not errorlevel 1 if not defined CXX set "CXX=g++"
    )
  )
)

if not defined CXX (
  echo No suitable MinGW C++ compiler found. Install LLVM-MinGW with:
  echo   winget install MartinStorsjo.LLVM-MinGW.UCRT
  exit /b 1
)

echo Compiling GRIDLOCK '02 for Windows with %CXX%...
"%CXX%" -std=c++17 -O2 -mwindows -static -Wno-deprecated-declarations gridlock.cpp -o gridlock.exe ^
  -lopengl32 -lgdi32 -luser32 -ld2d1 -ldwrite -lwindowscodecs -lole32 -luuid -lwinmm -ldwmapi -lshell32
if errorlevel 1 (
  echo Build FAILED.
  exit /b 1
)
echo Build SUCCEEDED: gridlock.exe
