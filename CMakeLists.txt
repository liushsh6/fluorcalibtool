cmake_minimum_required(VERSION 3.20)
project(FluorCalibTool LANGUAGES C CXX)


set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)


# ======= MSVC /utf-8 =======
if (MSVC)
  add_compile_options(/utf-8)      
  add_definitions(-DUNICODE -D_UNICODE)  
  set(CMAKE_RC_FLAGS "${CMAKE_RC_FLAGS} /c65001")
  message(STATUS "MSVC UTF-8 flags: ${CMAKE_C_FLAGS} | ${CMAKE_CXX_FLAGS} | RC:${CMAKE_RC_FLAGS}")

 set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>DLL")
endif()


# Qt包
find_package(Qt5 REQUIRED COMPONENTS Core Gui Widgets Charts Network SerialPort Sql)

if(WIN32)
    set(ZLIB_ROOT "${CMAKE_SOURCE_DIR}/ThirdParty/zlib/win")
    set(PROTOBUF_ROOT "${CMAKE_SOURCE_DIR}/ThirdParty/protobuf/win")
else()
    set(ZLIB_ROOT "${CMAKE_SOURCE_DIR}/ThirdParty/zlib/linux")
    set(PROTOBUF_ROOT "${CMAKE_SOURCE_DIR}/ThirdParty/protobuf/linux")
endif()
list(APPEND CMAKE_PREFIX_PATH ${ZLIB_ROOT})
list(APPEND CMAKE_PREFIX_PATH ${PROTOBUF_ROOT})


#压缩库zlib
find_package(ZLIB REQUIRED)

#protobuf库
set(Protobuf_USE_STATIC_LIBS ON)
find_package(Protobuf REQUIRED)


set(PROTO_FILES
    Public/Algorithm/proto/item.proto
    Public/Algorithm/proto/fitting.proto
    Public/Algorithm/proto/package.proto
)
set(OPTION_FILES
    Public/Algorithm/proto/item.options
    Public/Algorithm/proto/fitting.options
    Public/Algorithm/proto/package.options
)

# 生成到构建目录（${CMAKE_CURRENT_BINARY_DIR}）
set(Protobuf_PROTOC_EXECUTABLE "${PROTOBUF_ROOT}/bin/protoc")
protobuf_generate_cpp(PROTO_SRCS PROTO_HDRS ${PROTO_FILES})


# ===== 目标与源文件 =====
set(TARGET_NAME ${PROJECT_NAME})

#base45
set(BASE45_FILES
    ${CMAKE_SOURCE_DIR}/ThirdParty/base45/base45.h
    ${CMAKE_SOURCE_DIR}/ThirdParty/base45/base45.c
)
set_source_files_properties(${CMAKE_SOURCE_DIR}/ThirdParty/base45/base45.c
    PROPERTIES SKIP_PRECOMPILE_HEADERS ON)

# 显式列出源/头/ui/资源
set(SRCS
    Database/Base/APo.cpp
    Database/Po/FittingPo.cpp
    Database/Po/ItemPo.cpp
    Database/Po/PeakPo.cpp
    Database/Po/RangePo.cpp
    Database/Po/RawDataPo.cpp
    Database/Po/SampTypePo.cpp
    Database/Po/SubItemPo.cpp
    Database/Po/FittPointPo.cpp
    Database/QrPo/QrCtrl.cpp
    Database/QrPo/QrModel.cpp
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
    Public/QrCode/QrEncoder.cpp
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
    Database/Po/FittPointPo.h
    Database/QrPo/ItemInfoHtmlRenderer.h
    Database/QrPo/ItemPoIO.h
    Database/QrPo/PoEnumMappings.h
    Database/QrPo/QrCtrl.h
    Database/QrPo/QrModel.h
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
    Public/QrCode/QrEncoder.h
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

    Public/Algorithm/Calib/ModelCRTP.hpp
    Public/Algorithm/Calib/CalibIface.hpp
    Public/Algorithm/Algo/1.LinearModel.hpp
    Public/Algorithm/Algo/2.LogModel.hpp
    Public/Algorithm/Algo/3.ExpModel.hpp
    Public/Algorithm/Algo/4.PowerModel.hpp
    Public/Algorithm/Algo/5.Hill.hpp   

    Public/Algorithm/Algo/6.Logist3PModel.hpp
    Public/Algorithm/Algo/7.Logist4PModel.hpp
    Public/Algorithm/Algo/8.Logist5PModel.hpp
    Public/Algorithm/Algo/9.Exp5PModel.hpp
    Public/Algorithm/Algo/10.MMFModel.hpp             
    Public/Algorithm/Algo/11.PolyModel.hpp       
    Public/Algorithm/Algo/12.MultiLineModel.hpp  
    Public/Algorithm/Algo/13.SplineCubicModel.hpp      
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
    ${BASE45_FILES}

    ${PROTO_FILES}
    ${OPTION_FILES}
    ${PROTO_SRCS}
    ${PROTO_HDRS}
)

add_dependencies(${TARGET_NAME} translations)

