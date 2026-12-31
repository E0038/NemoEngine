# Contributing

Thanks for your interest in contributing to NemoEngine! This guide covers the project layout and the branching workflow.

## Project structure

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

## Branching workflow

- **`master`** — stable, released versions only. Only updated when a release has been tested.
- **`devel`** — integration branch where completed features are merged and tested together.
- **Feature branches** — one branch per feature, branched from `devel`, e.g. `feature/load-duck`

Avoid committing directly to `master` or `devel`; always go through a feature branch.

## Building

### With Cmake (non Visual Studio editors or automated builds)
- Configure and build manually:
  ```
  cmake -B build -S . -DCMAKE_BUILD_TYPE=Release
  ```
### With Visual Studio
- Open `Source/Engine.sln` in Visual Studio.

New source files must be added to the `add_executable` list in `engine.cmake` so they are compiled.

## Guidelines

- Do not commit build output or generated files (`*.exe`, `*.dll`, `*.cso`, `*.pdb`, `build/`).
- For now the Assets are not included in the repository the folder Game contains the folder structure but not the files if required to add them use git-lfs
- Make sure the project builds cleanly in both your target configuration and `devel` before merging.
