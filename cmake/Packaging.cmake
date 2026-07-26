include(GNUInstallDirs)

if(UNIX AND NOT APPLE)
    set_target_properties(${TARGET_NAME} PROPERTIES
        INSTALL_RPATH "$ORIGIN/../lib"
    )
endif()

if(APPLE)
    install(TARGETS ${TARGET_NAME}
        BUNDLE DESTINATION .
        RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    )
elseif(UNIX)
    install(TARGETS ${TARGET_NAME}
        RUNTIME DESTINATION "/opt/FluorCalibTool/bin"
    )
    install(CODE [[
        file(MAKE_DIRECTORY "$ENV{DESTDIR}/usr/bin")
        file(CREATE_LINK
            "/opt/FluorCalibTool/bin/FluorCalibTool"
            "$ENV{DESTDIR}/usr/bin/FluorCalibTool"
            SYMBOLIC)
    ]])
else()
    install(TARGETS ${TARGET_NAME}
        RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    )
endif()

if(WIN32)
    install(FILES $<TARGET_RUNTIME_DLLS:${TARGET_NAME}>
        DESTINATION "${CMAKE_INSTALL_BINDIR}"
        OPTIONAL
    )
endif()

if(UNIX AND NOT APPLE)
    configure_file(
        "${PROJECT_SOURCE_DIR}/packaging/fluorcalibtool.desktop.in"
        "${PROJECT_BINARY_DIR}/fluorcalibtool.desktop"
        @ONLY
    )
    install(FILES "${PROJECT_BINARY_DIR}/fluorcalibtool.desktop"
        DESTINATION "/usr/share/applications")
    install(FILES "${PROJECT_SOURCE_DIR}/resources/res/app_icon.png"
        DESTINATION "/usr/share/icons/hicolor/256x256/apps"
        RENAME fluorcalibtool.png)
endif()

get_target_property(_qt_qmake Qt5::qmake IMPORTED_LOCATION)
get_target_property(_qt_core_type Qt5::Core TYPE)
set(QT_IS_STATIC OFF)
if(_qt_core_type STREQUAL "STATIC_LIBRARY")
    set(QT_IS_STATIC ON)
endif()
execute_process(
    COMMAND "${_qt_qmake}" -query QT_INSTALL_BINS
    OUTPUT_VARIABLE QT_INSTALL_BINS
    OUTPUT_STRIP_TRAILING_WHITESPACE
)
execute_process(
    COMMAND "${_qt_qmake}" -query QT_INSTALL_PLUGINS
    OUTPUT_VARIABLE QT_INSTALL_PLUGINS
    OUTPUT_STRIP_TRAILING_WHITESPACE
)
configure_file(
    "${PROJECT_SOURCE_DIR}/cmake/DeployQt.cmake.in"
    "${PROJECT_BINARY_DIR}/DeployQt.cmake"
    @ONLY
)
install(SCRIPT "${PROJECT_BINARY_DIR}/DeployQt.cmake")

set(CPACK_PACKAGE_NAME "FluorCalibTool")
set(CPACK_PACKAGE_VENDOR "Fluor")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Fluorescence calibration tool")
set(CPACK_PACKAGE_INSTALL_DIRECTORY "FluorCalibTool")
set(CPACK_PACKAGE_FILE_NAME
    "${CPACK_PACKAGE_NAME}-${PROJECT_VERSION}-${CMAKE_SYSTEM_NAME}-${CMAKE_SYSTEM_PROCESSOR}")

if(WIN32)
    set(CPACK_GENERATOR "NSIS")
    set(CPACK_NSIS_DISPLAY_NAME "FluorCalibTool")
    set(CPACK_NSIS_PACKAGE_NAME "FluorCalibTool")
    set(CPACK_NSIS_ENABLE_UNINSTALL_BEFORE_INSTALL ON)
    set(CPACK_NSIS_MODIFY_PATH OFF)
    set(CPACK_PACKAGE_FILE_NAME "${CPACK_PACKAGE_FILE_NAME}-unsigned")
elseif(APPLE)
    set(CPACK_GENERATOR "DragNDrop")
    set(CPACK_DMG_VOLUME_NAME "FluorCalibTool")
    set(CPACK_PACKAGE_FILE_NAME
        "${CPACK_PACKAGE_NAME}-${PROJECT_VERSION}-macOS-${CMAKE_SYSTEM_PROCESSOR}-unsigned")
else()
    set(CPACK_GENERATOR "DEB")
    set(CPACK_DEBIAN_PACKAGE_MAINTAINER "Fluor")
    set(CPACK_DEBIAN_PACKAGE_SECTION "science")
    set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS OFF)
    set(CPACK_DEBIAN_FILE_NAME "DEB-DEFAULT")
endif()

include(CPack)
