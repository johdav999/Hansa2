# Hansa 2

Hansa 2 is a Windows game built on the native WebEngine desktop host. The first playable scene, **Harbor Run**, lets you sail a trading boat between two piers.

Sail to the amber pier and press **E** to load a crate. Take it to the green pier and press **E** to deliver it. Use **WASD** or the **arrow keys** to sail, and press **R** to restart the route.

## Build on Windows

You need Windows x64 with a Direct3D 12 GPU and driver, Git, Python 3.12+, and Visual Studio 2026 with the **Desktop development with C++** workload and Windows SDK. The included preset uses the Visual Studio 2026 generator, available in CMake 4.2 and newer.

```powershell
git clone --recurse-submodules https://github.com/johdav999/Hansa2.git
cd Hansa2
powershell -ExecutionPolicy Bypass -File .\external\WebEngine\scripts\setup-windows.ps1
cmake --preset windows
cmake --build --preset windows-release --parallel 4
.\build\windows\Release\Hansa2.exe
```

For an existing clone, use `git submodule update --init` to check out the pinned WebEngine revision. The WebEngine setup script verifies and installs its Windows SDK packages, and CMake fetches the pinned Jolt dependency during configuration. The game uses WebEngine's direct Direct3D 12 backend. CMake stages the required DLLs and font next to the executable.

## Verify the desktop build

Run this on a Windows desktop session with Direct3D 12 available:

```powershell
.\build\windows\Release\Hansa2.exe --smoke build/harbor-run.ppm
```

The smoke check requires frames presented by Direct3D 12, verifies that cargo cannot be delivered before pickup, sails the full route, checks restart, and captures the harbor as a PPM image.

Game rules and scene assembly live in `src/main.cpp`. The `external/WebEngine` Git submodule provides the native window, rendering, input, GUI, and frame loop.
