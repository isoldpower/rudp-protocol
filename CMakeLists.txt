cmake_minimum_required(VERSION 4.0..4.5)
project(rudp_protocol
	LANGUAGES CXX C
	VERSION 0.0.1
	DESCRIPTION "Multi-environment transport protocol living purely in layer 4 of the OSI model")

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
if (NOT CMAKE_BUILD_TYPE)
	set(CMAKE_BUILD_TYPE Release CACHE STRING "CMake build type" FORCE)
endif()
message(STATUS "CMAKE_BUILD_TYPE: ${CMAKE_BUILD_TYPE}")

if (CMAKE_BUILD_TYPE STREQUAL "Debug")
    set(_testing_default ON)
    set(_tidy_default OFF)
else()
    set(_testing_default OFF)
    set(_tidy_default ON)
endif()

# List all build options and their defaults
option(ENABLE_ASAN "Enable AddressSanitizer" OFF)
option(BUILD_TESTING "Build the test suite" ${_testing_default})
option(ENABLE_CLANG_TIDY "Run clang-tidy during build" ${_tidy_default})

# Enable GTest library
include(CTest)
# Dummy library to apply shared project settings across targets.
add_library(cxx_setup INTERFACE)

# Enable .clang-tidy per-file formatting when specified
if(ENABLE_CLANG_TIDY)
    find_program(CLANG_TIDY_EXE NAMES clang-tidy REQUIRED)
    set(CMAKE_CXX_CLANG_TIDY "${CLANG_TIDY_EXE}")
endif()
# Enable ASan compiler modifier when specified
if (ENABLE_ASAN)
    if (CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(cxx_setup INTERFACE -fsanitize=address -fno-omit-frame-pointer)
        target_link_options(cxx_setup INTERFACE -fsanitize=address)
    else()
        message(WARNING "ASan is not supported for this compiler, skipping...")
    endif()
endif()

# Configuration settings and options
target_compile_options(cxx_setup INTERFACE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic>
    $<$<CXX_COMPILER_ID:MSVC>:/W4 /WX /permissive- /utf-8>)
target_compile_features(cxx_setup INTERFACE cxx_std_20)

add_subdirectory(external)
add_subdirectory(${PROJECT_NAME})
add_subdirectory(executables)
