cmake_minimum_required(VERSION 3.13)
project(fuse_cpu_emulator LANGUAGES CXX)

add_executable(mycpu src/main.cpp src/memory.cpp src/decoder.cpp src/arithmetic.cpp src/control.cpp)
target_compile_features(mycpu PRIVATE cxx_std_17)
set_target_properties(mycpu PROPERTIES CXX_EXTENSIONS OFF)
