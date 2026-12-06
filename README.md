# SPACE//BR3AKER (C++20 / Direct2D / Win32)

A fast-paced 2D neon arena survival shooter built in pure C++20 with zero external dependencies using Win32, Direct2D, DirectWrite, and a real-time procedural `waveOut` synthesizer.

## Controls
- **WASD / Arrow Keys**: Move ship
- **Mouse**: Aim crosshair
- **Left Click / Space**: Fire cannons
- **Shift / Right Click**: Phase Dash (brief invulnerability)
- **Q / E**: Unleash Nova Pulse (when charged to 100%)
- **1 / 2 / 3** (or Click): Choose upgrade modules between waves
- **Esc / P**: Pause
- **M**: Mute / Unmute procedural SFX

## Build & Run
Run `build.bat` or execute:
```bat
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
build\SpaceBreaker.exe
```

## Project Layout
- `src/main.cpp` — Win32 window, input handling, and high-precision frame loop
- `src/game.h`, `src/game.cpp` — Game state machine, enemy AI, waves, upgrades, high scores
- `src/renderer.h`, `src/renderer.cpp` — Direct2D & DirectWrite neon vector renderer
- `src/audio.h`, `src/audio.cpp` — Multi-voice procedural PCM synthesizer (`waveOut`)
- `src/math_utils.h` — 2D vector math, RNG, and color helpers
- `src/game_types.h` — Entity and state definitions
