# Builds this port. Generated once by EE2Native; edit it freely.
#   generated/  recompiled game code (overwritten on every recompile)
#   support/    EE2Native's helper code (overwritten too)
#   src/        your own code: main.cpp, function replacements and hooks
set(PORT_DIR "${CMAKE_CURRENT_LIST_DIR}")
set(PORT_NAME "@PORT_NAME@")
set(PORT_RUNTIME "${EE2N_ENGINE_DIR}/ps2xRuntime")

file(GLOB PORT_GENERATED CONFIGURE_DEPENDS "${PORT_DIR}/generated/*.cpp")
file(GLOB_RECURSE PORT_SOURCES CONFIGURE_DEPENDS "${PORT_DIR}/src/*.cpp" "${PORT_DIR}/support/*.cpp")

add_executable(${PORT_NAME} ${PORT_GENERATED} ${PORT_SOURCES})
target_compile_features(${PORT_NAME} PRIVATE cxx_std_20)
target_include_directories(${PORT_NAME} PRIVATE "${PORT_DIR}/generated" "${PORT_DIR}/support" "${PORT_DIR}/src")
target_link_libraries(${PORT_NAME} PRIVATE ps2_runtime)
set_target_properties(${PORT_NAME} PROPERTIES
    UNITY_BUILD ON
    UNITY_BUILD_BATCH_SIZE 32
    RUNTIME_OUTPUT_DIRECTORY "${PORT_DIR}/bin"
    RUNTIME_OUTPUT_DIRECTORY_RELEASE "${PORT_DIR}/bin")
# Hand-written files keep their own scope, so equal helper names never clash.
set_source_files_properties(${PORT_SOURCES} PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON)
set_source_files_properties("${PORT_DIR}/support/crash.cpp" PROPERTIES SKIP_PRECOMPILE_HEADERS ON)
# A huge function takes minutes at full optimisation and would hold up the files around it.
foreach(PORT_FILE IN LISTS PORT_GENERATED)
    file(SIZE "${PORT_FILE}" PORT_FILE_SIZE)
    if(PORT_FILE_SIZE GREATER 150000)
        set_source_files_properties("${PORT_FILE}" PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON)
        if(NOT MSVC)
            set_source_files_properties("${PORT_FILE}" PROPERTIES COMPILE_OPTIONS -O1)
        endif()
    endif()
endforeach()
target_precompile_headers(${PORT_NAME} PRIVATE
    "${PORT_RUNTIME}/include/ps2_runtime_macros.h"
    "${PORT_RUNTIME}/include/ps2_runtime.h"
    "${PORT_RUNTIME}/include/ps2_syscalls.h"
    "${PORT_RUNTIME}/include/ps2_stubs.h")
# Pure translation of game code: warnings there say nothing useful.
if(NOT MSVC)
    target_compile_options(${PORT_NAME} PRIVATE -w)
endif()

if(TARGET rlImGui)
    target_sources(${PORT_NAME} PRIVATE "${PORT_RUNTIME}/src/lib/ps2_debug_panel.cpp")
    set_source_files_properties("${PORT_RUNTIME}/src/lib/ps2_debug_panel.cpp"
        PROPERTIES SKIP_UNITY_BUILD_INCLUSION ON)
    target_link_libraries(${PORT_NAME} PRIVATE rlImGui imgui)
    target_compile_definitions(${PORT_NAME} PRIVATE PS2X_ENABLE_DEBUG_UI=1)
endif()

if(MSVC)
    # Same flags as PS2Recomp's own runner: raylib and the Windows API both define CloseWindow.
    target_compile_options(${PORT_NAME} PRIVATE /FS /bigobj)
    target_link_options(${PORT_NAME} PRIVATE /FORCE:MULTIPLE)
endif()
ps2x_stage_ffmpeg_runtime_dlls(${PORT_NAME})
