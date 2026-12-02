# Joltik 3D Model

A C++ OpenGL graphics project that displays a Joltik model with a GLFW window and an ImGui control panel.

## Download and run (Windows)

For a ready-to-run Windows build, download `CG-Windows-x64.zip` from the latest [GitHub Release](https://github.com/ChrisOfRivia/Computer-Graphics-Joltik-Model/releases/latest), extract it, and run `CG.exe`. Keep the `resources` folder beside the executable; it contains the model, shaders, and textures the program loads at runtime. The ZIP also contains the required Assimp runtime DLLs.

The release is a 64-bit Windows build. Windows may require the **Microsoft Visual C++ 2015–2022 Redistributable (x64)** if it is not already installed.

## Build from source (Windows)

Requirements:

- Visual Studio 2022 or Build Tools with the **Desktop development with C++** workload
- CMake 3.14 or newer
- Git
- [vcpkg](https://learn.microsoft.com/vcpkg/get_started/get-started) available as the `VCPKG_ROOT` environment variable

From PowerShell at the repository root, configure and build with:

```powershell
cmake -S . -B build -A x64 `
  "-DCMAKE_TOOLCHAIN_FILE=$env:VCPKG_ROOT\scripts\buildsystems\vcpkg.cmake" `
  -DVCPKG_TARGET_TRIPLET=x64-windows
cmake --build build --config Release
```

CMake uses the root `vcpkg.json` manifest to install Assimp. Other libraries (GLFW, GLM, GLAD, and ImGui) are fetched during CMake configuration. Run `build\src\CG.exe`; CMake copies the required `resources` directory beside it. The release ZIP also includes the runtime DLLs installed by vcpkg.

## Create a release

Pushing a version tag such as `v1.0.0` triggers the Windows release workflow. It builds the app and attaches `CG-Windows-x64.zip` to a GitHub Release. The archive contains `CG.exe` and the required `resources` folder.

## Controls

See the on-screen ImGui panel for the available controls.
