cmake_minimum_required(VERSION 3.13)
project(VolatileTuner LANGUAGES CXX C)

set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE TRUE)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(BUILD_TUNING ON CACHE BOOL "Build HCE tuning tools")
    add_subdirectory(.. ${CMAKE_BINARY_DIR}/engine)
endif()
# CMakeLists.txt for Volatile Texel Tuner

file(READ "${CMAKE_CURRENT_SOURCE_DIR}/config.h" CONFIG_H_CONTENT)
string(REGEX MATCH "#define[ \t]+TEXEL_TUNER_PATH[ \t]+\"([^\"]+)\"" _match "${CONFIG_H_CONTENT}")
set(TEXEL_TUNER_PATH "${CMAKE_MATCH_1}")

if(NOT TEXEL_TUNER_PATH)
    message(FATAL_ERROR "Could not find #define TEXEL_TUNER_PATH \"...\" in tune/config.h")
endif()

get_filename_component(TEXEL_TUNER_ROOT "${TEXEL_TUNER_PATH}" ABSOLUTE BASE_DIR "${CMAKE_CURRENT_SOURCE_DIR}")
set(TEXEL_TUNER_DIR "${TEXEL_TUNER_ROOT}/src")

# The tuner executable
add_executable(run_texel_tuner
    ${CMAKE_CURRENT_SOURCE_DIR}/main.cpp
    ${TEXEL_TUNER_DIR}/tuner.cpp
    ${TEXEL_TUNER_DIR}/threadpool.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/VolatileEval.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/RuntimeEval.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/EvalParameters.cpp
)

# Force CMake to put the executable directly in build_tuner/ instead of build_tuner/tune/
set_target_properties(run_texel_tuner PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")

# Include paths:
# Our tune/ directory (for VolatileEval.h and our custom config.h)
# The texel-tuner src/ directory (for base.h, tuner.h, external/chess.hpp)
target_include_directories(run_texel_tuner PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${TEXEL_TUNER_DIR}
)

# C++20 required by texel-tuner
target_compile_features(run_texel_tuner PRIVATE cxx_std_20)
target_compile_definitions(run_texel_tuner PRIVATE TUNE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")

# Threading
find_package(Threads REQUIRED)
target_link_libraries(run_texel_tuner PRIVATE Threads::Threads)
target_link_libraries(run_texel_tuner PRIVATE EngineLib)

# Hardware optimizations for speed
if(COMMAND apply_hardware_optimizations)
    apply_hardware_optimizations(run_texel_tuner)
endif()


# SPSA Tuner executable
add_executable(run_spsa_tuner ${CMAKE_CURRENT_SOURCE_DIR}/../tools/tuning/RunSPSA.cpp)
target_compile_definitions(run_spsa_tuner PRIVATE VENGINE_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/..")
set_target_properties(run_spsa_tuner PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
if(COMMAND apply_hardware_optimizations)
    apply_hardware_optimizations(run_spsa_tuner)
endif()

# SPSA Engine executable (with SPSA_TUNING macro)
add_executable(Volatile_SPSA ${CMAKE_CURRENT_SOURCE_DIR}/../src/main.cpp)
target_link_libraries(Volatile_SPSA PRIVATE ApplicationLib)
target_compile_definitions(Volatile_SPSA PRIVATE SPSA_TUNING)
# Make sure EngineLib itself gets compiled with SPSA_TUNING in the tuner build
target_compile_definitions(EngineLib PUBLIC SPSA_TUNING)
set_target_properties(Volatile_SPSA PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}")
if(COMMAND apply_hardware_optimizations)
    apply_hardware_optimizations(Volatile_SPSA)
endif()
add_executable(run_tuning_trace_tests
    ${CMAKE_CURRENT_SOURCE_DIR}/../tests/eval/RunTuningTrace.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/VolatileEval.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/RuntimeEval.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/EvalParameters.cpp)
target_include_directories(run_tuning_trace_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR} ${TEXEL_TUNER_DIR})
target_compile_features(run_tuning_trace_tests PRIVATE cxx_std_20)
target_compile_definitions(run_tuning_trace_tests PRIVATE TUNE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
target_link_libraries(run_tuning_trace_tests PRIVATE EngineLib)

enable_testing()
add_test(NAME tuning_trace COMMAND run_tuning_trace_tests)

if(TARGET run_all_tests)
    add_dependencies(run_all_tests run_tuning_trace_tests)
endif()
