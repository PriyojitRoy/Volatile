# ==============================================================================
# Link-Time Optimization (LTO / IPO)
# ==============================================================================
include_guard(GLOBAL)

function(volatile_configure_lto)
    # Force Termux (Android) Clang to use lld for successful LTO compilation
    if(CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND CMAKE_SYSTEM_NAME MATCHES "Android")
        add_link_options(-fuse-ld=lld)
    endif()

    cmake_policy(SET CMP0069 NEW)
    include(CheckIPOSupported)
    check_ipo_supported(RESULT _ipo_supported OUTPUT _ipo_error)

    if(_ipo_supported)
        message(STATUS "IPO / LTO supported - Enabling Release LTO")
        set(CMAKE_INTERPROCEDURAL_OPTIMIZATION_RELEASE TRUE PARENT_SCOPE)
    else()
        message(STATUS "IPO / LTO not supported on this platform/compiler")
    endif()
endfunction()
