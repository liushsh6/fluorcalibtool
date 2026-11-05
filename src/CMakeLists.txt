set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)


set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")

set(PROTO_FILES
    database/calibfit/proto/item.proto
    database/calibfit/proto/fitting.proto
    database/calibfit/proto/package.proto
    database/calibfit/proto/signal.proto
)
set(OPTION_FILES
    database/calibfit/proto/item.options
    database/calibfit/proto/fitting.options
    database/calibfit/proto/package.options
    database/calibfit/proto/signal.options
)

protobuf_generate_cpp(PROTO_SRCS PROTO_HDRS ${PROTO_FILES})

include(database/calibfit/sources.cmake)


# ===== 目标与源文件 =====
set(TARGET_NAME ${PROJECT_NAME})

#base45
set(BASE45_FILES
    ${PROJECT_SOURCE_DIR}/src/public/utils/base45/base45.h
    ${PROJECT_SOURCE_DIR}/src/public/utils/base45/base45.c
)
set_source_files_properties(${PROJECT_SOURCE_DIR}/src/public/utils/base45/base45.c
    PROPERTIES SKIP_PRECOMPILE_HEADERS ON)

# 显式列出源/头/ui/资源
set(SRCS
    database/base/APo.cpp
    database/po/FittingPo.cpp
    database/po/BindingPo.cpp
    database/po/RangeProfilePo.cpp
    database/po/ItemPo.cpp
    database/po/PeakPo.cpp
    database/po/RangePo.cpp
    database/po/RawDataPo.cpp
    database/po/SampTypePo.cpp
    database/po/SubItemPo.cpp
    database/po/FittPointPo.cpp
    database/show/ItemInfoHtmlRenderer.cpp
    database/show/PoEnumMappings.cpp
    middle/model/ItemModel.cpp
    middle/delegate/ButtonDelegate.cpp
    middle/delegate/ComboBoxDelegate.cpp
    middle/delegate/DoubleSpinBoxDelegate.cpp
    middle/delegate/EnumDelegate.cpp
    middle/delegate/LineEditDelegate.cpp
    middle/delegate/SpinBoxDelegate.cpp
    middle/service/DataSrv.cpp
    middle/service/SignalExport.cpp
    ${CALIBFIT_SOURCES}
    database/calibfit/fluor/SignalAnalyzer.cpp
    public/cardreader/CardReader.cpp
    public/cardreader/HXW523.cpp
    public/modelproxy/model/PoModel.cpp
    public/modelproxy/proxy/TableViewProxy.cpp
    public/network/CmdFrame.cpp
    public/network/DeviceServer.cpp
    public/qrcode/CalibrateParam.cpp
    public/qrcode/QrCodeCombo.cpp
    public/qrcode/QrCodeItem.cpp
    public/qrcode/QrCodeSrv.cpp
    public/settings/DbgCfg.cpp
    public/settings/AppPaths.cpp
    public/settings/LogCfg.cpp
    public/settings/SysCfg.cpp
    public/utils/Logger.cpp
    public/utils/TableViewClipboard.cpp
    public/utils/Util.cpp
    public/widgets/ClickableLabel.cpp
    public/widgets/NetWorkEdit.cpp
    public/widgets/FormulaCfgWgt.cpp
    public/widgets/ToggleButton.cpp
    widgets/dialog/CalibrationConfigDlg.cpp
    widgets/dialog/ClientOnlineDlg.cpp
    widgets/dialog/LoginDlg.cpp
    widgets/dialog/NewItemDlg.cpp
    widgets/dialog/SegmentConfigDlg.cpp
    widgets/graphics/ChartView.cpp
    widgets/page/CalibPageWgt.cpp
    widgets/page/CardPageWgt.cpp
    widgets/page/DebugPageWgt.cpp
    widgets/page/HomePageWgt.cpp
    widgets/page/ItemPageWgt.cpp
    widgets/page/MeasPageWgt.cpp
    widgets/widget/CurveChartView.cpp
    widgets/widget/RawDataChartView.cpp
    widgets/widget/StripRangeWgt.cpp
    widgets/widget/SubItemWgt.cpp
    app/main.cpp
    app/MainWindow.cpp
)

