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

# ==============================================================================
# Code Formatting (clang-format)
# ==============================================================================
include_guard(GLOBAL)

set(VOLATILE_CLANG_FORMAT_VERSION "18")

find_program(CLANG_FORMAT_EXECUTABLE
    NAMES "clang-format-${VOLATILE_CLANG_FORMAT_VERSION}" clang-format
    HINTS
        "/opt/homebrew/opt/llvm@${VOLATILE_CLANG_FORMAT_VERSION}/bin"
        "/usr/local/opt/llvm@${VOLATILE_CLANG_FORMAT_VERSION}/bin"
        "/opt/homebrew/opt/llvm/bin"
        "/usr/local/opt/llvm/bin"
)

file(GLOB_RECURSE _VOLATILE_FORMAT_FILES
    CONFIGURE_DEPENDS
    "${PROJECT_SOURCE_DIR}/include/*.hpp"
    "${PROJECT_SOURCE_DIR}/include/*.h"
    "${PROJECT_SOURCE_DIR}/src/*.cpp"
    "${PROJECT_SOURCE_DIR}/src/*.hpp"
    "${PROJECT_SOURCE_DIR}/tools/*.cpp"
    "${PROJECT_SOURCE_DIR}/tools/*.hpp"
    "${PROJECT_SOURCE_DIR}/tests/*.cpp"
    "${PROJECT_SOURCE_DIR}/tests/*.hpp"
    "${PROJECT_SOURCE_DIR}/tune/*.cpp"
    "${PROJECT_SOURCE_DIR}/tune/*.hpp"
    "${PROJECT_SOURCE_DIR}/tune/*.h"
)

set(_VOLATILE_CLANG_FORMAT_OK FALSE)
if(CLANG_FORMAT_EXECUTABLE)
    execute_process(
        COMMAND "${CLANG_FORMAT_EXECUTABLE}" --version
        OUTPUT_VARIABLE _VOLATILE_CF_VERSION_OUT
        ERROR_VARIABLE _VOLATILE_CF_VERSION_OUT
        OUTPUT_STRIP_TRAILING_WHITESPACE
    )
    if(_VOLATILE_CF_VERSION_OUT MATCHES "version ([0-9]+)\\.")
        set(_VOLATILE_CF_MAJOR "${CMAKE_MATCH_1}")
    else()
        set(_VOLATILE_CF_MAJOR "unknown")
    endif()

    if(_VOLATILE_CF_MAJOR STREQUAL VOLATILE_CLANG_FORMAT_VERSION)
        set(_VOLATILE_CLANG_FORMAT_OK TRUE)
        message(STATUS "Found clang-format ${VOLATILE_CLANG_FORMAT_VERSION}: ${CLANG_FORMAT_EXECUTABLE}")
    else()
        message(WARNING "Found clang-format (${_VOLATILE_CF_VERSION_OUT}), but version ${VOLATILE_CLANG_FORMAT_VERSION}.x is required for consistent formatting.")
    endif()
else()
    message(STATUS "clang-format ${VOLATILE_CLANG_FORMAT_VERSION} not found - 'format' and 'format-check' targets will report an error if invoked")
endif()

if(_VOLATILE_CLANG_FORMAT_OK)
    add_custom_target(format
        COMMAND "${CLANG_FORMAT_EXECUTABLE}" -i ${_VOLATILE_FORMAT_FILES}
        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
        COMMENT "Formatting C++ source and header files with clang-format ${VOLATILE_CLANG_FORMAT_VERSION}"
        VERBATIM
    )

    add_custom_target(format-check
        COMMAND "${CLANG_FORMAT_EXECUTABLE}" --dry-run --Werror ${_VOLATILE_FORMAT_FILES}
        WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}"
        COMMENT "Checking C++ code formatting with clang-format ${VOLATILE_CLANG_FORMAT_VERSION}"
        VERBATIM
    )
else()
    add_custom_target(format
        COMMAND "${CMAKE_COMMAND}" -E echo "Error: clang-format ${VOLATILE_CLANG_FORMAT_VERSION}.x is required. Install clang-format-${VOLATILE_CLANG_FORMAT_VERSION} and reconfigure."
        COMMAND "${CMAKE_COMMAND}" -E false
        VERBATIM
    )

    add_custom_target(format-check
        COMMAND "${CMAKE_COMMAND}" -E echo "Error: clang-format ${VOLATILE_CLANG_FORMAT_VERSION}.x is required. Install clang-format-${VOLATILE_CLANG_FORMAT_VERSION} and reconfigure."
        COMMAND "${CMAKE_COMMAND}" -E false
        VERBATIM
    )
endif()
