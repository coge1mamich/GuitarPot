# Console tool: renders the editor to a PNG for visual verification.
# Linked like the plugin tests: PotLab shared code, JUCE include paths and definitions taken from it.
add_executable(potlab_snapshot Main.cpp)
target_link_libraries(potlab_snapshot PRIVATE PotLab potlab_dsp)
target_include_directories(potlab_snapshot PRIVATE
    $<TARGET_PROPERTY:PotLab,INCLUDE_DIRECTORIES>)
target_compile_definitions(potlab_snapshot PRIVATE
    $<TARGET_PROPERTY:PotLab,COMPILE_DEFINITIONS>)
target_compile_options(potlab_snapshot PRIVATE -Wall -Wextra)
