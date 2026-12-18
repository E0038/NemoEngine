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

target_link_libraries(${PROJECT_NAME} PRIVATE DirectXMath)
target_link_libraries(${PROJECT_NAME} PRIVATE DirectXTex)

# ---------------------------------------------------------------------------
# WinPixEventRuntime
# ---------------------------------------------------------------------------
# WinPixEventRuntime is distributed as a NuGet package without CMake support,
# so fetch it and expose an imported target manually.
FetchContent_Declare(
        winpixevent
        URL "https://www.nuget.org/api/v2/package/WinPixEventRuntime/1.0.240308001"
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
FetchContent_MakeAvailable(winpixevent)

if (CMAKE_SYSTEM_PROCESSOR MATCHES "ARM64|aarch64")
    set(PIX_ARCH "ARM64")
else ()
    set(PIX_ARCH "x64")
endif ()

set(PIX_ROOT "${winpixevent_SOURCE_DIR}")
set(PIX_BIN "${PIX_ROOT}/bin/${PIX_ARCH}")

add_library(Microsoft::WinPixEventRuntime SHARED IMPORTED)
set_target_properties(Microsoft::WinPixEventRuntime PROPERTIES
        IMPORTED_LOCATION "${PIX_BIN}/WinPixEventRuntime.dll"
        IMPORTED_IMPLIB "${PIX_BIN}/WinPixEventRuntime.lib"
        INTERFACE_INCLUDE_DIRECTORIES "${PIX_ROOT}/Include"
        IMPORTED_LINK_INTERFACE_LANGUAGES "C"
)
target_link_libraries(${PROJECT_NAME} PRIVATE Microsoft::WinPixEventRuntime)

# The DLL must sit next to the executable at runtime (debug builds use PIX).
add_custom_command(TARGET ${PROJECT_NAME} POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${PIX_BIN}/WinPixEventRuntime.dll"
        "$<TARGET_FILE_DIR:${PROJECT_NAME}>"
        COMMENT "Copying WinPixEventRuntime.dll"
)
