add_library(potlab_circuit STATIC
    Parts.cpp
    ParamMapping.cpp
    Network.cpp
    RootFinder.cpp
    Discretizer.cpp)
target_include_directories(potlab_circuit PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/..)
target_compile_features(potlab_circuit PUBLIC cxx_std_20)
target_compile_options(potlab_circuit PRIVATE -Wall -Wextra)
