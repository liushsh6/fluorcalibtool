cmake_minimum_required(VERSION 3.24)

project(FluorCalibTool VERSION 3.0.1 LANGUAGES C CXX)

list(APPEND CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/cmake")

include(GNUInstallDirs)
include(CTest)
include(Dependencies)

set(TARGET_NAME "${PROJECT_NAME}")

file(MAKE_DIRECTORY "${PROJECT_BINARY_DIR}/generated")
configure_file(
    "${PROJECT_SOURCE_DIR}/cmake/templates/version.hpp.in"
    "${PROJECT_BINARY_DIR}/generated/version.hpp"
    @ONLY
)

add_subdirectory(src)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

include(Packaging)