set(HDRS
    database/base/APo.h
    database/base/DbUtil.h
    database/calibfit/fluor/PoDef.h
    database/base/export.h
    database/base/precompiled.h
    database/po/FittingPo.h
    database/po/BindingPo.h
    database/po/RangeProfilePo.h
    database/po/ItemPo.h
    database/po/PeakPo.h
    database/po/PoCleanup.h
    database/po/RangePo.h
    database/po/RawDataPo.h
    database/po/SampTypePo.h
    database/po/SubItemPo.h
    database/po/FittPointPo.h
    database/show/ItemInfoHtmlRenderer.h
    database/show/PoEnumMappings.h
    database/codec/Backends.hpp
    database/codec/PkgCodec.hpp
    database/codec/QxOrmAdapter.hpp
    database/codec/Package.hpp

    middle/delegate/ButtonDelegate.h
    middle/delegate/ComboBoxDelegate.h
    middle/delegate/DoubleSpinBoxDelegate.h
    middle/delegate/EnumDelegate.h
    middle/delegate/LineEditDelegate.h
    middle/delegate/NoEditDelegate.h
    middle/delegate/SpinBoxDelegate.h
    app/MainWindow.h
    middle/model/ItemModel.h
    middle/service/DataSrv.h
    middle/service/SignalExport.h
    database/calibfit/codec/ModelCodec.hpp
    database/calibfit/core/Coefficients.hpp
    database/calibfit/core/Domain.hpp
    database/calibfit/core/FitOptions.hpp
    database/calibfit/core/Limits.hpp
    database/calibfit/solvers/TrustRegionLM.hpp
    database/calibfit/solvers/Dense.hpp
    database/calibfit/solvers/Inverse.hpp
    database/calibfit/solvers/LevenbergMarquardt.hpp
    database/calibfit/solvers/LineFit.hpp
    database/calibfit/solvers/Piecewise.hpp
    database/calibfit/solvers/SortSamples.hpp
    database/calibfit/iface/FittingEnumDef.hpp
    database/calibfit/fluor/SignalAnalyzer.h
    database/calibfit/fluor/SignalAdapter.hpp
    public/cardreader/CardReader.h
    public/cardreader/HXW523.h
    public/modelproxy/model/PoModel.h
    public/modelproxy/model/PoModelFiled.h
    public/modelproxy/proxy/TableViewProxy.h
    public/network/CmdFrame.h
    public/network/DeviceServer.h
    public/qrcode/CalibrateParam.h
    public/qrcode/GlobalEnum.h
    public/qrcode/QrCodeCombo.h
    public/qrcode/QrCodeItem.h
    public/qrcode/QrCodeSrv.h
    public/settings/AppConfig.h
    public/settings/AppPaths.h
    public/settings/DbgCfg.h
    public/settings/EnumSets.h
    public/settings/LogCfg.h
    public/settings/SysCfg.h
    public/utils/CharCode.h
    public/utils/EnumString.h
    public/utils/Logger.h
    public/utils/TableViewClipboard.h
    public/utils/MacrosLog.h
    public/utils/Singleton.h
    public/utils/Util.h
    public/utils/magic_enum/magic_enum.hpp
    public/utils/magic_enum/magic_enum_all.hpp
    public/utils/magic_enum/magic_enum_containers.hpp
    public/utils/magic_enum/magic_enum_flags.hpp
    public/utils/magic_enum/magic_enum_format.hpp
    public/utils/magic_enum/magic_enum_fuse.hpp
    public/utils/magic_enum/magic_enum_iostream.hpp
    public/utils/magic_enum/magic_enum_switch.hpp
    public/utils/magic_enum/magic_enum_utility.hpp
    public/widgets/ClickableLabel.h
    public/widgets/NetWorkEdit.h
    public/widgets/FormulaCfgWgt.h
    public/widgets/ToggleButton.h
    public/widgets/RoundedItemDelegate.hpp
    widgets/dialog/CalibrationConfigDlg.hpp
    widgets/dialog/ClientOnlineDlg.h
    widgets/dialog/LoginDlg.h
    widgets/dialog/NewItemDlg.h
    widgets/dialog/SegmentConfigDlg.h
    widgets/dialog/SegmentedChartView.h
    widgets/graphics/ChartView.h
    widgets/page/CalibPageWgt.h
    widgets/page/SegmentFitStatus.h
    widgets/page/CardPageWgt.h
    widgets/page/DebugPageWgt.h
    widgets/page/HomePageWgt.h
    widgets/page/ItemPageWgt.h
    widgets/page/MeasPageWgt.h
    widgets/widget/CurveChartView.h
    widgets/widget/XRangeSlider.h
    widgets/widget/IPageWidget.h
    widgets/widget/ListRowActions.h
    widgets/widget/RawDataChartView.h
    widgets/widget/PeakRangeColors.h
    widgets/widget/StripRangeWgt.h
    widgets/widget/SubItemWgt.h

    database/calibfit/iface/CalibEngine.hpp
    database/calibfit/iface/ICalibModel.hpp
    database/calibfit/iface/ModelFactory.hpp
    database/calibfit/iface/McuModelAdapter.hpp
    database/calibfit/iface/ModelText.hpp
    database/calibfit/iface/PcModelAdapter.hpp
    database/calibfit/models/Exp5PModel.hpp
    database/calibfit/models/ExpModel.hpp
    database/calibfit/models/HillModel.hpp
    database/calibfit/models/LinearModel.hpp
    database/calibfit/models/LogModel.hpp
    database/calibfit/models/Logist3PModel.hpp
    database/calibfit/models/Logist4PModel.hpp
    database/calibfit/models/Logist5PModel.hpp
    database/calibfit/models/MMFModel.hpp
    database/calibfit/models/MultiLineModel.hpp
    database/calibfit/models/PolyModel.hpp
    database/calibfit/models/PowerModel.hpp
    database/calibfit/models/SplineCubicModel.hpp
)

