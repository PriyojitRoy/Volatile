cmake_minimum_required(VERSION 3.13)
project(VolatileTests LANGUAGES CXX C)

set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE TRUE)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(BUILD_TESTING ON CACHE BOOL "Build regression tests and match tools")
    add_subdirectory(.. ${CMAKE_BINARY_DIR}/engine)
endif()

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

add_executable(run_sprt RunSPRT.cpp)
target_link_libraries(run_sprt PRIVATE EngineLib)
apply_hardware_optimizations(run_sprt)

add_executable(run_all_tests RunAllTests.cpp)
target_link_libraries(run_all_tests PRIVATE EngineLib)
apply_hardware_optimizations(run_all_tests)

add_executable(run_optimizer RunOptimizer.cpp)
target_link_libraries(run_optimizer PRIVATE EngineLib)
apply_hardware_optimizations(run_optimizer)

add_executable(run_regressions
    regression/RunRegressions.cpp
    regression/Evaluation.cpp
    regression/Search.cpp
    regression/MoveGeneration.cpp)
target_link_libraries(run_regressions PRIVATE EngineLib)
apply_hardware_optimizations(run_regressions)
enable_testing()
foreach(suite evaluation search movegen)
    add_test(NAME ${suite}_regressions COMMAND run_regressions ${suite})
    set_tests_properties(${suite}_regressions PROPERTIES LABELS ${suite})
endforeach()

target_compile_definitions(run_all_tests PRIVATE
    VENGINE_CTEST_COMMAND="${CMAKE_CTEST_COMMAND}"
    VENGINE_TEST_DIRECTORY="${CMAKE_BINARY_DIR}")
add_dependencies(run_all_tests run_regressions)
if(TARGET Volatile)
    add_custom_target(optimizer
        COMMAND $<TARGET_FILE:run_optimizer>
        DEPENDS Volatile run_optimizer
        VERBATIM)
endif()
