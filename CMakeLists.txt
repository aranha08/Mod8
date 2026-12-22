cmake_minimum_required(VERSION 3.22)

project(Mod8 VERSION 2.0.0 LANGUAGES C CXX) # GitHub builds are named "Mod8 v2", "Mod8 v2.1", ...

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(MOD8_BUILD_TESTS "Build offline DSP tests" ON)
option(MOD8_BUILD_PLUGIN "Build the JUCE VST3 plugin (needs JUCE)" OFF)

add_subdirectory(dsp)

if(MOD8_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

if(MOD8_BUILD_PLUGIN)
    if(NOT EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/external/JUCE/CMakeLists.txt)
        message(FATAL_ERROR "JUCE 8 not found. Run: git clone --depth 1 --branch 8.0.15 https://github.com/juce-framework/JUCE.git external/JUCE")
    endif()
    add_subdirectory(external/JUCE)
    add_subdirectory(plugin)
endif()
