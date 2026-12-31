# ---------------------------------------------------------------------------
# Shaders
# ---------------------------------------------------------------------------
set(HLSL_SHADER_FILES
        Source/shaders/Ex2PixelS.hlsl
        Source/shaders/ex2VertexS.hlsl
        Source/shaders/Ex3ContantS.hlsl
        Source/shaders/Ex4PS.hlsl
        Source/shaders/Ex4VS.hlsl
        Source/shaders/DuckPS.hlsl
        Source/shaders/DuckVS.hlsl
)
set_source_files_properties(Source/shaders/Ex2PixelS.hlsl PROPERTIES VS_SHADER_TYPE "Pixel")
set_source_files_properties(Source/shaders/Ex4PS.hlsl PROPERTIES VS_SHADER_TYPE "Pixel")
set_source_files_properties(Source/shaders/Ex4PS.hlsl PROPERTIES VS_SHADER_TYPE "Pixel")
set_source_files_properties(Source/shaders/DuckPS.hlsl PROPERTIES VS_SHADER_TYPE "Pixel")

set_source_files_properties(Source/shaders/ex2VertexS.hlsl PROPERTIES VS_SHADER_TYPE "Vertex")
set_source_files_properties(Source/shaders/Ex3ContantS.hlsl PROPERTIES VS_SHADER_TYPE "Vertex")
set_source_files_properties(Source/shaders/Ex4VS.hlsl PROPERTIES VS_SHADER_TYPE "Vertex")
set_source_files_properties(Source/shaders/DuckVS.hlsl PROPERTIES VS_SHADER_TYPE "Vertex")

set_source_files_properties(${HLSL_SHADER_FILES} PROPERTIES VS_SHADER_MODEL "6_0")

if (CMAKE_BUILD_TYPE STREQUAL "Debug")
    set_source_files_properties(${HLSL_SHADER_FILES} PROPERTIES VS_SHADER_FLAGS "/Zi /Od")
else()
    set_source_files_properties(${HLSL_SHADER_FILES} PROPERTIES VS_SHADER_FLAGS "/O3 -Qstrip_debug -Qstrip_reflect")
endif()

# ---------------------------------------------------------------------------
# DXC Shader Compilation Setup with shader properties
# ---------------------------------------------------------------------------
set(DXC_PATH "dxc.exe" CACHE PATH "DXC compiler path" FORCE)

# Function to compile a single shader with DXC, using previously set VS properties
function(compile_dx_shader INPUT_FILE)
    get_filename_component(SHADE_NAME "${INPUT_FILE}" NAME_WE)
    set(OUTPUT_FILE "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/${SHADE_NAME}.cso")
    get_source_file_property(SHADER_TYPE ${INPUT_FILE} VS_SHADER_TYPE)
    get_source_file_property(SHADER_MODEL ${INPUT_FILE} VS_SHADER_MODEL)
    get_source_file_property(SHADER_FLAGS ${INPUT_FILE} VS_SHADER_FLAGS)

    # Get shader flags from file properties (defaults if not set)
    get_filename_component(FULL_PATH "${INPUT_FILE}" ABSOLUTE)

    add_custom_command(
            OUTPUT "${OUTPUT_FILE}"
            COMMAND "${DXC_PATH}"
            -E ${SHADER_TYPE}
            --shader_model ${SHADER_MODEL}
            ${SHADER_FLAGS}
            --compile
            ${INPUT_FILE}
            > "${OUTPUT_FILE}"
            DEPENDS ${INPUT_FILE}
            COMMENT "Compiling shader: ${SHADE_NAME} (${VS_SHADER_TYPE})"
            VERBATIM
    )
endfunction()
# Compile shaders with DXC
foreach(SHADE_FILE ${HLSL_SHADER_FILES})
    get_filename_component(SHADE_NAME "${SHADE_FILE}" NAME_WE)
    compile_dx_shader(${SHADE_FILE})
endforeach()
