cmake_minimum_required(VERSION 3.16)

# 工程名可按需调整；安装路径里会用到这个名字
project(FluorCalibTool LANGUAGES CXX)

# ========== Qt ==========
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)

# Qt5/Qt6 兼容写法
find_package(QT NAMES Qt6 Qt5 REQUIRED COMPONENTS Core Gui Widgets Charts Network SerialPort Sql)
find_package(Qt${QT_VERSION_MAJOR} REQUIRED COMPONENTS Core Gui Widgets Charts Network SerialPort Sql)

# C++17
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# ===== 目标与源文件 =====
set(TARGET_NAME ${PROJECT_NAME})

# 和 qmake 保持一致：显式列出源/头/ui/资源
set(SRCS
    Database/Base/APo.cpp
    Database/Po/FittingPo.cpp
    Database/Po/ItemPo.cpp
    Database/Po/PeakPo.cpp
    Database/Po/RangePo.cpp
    Database/Po/RawDataPo.cpp
    Database/Po/SampTypePo.cpp
    Database/Po/SubItemPo.cpp
    Database/QrPo/QrCtrl.cpp
    Database/QrPo/QrModel.cpp
    Database/jzg/JzgBaseInfo.cpp
    Database/jzg/JzgCalibData.cpp
    Database/jzg/JzgCardData.cpp
    Database/jzg/JzgCtrl.cpp
    Database/jzg/JzgItemInfo.cpp
    Database/jzg/JzgTestPara.cpp
    Middle/Delegate/ButtonDelegate.cpp
    Middle/Delegate/ComboBoxDelegate.cpp
    Middle/Delegate/DoubleSpinBoxDelegate.cpp
    Middle/Delegate/EnumDelegate.cpp
    Middle/Delegate/LineEditDelegate.cpp
    Middle/Delegate/SpinBoxDelegate.cpp
    Middle/Model/ItemModel.cpp
    Middle/Model/RangeModel.cpp
    Middle/Service/DataSrv.cpp
    Public/Algorithm/Alg/AlgUtil.cpp
    Public/Algorithm/Alg/CurveFitting.cpp
    Public/Algorithm/Alg/Matrix.cpp
    Public/Algorithm/Alg/Scale.cpp
    Public/Algorithm/Fitting/ExpModel.cpp
    Public/Algorithm/Fitting/HillModel.cpp
    Public/Algorithm/Fitting/LogModel.cpp
    Public/Algorithm/Fitting/Logist3PModel.cpp
    Public/Algorithm/Fitting/MMFModel.cpp
    Public/Algorithm/Fitting/PowerModel.cpp
    Public/Algorithm/Fluor/SignalAnalyzer.cpp
    Public/CardReader/CardReader.cpp
    Public/CardReader/HXW523.cpp
    Public/ModelProxy/Model/PoModel.cpp
    Public/ModelProxy/Proxy/TableViewProxy.cpp
    Public/NetWork/TcpSocket.cpp
    Public/QrCode/CalibrateParam.cpp
    Public/QrCode/QrCodeCombo.cpp
    Public/QrCode/QrCodeItem.cpp
    Public/QrCode/QrCodeSrv.cpp
    Public/Settings/DbgCfg.cpp
    Public/Settings/LogCfg.cpp
    Public/Settings/SysCfg.cpp
    Public/Utils/Logger.cpp
    Public/Utils/Util.cpp
    Public/Widgets/ClickableLabel.cpp
    Public/Widgets/NetWorkEdit.cpp
    Public/Widgets/ToggleButton.cpp
    Widgets/Dialog/InstrConnDlg.cpp
    Widgets/Dialog/LoginDlg.cpp
    Widgets/Dialog/NewItemDlg.cpp
    Widgets/Graphics/ChartView.cpp
    Widgets/Page/CalibPageWgt.cpp
    Widgets/Page/CardPageWgt.cpp
    Widgets/Page/DebugPageWgt.cpp
    Widgets/Page/HomePageWgt.cpp
    Widgets/Page/ItemPageWgt.cpp
    Widgets/Page/MeasPageWgt.cpp
    Widgets/Widget/CurveChartView.cpp
    Widgets/Widget/RawDataChartView.cpp
    Widgets/Widget/SubItemWgt.cpp
    main.cpp
    MainWindow.cpp
)

