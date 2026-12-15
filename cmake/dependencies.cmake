
#private system requirements
target_link_libraries(${PROJECT_NAME} PRIVATE
        dxguid.lib
        d3d12.lib
        dxgi.lib
        d3dcompiler.lib
        gdi32.lib
        user32.lib
        shell32.lib
        windowscodecs.lib
        uuid.lib
        ole32.lib
)
# ---------------------------------------------------------------------------
# dependencies
# ---------------------------------------------------------------------------
include(FetchContent)
FetchContent_Declare(
        DirectXMath
        GIT_REPOSITORY https://github.com/microsoft/DirectXMath.git
        GIT_TAG jun2026
        GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(DirectXMath)

#fixme finish migrate to Fetch so i can remove the last dependency from vcpkg and have the project cleaner
#[[
#WIN PIX does not have cmake file so i have build it a bit different
# 1. download the NuGet package
FetchContent_Declare(
        winpixevent
        URL "https://www.nuget.org/api/v2/package/WinPixEventRuntime/1.0.240308001"
)
FetchContent_MakeAvailable(winpixevent)

if(CMAKE_VS_PLATFORM_NAME STREQUAL "ARM64" OR CMAKE_SYSTEM_PROCESSOR MATCHES "ARM64|aarch64")
    set(PIX_ARCH "ARM64")
else()
    set(PIX_ARCH "x64")
endif()

# Create a CMake target manually
add_library(WinPixEventRuntime SHARED IMPORTED)
set_target_properties(WinPixEventRuntime PROPERTIES
        IMPORTED_IMPLIB "${winpixevent_SOURCE_DIR}/bin/${PIX_ARCH}/WinPixEventRuntime.lib"
        IMPORTED_LOCATION "${winpixevent_SOURCE_DIR}/bin/${PIX_ARCH}/WinPixEventRuntime.dll"
        INTERFACE_INCLUDE_DIRECTORIES "${winpixevent_SOURCE_DIR}/include"
        INTERFACE_COMPILE_DEFINITIONS "USE_PIX"
)
]]

# this works but i don't want to have two instances of so I created and adapted the cmake build file in the vendored dir
#FetchContent_Declare(
#        DirectXTex
#        GIT_REPOSITORY https://github.com/microsoft/DirectXTex.git
#        GIT_TAG may2026
#        GIT_SHALLOW TRUE
#)
#
#FetchContent_MakeAvailable(DirectXTex)
# I still keep the lib vendored because in the vcpkg is missing some headers, I might move it outside when I have more time to fix it.
#find_package(directxtex CONFIG REQUIRED) # don't work with vcpkg
target_link_libraries(${PROJECT_NAME} PRIVATE DirectXTex)

find_package(winpixevent CONFIG REQUIRED)
target_link_libraries(${PROJECT_NAME} PRIVATE Microsoft::WinPixEventRuntime)

#find_package(directxmath CONFIG REQUIRED)
target_link_libraries(${PROJECT_NAME} PRIVATE DirectXMath)

#find_package(directx-headers CONFIG REQUIRED)
#target_link_libraries(${PROJECT_NAME} PRIVATE Microsoft::DirectX-Headers Microsoft::DirectX-Guids)
