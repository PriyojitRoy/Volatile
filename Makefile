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

# Thin wrapper around the CMake build for tools that expect `make`, such as OpenBench workers,
# which run `make -j EXE=<name> [CXX=<compiler>]` in the repository root and expect the engine
# binary at ./<name>. CMake stays the only real build description.
#
#   make                     Release HCE engine at ./Volatile
#   make EXE=foo CXX=clang++ engine at ./foo, built with clang++
#   make TUNE=1              expose search/time parameters as UCI options (OpenBench SPSA)

EXE       ?= Volatile
TUNE      ?= 0
BUILD_DIR ?= build_make
JOBS      ?= $(shell nproc 2>/dev/null || echo 4)

# The C compiler builds Fathom and must match the C++ compiler, or LTO cannot link them.
ifeq ($(origin CC),default)
    CC := $(subst clang++,clang,$(subst g++,gcc,$(CXX)))
endif

ifeq ($(TUNE),1)
    SPSA := ON
else
    SPSA := OFF
endif

.PHONY: all clean format format-check docs

all:
	cmake -S . -B $(BUILD_DIR) -DCMAKE_BUILD_TYPE=Release -DUSE_NNUE=OFF -DSPSA_TUNING=$(SPSA) \
		-DCMAKE_CXX_COMPILER=$(CXX) -DCMAKE_C_COMPILER=$(CC)
	env -u MAKEFLAGS -u MFLAGS cmake --build $(BUILD_DIR) --target Volatile --parallel $(JOBS)
	cp $(BUILD_DIR)/Volatile $(EXE)

format:
	cmake -S . -B $(BUILD_DIR)
	cmake --build $(BUILD_DIR) --target format

format-check:
	cmake -S . -B $(BUILD_DIR)
	cmake --build $(BUILD_DIR) --target format-check

docs:
	cmake -S . -B $(BUILD_DIR)
	cmake --build $(BUILD_DIR) --target docs

clean:
	rm -rf $(BUILD_DIR)
