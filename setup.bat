@echo off
rem SPDX-License-Identifier: MIT
rem
rem MIT License
rem
rem Copyright (c) 2026 Priyojit Roy
rem
rem Permission is hereby granted, free of charge, to any person obtaining a copy
rem of this software and associated documentation files (the "Software"), to deal
rem in the Software without restriction, including without limitation the rights
rem to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
rem copies of the Software, and to permit persons to whom the Software is
rem furnished to do so, subject to the following conditions:
rem
rem The above copyright notice and this permission notice shall be included in all
rem copies or substantial portions of the Software.
rem
rem THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
rem IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
rem FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
rem AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
rem LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
rem OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
rem SOFTWARE.

setlocal EnableDelayedExpansion

echo =====================================
echo   Volatile Setup Script (Windows)
echo =====================================

:: ==========================================
:: Volatile Setup Configuration
:: ==========================================
set VENV_DIR=.venv
set REQUIRED_TOOLS=cmake
set REQUIRED_CLANG_FORMAT_VERSION=18
set OPTIONAL_TOOLS=fastchess cutechess-cli

:: 1. Resolve Python (python3 vs python)
where python >nul 2>nul
if %ERRORLEVEL% EQU 0 (
    set PYTHON_CMD=python
) else (
    set PYTHON_CMD=python3
)
set REQUIRED_TOOLS=%REQUIRED_TOOLS% %PYTHON_CMD%

:: 2. Resolve C++ Compiler (cl vs g++)
where cl >nul 2>nul
if %ERRORLEVEL% EQU 0 (
    set REQUIRED_TOOLS=%REQUIRED_TOOLS% cl
) else (
    where g++ >nul 2>nul
    if %ERRORLEVEL% EQU 0 (
        set REQUIRED_TOOLS=%REQUIRED_TOOLS% g++
    ) else (
        :: Fallback so it fails gracefully in check loop
        set REQUIRED_TOOLS=%REQUIRED_TOOLS% cl
    )
)

:: ==========================================
:: Main Execution
:: ==========================================

:: Check Required Tools
for %%T in (%REQUIRED_TOOLS%) do (
    call :CheckTool %%T true
    if !ERRORLEVEL! NEQ 0 exit /b 1
)

:: Check pinned clang-format (required for consistent code formatting)
call :CheckClangFormat
if %ERRORLEVEL% NEQ 0 exit /b 1

:: ==========================================
:: SPRT Testing Notice
:: ==========================================
echo.
echo [*] NOTE: If you plan to make changes to the search or evaluation logic,
echo     SPRT verification is STRICTLY REQUIRED. To run SPRT tests, you must
echo     have either fastchess or cutechess-cli installed on your system.
echo     Please see tests\RunSPRT.cpp for path configuration.
echo.
:: Setup Virtual Environment
call :SetupVenv

echo =====================================
echo Setup complete!
echo To activate the virtual environment manually, run: %VENV_DIR%\Scripts\activate
echo To build the engine, run:
echo   mkdir build ^&^& cd build ^&^& cmake .. -DUSE_NNUE=OFF ^&^& cmake --build . --config Release
exit /b 0

:: ==========================================
:: Subroutines
:: ==========================================

:CheckTool
set TOOL=%1
set IS_REQUIRED=%2

where %TOOL% >nul 2>nul
if %ERRORLEVEL% EQU 0 (
    :: Try to print version if possible
    for /f "tokens=*" %%i in ('%TOOL% --version 2^>nul ^| findstr /R "."') do (
        echo [+] Found %TOOL%: %%i
        exit /b 0
    )
    echo [+] Found %TOOL%
) else (
    if "%IS_REQUIRED%"=="true" (
        echo [-] Error: Required tool '%TOOL%' is missing.
        exit /b 1
    ) else (
        echo [-] Warning: Optional tool '%TOOL%' is missing.
    )
)
exit /b 0

:CheckClangFormat
set CF_CMD=
where clang-format-%REQUIRED_CLANG_FORMAT_VERSION% >nul 2>nul
if %ERRORLEVEL% EQU 0 (
    set CF_CMD=clang-format-%REQUIRED_CLANG_FORMAT_VERSION%
) else (
    where clang-format >nul 2>nul
    if %ERRORLEVEL% EQU 0 (
        set CF_CMD=clang-format
    )
)
if "%CF_CMD%"=="" (
    echo [-] Error: Required tool 'clang-format' ^(version %REQUIRED_CLANG_FORMAT_VERSION%.x^) is missing.
    echo     Install LLVM %REQUIRED_CLANG_FORMAT_VERSION% ^(clang-format^) and re-run setup.bat.
    exit /b 1
)
for /f "tokens=*" %%i in ('%CF_CMD% --version 2^>nul') do (
    echo %%i | findstr /R "version %REQUIRED_CLANG_FORMAT_VERSION%\." >nul
    if !ERRORLEVEL! EQU 0 (
        echo [+] Found clang-format: %%i
        exit /b 0
    ) else (
        echo [-] Error: clang-format version %REQUIRED_CLANG_FORMAT_VERSION%.x is required ^(found: %%i^).
        echo     Install LLVM %REQUIRED_CLANG_FORMAT_VERSION% so formatting matches CI.
        exit /b 1
    )
)
echo [-] Error: Could not determine clang-format version.
exit /b 1

:SetupVenv
echo -------------------------------------
    if exist %VENV_DIR% (
        echo Removing existing virtual environment to ensure a clean build...
        rmdir /s /q %VENV_DIR%
    )
    
    echo Creating Python virtual environment in %VENV_DIR%...
    %PYTHON_CMD% -m venv %VENV_DIR%

echo Activating virtual environment...
call %VENV_DIR%\Scripts\activate.bat

echo Installing Python dependencies...
python -m pip install --upgrade pip
python -m pip install -r requirements-sys.txt -r requirements.txt
if %ERRORLEVEL% NEQ 0 (
    echo.
    echo ================================================================
    echo  [WARNING] Python Dependencies Failed to Install
    echo ================================================================
    echo  Some utility scripts in scripts/ may not work correctly.
    echo  However, this does NOT affect the actual C++ chess engine.
    echo  You can still compile, run, and play against the engine perfectly!
    echo ================================================================
)
exit /b 0
