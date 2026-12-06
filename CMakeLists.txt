# SPDX-License-Identifier: MIT
#
# MIT License
#
# Copyright (c) 2026 Priyojit Roy
#
# Permission is hereby granted, free of charge, to any person obtaining a copy
# of this software and associated documentation files (the "Software"), to deal
# in the Software without restriction, including without limitation the rights
# to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
# copies of the Software, and to permit persons to whom the Software is
# furnished to do so, subject to the following conditions:
#
# The above copyright notice and this permission notice shall be included in all
# copies or substantial portions of the Software.
#
# THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
# IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
# FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
# AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
# LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
# OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
# SOFTWARE.

cmake_minimum_required(VERSION 3.13)
project(Volatile LANGUAGES CXX C)

if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build configuration" FORCE)
endif()

# A build directory keeps its cached build type, so a folder once configured as Debug silently
# stays Debug on every later "cmake ..".
if(NOT CMAKE_CONFIGURATION_TYPES)
    message(STATUS "Volatile build type: ${CMAKE_BUILD_TYPE}")
    if(CMAKE_BUILD_TYPE STREQUAL "Debug")
        message(WARNING
            "\n"
            "  *************************************************************\n"
            "  *  Volatile is configured as a DEBUG build (several times    *\n"
            "  *  slower). Do not use it for SPRT, tuning or play.          *\n"
            "  *  Reconfigure with:  cmake .. -DCMAKE_BUILD_TYPE=Release    *\n"
            "  *************************************************************")
    endif()
endif()

# ==============================================================================
# Build Configuration Options
# ==============================================================================
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(NATIVE_ARCH "Optimize for the build machine" ON)
option(ENABLE_SANITIZERS "Enable address and undefined behavior sanitizers" OFF)

option(USE_NNUE "Build with NNUE evaluation instead of HCE" OFF)
option(BUILD_TESTING "Build regression tests and match tools" OFF)
option(BUILD_TUNING "Build HCE tuning tools" OFF)
option(SPSA_TUNING "Expose search and time parameters as UCI options for SPSA tuning" OFF)

if(BUILD_TUNING AND USE_NNUE)
    message(FATAL_ERROR "HCE tuning tools require USE_NNUE=OFF")
endif()

if(USE_NNUE)
    message(STATUS "Evaluation backend: NNUE")
else()
    message(STATUS "Evaluation backend: HCE (default)")
endif()

# ==============================================================================
# CMake Modules & Global Policies
# ==============================================================================
list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(CompilerOptions)
include(LTO)
include(TargetHelpers)

volatile_configure_lto()

# ==============================================================================
# Core Libraries
# ==============================================================================
add_library(EngineLib STATIC)
target_include_directories(EngineLib PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(EngineLib PUBLIC VolatileCompileOptions)

if(USE_NNUE)
    target_compile_definitions(EngineLib PUBLIC USE_NNUE)
endif()
if(SPSA_TUNING)
    target_compile_definitions(EngineLib PUBLIC SPSA_TUNING)
endif()

add_library(ApplicationLib STATIC)
target_link_libraries(ApplicationLib PUBLIC EngineLib)

# ==============================================================================
# Subdirectories & Main Executable
# ==============================================================================
add_subdirectory(src)
add_subdirectory(third_party/fathom)
add_subdirectory(tools)

if(NOT BUILD_TUNING)
    volatile_add_executable(Volatile
        SOURCES src/main.cpp
        LIBS    ApplicationLib
    )
endif()

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    if(BUILD_TESTING)
        enable_testing()
        add_subdirectory(tests)
    endif()
    if(BUILD_TUNING)
        enable_testing()
        add_subdirectory(tune)
    endif()
endif()