set(HDRS
    Database/Base/APo.h
    Database/Base/DbUtil.h
    Database/Base/PoDef.h
    Database/Base/export.h
    Database/Base/precompiled.h
    Database/Po/FittingPo.h
    Database/Po/ItemPo.h
    Database/Po/PeakPo.h
    Database/Po/PoCleanup.h
    Database/Po/RangePo.h
    Database/Po/RawDataPo.h
    Database/Po/SampTypePo.h
    Database/Po/SubItemPo.h
    Database/QrPo/ItemInfoHtmlRenderer.h
    Database/QrPo/ItemPoIO.h
    Database/QrPo/PoEnumMappings.h
    Database/QrPo/QrCtrl.h
    Database/QrPo/QrModel.h
    Database/jzg/JzgBaseInfo.h
    Database/jzg/JzgCalibData.h
    Database/jzg/JzgCardData.h
    Database/jzg/JzgCtrl.h
    Database/jzg/JzgItemInfo.h
    Database/jzg/JzgTestPara.h
    Middle/Delegate/ButtonDelegate.h
    Middle/Delegate/ComboBoxDelegate.h
    Middle/Delegate/DoubleSpinBoxDelegate.h
    Middle/Delegate/EnumDelegate.h
    Middle/Delegate/LineEditDelegate.h
    Middle/Delegate/NoEditDelegate.h
    Middle/Delegate/SpinBoxDelegate.h
    MainWindow.h
    Middle/Model/ItemModel.h
    Middle/Model/RangeModel.h
    Middle/Service/DataSrv.h
    Public/Algorithm/Alg/AlgUtil.h
    Public/Algorithm/Alg/BaseType.h
    Public/Algorithm/Alg/CurveFitting.h
    Public/Algorithm/Alg/Matrix.h
    Public/Algorithm/Alg/Scale.h
    Public/Algorithm/Fitting/AlgoAgent.h
    Public/Algorithm/Fitting/Exp5PModel.h
    Public/Algorithm/Fitting/ExpModel.h
    Public/Algorithm/Fitting/HillModel.h
    Public/Algorithm/Fitting/Interface/FitModel.h
    Public/Algorithm/Fitting/Interface/FittingEnumDef.h
    Public/Algorithm/Fitting/LogModel.h
    Public/Algorithm/Fitting/Logist3PModel.h
    Public/Algorithm/Fitting/MMFModel.h
    Public/Algorithm/Fitting/MultiLineModel.h
    Public/Algorithm/Fitting/LineModel.h
    Public/Algorithm/Fitting/Logist4PModel.h
    Public/Algorithm/Fitting/Logist5PModel.h
    Public/Algorithm/Fitting/Poly5PModel.h
    Public/Algorithm/Fitting/PolyModel.h
    Public/Algorithm/Fitting/PowerModel.h
    Public/Algorithm/Fitting/SplineModel.h
    Public/Algorithm/Fluor/SignalAnalyzer.h
    Public/CardReader/CardReader.h
    Public/CardReader/HXW523.h
    Public/ModelProxy/Model/PoModel.h
    Public/ModelProxy/Model/PoModelFiled.h
    Public/ModelProxy/Proxy/TableViewProxy.h
    Public/NetWork/Frame/CDFactory.h
    Public/NetWork/Frame/ICmdData.h
    Public/NetWork/Frame/InstrDef.h
    Public/NetWork/Protocol/CalibMeas.h
    Public/NetWork/Protocol/ContiMeas.h
    Public/NetWork/Protocol/HandShake.h
    Public/NetWork/TcpSocket.h
    Public/QrCode/CalibrateParam.h
    Public/QrCode/GlobalEnum.h
    Public/QrCode/QrCodeCombo.h
    Public/QrCode/QrCodeItem.h
    Public/QrCode/QrCodeSrv.h
    Public/Settings/AppConfig.h
    Public/Settings/DbgCfg.h
    Public/Settings/EnumSets.h
    Public/Settings/LogCfg.h
    Public/Settings/SysCfg.h
    Public/Utils/CharCode.h
    Public/Utils/EnumString.h
    Public/Utils/Logger.h
    Public/Utils/MacrosLog.h
    Public/Utils/Singleton.h
    Public/Utils/Util.h
    Public/Utils/magic_enum/magic_enum.hpp
    Public/Utils/magic_enum/magic_enum_all.hpp
    Public/Utils/magic_enum/magic_enum_containers.hpp
    Public/Utils/magic_enum/magic_enum_flags.hpp
    Public/Utils/magic_enum/magic_enum_format.hpp
    Public/Utils/magic_enum/magic_enum_fuse.hpp
    Public/Utils/magic_enum/magic_enum_iostream.hpp
    Public/Utils/magic_enum/magic_enum_switch.hpp
    Public/Utils/magic_enum/magic_enum_utility.hpp
    Public/Widgets/ClickableLabel.h
    Public/Widgets/NetWorkEdit.h
    Public/Widgets/ToggleButton.h
    Widgets/Dialog/InstrConnDlg.h
    Widgets/Dialog/LoginDlg.h
    Widgets/Dialog/NewItemDlg.h
    Widgets/Graphics/ChartView.h
    Widgets/Page/CalibPageWgt.h
    Widgets/Page/CardPageWgt.h
    Widgets/Page/DebugPageWgt.h
    Widgets/Page/HomePageWgt.h
    Widgets/Page/ItemPageWgt.h
    Widgets/Page/MeasPageWgt.h
    Widgets/Widget/CurveChartView.h
    Widgets/Widget/IPageWidget.h
    Widgets/Widget/RawDataChartView.h
    Widgets/Widget/SubItemWgt.h
)