set(UIS
    app/MainWindow.ui
    public/widgets/NetWorkEdit.ui
    public/widgets/FormulaCfgWgt.ui
    widgets/dialog/CalibrationConfigDlg.ui
    widgets/dialog/ClientOnlineDlg.ui
    widgets/dialog/LoginDlg.ui
    widgets/dialog/NewItemDlg.ui
    widgets/dialog/SegmentConfigDlg.ui
    widgets/page/CalibPageWgt.ui
    widgets/page/CardPageWgt.ui
    widgets/page/DebugPageWgt.ui
    widgets/page/HomePageWgt.ui
    widgets/page/ItemPageWgt.ui
    widgets/page/MeasPageWgt.ui
    widgets/widget/CurveChartView.ui
    widgets/widget/SubItemWgt.ui
)

# Embed the QM built from the current TS catalog, not the stale
# checked-in QM. All other resources remain sourced from the project.
set(_resource_root "${PROJECT_SOURCE_DIR}/resources")
file(READ "${_resource_root}/res.qrc" _resource_qrc)
string(REPLACE ">res/" ">${_resource_root}/res/"
       _resource_qrc "${_resource_qrc}")
string(REPLACE
       ">${_resource_root}/res/lan/en_US.qm</file>"
       ">${CMAKE_CURRENT_BINARY_DIR}/en_US.qm</file>"
       _resource_qrc "${_resource_qrc}")
set(QRCS "${CMAKE_CURRENT_BINARY_DIR}/res.generated.qrc")
file(WRITE "${QRCS}" "${_resource_qrc}")
set(APP_ICON "${PROJECT_SOURCE_DIR}/resources/res/app_icon.png")
set_source_files_properties("${APP_ICON}" PROPERTIES
    MACOSX_PACKAGE_LOCATION "Resources"
)

list(REMOVE_ITEM SRCS app/main.cpp)
set(APP_CORE_TARGET "${TARGET_NAME}Core")
add_library(${APP_CORE_TARGET} OBJECT
    ${SRCS}
    ${HDRS}
    ${UIS}
    ${QRCS}
    ${BASE45_FILES}

    ${PROTO_FILES}
    ${OPTION_FILES}
    ${PROTO_SRCS}
    ${PROTO_HDRS}
    ${APP_ICON}
)

add_executable(${TARGET_NAME} app/main.cpp ${APP_ICON})
target_link_libraries(${TARGET_NAME} PRIVATE ${APP_CORE_TARGET})

if(BUILD_TESTING)
    add_test(
        NAME AppSmokeTest
        COMMAND ${TARGET_NAME} --smoke-test
    )

    if(APPLE)
        set(_smoke_test_platform "cocoa")
    elseif(WIN32)
        set(_smoke_test_platform "windows")
    else()
        set(_smoke_test_platform "offscreen")
    endif()

    set(_smoke_test_environment
        "QT_QPA_PLATFORM=${_smoke_test_platform}"
    )

    if(WIN32)
        # The test runs before CPack invokes windeployqt. Point it at the
        # dynamic vcpkg runtime and Qt plugins explicitly so a missing plugin
        # cannot leave an invisible modal error dialog waiting on CI.
        list(APPEND _smoke_test_environment
            "QT_PLUGIN_PATH=${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/plugins"
        )
        set_property(TEST AppSmokeTest PROPERTY ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/bin"
        )
    endif()

    set_tests_properties(AppSmokeTest PROPERTIES
        ENVIRONMENT "${_smoke_test_environment}"
        TIMEOUT 20
    )
endif()

if (WIN32)
    set_target_properties(${TARGET_NAME} PROPERTIES
        WIN32_EXECUTABLE TRUE
    )
endif()

