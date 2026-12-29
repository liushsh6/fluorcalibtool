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
        RUNTIME DESTINATION "/opt/${APP_PRODUCT_NAME}/bin"
    )
    install(CODE "
        file(MAKE_DIRECTORY \"\$ENV{DESTDIR}/usr/bin\")
        file(CREATE_LINK
            \"/opt/${APP_PRODUCT_NAME}/bin/${APP_PRODUCT_NAME}\"
            \"\$ENV{DESTDIR}/usr/bin/${APP_PRODUCT_NAME}\"
            SYMBOLIC)
    ")
else()
    install(TARGETS ${TARGET_NAME}
        RUNTIME DESTINATION "${CMAKE_INSTALL_BINDIR}"
    )
endif()

if(APPLE)
    set(_dmath_notices "${APP_PRODUCT_NAME}.app/Contents/Resources/licenses")
elseif(UNIX)
    set(_dmath_notices "/opt/${APP_PRODUCT_NAME}/licenses")
else()
    set(_dmath_notices "licenses")
endif()
install(FILES
    "${PROJECT_SOURCE_DIR}/third_party/licenses/DMath-NOTICE.md"
    "${PROJECT_SOURCE_DIR}/third_party/licenses/DMath-LGPL-2.0.txt"
    "${PROJECT_SOURCE_DIR}/third_party/licenses/DMath-GPL-2.0.txt"
    DESTINATION "${_dmath_notices}" COMPONENT ThirdPartyNotices)

if(UNIX AND NOT APPLE)
    configure_file(
        "${PROJECT_SOURCE_DIR}/packaging/fluorcalibtool.desktop.in"
        "${PROJECT_BINARY_DIR}/${APP_DESKTOP_ID}.desktop"
        @ONLY
    )
    install(FILES "${PROJECT_BINARY_DIR}/${APP_DESKTOP_ID}.desktop"
        DESTINATION "/usr/share/applications")
    install(FILES "${PROJECT_SOURCE_DIR}/resources/res/app_icon.png"
        DESTINATION "/usr/share/icons/hicolor/256x256/apps"
        RENAME "${APP_DESKTOP_ID}.png")
endif()

get_target_property(_qt_qmake Qt5::qmake IMPORTED_LOCATION)
get_target_property(_qt_core_type Qt5::Core TYPE)

set(QT_IS_STATIC OFF)
if(_qt_core_type STREQUAL "STATIC_LIBRARY")
    set(QT_IS_STATIC ON)
endif()

# Qt 标准目录，Linux/macOS 原逻辑继续使用。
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

# Windows 下不要假设 windeployqt 与 Qt DLL 位于同一目录。
# vcpkg 会把 host tools 放到 tools 目录，因此单独查找。
if(WIN32 AND NOT QT_IS_STATIC)
    get_filename_component(_qt_qmake_dir "${_qt_qmake}" DIRECTORY)

    find_program(QT_WINDEPLOYQT_EXECUTABLE
        NAMES
            windeployqt.exe
            windeployqt
        HINTS
            "${_qt_qmake_dir}"
            "${_qt_qmake_dir}/bin"
            "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/tools/Qt5/bin"
            "${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/tools/qt5/bin"
        NO_DEFAULT_PATH
    )

    if(NOT QT_WINDEPLOYQT_EXECUTABLE)
        message(FATAL_ERROR
            "The vcpkg windeployqt executable was not found.\n"
            "Qt qmake: ${_qt_qmake}\n"
            "VCPKG_INSTALLED_DIR: ${VCPKG_INSTALLED_DIR}\n"
            "VCPKG_TARGET_TRIPLET: ${VCPKG_TARGET_TRIPLET}\n"
            "Windows packaging intentionally does not use a separately "
            "installed system Qt."
        )
    endif()

    message(
        STATUS
        "Windows Qt deploy tool: ${QT_WINDEPLOYQT_EXECUTABLE}"
    )
endif()

configure_file(
    "${PROJECT_SOURCE_DIR}/cmake/DeployQt.cmake.in"
    "${PROJECT_BINARY_DIR}/DeployQt.cmake"
    @ONLY
)
install(SCRIPT "${PROJECT_BINARY_DIR}/DeployQt.cmake")

set(CPACK_PACKAGE_NAME "${APP_PRODUCT_NAME}")
set(CPACK_PACKAGE_VENDOR "Fluor")
set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Fluorescence calibration tool")
set(CPACK_PACKAGE_INSTALL_DIRECTORY "${APP_PRODUCT_NAME}")
set(CPACK_PACKAGE_FILE_NAME
    "${CPACK_PACKAGE_NAME}-${PROJECT_VERSION}-${CMAKE_SYSTEM_NAME}-${CMAKE_SYSTEM_PROCESSOR}")

if(WIN32)
    # The Windows target uses the dynamic MSVC CRT.  The bootstrapper is
    # downloaded by CI (or PackageWindows.cmd) into the build tree.
    # Validate it at install/CPack time so ordinary configure/build remains
    # usable even when the prerequisite has not been downloaded yet.
    set(_vc_redist_x64
        "${PROJECT_BINARY_DIR}/_prereqs/VC_redist.x64.exe")

    install(CODE "
        if(NOT EXISTS \"${_vc_redist_x64}\")
            message(FATAL_ERROR
                \"Missing Windows prerequisite: ${_vc_redist_x64}\\n\"
                \"Run cmake/PrepareWindowsRedist.ps1 before packaging.\")
        endif()
    " COMPONENT Runtime)

    install(FILES "${_vc_redist_x64}"
        DESTINATION "redist"
        COMPONENT Runtime)

    # CPack gained the native Inno Setup generator in CMake 3.27.
    # Keep the project's global minimum unchanged so Linux/macOS behavior is
    # unaffected, but fail clearly when Windows packaging uses an older CMake.
    if(CMAKE_VERSION VERSION_LESS "3.27")
        message(FATAL_ERROR
            "Windows packaging requires CMake 3.27+ for the INNOSETUP generator")
    endif()

    set(CPACK_GENERATOR "INNOSETUP")

    # Preserve the behavior of the legacy FluorCalibTool.iss without any
    # machine-specific paths. CPack supplies version, staging paths and files
    # from the project's install() rules.
    set(CPACK_PACKAGE_VENDOR "zxsw")
    set(CPACK_PACKAGE_INSTALL_DIRECTORY "${APP_PRODUCT_NAME}")
    set(CPACK_PACKAGE_FILE_NAME
        "${APP_PRODUCT_NAME}_V${PROJECT_VERSION}_setup")

    set(CPACK_INNOSETUP_ARCHITECTURE "x64")
    set(CPACK_INNOSETUP_INSTALL_ROOT "{autopf}")
    set(CPACK_INNOSETUP_ALLOW_CUSTOM_DIRECTORY ON)
    set(CPACK_INNOSETUP_LANGUAGES "english")
    set(CPACK_INNOSETUP_USE_MODERN_WIZARD ON)
    set(CPACK_INNOSETUP_IGNORE_LICENSE_PAGE ON)
    set(CPACK_INNOSETUP_IGNORE_README_PAGE ON)
    set(CPACK_INNOSETUP_ICON_FILE
        "${PROJECT_SOURCE_DIR}/resources/res/app_icon.ico")

    # Inno Setup [Setup] directives retained from the old installer.
    if(FLUORCALIBTOOL_LITE)
        set(CPACK_INNOSETUP_SETUP_AppId
            "{{C5D3E6F4-08F5-48A9-86C3-9BC2BF558CA1}")
    else()
        set(CPACK_INNOSETUP_SETUP_AppId
            "{{8760574B-BD1E-4552-AD0B-9539B253FE3F}")
    endif()
    set(CPACK_INNOSETUP_SETUP_AppPublisher "zxsw")
    set(CPACK_INNOSETUP_SETUP_ArchitecturesAllowed "x64compatible")
    set(CPACK_INNOSETUP_SETUP_ArchitecturesInstallIn64BitMode "x64compatible")
    set(CPACK_INNOSETUP_SETUP_ChangesAssociations ON)
    set(CPACK_INNOSETUP_SETUP_DisableProgramGroupPage ON)
    set(CPACK_INNOSETUP_SETUP_PrivilegesRequired "admin")
    set(CPACK_INNOSETUP_SETUP_SetupLogging ON)
    set(CPACK_INNOSETUP_SETUP_Compression "lzma")
    set(CPACK_INNOSETUP_SETUP_SolidCompression ON)

    # File association, optional desktop shortcut and post-install launch.
    # This script contains only Inno constants such as {app}; it has no local
    # absolute paths and works both locally and on GitHub-hosted runners.
    if(FLUORCALIBTOOL_LITE)
        set(CPACK_INNOSETUP_EXTRA_SCRIPTS
            "${PROJECT_SOURCE_DIR}/packaging/windows/FluorCalibToolLiteExtra.iss")
    else()
        set(CPACK_INNOSETUP_EXTRA_SCRIPTS
            "${PROJECT_SOURCE_DIR}/packaging/windows/FluorCalibToolExtra.iss")
    endif()
    # Shared firewall tasks and Pascal code; the product name identifies both
    # the installed EXE and installer-owned rules (Full and Lite stay isolated).
    list(APPEND CPACK_INNOSETUP_EXTRA_SCRIPTS
        "${PROJECT_SOURCE_DIR}/packaging/windows/InstrumentFirewallTasks.iss")
    set(CPACK_INNOSETUP_DEFINE_FluorFirewallEdition "${APP_PRODUCT_NAME}")
    set(CPACK_INNOSETUP_CODE_FILES
        "${PROJECT_SOURCE_DIR}/packaging/windows/InstrumentFirewall.pas")
elseif(APPLE)
    set(CPACK_GENERATOR "DragNDrop")
    # Install resources and notices before sealing the app bundle.
    set(CPACK_MONOLITHIC_INSTALL ON)
    set(CPACK_DMG_VOLUME_NAME "${APP_PRODUCT_NAME}")
    set(CPACK_PACKAGE_FILE_NAME
        "${CPACK_PACKAGE_NAME}-${PROJECT_VERSION}-macOS-${CMAKE_SYSTEM_PROCESSOR}")
else()
    set(CPACK_GENERATOR "DEB")
    set(CPACK_STRIP_FILES ON)
    set(CPACK_DEBIAN_PACKAGE_MAINTAINER "Fluor")
    set(CPACK_DEBIAN_PACKAGE_SECTION "science")
    set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS OFF)
    set(CPACK_DEBIAN_FILE_NAME "DEB-DEFAULT")
endif()

include(CPack)
