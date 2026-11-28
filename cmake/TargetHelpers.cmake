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
