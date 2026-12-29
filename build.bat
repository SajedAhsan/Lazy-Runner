@echo off
setlocal

if not exist assets\sprites mkdir assets\sprites
if not exist assets\audio mkdir assets\audio
if not exist assets\levels\chunks mkdir assets\levels\chunks
if not exist build mkdir build

where cl >nul 2>nul
if %ERRORLEVEL%==0 (
    echo Building with MSVC...
    cl /std:c++17 /EHsc /O2 /Fe:build\generate_assets.exe tools\generate_assets.cpp
    if errorlevel 1 exit /b 1
    build\generate_assets.exe
    if errorlevel 1 exit /b 1

    cl /std:c++17 /EHsc /O2 /Isrc /Fe:build\pack_assets.exe tools\pack_assets.cpp src\engine\pack.cpp
    if errorlevel 1 exit /b 1
    build\pack_assets.exe
    if errorlevel 1 exit /b 1

    cl /std:c++17 /EHsc /O2 /Isrc /Fe:runner.exe ^
        src\main.cpp ^
        src\platform\platform.cpp ^
        src\platform\audio.cpp ^
        src\engine\image.cpp ^
        src\engine\renderer.cpp ^
        src\engine\font.cpp ^
        src\engine\pack.cpp ^
        src\game\level.cpp ^
        src\game\game.cpp ^
        user32.lib gdi32.lib winmm.lib /link /SUBSYSTEM:WINDOWS /ENTRY:mainCRTStartup
    if errorlevel 1 exit /b 1
    echo Build complete: runner.exe
    exit /b 0
)

where g++ >nul 2>nul
if %ERRORLEVEL%==0 (
    echo Building with g++...
    g++ -std=c++17 -O2 -Wall -Wextra tools\generate_assets.cpp -o build\generate_assets.exe
    if errorlevel 1 exit /b 1
    build\generate_assets.exe
    if errorlevel 1 exit /b 1

    g++ -std=c++17 -O2 -Wall -Wextra -Isrc tools\pack_assets.cpp src\engine\pack.cpp -o build\pack_assets.exe
    if errorlevel 1 exit /b 1
    build\pack_assets.exe
    if errorlevel 1 exit /b 1

    g++ -std=c++17 -O2 -Wall -Wextra -Isrc ^
        src\main.cpp ^
        src\platform\platform.cpp ^
        src\platform\audio.cpp ^
        src\engine\image.cpp ^
        src\engine\renderer.cpp ^
        src\engine\font.cpp ^
        src\engine\pack.cpp ^
        src\game\level.cpp ^
        src\game\game.cpp ^
        -lgdi32 -luser32 -lwinmm -mwindows -o runner.exe
    if errorlevel 1 exit /b 1
    echo Build complete: runner.exe
    exit /b 0
)

echo Error: No C++ compiler (cl or g++) found on PATH.
exit /b 1
