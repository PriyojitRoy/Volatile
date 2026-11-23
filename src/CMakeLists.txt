add_subdirectory(core)
add_subdirectory(eval)
add_subdirectory(search)
add_subdirectory(uci)
add_subdirectory(${PROJECT_SOURCE_DIR}/third_party/fathom ${CMAKE_BINARY_DIR}/third_party/fathom)

add_subdirectory(${PROJECT_SOURCE_DIR}/tools ${CMAKE_BINARY_DIR}/tools)
