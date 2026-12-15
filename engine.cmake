add_subdirectory(Source/3rdParty/DirectXTex)

set(CMAKE_WIN32_EXECUTABLE ON)
set(CMAKE_CXX_COMPILER_ID "MSVC")
set(MSVC_VERSION VS 18.0)
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_ARCHIVE_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
set(CMAKE_LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/lib")
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/bin")
set(VCPKG_TARGET_TRIPLET ON)

set(ENABLE_CODE_ANALYSIS ON)

set(BUILD_TEST_TEMPLATE ON)

if (NOT BUILD_TEST_TEMPLATE)
    set(ENABLE_CODE_ANALYSIS OFF)
endif ()

# ---------------------------------------------------------------------------
# Include paths
# ---------------------------------------------------------------------------
include_directories(Source)
include_directories(Source/3rdParty/ImGuizmo)
include_directories(Source/3rdParty/tinygltf)
include_directories(Source/3rdParty/imgui-docking)
include_directories(Source/3rdParty/DirectXTex)

# Cmake compiles the shaders automatically but uses the legacy compiler
# I did not found an option to make use the dxc instead. so i add it with custom commands
include(cmake/shaders.cmake)

# ---------------------------------------------------------------------------
# Executable
# ---------------------------------------------------------------------------
add_executable(${PROJECT_NAME} WIN32
#        Source/d3dx12.h
        Source/Engine.rc
        Source/Engine.cpp
        Source/Engine.h
        Source/dx12/debug/debug_draw.hpp
        Source/dx12/debug/DebugDrawPass.cpp
        Source/dx12/debug/DebugDrawPass.h

        Source/framework.h
        Source/Globals.cpp
        Source/Globals.h
        Source/Module.h
        Source/par_shapes.h
        Source/input/PlatformHelpers.h
        Source/dx12/util/ReadData.h
        Source/Resource.h
        Source/dx12/util/SimpleMath.cpp
        Source/dx12/util/SimpleMath.h
        Source/dx12/util/SimpleMath.inl
        Source/targetver.h

        Source/dx12/ModuleD3D12.cpp
        Source/dx12/ModuleD3D12.h
        Source/dx12/ModuleResources.cpp
        Source/dx12/ModuleResources.h

        Source/input/ModuleInput.cpp
        Source/input/ModuleInput.h
        Source/input/GamePad.cpp
        Source/input/GamePad.h
        Source/input/Keyboard.cpp
        Source/input/Keyboard.h
        Source/input/Mouse.cpp
        Source/input/Mouse.h

        Source/imgui/ImGuiPass.cpp
        Source/imgui/ImGuiPass.h
        Source/imgui/ModuleUI.cpp
        Source/imgui/ModuleUI.h

#        We don't need to compile all exercises for the relese this might reduce some size
#        todo migrate the exercises to work as scene in the new selector
#        Source/exercises/Exercise1.cpp
#        Source/exercises/Exercise1.h
#        Source/exercises/Exercise2.cpp
#        Source/exercises/Exercise2.h
#        Source/exercises/Exercise3.cpp
#        Source/exercises/Exercise3.h
#        Source/exercises/Exercise4.cpp
#        Source/exercises/Exercise4.h

        Source/exercises/Assignment1.cpp
        Source/exercises/Assignment1.h

        Source/dx12/ModuleShaderDescriptors.cpp
        Source/dx12/ModuleShaderDescriptors.h
        Source/dx12/ModuleSampler.cpp
        Source/dx12/ModuleSampler.h
        Source/dx12/ShaderTable.cpp
        Source/dx12/ShaderTable.h
        Source/dx12/ModuleCamera.cpp
        Source/dx12/ModuleCamera.h
        Source/dx12/ModuleScenes.cpp
        Source/dx12/ModuleScenes.h
        Source/dx12/SceneRenderTarget.cpp
        Source/dx12/SceneRenderTarget.h

        Source/Application.h
        Source/Application.cpp
        # imgui backend
        Source/3rdParty/imgui-docking/imgui.cpp
        Source/3rdParty/imgui-docking/imgui_draw.cpp
        Source/3rdParty/imgui-docking/imgui_tables.cpp
        Source/3rdParty/imgui-docking/imgui_widgets.cpp
        Source/3rdParty/imgui-docking/backends/imgui_impl_dx12.cpp
        Source/3rdParty/imgui-docking/backends/imgui_impl_win32.cpp

        #core editor objects new files WIP
        Source/core/GameObject.h
        Source/core/Scene.cpp
        Source/core/Scene.h

        # TODO : impl
#        Source/dx12/module/ModuleRingBuffer.cpp
#        Source/dx12/module/ModuleRingBuffer.h
#        Source/exercises/Exercise5.cpp
#        Source/exercises/Exercise5.h
#        Source/exercises/Exercise6.cpp
#        Source/exercises/Exercise6.h
)

# ---------------------------------------------------------------------------
# Precompiled headers
# ---------------------------------------------------------------------------
# Globals.h is the precompiled header: every first-party translation unit
# includes it first. The sources below must NOT be force-included with it:
#   * imgui defines IMGUI_DEFINE_MATH_OPERATORS after its first include.
#   * GamePad.cpp and SimpleMath.cpp are standalone Microsoft sources.
#   * DebugDrawPass.cpp defines DEBUG_DRAW_IMPLEMENTATION *before* including
#     Globals.h, which the PCH would skip.
target_precompile_headers(${PROJECT_NAME} PRIVATE Source/Globals.h)

set_source_files_properties(
        Source/3rdParty/imgui-docking/imgui.cpp
        Source/3rdParty/imgui-docking/imgui_draw.cpp
        Source/3rdParty/imgui-docking/imgui_tables.cpp
        Source/3rdParty/imgui-docking/imgui_widgets.cpp
        Source/3rdParty/imgui-docking/backends/imgui_impl_dx12.cpp
        Source/3rdParty/imgui-docking/backends/imgui_impl_win32.cpp
        Source/dx12/util/SimpleMath.cpp
        Source/input/GamePad.cpp
        Source/dx12/debug/DebugDrawPass.cpp
        PROPERTIES SKIP_PRECOMPILE_HEADERS ON
)
include(cmake/dependencies.cmake)

# ---------------------------------------------------------------------------
# Compiler options
# ---------------------------------------------------------------------------
target_compile_options(${PROJECT_NAME} PRIVATE
        "/wd4061" "/wd4365" "/wd4514" "/wd4571" "/wd4668" "/wd4710" "/wd4820" "/wd5039" "/wd5045"
        "/wd4265" "/wd4625" "/wd4626" "/wd4986" "/wd5204" "/wd5220")

if (ENABLE_CODE_ANALYSIS)
    target_compile_options(${PROJECT_NAME} PRIVATE /analyze)
endif ()

if (BUILD_TEST_TEMPLATE)
    target_compile_options(${PROJECT_NAME} PRIVATE "/wd4555")
endif ()

target_compile_definitions(${PROJECT_NAME} PRIVATE _WIN32_WINNT=0x0A00)

set_property(DIRECTORY PROPERTY VS_STARTUP_PROJECT ${PROJECT_NAME})
