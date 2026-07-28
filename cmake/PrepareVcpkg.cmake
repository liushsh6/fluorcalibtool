cmake_minimum_required(VERSION 3.24)

set(VCPKG_BASELINE "d015e31e90838a4c9dfa3eed45979bc70d9357fc")
cmake_path(SET VCPKG_ROOT NORMALIZE
    "${CMAKE_CURRENT_LIST_DIR}/../.tools/vcpkg")

find_program(GIT_EXECUTABLE NAMES git REQUIRED)
find_program(NINJA_EXECUTABLE NAMES ninja ninja-build REQUIRED)

if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux")
    find_program(BISON_EXECUTABLE NAMES bison)
    find_file(AUTOCONF_ARCHIVE_PTHREAD
        NAMES ax_pthread.m4
        PATHS /usr/share/aclocal /usr/local/share/aclocal
        NO_DEFAULT_PATH
    )
    if(NOT BISON_EXECUTABLE OR NOT AUTOCONF_ARCHIVE_PTHREAD)
        message(FATAL_ERROR
            "Linux host tools are incomplete. Install the required Ubuntu "
            "packages with:\n"
            "  sudo apt-get install -y autoconf autoconf-archive automake "
            "bison libtool\n"
            "Then run Environment | Prepare again."
        )
    endif()
endif()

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

set(VCPKG_CHECKOUT_VALID FALSE)
if(EXISTS "${VCPKG_ROOT}/.git")
    execute_process(
        COMMAND "${GIT_EXECUTABLE}" rev-parse --verify HEAD
        WORKING_DIRECTORY "${VCPKG_ROOT}"
        RESULT_VARIABLE VCPKG_HEAD_RESULT
        OUTPUT_QUIET
        ERROR_QUIET
    )
    if(VCPKG_HEAD_RESULT EQUAL 0)
        set(VCPKG_CHECKOUT_VALID TRUE)
    else()
        message(STATUS "Removing incomplete vcpkg checkout: ${VCPKG_ROOT}")
        file(REMOVE_RECURSE "${VCPKG_ROOT}")
    endif()
endif()

if(NOT VCPKG_CHECKOUT_VALID)
    file(MAKE_DIRECTORY "${CMAKE_CURRENT_LIST_DIR}/../.tools")
    message(STATUS "Fetching pinned vcpkg into ${VCPKG_ROOT}")
    execute_process(
        COMMAND "${GIT_EXECUTABLE}" init "${VCPKG_ROOT}"
        COMMAND_ERROR_IS_FATAL ANY
    )
    execute_process(
        COMMAND "${GIT_EXECUTABLE}" remote add origin
                https://github.com/microsoft/vcpkg.git
        WORKING_DIRECTORY "${VCPKG_ROOT}"
        COMMAND_ERROR_IS_FATAL ANY
    )
    execute_process(
        COMMAND "${GIT_EXECUTABLE}" fetch
                origin "${VCPKG_BASELINE}"
        WORKING_DIRECTORY "${VCPKG_ROOT}"
        COMMAND_ERROR_IS_FATAL ANY
    )
    execute_process(
        COMMAND "${GIT_EXECUTABLE}" checkout --detach FETCH_HEAD
        WORKING_DIRECTORY "${VCPKG_ROOT}"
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
            COMMAND "${GIT_EXECUTABLE}" fetch
                    origin "${VCPKG_BASELINE}"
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
