cmake_minimum_required(VERSION 3.13)
project(fuse_cpu_emulator VERSION 0.1.0 LANGUAGES CXX)

find_package(PkgConfig REQUIRED)
find_package(Threads REQUIRED)
pkg_check_modules(FUSE3 REQUIRED IMPORTED_TARGET fuse3>=3.2)

set(CMAKE_CXX_EXTENSIONS OFF)
add_library(cpu STATIC
    src/memory.cpp
    src/decoder.cpp
    src/arithmetic.cpp
    src/control.cpp
)
target_compile_features(cpu PUBLIC cxx_std_17)
target_include_directories(cpu PUBLIC src)
target_link_libraries(cpu PUBLIC Threads::Threads)

add_executable(mycpu src/main.cpp src/filesystem.cpp)
target_compile_definitions(mycpu PRIVATE FUSE_USE_VERSION=31 _FILE_OFFSET_BITS=64)
target_link_libraries(mycpu PRIVATE cpu PkgConfig::FUSE3)

option(BUILD_TESTING "Тесты" OFF)
if(BUILD_TESTING)
    enable_testing()
    find_package(Catch2 CONFIG REQUIRED)
    add_executable(cpu_tests tests/cpu.cpp)
    target_link_libraries(cpu_tests PRIVATE cpu Catch2::Catch2WithMain)
    include(Catch)
    catch_discover_tests(cpu_tests)
endif()

find_package(Doxygen QUIET)
if(Doxygen_FOUND)
    set(DOXYGEN_EXTRACT_ALL YES)
    set(DOXYGEN_GENERATE_LATEX NO)
    set(DOXYGEN_OUTPUT_LANGUAGE Russian)
    set(DOXYGEN_USE_MDFILE_AS_MAINPAGE docs/usage.md)
    doxygen_add_docs(docs docs/usage.md src)
endif()

include(GNUInstallDirs)
install(TARGETS mycpu RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
install(FILES docs/usage.md DESTINATION ${CMAKE_INSTALL_DOCDIR})
install(FILES examples/add.pram examples/sort3.pram DESTINATION ${CMAKE_INSTALL_DATADIR}/mycpu/examples)

set(CPACK_GENERATOR "DEB;TGZ")
set(CPACK_PACKAGE_NAME "fuse-cpu-emulator")
set(CPACK_PACKAGE_CONTACT "mrggrmexe")
set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
set(CPACK_DEBIAN_PACKAGE_DEPENDS "fuse3, libfuse3-3 (>= 3.2), libstdc++6, libc6")
include(CPack)
