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
project(VolatileTuner LANGUAGES CXX C)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(BUILD_TUNING ON CACHE BOOL "Build HCE tuning tools")
    add_subdirectory(.. "${CMAKE_BINARY_DIR}/engine")
    volatile_configure_lto()
endif()

# ==============================================================================
# External Texel Tuner Discovery
# ==============================================================================
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/config.h" CONFIG_H_CONTENT)
string(REGEX MATCH "#define[ \t]+TEXEL_TUNER_PATH[ \t]+\"([^\"]+)\"" _match "${CONFIG_H_CONTENT}")
set(TEXEL_TUNER_PATH "${CMAKE_MATCH_1}")

if(NOT TEXEL_TUNER_PATH)
    message(FATAL_ERROR "Could not find #define TEXEL_TUNER_PATH \"...\" in tune/config.h")
endif()

get_filename_component(TEXEL_TUNER_ROOT "${TEXEL_TUNER_PATH}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(TEXEL_TUNER_DIR "${TEXEL_TUNER_ROOT}/src")

# ==============================================================================
# Shared Texel Adapter Library
# ==============================================================================
add_library(TexelAdapterLib STATIC
    VolatileEval.cpp
    RuntimeEval.cpp
    EvalParameters.cpp
)
target_include_directories(TexelAdapterLib PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}"
    "${TEXEL_TUNER_DIR}"
)
target_compile_features(TexelAdapterLib PUBLIC cxx_std_20)
target_compile_definitions(TexelAdapterLib PUBLIC TUNE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(TexelAdapterLib PUBLIC EngineLib)

# ==============================================================================
# Tuning Executables
# ==============================================================================
find_package(Threads REQUIRED)

volatile_add_executable(run_texel_tuner
    SOURCES
        main.cpp
        "${TEXEL_TUNER_DIR}/tuner.cpp"
        "${TEXEL_TUNER_DIR}/threadpool.cpp"
    LIBS
        TexelAdapterLib
        Threads::Threads
)

get_filename_component(VOLATILE_SOURCE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
volatile_add_executable(run_spsa_tuner
    SOURCES "${VOLATILE_SOURCE_ROOT}/tools/tuning/RunSPSA.cpp"
    DEFS    VENGINE_SOURCE_DIR="${VOLATILE_SOURCE_ROOT}"
)

# Enable SPSA_TUNING across EngineLib for the tunable UCI engine build
target_compile_definitions(EngineLib PUBLIC SPSA_TUNING)

volatile_add_executable(Volatile_SPSA
    SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/../src/main.cpp"
    LIBS    ApplicationLib
)

volatile_add_executable(run_tuning_trace_tests
    SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/../tests/eval/RunTuningTrace.cpp"
    LIBS    TexelAdapterLib
)

# ==============================================================================
# CTest Registration
# ==============================================================================
enable_testing()
add_test(NAME tuning_trace COMMAND run_tuning_trace_tests)

if(TARGET run_all_tests)
    add_dependencies(run_all_tests run_tuning_trace_tests)
endif()
