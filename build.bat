@echo off
rem Builds gridlock.exe with a MinGW-w64 compiler: clang++ from llvm-mingw (about 2 minutes) or g++ from WinLibs or MSYS2 (about 5).
rem To choose one yourself:  set CXX=g++  and run this again.
setlocal
cd /d "%~dp0"

if not defined CXX (
  clang++ -dumpmachine 2>nul | findstr /i "windows-gnu mingw" >nul && set CXX=clang++
)
if not defined CXX (
  where g++ >nul 2>nul && set CXX=g++
)
if not defined CXX (
  echo No compiler found. This gets one, then open a new terminal and try again:
  echo   winget install BrechtSanders.WinLibs.POSIX.UCRT
  exit /b 1
)

if not exist build mkdir build
echo Building with %CXX%. The game is one very big file, so this takes a few minutes...

pushd win
windres gridlock.rc -O coff -o ..\build\res.o || (popd & goto failed)
popd
rem GCC links a manifest of its own unless it finds this empty one first, and two of them do not go together.
type nul > build\empty.cpp
%CXX% -c build\empty.cpp -o build\default-manifest.o || goto failed
%CXX% -std=c++17 -O2 -c win\paint.cpp -o build\paint.o || goto failed
%CXX% -std=c++17 -O2 -c win\platform.cpp -o build\platform.o || goto failed
%CXX% -std=c++17 -O2 -c gridlock.cpp -o build\gridlock.o || goto failed
%CXX% -Bbuild/ build\gridlock.o build\platform.o build\paint.o build\res.o -o gridlock.exe -static -mwindows -Wl,--stack,16777216 -lopengl32 -lgdi32 -lgdiplus -lole32 -lavrt -lwinmm || goto failed

echo Done. Start gridlock.exe
exit /b 0

:failed
echo The build failed.
exit /b 1
