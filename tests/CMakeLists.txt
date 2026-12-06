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
project(VolatileTests LANGUAGES CXX C)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(BUILD_TESTING ON CACHE BOOL "Build regression tests and match tools")
    add_subdirectory(.. "${CMAKE_BINARY_DIR}/engine")
    volatile_configure_lto()
endif()

# ==============================================================================
# Test & Benchmark Executables
# ==============================================================================
volatile_add_executable(run_sprt
    SOURCES RunSPRT.cpp
    LIBS    EngineLib
)

volatile_add_executable(run_optimizer
    SOURCES RunOptimizer.cpp
    LIBS    EngineLib
)

volatile_add_executable(run_regressions
    SOURCES
        regression/RunRegressions.cpp
        regression/Evaluation.cpp
        regression/Search.cpp
        regression/MoveGeneration.cpp
    LIBS    EngineLib
)

volatile_add_executable(run_all_tests
    SOURCES RunAllTests.cpp
    LIBS    EngineLib
    DEFS
        VENGINE_CTEST_COMMAND="${CMAKE_CTEST_COMMAND}"
        VENGINE_TEST_DIRECTORY="${CMAKE_BINARY_DIR}"
)
add_dependencies(run_all_tests run_regressions)

# ==============================================================================
# CTest Registration & Custom Targets
# ==============================================================================
enable_testing()
foreach(suite evaluation search movegen)
    add_test(NAME ${suite}_regressions COMMAND run_regressions ${suite})
    set_tests_properties(${suite}_regressions PROPERTIES LABELS ${suite})
endforeach()

if(TARGET Volatile)
    add_custom_target(optimizer
        COMMAND $<TARGET_FILE:run_optimizer>
        DEPENDS Volatile run_optimizer
        VERBATIM
    )
endif()
