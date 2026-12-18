# Compile deko3d shaders and link uam runtime library
# uam must be linked BEFORE EGL because both bundle mesa GLSL symbols;
# link order determines which symbols win with -z,muldefs
find_program(NX_UAM_EXE NAMES uam HINTS "${DEVKITPRO}/tools/bin")
if (NOT NX_UAM_EXE)
    message(FATAL_ERROR "Could not find uam: try installing uam")
endif()

find_library(UAM_LIB uam HINTS "$ENV{NX_DEPS}/uam/lib")
find_path(UAM_INCLUDE_DIR uam.h HINTS "$ENV{NX_DEPS}/uam/include")
if (NOT UAM_LIB OR NOT UAM_INCLUDE_DIR)
    message(FATAL_ERROR "Could not find libuam and uam.h: the nx builder installs them from nx-deps")
endif()
target_link_libraries(${AKIRA_TARGET} PRIVATE ${UAM_LIB})
target_include_directories(${AKIRA_TARGET} PRIVATE "${UAM_INCLUDE_DIR}")
target_link_options(${AKIRA_TARGET} PRIVATE -Wl,-z,muldefs)

set(SHADER_DIR "${PROJECT_RESOURCES}/video/deko3d/shaders")
set(SHADER_OUT_DIR "${CMAKE_BINARY_DIR}/resources/shaders")

# Compile text shaders (video shaders are compiled at runtime via uam library)
file(MAKE_DIRECTORY "${SHADER_OUT_DIR}")

execute_process(COMMAND ${NX_UAM_EXE} -s vert --min-stall=6 -o "${SHADER_OUT_DIR}/text_vsh.dksh" "${SHADER_DIR}/text_vsh.glsl" TIMEOUT 5)
execute_process(COMMAND ${NX_UAM_EXE} -s frag --min-stall=6 -o "${SHADER_OUT_DIR}/text_fsh.dksh" "${SHADER_DIR}/text_fsh.glsl" TIMEOUT 5)
message(STATUS "Compiled text shaders to ${SHADER_OUT_DIR}")
message(STATUS "Video shaders will be compiled at runtime via uam library")

# Validate the optional runtime fragment shader against the same compiler used
# by the Switch build, without packing another copy of the generated DKSH.
if (AKIRA_LSFG)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${SHADER_DIR}/lsfg_hud_fsh.glsl")
    execute_process(
        COMMAND ${NX_UAM_EXE} -s frag --min-stall=6 -o "${CMAKE_BINARY_DIR}/lsfg_hud_check.dksh" "${SHADER_DIR}/lsfg_hud_fsh.glsl"
        RESULT_VARIABLE hud_shader_status
        TIMEOUT 30)
    if (NOT hud_shader_status STREQUAL "0")
        message(FATAL_ERROR "LSFG HUD shader validation failed: ${hud_shader_status}")
    endif()
endif()
