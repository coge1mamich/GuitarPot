# Console tool: runs a WAV through the plugin with parameter automation (for demo videos).
add_executable(potlab_render Main.cpp)
target_link_libraries(potlab_render PRIVATE GuitarPot potlab_dsp)
target_include_directories(potlab_render PRIVATE
    $<TARGET_PROPERTY:GuitarPot,INCLUDE_DIRECTORIES>)
target_compile_definitions(potlab_render PRIVATE
    $<TARGET_PROPERTY:GuitarPot,COMPILE_DEFINITIONS>)
target_compile_options(potlab_render PRIVATE -Wall -Wextra)
