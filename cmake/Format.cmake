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

# Read pinned clang-format version from requirements-sys.txt
set(VOLATILE_CLANG_FORMAT_VERSION "18.1.8")
if(EXISTS "${PROJECT_SOURCE_DIR}/requirements-sys.txt")
    file(STRINGS "${PROJECT_SOURCE_DIR}/requirements-sys.txt" _VOLATILE_REQ_CF REGEX "^clang-format==")
    if(_VOLATILE_REQ_CF MATCHES "clang-format==([0-9]+\\.[0-9]+\\.[0-9]+)")
        set(VOLATILE_CLANG_FORMAT_VERSION "${CMAKE_MATCH_1}")
    endif()
endif()
string(REGEX REPLACE "^([0-9]+)\\..*" "\\1" _VOLATILE_CLANG_FORMAT_MAJOR "${VOLATILE_CLANG_FORMAT_VERSION}")

find_program(CLANG_FORMAT_EXECUTABLE
    NAMES clang-format "clang-format-${_VOLATILE_CLANG_FORMAT_MAJOR}"
    HINTS
        "${PROJECT_SOURCE_DIR}/.venv/bin"
        "${PROJECT_SOURCE_DIR}/.venv/Scripts"
    PATHS
        "/opt/homebrew/opt/llvm@${_VOLATILE_CLANG_FORMAT_MAJOR}/bin"
        "/usr/local/opt/llvm@${_VOLATILE_CLANG_FORMAT_MAJOR}/bin"
        "/opt/homebrew/opt/llvm/bin"
        "/usr/local/opt/llvm/bin"
    NO_DEFAULT_PATH
)
if(NOT CLANG_FORMAT_EXECUTABLE)
    find_program(CLANG_FORMAT_EXECUTABLE
        NAMES "clang-format-${_VOLATILE_CLANG_FORMAT_MAJOR}" clang-format
    )
endif()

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

# License headers come from LICENSE (see LicenseHeader.cmake). They need no
# clang-format, so these targets always exist and the format targets run them first.
set(_VOLATILE_FORMAT_LIST "${CMAKE_BINARY_DIR}/volatile_format_files.txt")
string(REPLACE ";" "\n" _VOLATILE_FORMAT_LINES "${_VOLATILE_FORMAT_FILES}")
file(WRITE "${_VOLATILE_FORMAT_LIST}" "${_VOLATILE_FORMAT_LINES}\n")
foreach(_mode IN ITEMS fix check)
    if(_mode STREQUAL "fix")
        set(_target license-headers)
    else()
        set(_target license-headers-check)
    endif()
    add_custom_target(${_target}
        COMMAND "${CMAKE_COMMAND}"
            -DMODE=${_mode}
            "-DLICENSE_FILE=${PROJECT_SOURCE_DIR}/LICENSE"
            "-DFILE_LIST=${_VOLATILE_FORMAT_LIST}"
            "-DROOT=${PROJECT_SOURCE_DIR}"
            -P "${CMAKE_CURRENT_LIST_DIR}/LicenseHeader.cmake"
        COMMENT "Checking license headers against LICENSE"
        VERBATIM
    )
endforeach()

set(_VOLATILE_CLANG_FORMAT_OK FALSE)
if(CLANG_FORMAT_EXECUTABLE)
    execute_process(
        COMMAND "${CLANG_FORMAT_EXECUTABLE}" --version
        OUTPUT_VARIABLE _VOLATILE_CF_VERSION_OUT
        ERROR_VARIABLE _VOLATILE_CF_VERSION_OUT
        OUTPUT_STRIP_TRAILING_WHITESPACE
    )
    if(_VOLATILE_CF_VERSION_OUT MATCHES "version ([0-9]+\\.[0-9]+\\.[0-9]+)")
        set(_VOLATILE_CF_VER "${CMAKE_MATCH_1}")
    else()
        set(_VOLATILE_CF_VER "unknown")
    endif()

    if(_VOLATILE_CF_VER STREQUAL VOLATILE_CLANG_FORMAT_VERSION)
        set(_VOLATILE_CLANG_FORMAT_OK TRUE)
        message(STATUS "Found clang-format ${VOLATILE_CLANG_FORMAT_VERSION}: ${CLANG_FORMAT_EXECUTABLE}")
    else()
        message(WARNING "Found clang-format (${_VOLATILE_CF_VERSION_OUT}), but version ${VOLATILE_CLANG_FORMAT_VERSION} (from requirements-sys.txt) is required for consistent formatting.")
        unset(CLANG_FORMAT_EXECUTABLE CACHE)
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
        COMMAND "${CMAKE_COMMAND}" -E echo "Error: clang-format ${VOLATILE_CLANG_FORMAT_VERSION} is required. Run 'pip install -r requirements-sys.txt' and reconfigure."
        COMMAND "${CMAKE_COMMAND}" -E false
        VERBATIM
    )

    add_custom_target(format-check
        COMMAND "${CMAKE_COMMAND}" -E echo "Error: clang-format ${VOLATILE_CLANG_FORMAT_VERSION} is required. Run 'pip install -r requirements-sys.txt' and reconfigure."
        COMMAND "${CMAKE_COMMAND}" -E false
        VERBATIM
    )
endif()

add_dependencies(format license-headers)
add_dependencies(format-check license-headers-check)
