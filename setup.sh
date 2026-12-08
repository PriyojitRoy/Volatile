#!/usr/bin/env bash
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

# Volatile Setup Script for Unix-like systems (Linux, macOS, Termux)
set -e

echo "====================================="
echo "  Volatile Setup Script (Unix)"
echo "====================================="

# ==========================================
# Volatile Setup Configuration
# ==========================================
REQUIRED_TOOLS=("cmake" "make")
REQUIRED_CLANG_FORMAT_VERSION="18"
# SPRT Testing Requirements
VENV_DIR=".venv"

# 1. Resolve Python (python3 vs python)
if command -v python3 &> /dev/null; then
    PYTHON_CMD="python3"
elif command -v python &> /dev/null; then
    PYTHON_CMD="python"
else
    PYTHON_CMD="python3" # Fallback so it fails gracefully in check loop
fi
REQUIRED_TOOLS+=("$PYTHON_CMD")

# 2. Resolve C++ Compiler (g++ vs clang++)
if command -v g++ &> /dev/null; then
    COMPILER_CMD="g++"
elif command -v clang++ &> /dev/null; then
    COMPILER_CMD="clang++"
else
    COMPILER_CMD="g++" # Fallback so it fails gracefully in check loop
fi
REQUIRED_TOOLS+=("$COMPILER_CMD")

# ==========================================
# Core Functions
# ==========================================

check_tool() {
    local tool=$1
    local is_required=$2
    
    if command -v "$tool" &> /dev/null; then
        # Capture the first line of the version string
        local version_info=$("$tool" --version 2>&1 | head -n 1 || echo "Found")
        echo "[+] Found $tool: $version_info"
    else
        if [ "$is_required" = true ]; then
            echo "[-] Error: Required tool '$tool' is missing."
            exit 1
        else
            echo "[-] Warning: Optional tool '$tool' is missing."
        fi
    fi
}

setup_venv() {
    local python_cmd=$1
    echo "-------------------------------------"
    
    # Termux specific fixes for numpy/ninja compilation issues
    local is_termux=false
    local venv_args=""
    if [[ "$(uname -o 2>/dev/null)" == *"Android"* ]] || [[ "$PREFIX" == *"com.termux"* ]]; then
        is_termux=true
        echo "Termux environment detected!"
        echo "Translating requirements.txt into native Termux packages..."
        
        # Read from requirements-sys.txt for heavy C-extension packages
        if [ -f "requirements-sys.txt" ]; then
            while read -r line; do
                # Skip comments and empty lines
                [[ "$line" =~ ^#.*$ ]] || [[ -z "$line" ]] && continue
                local pkg_name=$(echo "$line" | grep -o '^[A-Za-z0-9_-]*' | tr '[:upper:]' '[:lower:]')
                if [ -n "$pkg_name" ]; then
                    echo "Attempting to install system-level C-extension: python-$pkg_name"
                    if ! pkg install -y "python-$pkg_name"; then
                        echo "[-] Warning: Failed to install python-$pkg_name natively. Pip will attempt to build it."
                    fi
                fi
            done < requirements-sys.txt
        fi
        venv_args="--system-site-packages"
    fi

    if [ -d "$VENV_DIR" ]; then
        echo "Removing existing virtual environment to ensure a clean build..."
        rm -rf "$VENV_DIR"
    fi
    
    echo "Creating Python virtual environment in $VENV_DIR..."
    "$python_cmd" -m venv $venv_args "$VENV_DIR"

    echo "Activating virtual environment..."
    source "$VENV_DIR/bin/activate"

    echo "Installing Python dependencies via pip..."
    python -m pip install --upgrade pip
    
    # On Termux, we completely hide requirements-sys.txt from pip to strictly forbid
    # it from attempting to build numpy/pillow from source if the native pkg install failed
    # or if the venv fails to expose the system site-packages correctly.
    if [ "$is_termux" = true ]; then
        PIP_ARGS="-r requirements.txt"
    else
        PIP_ARGS="-r requirements-sys.txt -r requirements.txt"
    fi

    if ! python -m pip install $PIP_ARGS; then
        echo ""
        echo "================================================================"
        echo " [WARNING] Python Dependencies Failed to Install"
        echo "================================================================"
        echo " Some utility scripts in scripts/ may not work correctly."
        echo " However, this does NOT affect the actual C++ chess engine."
        echo " You can still compile, run, and play against the engine perfectly!"
        echo "================================================================"
    fi
}

# ==========================================
# Main Execution
# ==========================================

# Check Required Tools
for tool in "${REQUIRED_TOOLS[@]}"; do
    check_tool "$tool" true
done

# Check pinned clang-format (required for consistent code formatting)
check_clang_format() {
    local cf_cmd=""
    if command -v "clang-format-${REQUIRED_CLANG_FORMAT_VERSION}" &> /dev/null; then
        cf_cmd="clang-format-${REQUIRED_CLANG_FORMAT_VERSION}"
    elif [ -x "/opt/homebrew/opt/llvm@${REQUIRED_CLANG_FORMAT_VERSION}/bin/clang-format" ]; then
        cf_cmd="/opt/homebrew/opt/llvm@${REQUIRED_CLANG_FORMAT_VERSION}/bin/clang-format"
    elif command -v clang-format &> /dev/null; then
        cf_cmd="clang-format"
    else
        echo "[-] Error: Required tool 'clang-format' (version ${REQUIRED_CLANG_FORMAT_VERSION}.x) is missing."
        echo "    Install clang-format-${REQUIRED_CLANG_FORMAT_VERSION} and re-run setup.sh."
        exit 1
    fi

    local cf_version
    cf_version=$("$cf_cmd" --version 2>&1 | head -n 1 || echo "")
    if echo "$cf_version" | grep -qE "version ${REQUIRED_CLANG_FORMAT_VERSION}\."; then
        echo "[+] Found clang-format: $cf_version"
    else
        echo "[-] Error: clang-format version ${REQUIRED_CLANG_FORMAT_VERSION}.x is required (found: ${cf_version:-unknown})."
        echo "    Install clang-format-${REQUIRED_CLANG_FORMAT_VERSION} so formatting matches CI."
        exit 1
    fi
}
check_clang_format

# ==========================================
# SPRT Testing Notice
# ==========================================
echo ""
echo "[*] NOTE: If you plan to make changes to the search or evaluation logic,"
echo "    SPRT verification is STRICTLY REQUIRED. To run SPRT tests, you must"
echo "    have either \`fastchess\` or \`cutechess-cli\` installed on your system."
echo "    Please see tests/RunSPRT.cpp for path configuration."
echo ""
# Setup Python Environment
setup_venv "$PYTHON_CMD"

echo "====================================="
echo "Setup complete!"
echo "To activate the virtual environment manually, run: source $VENV_DIR/bin/activate"
echo "To build the engine, run:"
echo "  mkdir -p build && cd build && cmake .. -DUSE_NNUE=OFF && make -j\$(nproc)"
