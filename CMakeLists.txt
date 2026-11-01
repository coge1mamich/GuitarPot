cmake_minimum_required(VERSION 3.22)
project(PotLab VERSION 0.1.0 LANGUAGES C CXX)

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

# plugin/ arrives in a later task
if(POTLAB_BUILD_PLUGIN AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/plugin/CMakeLists.txt")
    add_subdirectory(plugin)
endif()

if(POTLAB_BUILD_TESTS)
    enable_testing()
    include(FetchContent)
    FetchContent_Declare(
        Catch2
        GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG v3.7.1)
    FetchContent_MakeAvailable(Catch2)
    list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
    add_subdirectory(tests)
endif()