set(UIS
    MainWindow.ui
    Public/Widgets/NetWorkEdit.ui
    Widgets/Dialog/InstrConnDlg.ui
    Widgets/Dialog/LoginDlg.ui
    Widgets/Dialog/NewItemDlg.ui
    Widgets/Page/CalibPageWgt.ui
    Widgets/Page/CardPageWgt.ui
    Widgets/Page/DebugPageWgt.ui
    Widgets/Page/HomePageWgt.ui
    Widgets/Page/ItemPageWgt.ui
    Widgets/Page/MeasPageWgt.ui
    Widgets/Widget/CurveChartView.ui
    Widgets/Widget/SubItemWgt.ui
)

set(QRCS res.qrc)

add_executable(${TARGET_NAME}
    ${SRCS}
    ${HDRS}
    ${UIS}
    ${QRCS}
)

# Windows 资源文件（等价 qmake: RC_FILE += app.rc）
if(WIN32 AND EXISTS "${CMAKE_SOURCE_DIR}/app.rc")
    target_sources(${TARGET_NAME} PRIVATE "${CMAKE_SOURCE_DIR}/app.rc")
endif()

# ======= 包含路径（等价 qmake INCLUDEPATH）=======
target_include_directories(${TARGET_NAME} PRIVATE
    ${CMAKE_SOURCE_DIR}/ThirdParty/QxOrm/include
    ${CMAKE_SOURCE_DIR}/ThirdParty/cryptopp564/include
    ${CMAKE_SOURCE_DIR}/ThirdParty/ZXing/include

    # EIGEN
    ${CMAKE_SOURCE_DIR}/ThirdParty/eigen
    ${CMAKE_SOURCE_DIR}/ThirdParty/eigen/unsupported

    # Public
    ${CMAKE_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/Public
    ${CMAKE_SOURCE_DIR}/Public/Utils
    ${CMAKE_SOURCE_DIR}/Public/Utils/magic_enum
)

# ======= 宏定义（等价 qmake DEFINES）=======
target_compile_definitions(${TARGET_NAME} PRIVATE
    _QX_ENABLE_SQLITE_FOREIGN_KEYS_ON
    _BUILDING
    EIGEN_MPL2_ONLY
    EIGEN_NO_DEBUG
    # LOG_LEVEL：Debug=0，其他=1
    $<$<CONFIG:Debug>:LOG_LEVEL=0>
    $<$<NOT:$<CONFIG:Debug>>:LOG_LEVEL=1>
)

# ======= MSVC /utf-8（等价 qmake msvc 块）=======
if(MSVC)
    add_compile_options(/utf-8)
endif()

# ======= 链接 Qt 模块 =======
target_link_libraries(${TARGET_NAME} PRIVATE
    Qt${QT_VERSION_MAJOR}::Core
    Qt${QT_VERSION_MAJOR}::Gui
    Qt${QT_VERSION_MAJOR}::Widgets
    Qt${QT_VERSION_MAJOR}::Charts
    Qt${QT_VERSION_MAJOR}::Network
    Qt${QT_VERSION_MAJOR}::SerialPort
    Qt${QT_VERSION_MAJOR}::Sql
)

# ======= 第三方库：QxOrm / cryptopp564 / ZXing =======
# 与 qmake 完全一致：按平台和 Debug/Release 切路径与库名

if(WIN32)
    # 系统库
    target_link_libraries(${TARGET_NAME} PRIVATE advapi32)

    # 库目录
    set(QX_WIN_DIR "${CMAKE_SOURCE_DIR}/ThirdParty/QxOrm/lib/win64")
    set(CRY_WIN_DIR "${CMAKE_SOURCE_DIR}/ThirdParty/cryptopp564/lib/win64")
    set(ZZX_WIN_DIR_DBG "${CMAKE_SOURCE_DIR}/ThirdParty/ZXing/lib/win64/debug")
    set(ZZX_WIN_DIR_REL "${CMAKE_SOURCE_DIR}/ThirdParty/ZXing/lib/win64")

    # Debug/Release 不同库
    # QxOrm: QxOrmd / QxOrm
    # cryptopp: qmake 两个配置都写了 -lcryptopp（假定同名 .lib，不区分 d）
    # ZXing: debug 目录下的 ZXing.lib / release 目录下的 ZXing.lib
    target_link_directories(${TARGET_NAME} PRIVATE
        ${QX_WIN_DIR}
        ${CRY_WIN_DIR}
        $<$<CONFIG:Debug>:${ZZX_WIN_DIR_DBG}>
        $<$<NOT:$<CONFIG:Debug>>:${ZZX_WIN_DIR_REL}>
    )
    target_link_libraries(${TARGET_NAME} PRIVATE
        $<$<CONFIG:Debug>:QxOrmd>
        $<$<NOT:$<CONFIG:Debug>>:QxOrm>
        cryptopp
        ZXing
    )

else() # UNIX (linux), 按 qmake：-L... -lQxOrmd/ QxOrm, -lcryptopp564(d), -lZXing
    set(QX_LIN_DIR "${CMAKE_SOURCE_DIR}/ThirdParty/QxOrm/lib/linux")
    set(CRY_LIN_DIR "${CMAKE_SOURCE_DIR}/ThirdParty/cryptopp564/lib/linux")
    set(ZZX_LIN_DIR "${CMAKE_SOURCE_DIR}/ThirdParty/ZXing/lib/linux")

    target_link_directories(${TARGET_NAME} PRIVATE
        ${QX_LIN_DIR}
        ${CRY_LIN_DIR}
        ${ZZX_LIN_DIR}
    )
    target_link_libraries(${TARGET_NAME} PRIVATE
        $<$<CONFIG:Debug>:QxOrmd>
        $<$<NOT:$<CONFIG:Debug>>:QxOrm>
        $<$<CONFIG:Debug>:cryptopp564d>
        $<$<NOT:$<CONFIG:Debug>>:cryptopp564>
        ZXing
    )
endif()

# ======= 预编译头（等价 qmake PRECOMPILED_HEADER）=======
# 仅当文件存在时启用
if(EXISTS "${CMAKE_SOURCE_DIR}/Database/Base/precompiled.h")
    target_precompile_headers(${TARGET_NAME} PRIVATE Database/Base/precompiled.h)
endif()

# ======= 翻译（等价 qmake TRANSLATIONS）=======
set(TS_FILES
    ${CMAKE_SOURCE_DIR}/Res/lan/en_US.ts
    ${CMAKE_SOURCE_DIR}/Res/lan/es_ES.ts
)
# 检查哪些 ts 存在
set(_ts_exist_list "")
foreach(_ts IN LISTS TS_FILES)
  if(EXISTS "${_ts}")
    list(APPEND _ts_exist_list "${_ts}")
  endif()
endforeach()

if(QT_VERSION_MAJOR EQUAL 6)
  find_package(Qt6 COMPONENTS LinguistTools REQUIRED)

  if(_ts_exist_list)
    # 1) 已有 .ts → 只做 lrelease（生成 .qm）
    qt_add_translation(QM_FILES ${_ts_exist_list})
    add_custom_target(translations ALL DEPENDS ${QM_FILES})
  else()
    # 2) 没有 .ts → 用 lupdate 先创建（扫描源代码），再 lrelease
    #    这里用全目录扫描最简单，也可改成 ${SRCS} ${HDRS} ${UIS}
    file(GLOB_RECURSE _scan_src
      "${CMAKE_SOURCE_DIR}/*.cpp" "${CMAKE_SOURCE_DIR}/*.h" "${CMAKE_SOURCE_DIR}/*.ui")
    set(_gen_ts
      "${CMAKE_SOURCE_DIR}/Res/lan/en_US.ts"
      "${CMAKE_SOURCE_DIR}/Res/lan/es_ES.ts")
    qt_add_translations(${TARGET_NAME}
      TS_FILES ${_gen_ts}
      SOURCES ${_scan_src})  # 这一步会跑 lupdate + lrelease
  endif()

else() # Qt5
  find_package(Qt5 COMPONENTS LinguistTools REQUIRED)

  if(_ts_exist_list)
    # 1) 已有 .ts → 只做 lrelease
    qt5_add_translation(QM_FILES ${_ts_exist_list})
    add_custom_target(translations ALL DEPENDS ${QM_FILES})
  else()
    # 2) 没有 .ts → 先 lupdate 创建，再 lrelease
    #    直接用工程目录扫描，避免 lst_file 问题
    file(GLOB_RECURSE _scan_src
      "${CMAKE_SOURCE_DIR}/*.cpp" "${CMAKE_SOURCE_DIR}/*.h" "${CMAKE_SOURCE_DIR}/*.ui")
    set(_gen_ts
      "${CMAKE_SOURCE_DIR}/Res/lan/en_US.ts"
      "${CMAKE_SOURCE_DIR}/Res/lan/es_ES.ts")
    qt5_create_translation(QM_FILES
      ${_scan_src}
      ${_gen_ts})
    add_custom_target(translations ALL DEPENDS ${QM_FILES})
  endif()
endif()

# ======= 安装（等价 qmake 的 INSTALLS 逻辑）=======
# qmake: else: unix:!android: target.path = /opt/$${TARGET}/bin
# 这里用项目名替代 $${TARGET}，可按需改为 TARGET_NAME
if(UNIX AND NOT ANDROID)
    install(TARGETS ${TARGET_NAME} RUNTIME DESTINATION /opt/${PROJECT_NAME}/bin)
endif()

