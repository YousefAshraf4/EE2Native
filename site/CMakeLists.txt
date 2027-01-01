# The web version's tools: the recompiler and the disassembler as WebAssembly. `site/build.py` builds them with
# Emscripten, through the engine's own CMake project.
set(EE2N_LINK
    "SHELL:-s MODULARIZE=1" "SHELL:-s EXPORT_ES6=1" "SHELL:-s ENVIRONMENT=worker,node"
    "SHELL:-s ALLOW_MEMORY_GROWTH=1" "SHELL:-s INITIAL_MEMORY=64MB"
    "SHELL:-s MAXIMUM_MEMORY=4GB")
foreach(TOOL ps2_recomp ps2_analyzer)
    target_link_options(${TOOL} PRIVATE ${EE2N_LINK}
        "SHELL:-s INVOKE_RUN=0" "SHELL:-s EXIT_RUNTIME=1" "SHELL:-s FORCE_FILESYSTEM=1" "SHELL:-s STACK_SIZE=8MB"
        "SHELL:-s EXPORTED_RUNTIME_METHODS=FS,PROXYFS,callMain" -lproxyfs.js)
    set_target_properties(${TOOL} PROPERTIES SUFFIX ".mjs" RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/out")
endforeach()

# The release that the desktop version gets with pip (ee2native/engine.py).
include(FetchContent)
FetchContent_Declare(rabbitizer_text
    GIT_REPOSITORY https://github.com/Decompollaborate/rabbitizer.git
    GIT_TAG 1.16.2
    GIT_SHALLOW TRUE
    SOURCE_SUBDIR none)
FetchContent_MakeAvailable(rabbitizer_text)
file(GLOB_RECURSE EE2N_DISASM "${rabbitizer_text_SOURCE_DIR}/src/*.c")
add_executable(disasm disasm.c ${EE2N_DISASM})
target_include_directories(disasm PRIVATE "${rabbitizer_text_SOURCE_DIR}/include" "${rabbitizer_text_SOURCE_DIR}/tables"
    "${rabbitizer_text_SOURCE_DIR}/tables/tables")
target_link_options(disasm PRIVATE ${EE2N_LINK} --no-entry
    "SHELL:-s EXPORTED_RUNTIME_METHODS=UTF8ToString,stringToUTF8" "SHELL:-s FILESYSTEM=0"
    "SHELL:-s EXPORTED_FUNCTIONS=_decode,_branch_target,_text,_name_buffer")
set_target_properties(disasm PROPERTIES SUFFIX ".mjs" RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/out")
