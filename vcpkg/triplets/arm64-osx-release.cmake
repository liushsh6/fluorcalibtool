set(VCPKG_TARGET_ARCHITECTURE arm64)
set(VCPKG_CRT_LINKAGE dynamic)
set(VCPKG_LIBRARY_LINKAGE static)

set(VCPKG_CMAKE_SYSTEM_NAME Darwin)
set(VCPKG_OSX_ARCHITECTURES arm64)
# Match CMakePresets.json: dependencies must not require macOS 15 APIs.
set(VCPKG_OSX_DEPLOYMENT_TARGET "14.0")
set(VCPKG_BUILD_TYPE release)
# CMake 4 removed compatibility with policy versions older than 3.5. Some
# ports in the pinned vcpkg baseline still declare an older minimum.
list(APPEND VCPKG_CMAKE_CONFIGURE_OPTIONS
    "-DCMAKE_POLICY_VERSION_MINIMUM=3.5"
    "-DCMAKE_OSX_SYSROOT=macosx")
