# Compiler selection has to happen before project(), so mirror CTest's ON
# default and the optimized development profile's default RelWithDebInfo.
function(pictura_prefer_clang23)
    get_property(multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
    if(NOT CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux" OR multi_config
       OR CMAKE_CONFIGURATION_TYPES OR (DEFINED BUILD_TESTING AND NOT BUILD_TESTING)
       OR DEFINED CMAKE_CXX_COMPILER OR DEFINED ENV{CXX}
       OR DEFINED CMAKE_TOOLCHAIN_FILE OR DEFINED ENV{CMAKE_TOOLCHAIN_FILE}
       OR DEFINED CMAKE_SYSTEM_NAME OR CMAKE_CROSSCOMPILING
       OR DEFINED CMAKE_CXX_COMPILER_TARGET OR DEFINED CMAKE_SYSROOT
       OR EXISTS "${CMAKE_BINARY_DIR}/CMakeCache.txt")
        return()
    endif()

    if(DEFINED CMAKE_BUILD_TYPE)
        set(profile "${CMAKE_BUILD_TYPE}")
    else()
        set(profile "$ENV{CMAKE_BUILD_TYPE}")
    endif()
    if(profile AND NOT profile MATCHES "^(Release|RelWithDebInfo)$")
        return()
    endif()

    foreach(name IN ITEMS clang++-23 clang++)
        unset(driver)
        find_program(driver NAMES "${name}" PATHS ENV PATH NO_DEFAULT_PATH NO_CACHE)
        if(NOT driver)
            continue()
        endif()
        execute_process(COMMAND "${driver}" --version
            RESULT_VARIABLE status OUTPUT_VARIABLE version ERROR_QUIET TIMEOUT 5)
        if(status STREQUAL "0" AND version MATCHES "(^|[ \t])clang version 23\\.")
            set(CMAKE_CXX_COMPILER "${driver}" CACHE FILEPATH "C++ compiler")
            message(STATUS "Using Clang 23 for development: ${driver}")
            return()
        endif()
    endforeach()
endfunction()

pictura_prefer_clang23()
