# ==============================================================================
# Compiler & Hardware Optimization Options
# ==============================================================================
include_guard(GLOBAL)

add_library(VolatileCompileOptions INTERFACE)

set(_VOLATILE_GCC_CLANG_WARNINGS
    -Wall
    -Wextra
    -Wno-unused-parameter
    -Wno-unused-variable
    -Wno-array-bounds
    -Wno-missing-field-initializers
    -Wno-unused-result
)

set(_VOLATILE_MSVC_WARNINGS
    /W4
    /wd4101
    /wd4100
    /wd4834
)

if(MSVC)
    target_compile_options(VolatileCompileOptions INTERFACE
        ${_VOLATILE_MSVC_WARNINGS}
        $<$<CONFIG:Release>:/Ox>
        $<$<CONFIG:Release>:/DNDEBUG>
    )
    if(NATIVE_ARCH AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|amd64|AMD64)$")
        target_compile_options(VolatileCompileOptions INTERFACE /arch:AVX2)
        message(STATUS "Detected x86_64 (MSVC) - Enabling /arch:AVX2")
    endif()
else()
    target_compile_options(VolatileCompileOptions INTERFACE
        ${_VOLATILE_GCC_CLANG_WARNINGS}
        $<$<CONFIG:Release>:-O3>
        $<$<CONFIG:Release>:-DNDEBUG>
    )
    target_link_options(VolatileCompileOptions INTERFACE
        $<$<CONFIG:Release>:-O3>
    )

    if(ENABLE_SANITIZERS)
        target_compile_options(VolatileCompileOptions INTERFACE
            -fsanitize=address,undefined
            -fno-omit-frame-pointer
        )
        target_link_options(VolatileCompileOptions INTERFACE
            -fsanitize=address,undefined
        )
    endif()

    if(NATIVE_ARCH AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(x86_64|amd64|AMD64)$")
        target_compile_options(VolatileCompileOptions INTERFACE -march=native -mbmi2 -mavx2)
        target_link_options(VolatileCompileOptions INTERFACE -march=native -mbmi2 -mavx2)
        message(STATUS "Detected x86_64 (GCC/Clang) - Enabling AVX2 and BMI2")
    elseif(NATIVE_ARCH AND CMAKE_SYSTEM_PROCESSOR MATCHES "^(aarch64|arm|arm64)$")
        target_compile_options(VolatileCompileOptions INTERFACE -march=native)
        target_link_options(VolatileCompileOptions INTERFACE -march=native)
        message(STATUS "Detected ARM64 (GCC/Clang) - Enabling NEON optimizations")
    endif()
endif()
