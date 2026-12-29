cmake_minimum_required(VERSION 3.24)

project(FluorCalibTool VERSION 4.6.2 LANGUAGES C CXX)

# A two-part display version still needs a numeric patch macro in version.hpp.
if(PROJECT_VERSION_PATCH STREQUAL "")
    set(PROJECT_VERSION_PATCH 0)
endif()

# Public HTTPS JSON feed maintained by the software publisher; empty disables
# remote update checks rather than attempting to access private GitHub releases.
set(APP_UPDATE_FEED_URL "" CACHE STRING "HTTPS URL of the release update manifest")
option(FLUORCALIBTOOL_LITE "Build the lite edition" OFF)
set(APP_LITE_UPDATE_FEED_URL "" CACHE STRING "HTTPS URL of the lite release update manifest")
set(APP_PRODUCT_NAME "FluorCalibTool")
set(APP_DESKTOP_ID "fluorcalibtool")
set(APP_BUNDLE_ID "com.fluor.calibtool")
if(FLUORCALIBTOOL_LITE)
    set(APP_PRODUCT_NAME "FluorCalibToolLite")
    set(APP_DESKTOP_ID "fluorcalibtool-lite")
    set(APP_BUNDLE_ID "com.fluor.calibtool.lite")
    # Never let a lite package follow the full edition update feed.
    set(APP_UPDATE_FEED_URL "${APP_LITE_UPDATE_FEED_URL}")
endif()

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

configure_file(
    "${PROJECT_SOURCE_DIR}/cmake/templates/edition.hpp.in"
    "${PROJECT_BINARY_DIR}/generated/edition.hpp"
    @ONLY
)

add_subdirectory(src)

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

include(Packaging)
