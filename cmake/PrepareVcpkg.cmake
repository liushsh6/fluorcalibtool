cmake_minimum_required(VERSION 3.24)

set(VCPKG_BASELINE "7989da9b9a6a900415682b47d1232dbbf60f9dfb")
cmake_path(SET VCPKG_ROOT NORMALIZE
    "${CMAKE_CURRENT_LIST_DIR}/../.tools/vcpkg")

find_program(GIT_EXECUTABLE NAMES git REQUIRED)
find_program(NINJA_EXECUTABLE NAMES ninja ninja-build REQUIRED)

# CMake keeps the first toolchain path in its cache. Remove only caches created
# by the former empty VCPKG_ROOT expansion so the corrected preset can take effect.
file(GLOB OLD_CMAKE_CACHES
    "${CMAKE_CURRENT_LIST_DIR}/../build/*/CMakeCache.txt")
foreach(CACHE_FILE IN LISTS OLD_CMAKE_CACHES)
    file(READ "${CACHE_FILE}" CACHE_CONTENT)
    if(CACHE_CONTENT MATCHES
            "CMAKE_TOOLCHAIN_FILE:[^=]*=/scripts/buildsystems/vcpkg\\.cmake")
        message(STATUS "Removing stale toolchain cache: ${CACHE_FILE}")
        file(REMOVE "${CACHE_FILE}")
    endif()
endforeach()

if(EXISTS "${VCPKG_ROOT}" AND NOT EXISTS "${VCPKG_ROOT}/.git")
    message(FATAL_ERROR
        "${VCPKG_ROOT} exists but is not a vcpkg Git checkout. "
        "Please remove or rename this directory and run the task again.")
endif()

if(NOT EXISTS "${VCPKG_ROOT}/.git")
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_LIST_DIR}/../.tools")
    message(STATUS "Cloning pinned vcpkg into ${VCPKG_ROOT}")
    execute_process(
        COMMAND "${GIT_EXECUTABLE}" clone --filter=blob:none
                https://github.com/microsoft/vcpkg.git "${VCPKG_ROOT}"
        COMMAND_ERROR_IS_FATAL ANY
    )
endif()

execute_process(
    COMMAND "${GIT_EXECUTABLE}" rev-parse HEAD
    WORKING_DIRECTORY "${VCPKG_ROOT}"
    OUTPUT_VARIABLE VCPKG_HEAD
    OUTPUT_STRIP_TRAILING_WHITESPACE
    COMMAND_ERROR_IS_FATAL ANY
)

set(VCPKG_CHECKOUT_CHANGED FALSE)
if(NOT VCPKG_HEAD STREQUAL VCPKG_BASELINE)
    set(VCPKG_CHECKOUT_CHANGED TRUE)
    message(STATUS "Checking out vcpkg baseline ${VCPKG_BASELINE}")
    execute_process(
        COMMAND "${GIT_EXECUTABLE}" checkout --detach "${VCPKG_BASELINE}"
        WORKING_DIRECTORY "${VCPKG_ROOT}"
        RESULT_VARIABLE CHECKOUT_RESULT
    )
    if(NOT CHECKOUT_RESULT EQUAL 0)
        execute_process(
            COMMAND "${GIT_EXECUTABLE}" fetch --depth=1 origin "${VCPKG_BASELINE}"
            WORKING_DIRECTORY "${VCPKG_ROOT}"
            COMMAND_ERROR_IS_FATAL ANY
        )
        execute_process(
            COMMAND "${GIT_EXECUTABLE}" checkout --detach "${VCPKG_BASELINE}"
            WORKING_DIRECTORY "${VCPKG_ROOT}"
            COMMAND_ERROR_IS_FATAL ANY
        )
    endif()
endif()

if(WIN32)
    set(VCPKG_PROGRAM "${VCPKG_ROOT}/vcpkg.exe")
    set(BOOTSTRAP_COMMAND "${VCPKG_ROOT}/bootstrap-vcpkg.bat")
else()
    set(VCPKG_PROGRAM "${VCPKG_ROOT}/vcpkg")
    set(BOOTSTRAP_COMMAND "${VCPKG_ROOT}/bootstrap-vcpkg.sh")
endif()

if(VCPKG_CHECKOUT_CHANGED AND EXISTS "${VCPKG_PROGRAM}")
    file(REMOVE "${VCPKG_PROGRAM}")
endif()

if(NOT EXISTS "${VCPKG_PROGRAM}")
    message(STATUS "Bootstrapping vcpkg")
    execute_process(
        COMMAND "${BOOTSTRAP_COMMAND}" -disableMetrics
        WORKING_DIRECTORY "${VCPKG_ROOT}"
        COMMAND_ERROR_IS_FATAL ANY
    )
endif()

message(STATUS "Ninja: ${NINJA_EXECUTABLE}")
message(STATUS "vcpkg: ${VCPKG_ROOT}")
