vcpkg_from_github(
    OUT_SOURCE_PATH SOURCE_PATH
    REPO QxOrm/QxOrm
    REF 1.5.0
    SHA512 a086d846c933929f2236af3e158c7715814b0caf4b9f76d34a95e4aa63b497fcdd47f20a2d5d68929d5f3fccc692ca1121d39aedcd18b4b375f94736756c85a6
    HEAD_REF master
)

vcpkg_replace_string(
    "${SOURCE_PATH}/CMakeLists.txt"
    "install(TARGETS QxOrm DESTINATION lib)"
    "install(TARGETS QxOrm RUNTIME DESTINATION bin LIBRARY DESTINATION lib ARCHIVE DESTINATION lib)"
)

if(VCPKG_LIBRARY_LINKAGE STREQUAL "static")
    set(QXORM_STATIC_BUILD ON)
    set(QXORM_LIBRARY_TYPE STATIC)
else()
    set(QXORM_STATIC_BUILD OFF)
    set(QXORM_LIBRARY_TYPE SHARED)
endif()

vcpkg_cmake_configure(
    SOURCE_PATH "${SOURCE_PATH}"
    OPTIONS
        -D_QX_ENABLE_QT_GUI=OFF
        -D_QX_ENABLE_QT_NETWORK=OFF
        -D_QX_STATIC_BUILD=${QXORM_STATIC_BUILD}
)
vcpkg_cmake_install()
vcpkg_copy_pdbs()

file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/debug/include")
file(REMOVE_RECURSE "${CURRENT_PACKAGES_DIR}/debug/inl")
file(MAKE_DIRECTORY "${CURRENT_PACKAGES_DIR}/share/qxorm")
configure_file(
    "${CMAKE_CURRENT_LIST_DIR}/QxOrmConfig.cmake.in"
    "${CURRENT_PACKAGES_DIR}/share/qxorm/QxOrmConfig.cmake"
    @ONLY
)
file(WRITE "${CURRENT_PACKAGES_DIR}/share/qxorm/QxOrmConfigVersion.cmake"
"set(PACKAGE_VERSION \"1.5.0\")
if(PACKAGE_FIND_VERSION VERSION_GREATER PACKAGE_VERSION)
  set(PACKAGE_VERSION_COMPATIBLE FALSE)
else()
  set(PACKAGE_VERSION_COMPATIBLE TRUE)
  if(PACKAGE_FIND_VERSION VERSION_EQUAL PACKAGE_VERSION)
    set(PACKAGE_VERSION_EXACT TRUE)
  endif()
endif()
")
file(INSTALL "${SOURCE_PATH}/license.gpl3.txt"
    DESTINATION "${CURRENT_PACKAGES_DIR}/share/qxorm"
    RENAME copyright
)
