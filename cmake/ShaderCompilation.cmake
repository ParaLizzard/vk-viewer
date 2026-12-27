# Licensed under MIT License
# Copyright (c) 2026 Martin Varga
#
# ShaderCompilation.cmake
# Shader compilation cmake script

# Shader compilation
set(SHADER_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/shaders")
set(SHADER_OUTPUT_DIR "${CMAKE_CURRENT_BINARY_DIR}/shaders")

file(GLOB_RECURSE SHADER_COMMON_FILES CONFIGURE_DEPENDS
        "${SHADER_SOURCE_DIR}/common/*"
)

file(GLOB_RECURSE SHADER_SOURCES CONFIGURE_DEPENDS
        "${SHADER_SOURCE_DIR}/*.slang"
        "${SHADER_SOURCE_DIR}/*.hlsl"
        "${SHADER_SOURCE_DIR}/*.glsl"
        "${SHADER_SOURCE_DIR}/*.vert"
        "${SHADER_SOURCE_DIR}/*.frag"
        "${SHADER_SOURCE_DIR}/*.comp"
        "${SHADER_SOURCE_DIR}/*.mesh"
        "${SHADER_SOURCE_DIR}/*.task"
)

# Exclude shared modules/headers in common/ from standalone SPIR-V compilation
list(FILTER SHADER_SOURCES EXCLUDE REGEX "^${SHADER_SOURCE_DIR}/common/")

set(COMPILED_SHADERS "")

foreach(SHADER_SRC IN LISTS SHADER_SOURCES)
    file(RELATIVE_PATH REL_PATH "${SHADER_SOURCE_DIR}" "${SHADER_SRC}")
    set(SHADER_OUT "${SHADER_OUTPUT_DIR}/${REL_PATH}.spv")
    get_filename_component(SHADER_OUT_DIR "${SHADER_OUT}" DIRECTORY)
    get_filename_component(SHADER_EXT "${SHADER_SRC}" EXT)

    if(SLANGC_EXECUTABLE)
        set(SLANG_LANG_FLAGS "")
        if(SHADER_EXT STREQUAL ".glsl" OR SHADER_EXT STREQUAL ".vert" OR SHADER_EXT STREQUAL ".frag"
                OR SHADER_EXT STREQUAL ".comp" OR SHADER_EXT STREQUAL ".mesh" OR SHADER_EXT STREQUAL ".task")
            set(SLANG_LANG_FLAGS "-allow-glsl")
        endif()

        add_custom_command(
                OUTPUT "${SHADER_OUT}"
                COMMAND ${CMAKE_COMMAND} -E make_directory "${SHADER_OUT_DIR}"
                COMMAND "${SLANGC_EXECUTABLE}" "${SHADER_SRC}"
                -I "${SHADER_SOURCE_DIR}"
                -target spirv
                -profile spirv_1_6
                -fvk-use-entrypoint-name
                ${SLANG_LANG_FLAGS}
                -o "${SHADER_OUT}"
                DEPENDS "${SHADER_SRC}" ${SHADER_COMMON_FILES}
                COMMENT "Compiling shader ${REL_PATH} -> ${REL_PATH}.spv (slangc)"
                VERBATIM
        )
    elseif(TARGET Vulkan::glslc)
        add_custom_command(
                OUTPUT "${SHADER_OUT}"
                COMMAND ${CMAKE_COMMAND} -E make_directory "${SHADER_OUT_DIR}"
                COMMAND Vulkan::glslc -I "${SHADER_SOURCE_DIR}" "${SHADER_SRC}" -o "${SHADER_OUT}"
                DEPENDS "${SHADER_SRC}" ${SHADER_COMMON_FILES}
                COMMENT "Compiling shader ${REL_PATH} -> ${REL_PATH}.spv (glslc)"
                VERBATIM
        )
    else()
        message(FATAL_ERROR "Neither slangc nor glslc was found in the Vulkan SDK.")
    endif()

    list(APPEND COMPILED_SHADERS "${SHADER_OUT}")
endforeach()

if(COMPILED_SHADERS)
    add_custom_target(compile_shaders DEPENDS ${COMPILED_SHADERS})
    add_dependencies(vkvw compile_shaders)
endif()

# Expose the compiled shader output folder to consumers of vkvw
target_compile_definitions(vkvw PUBLIC
        VKVW_SHADER_DIR="${SHADER_OUTPUT_DIR}"
        VKVW_SHADER_SOURCE_DIR="${SHADER_SOURCE_DIR}"
)