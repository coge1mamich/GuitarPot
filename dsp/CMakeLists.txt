add_library(potlab_dsp STATIC
    BiquadCascade.cpp
    ToneStackProcessor.cpp)
target_include_directories(potlab_dsp PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_link_libraries(potlab_dsp PUBLIC potlab_circuit)
target_compile_features(potlab_dsp PUBLIC cxx_std_20)
target_compile_options(potlab_dsp PRIVATE -Wall -Wextra)
