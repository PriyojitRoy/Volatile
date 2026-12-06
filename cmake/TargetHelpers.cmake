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
# Shared Target Helpers
# ==============================================================================
include_guard(GLOBAL)

function(volatile_add_executable target_name)
    cmake_parse_arguments(ARG "" "CXX_STANDARD" "SOURCES;LIBS;DEFS;INCLUDES" ${ARGN})

    add_executable(${target_name} ${ARG_SOURCES})
    set_target_properties(${target_name} PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}"
    )

    target_link_libraries(${target_name} PRIVATE VolatileCompileOptions ${ARG_LIBS})

    if(ARG_CXX_STANDARD)
        target_compile_features(${target_name} PRIVATE cxx_std_${ARG_CXX_STANDARD})
    endif()
    if(ARG_DEFS)
        target_compile_definitions(${target_name} PRIVATE ${ARG_DEFS})
    endif()
    if(ARG_INCLUDES)
        target_include_directories(${target_name} PRIVATE ${ARG_INCLUDES})
    endif()
endfunction()
