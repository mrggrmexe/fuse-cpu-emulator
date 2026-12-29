cmake_minimum_required(VERSION 3.13)
project(fuse_cpu_emulator LANGUAGES CXX)

find_package(PkgConfig REQUIRED)
find_package(Threads REQUIRED)
pkg_check_modules(FUSE3 REQUIRED IMPORTED_TARGET fuse3>=3.2)

add_executable(mycpu
    src/main.cpp
    src/memory.cpp
    src/decoder.cpp
    src/arithmetic.cpp
    src/control.cpp
    src/filesystem.cpp
)
target_compile_features(mycpu PRIVATE cxx_std_17)
set_target_properties(mycpu PROPERTIES CXX_EXTENSIONS OFF)
target_compile_definitions(mycpu PRIVATE FUSE_USE_VERSION=31 _FILE_OFFSET_BITS=64)
target_link_libraries(mycpu PRIVATE PkgConfig::FUSE3 Threads::Threads)
