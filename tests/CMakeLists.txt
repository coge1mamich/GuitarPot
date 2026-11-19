include(Catch)

file(GLOB POTLAB_TEST_SOURCES CONFIGURE_DEPENDS
     ${CMAKE_CURRENT_SOURCE_DIR}/circuit/*.cpp
     ${CMAKE_CURRENT_SOURCE_DIR}/dsp/*.cpp)

add_executable(potlab_tests ${POTLAB_TEST_SOURCES})
target_link_libraries(potlab_tests PRIVATE potlab_circuit potlab_dsp Catch2::Catch2WithMain)
target_compile_options(potlab_tests PRIVATE -Wall -Wextra)
catch_discover_tests(potlab_tests)
target_compile_definitions(potlab_tests PRIVATE
    POTLAB_GOLDEN_DIR="${CMAKE_SOURCE_DIR}/tests/golden")

# Plugin-level tests: link the plugin's shared-code target. Its JUCE modules are
# linked privately, so take the module include paths and definitions from it.
if(TARGET GuitarPot)
    add_executable(potlab_plugin_tests plugin/test_processor.cpp plugin/test_ab_presets.cpp plugin/test_response_data.cpp plugin/test_meter_mapping.cpp plugin/test_pullup.cpp plugin/test_guitars.cpp plugin/test_skin_settings.cpp plugin/test_jazzmaster.cpp plugin/test_tortoise.cpp plugin/test_jazzmaster_plate.cpp plugin/test_update_check.cpp plugin/test_param_history.cpp plugin/test_help.cpp)
    target_link_libraries(potlab_plugin_tests PRIVATE GuitarPot potlab_dsp Catch2::Catch2WithMain)
    target_include_directories(potlab_plugin_tests PRIVATE
        $<TARGET_PROPERTY:GuitarPot,INCLUDE_DIRECTORIES>)
    target_compile_definitions(potlab_plugin_tests PRIVATE
        $<TARGET_PROPERTY:GuitarPot,COMPILE_DEFINITIONS>)
    target_compile_options(potlab_plugin_tests PRIVATE -Wall -Wextra)
    catch_discover_tests(potlab_plugin_tests)
endif()

# Performance benchmark: Release only, so plain ctest in Debug never runs it.
if(CMAKE_BUILD_TYPE STREQUAL "Release")
    add_executable(potlab_bench perf/bench_tone_stack.cpp)
    target_link_libraries(potlab_bench PRIVATE potlab_circuit potlab_dsp Catch2::Catch2WithMain)
    target_compile_options(potlab_bench PRIVATE -Wall -Wextra)
    add_test(NAME potlab_bench COMMAND potlab_bench)
    set_tests_properties(potlab_bench PROPERTIES LABELS perf)
endif()
