cmake_minimum_required(VERSION 3.13)
project(Volatile LANGUAGES CXX C)

if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build configuration" FORCE)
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
if(BUILD_TUNING AND USE_NNUE)
    message(FATAL_ERROR "HCE tuning tools require USE_NNUE=OFF")
endif()
if(USE_NNUE)
    message(STATUS "Evaluation backend: NNUE")
else()
    message(STATUS "Evaluation backend: HCE (default)")
endif()

# ==============================================================================
# Architecture & Warning Optimizations
# ==============================================================================
set(GCC_CLANG_WARNINGS
    -Wall
    -Wextra
    -Wno-unused-parameter
    -Wno-unused-variable
    -Wno-array-bounds
    -Wno-missing-field-initializers
    -Wno-unused-result
)

set(MSVC_WARNINGS
    /W4
    /wd4101
    /wd4100
    /wd4834 
)

function(apply_hardware_optimizations target_name)
    if(MSVC)
        target_compile_options(${target_name} PUBLIC ${MSVC_WARNINGS} $<$<CONFIG:Release>:/Ox> $<$<CONFIG:Release>:/DNDEBUG>)
        if(NATIVE_ARCH AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|amd64|AMD64)$")
            target_compile_options(${target_name} PUBLIC /arch:AVX2)
            message(STATUS "Detected x86_64 (MSVC) - Enabling /arch:AVX2")
        endif()
    else()
        target_compile_options(${target_name} PUBLIC ${GCC_CLANG_WARNINGS} $<$<CONFIG:Release>:-O3> $<$<CONFIG:Release>:-DNDEBUG>)
        target_link_options(${target_name} PUBLIC $<$<CONFIG:Release>:-O3>)
        if(ENABLE_SANITIZERS)
            target_compile_options(${target_name} PUBLIC -fsanitize=address,undefined -fno-omit-frame-pointer)
            target_link_options(${target_name} PUBLIC -fsanitize=address,undefined)
        endif()
        if(NATIVE_ARCH AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|amd64|AMD64)$")
            target_compile_options(${target_name} PUBLIC -march=native -mbmi2 -mavx2)
            target_link_options(${target_name} PUBLIC -march=native -mbmi2 -mavx2)
            message(STATUS "Detected x86_64 (GCC/Clang) - Enabling AVX2 and BMI2")
        elseif(NATIVE_ARCH AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm|arm64)$")
            target_compile_options(${target_name} PUBLIC -march=native)
            target_link_options(${target_name} PUBLIC -march=native)
            message(STATUS "Detected ARM64 (GCC/Clang) - Enabling NEON optimizations")
        endif()
    endif()
endfunction()

# ==============================================================================
# Global Optimization: Link-Time Optimization (LTO / IPO)
# ==============================================================================
# Force Termux (Android) Clang to use 'lld' linker for successful LTO compilation
if(CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND CMAKE_SYSTEM_NAME MATCHES "Android")
    add_link_options(-fuse-ld=lld)
endif()

cmake_policy(SET CMP0069 NEW)
include(CheckIPOSupported)
check_ipo_supported(RESULT ipo_supported OUTPUT error)

if(ipo_supported)
    message(STATUS "IPO / LTO supported - Enabling it for maximum speed!")
    set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE TRUE)
else()
    message(STATUS "IPO / LTO not supported on this platform/compiler.")
endif()

# ==============================================================================
# Target Definitions
# ==============================================================================
# 1. Engine Library (Core logic)
add_library(EngineLib STATIC)
target_include_directories(EngineLib PUBLIC include)
apply_hardware_optimizations(EngineLib)

if(USE_NNUE)
    target_compile_definitions(EngineLib PUBLIC USE_NNUE)
endif()

add_library(ApplicationLib STATIC)
target_link_libraries(ApplicationLib PUBLIC EngineLib)

add_subdirectory(src)

if(NOT BUILD_TUNING)
    add_executable(Volatile src/main.cpp)
    target_link_libraries(Volatile PRIVATE ApplicationLib)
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
