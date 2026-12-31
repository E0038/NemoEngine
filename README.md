# Engine Upc

This is a 3D engine written in C++ using DirectX 12. for educational purposes.

## License
This project is licensed under the GPLv3 License - see the [LICENSE](LICENCE.md) file for details.

## Project structure
The project is structured as follows:
- `Source/` — engine source code (C++23, DirectX 12, Windows only).
  - `Source/dx12/` — DirectX 12 backend modules (resources, descriptors, render targets, shaders).
  - `Source/core/` — core game objects (`Scene`, `GameObject`, `Model`, `Material`, `Light`).
  - `Source/input/` — keyboard, mouse, and gamepad input modules.
  - `Source/imgui/` — ImGui integration and UI modules.
  - `Source/scenes/` — Scenes folder / new exercises implemented as scenes.
  - `Source/shaders/` — HLSL shaders. **Important Note**: I'm using row_major in the shaders this is different from the references so no Transpose in the cpp but make sure to declare the types in the shader as row_major.
  - `Source/3rdParty/` — vendored third-party libraries (ImGui, ImGuizmo, DirectXTex, tinygltf, etc.).
- `Game/` — runtime assets and the built executable.
- `cmake/` — CMake helper files (`dependencies.cmake`, `shaders.cmake`). External dependencies (DirectXMath, WinPixEventRuntime) are fetched automatically by CMake.
- `engine.cmake` — main build configuration (source list, compiler flags, PCH).
- `CMakeLists.txt` — root CMake entry point.


## Getting Started
To build you can choose 2 ways to build the project one using the cmake configuration on the root or the Visual Studio solution file located in the Sources the preferred way for me, it's with cmake but the class requirement say that should work with VS, so I leave both for now.

All extra dependencies are fetched automatically by CMake (DirectXMath and WinPixEventRuntime)

To get started, clone the repository and with the submodules using git:
````
git clone https://github.com/E0038/NemoEngine.git
````
## Building
### With Cmake (non Visual Studio editors or automated builds)
- Configure and build manually:
  ```
  cmake -B build -S . -DCMAKE_BUILD_TYPE=Release
  ```
### With Visual Studio
- Open `Source/Engine.sln` in Visual Studio.

## Notes

### Camera controls

- **Keyboard**: WASD or Arrow keys to move, Shift to increase speed, Ctrl to look around. "f" to focus on the texture object
- **Mouse**: scroll wheel to zoom. Ctrl + Left click to rotate
- **Gamepad**: Left stick to move, right stick to look around, triggers to move up/down.
