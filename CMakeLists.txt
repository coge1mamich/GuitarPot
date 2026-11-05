cmake_minimum_required(VERSION 3.22)

# macOS: universal binary, macOS 11+ (must be set before project()).
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "macOS architectures")
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "Minimum macOS version")

project(GuitarPot VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(POTLAB_BUILD_PLUGIN "Build the JUCE plugin" ON)
option(POTLAB_BUILD_TESTS "Build the unit tests" ON)

add_subdirectory(circuit)

# dsp/ arrives in a later task
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/dsp/CMakeLists.txt")
    add_subdirectory(dsp)
endif()

include(FetchContent)

if(POTLAB_BUILD_PLUGIN)
    FetchContent_Declare(
        JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.4
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
    add_subdirectory(plugin)
    add_subdirectory(tools/snapshot)
    add_subdirectory(tools/render)
endif()

if(POTLAB_BUILD_TESTS)
    enable_testing()
    FetchContent_Declare(
        Catch2
        GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG v3.7.1)
    FetchContent_MakeAvailable(Catch2)
    list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
    add_subdirectory(tests)
endif()
