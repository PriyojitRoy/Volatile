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
# License Headers (script mode)
# ==============================================================================
# Every C++ file starts with the LICENSE text as a block comment. LICENSE is the
# only copy that is edited by hand; this script builds the header from it, so a
# change there (a new copyright year, say) reaches every file on `make format`.
#
#   cmake -DMODE=fix|check -DLICENSE_FILE=<LICENSE> -DFILE_LIST=<list> \
#         -DROOT=<source dir> -P LicenseHeader.cmake
#
# FILE_LIST holds one absolute path per line. In fix mode a file with no header
# gets one prepended, and a leading block comment that mentions a license is
# replaced. A file whose header is not at the very top is never rewritten,
# because guessing where it ends could delete code; it is reported instead.
cmake_minimum_required(VERSION 3.16)

set(SPDX_ID "MIT")

foreach(_var MODE LICENSE_FILE FILE_LIST ROOT)
    if(NOT DEFINED ${_var})
        message(FATAL_ERROR "LicenseHeader.cmake: -D${_var}=... is required")
    endif()
endforeach()
if(NOT MODE STREQUAL "fix" AND NOT MODE STREQUAL "check")
    message(FATAL_ERROR "LicenseHeader.cmake: MODE must be 'fix' or 'check', got '${MODE}'")
endif()

# Build the header: " * " before each LICENSE line, a bare " *" for blank ones.
file(READ "${LICENSE_FILE}" _license)
string(REGEX REPLACE "\n+$" "" _license "${_license}")
string(REPLACE "\n" "\n * " _body " * ${_license}")
string(REPLACE " * \n" " *\n" _body "${_body}")
set(_header "/*\n * SPDX-License-Identifier: ${SPDX_ID}\n *\n${_body}\n */\n")
string(LENGTH "${_header}" _header_len)

file(STRINGS "${FILE_LIST}" _files)
set(_bad "")
set(_manual "")
set(_changed 0)

foreach(_file IN LISTS _files)
    file(READ "${_file}" _src)
    string(SUBSTRING "${_src}" 0 ${_header_len} _head)
    if(_head STREQUAL _header)
        continue()
    endif()

    file(RELATIVE_PATH _rel "${ROOT}" "${_file}")

    # Find an existing license comment at the very top of the file.
    set(_old_end -1)
    string(SUBSTRING "${_src}" 0 2 _opening)
    if(_opening STREQUAL "/*")
        string(FIND "${_src}" "*/" _close)
        if(_close GREATER 0)
            string(SUBSTRING "${_src}" 0 ${_close} _comment)
            if(_comment MATCHES "SPDX-License-Identifier|License|Copyright")
                math(EXPR _old_end "${_close} + 2")
            endif()
        endif()
    endif()

    if(_old_end LESS 0)
        string(SUBSTRING "${_src}" 0 2048 _top)
        if(_top MATCHES "SPDX-License-Identifier")
            list(APPEND _manual "${_rel}")
            continue()
        endif()
    endif()

    if(MODE STREQUAL "check")
        list(APPEND _bad "${_rel}")
        continue()
    endif()

    if(_old_end LESS 0)
        set(_new "${_header}\n${_src}")
        set(_what "Added")
    else()
        # Keep everything after the old comment, minus the newline that ended it.
        # (Not REGEX REPLACE "^\n": CMake re-anchors ^ after each match and would
        # also eat the blank line below the header.)
        string(SUBSTRING "${_src}" ${_old_end} -1 _rest)
        string(SUBSTRING "${_rest}" 0 1 _first)
        if(_first STREQUAL "\n")
            string(SUBSTRING "${_rest}" 1 -1 _rest)
        endif()
        set(_new "${_header}${_rest}")
        set(_what "Updated")
    endif()
    file(WRITE "${_file}" "${_new}")
    message(STATUS "${_what} license header: ${_rel}")
    math(EXPR _changed "${_changed} + 1")
endforeach()

set(_report "")
if(_bad)
    list(JOIN _bad "\n  " _bad_text)
    string(APPEND _report "These files do not start with the license header built from LICENSE. "
        "Run 'make format' to fix them:\n  ${_bad_text}\n")
endif()
if(_manual)
    list(JOIN _manual "\n  " _manual_text)
    string(APPEND _report "These files mention SPDX-License-Identifier but not in a header at the "
        "top, so they were left alone. Move the license comment to line 1:\n  ${_manual_text}\n")
endif()
if(_report)
    message(FATAL_ERROR "${_report}")
endif()
if(MODE STREQUAL "fix" AND _changed EQUAL 0)
    message(STATUS "License headers: all files up to date")
endif()
