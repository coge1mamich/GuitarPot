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
if(TARGET PotLab)
    add_executable(potlab_plugin_tests plugin/test_processor.cpp plugin/test_ab_presets.cpp plugin/test_response_data.cpp plugin/test_meter_mapping.cpp)
    target_link_libraries(potlab_plugin_tests PRIVATE PotLab potlab_dsp Catch2::Catch2WithMain)
    target_include_directories(potlab_plugin_tests PRIVATE
        $<TARGET_PROPERTY:PotLab,INCLUDE_DIRECTORIES>)
    target_compile_definitions(potlab_plugin_tests PRIVATE
        $<TARGET_PROPERTY:PotLab,COMPILE_DEFINITIONS>)
    target_compile_options(potlab_plugin_tests PRIVATE -Wall -Wextra)
    catch_discover_tests(potlab_plugin_tests)
endif()
