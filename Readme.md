# Lazy Runner

A 2D platform running game built from scratch in **C++17**, the C++ standard library, and the **Win32 API** with zero third-party libraries.

## Features
- **320 × 180** pixel-art software framebuffer with aspect-ratio-preserving scaling and letterboxing
- **120 Hz** fixed-timestep game loop using `QueryPerformanceCounter`
- Responsive movement with **coyote time**, **jump buffering**, and **variable jump height**
- **3 Campaign levels** (`level1.txt`–`level3.txt`) with checkpoints, coins, spikes, patrolling enemies, stomping, and best-time saving
- **Endless mode** auto-runner stitched from **12 seamless hand-made chunks** with ramping speed and high-score tracking
- **Built-in Level Editor** (paint/erase tiles, save/load `custom.txt`, instant playtest)
- **Uncompressed 24-bit BMP** sprite & bitmap font loader with magenta transparency and horizontal flipping
- **Win32 `waveOut` PCM WAV audio mixer** mixing looping music and simultaneous sound effects
- **Asset packer** (`assets/assets.pak`) with loose-file override and clear missing-asset error dialogs
- Parallax backgrounds, particles, and screen shake

## Project Layout
```text
src/platform/   Win32 window, input, timer, waveOut audio mixer (only place with windows.h)
src/engine/     Math, 24-bit BMP loader, clipped renderer, bitmap font, asset pack store
src/game/       Tilemap/collision, entities, campaign, endless mode, menus, level editor
tools/          Asset generator (BMPs + WAVs) and asset packer
assets/         Sprites, audio, levels, endless chunks, assets.pak
```

## Build & Run
Run `build.bat` (auto-detects MSVC `cl` or MinGW `g++`):
```powershell
.\build.bat
.\runner.exe
```

## Controls
- **Move:** `Left`/`Right` or `A`/`D`
- **Jump:** `Space`, `Up`, `W`, or `Z` (tap for short hop, hold for high jump)
- **Pause:** `P` or `Esc`
- **Restart:** `R`
- **Mute audio:** `M`
- **Level Editor:** `1`–`8` select brush (`# . P C E ^ F S`), Left-click paint, Right-click erase, `A`/`D` or arrows scroll, `S` save `custom.txt`, `L` load `custom.txt`, `P`/`Enter` playtest
