cmake_minimum_required(VERSION 3.16)

project(module C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/bin)

add_compile_definitions(_GNU_SOURCE)
add_compile_options(-Wall -Wextra -Werror=implicit-function-declaration)

find_package(PkgConfig REQUIRED)

add_subdirectory(modules)

option(BUILD_EXAMPLES "Build example applications" ON)

if(BUILD_EXAMPLES)
    message(STATUS "Building Examples Enabled")
    add_subdirectory(examples)
endif()