# Windows 资源文件（等价 qmake: RC_FILE += app.rc）
if(WIN32 AND EXISTS "${CMAKE_SOURCE_DIR}/app.rc")
    target_sources(${TARGET_NAME} PRIVATE "${CMAKE_SOURCE_DIR}/app.rc")
endif()

# ======= 包含路径 =======
target_include_directories(${TARGET_NAME} PRIVATE
    #QxORM cryptopp ZXing
    ${CMAKE_SOURCE_DIR}/ThirdParty/QxOrm/include
    ${CMAKE_SOURCE_DIR}/ThirdParty/cryptopp564/include
    ${CMAKE_SOURCE_DIR}/ThirdParty/ZXing/include

    # EIGEN
    ${CMAKE_SOURCE_DIR}/ThirdParty/eigen
    ${CMAKE_SOURCE_DIR}/ThirdParty/eigen/unsupported

    # protobuf .pb.h base45
    ${CMAKE_SOURCE_DIR}/ThirdParty/base45
    ${CMAKE_SOURCE_DIR}/ThirdParty/zlib/include
    ${CMAKE_SOURCE_DIR}/ThirdParty/protobuf/include

    # Public
    ${CMAKE_SOURCE_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}
    ${CMAKE_SOURCE_DIR}/Public
    ${CMAKE_SOURCE_DIR}/Public/Utils
    ${CMAKE_SOURCE_DIR}/Public/Utils/magic_enum
    ${CMAKE_CURRENT_BINARY_DIR}
)

# ======= 宏定义=======
target_compile_definitions(${TARGET_NAME} PRIVATE
    _QX_ENABLE_SQLITE_FOREIGN_KEYS_ON
    _BUILDING
    EIGEN_MPL2_ONLY
    EIGEN_NO_DEBUG
    # LOG_LEVEL：Debug=0，其他=1
    $<$<CONFIG:Debug>:LOG_LEVEL=0>
    $<$<NOT:$<CONFIG:Debug>>:LOG_LEVEL=1>
)



# ======= 链接 Qt 模块 =======
target_link_libraries(${TARGET_NAME} PRIVATE
    Qt5::Core
    Qt5::Gui
    Qt5::Widgets
    Qt5::Charts
    Qt5::Network
    Qt5::SerialPort
    Qt5::Sql

    ZLIB::ZLIB

    protobuf::libprotobuf
)


# ======= 第三方库 =======
if(WIN32)
    # 系统库
    # target_link_libraries(${TARGET_NAME} PRIVATE advapi32)

    # 库目录
    set(QX_WIN_DIR "${CMAKE_SOURCE_DIR}/ThirdParty/QxOrm/lib/win64")


    set(ZZX_WIN_DIR_DBG "${CMAKE_SOURCE_DIR}/ThirdParty/ZXing/lib/win64/debug")
    set(ZZX_WIN_DIR_REL "${CMAKE_SOURCE_DIR}/ThirdParty/ZXing/lib/win64")


    # Debug/Release 不同库
    # QxOrm: QxOrmd / QxOrm
    # cryptopp: qmake 两个配置都写了 -lcryptopp（假定同名 .lib，不区分 d）
    # ZXing: debug 目录下的 ZXing.lib / release 目录下的 ZXing.lib
    target_link_directories(${TARGET_NAME} PRIVATE
        ${QX_WIN_DIR}
        $<$<CONFIG:Debug>:${ZZX_WIN_DIR_DBG}>
        $<$<NOT:$<CONFIG:Debug>>:${ZZX_WIN_DIR_REL}>

    )
    target_link_libraries(${TARGET_NAME} PRIVATE
        ZXing
        $<$<CONFIG:Debug>:QxOrmd>
        $<$<CONFIG:Release>:QxOrm>
    )

else() # UNIX (linux), 按 qmake：-L... -lQxOrmd/ QxOrm, -lcryptopp564(d), -lZXing
    set(QX_LIN_DIR "${CMAKE_SOURCE_DIR}/ThirdParty/QxOrm/lib/linux")
    set(ZZX_LIN_DIR "${CMAKE_SOURCE_DIR}/ThirdParty/ZXing/lib/linux")

    target_link_directories(${TARGET_NAME} PRIVATE
        ${QX_LIN_DIR}
        ${ZZX_LIN_DIR}
    )
    target_link_libraries(${TARGET_NAME} PRIVATE
        ZXing
        $<$<CONFIG:Debug>:QxOrmd>
        $<$<CONFIG:Release>:QxOrm>
    )
endif()


# ======= 预编译头（等价 qmake PRECOMPILED_HEADER）=======
# 仅当文件存在时启用
if(EXISTS "${CMAKE_SOURCE_DIR}/Database/Base/precompiled.h")
    target_precompile_headers(${TARGET_NAME} PRIVATE
        $<$<COMPILE_LANGUAGE:CXX>:Database/Base/precompiled.h>)
endif()



# ======= 翻译=======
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

find_package(Qt5 COMPONENTS LinguistTools REQUIRED)

if(_ts_exist_list)
  # 1) 已有 .ts → 只做 lrelease
  qt5_add_translation(QM_FILES ${_ts_exist_list})
  add_custom_target(translations  DEPENDS ${QM_FILES})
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
  add_custom_target(translations  DEPENDS ${QM_FILES})
endif()
