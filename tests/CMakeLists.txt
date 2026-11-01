include(Catch)

file(GLOB POTLAB_CIRCUIT_TEST_SOURCES CONFIGURE_DEPENDS
     ${CMAKE_CURRENT_SOURCE_DIR}/circuit/*.cpp)

add_executable(potlab_tests ${POTLAB_CIRCUIT_TEST_SOURCES})
target_link_libraries(potlab_tests PRIVATE potlab_circuit Catch2::Catch2WithMain)
target_compile_options(potlab_tests PRIVATE -Wall -Wextra)
catch_discover_tests(potlab_tests)
target_compile_definitions(potlab_tests PRIVATE
    POTLAB_GOLDEN_DIR="${CMAKE_SOURCE_DIR}/tests/golden")
