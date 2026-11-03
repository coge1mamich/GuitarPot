# Console tool: renders the editor to a PNG for visual verification.
# Linked like the plugin tests: GuitarPot shared code, JUCE include paths and definitions taken from it.
add_executable(potlab_snapshot Main.cpp)
target_link_libraries(potlab_snapshot PRIVATE GuitarPot potlab_dsp)
target_include_directories(potlab_snapshot PRIVATE
    $<TARGET_PROPERTY:GuitarPot,INCLUDE_DIRECTORIES>)
target_compile_definitions(potlab_snapshot PRIVATE
    $<TARGET_PROPERTY:GuitarPot,COMPILE_DEFINITIONS>)
target_compile_options(potlab_snapshot PRIVATE -Wall -Wextra)