set_target_properties(${TARGET_NAME} PROPERTIES
    OUTPUT_NAME "FluorCalibTool"
    MACOSX_BUNDLE TRUE
    MACOSX_BUNDLE_BUNDLE_NAME "FluorCalibTool"
    MACOSX_BUNDLE_GUI_IDENTIFIER "com.fluor.calibtool"
    MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
    MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
    MACOSX_BUNDLE_ICON_FILE "app_icon.png"
)
if(UNIX AND NOT APPLE)
    set_target_properties(${TARGET_NAME} PROPERTIES
        INSTALL_RPATH "$ORIGIN/../${CMAKE_INSTALL_LIBDIR}/fluorcalibtool"
    )
endif()

add_dependencies(${APP_CORE_TARGET} translations)

# Windows 资源文件（等价 qmake: RC_FILE += app.rc）
if(WIN32)
    target_sources(${TARGET_NAME} PRIVATE
        "${PROJECT_SOURCE_DIR}/resources/app.rc")
endif()

# ======= 包含路径 =======
target_include_directories(${APP_CORE_TARGET} PUBLIC
    # project sources, generated protobuf headers and base45
    ${PROJECT_SOURCE_DIR}/src/public/utils/base45
    ${PROJECT_SOURCE_DIR}/src
    ${PROJECT_SOURCE_DIR}/src/app
    ${PROJECT_SOURCE_DIR}/src/public
    ${PROJECT_SOURCE_DIR}/src/public/utils
    ${PROJECT_SOURCE_DIR}/src/public/utils/magic_enum
    ${PROJECT_BINARY_DIR}/generated
    ${CMAKE_CURRENT_BINARY_DIR}
)

# ======= 宏定义=======
target_compile_definitions(${APP_CORE_TARGET} PUBLIC
    _QX_ENABLE_SQLITE_FOREIGN_KEYS_ON
    _BUILDING
    # LOG_LEVEL：Debug=0，其他=1
    $<$<CONFIG:Debug>:LOG_LEVEL=0>
    $<$<NOT:$<CONFIG:Debug>>:LOG_LEVEL=1>
)

if(MSVC)
    target_compile_options(${APP_CORE_TARGET} PUBLIC /utf-8)
    target_compile_definitions(${APP_CORE_TARGET} PUBLIC UNICODE _UNICODE)
endif()

# ======= 链接 Qt 模块 =======
target_link_libraries(${APP_CORE_TARGET} PUBLIC
    Qt5::Core
    Qt5::Gui
    Qt5::Widgets
    Qt5::Charts
    Qt5::Network
    Qt5::SerialPort
    Qt5::Sql
    Qt5::Svg

    ZLIB::ZLIB

    protobuf::libprotobuf
    QxOrm::QxOrm
    ZXing::ZXing
)


# ======= 第三方库 =======
# All third-party libraries are consumed through imported CMake targets above.


# ======= 预编译头（等价 qmake PRECOMPILED_HEADER）=======
# 仅当文件存在时启用
if(EXISTS "${PROJECT_SOURCE_DIR}/src/database/base/precompiled.h")
    target_precompile_headers(${APP_CORE_TARGET} PRIVATE
        $<$<COMPILE_LANGUAGE:CXX>:database/base/precompiled.h>)
endif()



# ======= 翻译=======
set(TS_FILES
    ${PROJECT_SOURCE_DIR}/resources/res/lan/en_US.ts
)
# 检查哪些 ts 存在
set(_ts_exist_list "")
foreach(_ts IN LISTS TS_FILES)
  if(EXISTS "${_ts}")
    list(APPEND _ts_exist_list "${_ts}")
  endif()
endforeach()

if(_ts_exist_list)
  # 1) 已有 .ts → 只做 lrelease
  qt5_add_translation(QM_FILES ${_ts_exist_list})
  add_custom_target(translations  DEPENDS ${QM_FILES})
else()
#   2) 没有 .ts → 先 lupdate 创建，再 lrelease
#      直接用工程目录扫描，避免 lst_file 问题
  file(GLOB_RECURSE _scan_src
    "${PROJECT_SOURCE_DIR}/src/*.cpp"
    "${PROJECT_SOURCE_DIR}/src/*.h"
    "${PROJECT_SOURCE_DIR}/src/*.hpp"
    "${PROJECT_SOURCE_DIR}/src/*.ui")
  set(_gen_ts
    "${PROJECT_SOURCE_DIR}/resources/res/lan/en_US.ts")
  qt5_create_translation(QM_FILES
    ${_scan_src}
    ${_gen_ts})
  add_custom_target(translations  DEPENDS ${QM_FILES})
endif()
