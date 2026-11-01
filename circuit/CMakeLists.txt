# Header-only for now; becomes STATIC once a .cpp is added.
add_library(potlab_circuit INTERFACE)
target_include_directories(potlab_circuit INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_compile_features(potlab_circuit INTERFACE cxx_std_20)
