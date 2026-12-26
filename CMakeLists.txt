# Blender Reverb 63 - SPDX-License-Identifier: GPL-3.0-or-later
cmake_minimum_required(VERSION 3.16)
project(BlenderReverb63 VERSION 1.1.1 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Only build the plugin targets we specify
set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(BUILD_TESTS OFF CACHE BOOL "" FORCE)

# keep local folder names out of the binaries (DPF assert messages use __FILE__)
if(MINGW OR CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options("-fmacro-prefix-map=${CMAKE_CURRENT_SOURCE_DIR}/=")
endif()

include(cmake/PatchDpfTail.cmake)
set(DPF_DIR "${CMAKE_CURRENT_SOURCE_DIR}/dpf")
include(cmake/PatchDpfAU.cmake)
add_subdirectory(dpf)

# Windows: VST3 + standalone (used for UI screenshots); macOS: VST3 + Audio Unit
if(APPLE)
    set(V63_TARGETS vst3 au)
else()
    set(V63_TARGETS vst3 jack)
endif()

dpf_add_plugin(BlenderReverb63
    TARGETS ${V63_TARGETS}
    UI_TYPE opengl
    FILES_DSP
        src/BlenderReverb63Plugin.cpp
    FILES_UI
        src/BlenderReverb63UI.cpp
        src/SystemLanguage.cpp
)

target_include_directories(BlenderReverb63 PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
)

if(MINGW OR APPLE)
    target_compile_options(BlenderReverb63 PUBLIC -O3 -ffast-math -fno-finite-math-only)
endif()
if(MINGW)
    target_link_options(BlenderReverb63-vst3 PRIVATE -static -static-libgcc -static-libstdc++)
endif()

# Offline DSP verification harness (not shipped as a plugin)
add_executable(dsp_verify src/dsp_test.cpp)
target_include_directories(dsp_verify PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
if(MINGW OR APPLE)
    target_compile_options(dsp_verify PRIVATE -O3 -ffast-math -fno-finite-math-only -Wall -Wextra)
endif()
