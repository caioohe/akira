if (PLATFORM_SWITCH2)
    return()
endif()
if (AKIRA_LSFG)
    set_source_files_properties(source/platform/video/deko3d/lsfg/native_lsfg.cpp PROPERTIES COMPILE_OPTIONS "-fexceptions")
    set(lsfg_dir "${CMAKE_SOURCE_DIR}/build/lsfg-switch")
    if (NOT EXISTS "${lsfg_dir}/uam-generated/uam_isolated.o")
        message(FATAL_ERROR "Run scripts/build_lsfg_switch.sh before configuring LSFG.")
    endif()
    target_compile_definitions(${PROJECT_NAME} PRIVATE AKIRA_LSFG=1)
    target_include_directories(${PROJECT_NAME} PRIVATE
        "${CMAKE_SOURCE_DIR}/build/lsfg-source/third_party/lsfg-deko3d/include"
        "${lsfg_dir}/lsfg/include")
    target_link_libraries(${PROJECT_NAME} PRIVATE
        "-Wl,--start-group"
        "${lsfg_dir}/lsfg/liblsfg.a"
        "${lsfg_dir}/lsfg/liblsfg_spirv_cross.a"
        "${lsfg_dir}/uam-generated/uam_isolated.o"
        "-Wl,--end-group")
endif()
