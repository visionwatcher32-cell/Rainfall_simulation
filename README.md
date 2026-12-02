# Rainfall and Rainbow Animation

A 2D village weather animation written in C++ with OpenGL, GLU, and FreeGLUT. The scene features animated rain, adjustable wind, puddle ripples, drifting clouds, hills, a village house, and a weather-responsive rainbow.

## Requirements

- C++11 compiler
- CMake 3.16 or newer
- OpenGL and GLU development libraries
- FreeGLUT development package

## Build

Configure CMake with FreeGLUT installed and available to `find_package`:

```powershell
cmake -S . -B build
cmake --build build --config Release
```

Run `build/rainfall_rainbow` (on Windows, `build/Release/rainfall_rainbow.exe` when using a multi-configuration generator).

## Controls

Use the right-side panel sliders to set rain intensity, wind direction and strength, and rainbow intensity. The panel also includes pause/resume and scene reset controls. Press `Esc` to exit.
