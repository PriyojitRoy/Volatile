cmake_minimum_required(VERSION 3.13)
project(VolatileTests LANGUAGES CXX C)

set(CMAKE_INTERPROCEDURAL_OPTIMIZATION TRUE)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    add_subdirectory(.. ${CMAKE_BINARY_DIR}/engine)
endif()

set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR})

add_executable(run_movegen RunMoveGen.cpp)
target_link_libraries(run_movegen PRIVATE EngineLib)
apply_hardware_optimizations(run_movegen)

add_executable(run_eval RunEval.cpp)
target_link_libraries(run_eval PRIVATE EngineLib)
apply_hardware_optimizations(run_eval)

add_executable(run_sprt RunSPRT.cpp)
target_link_libraries(run_sprt PRIVATE EngineLib)
apply_hardware_optimizations(run_sprt)

add_executable(run_all_tests RunAllTests.cpp)
target_link_libraries(run_all_tests PRIVATE EngineLib)
apply_hardware_optimizations(run_all_tests)
