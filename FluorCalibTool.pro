QT       += core gui charts network serialport

greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

# this will make all Makefile includes to absolute paths
QMAKE_PROJECT_DEPTH = 0

DEFINES += _QX_ENABLE_SQLITE_FOREIGN_KEYS_ON

CONFIG += c++17

DEFINES += _BUILDING
INCLUDEPATH += $$PWD/ThirdParty/QxOrm/include
INCLUDEPATH += $$PWD/ThirdParty/cryptopp564/include
INCLUDEPATH += $$PWD/ThirdParty/ZXing/include
include($$PWD/ThirdParty/QxOrm/QxOrm.pri)

# EIGEN
INCLUDEPATH += $$PWD/ThirdParty/eigen
INCLUDEPATH += $$PWD/ThirdParty/eigen/unsupported
DEFINES += EIGEN_MPL2_ONLY        # 只使用 MPL2 许可模块
DEFINES += EIGEN_NO_DEBUG         # 关闭运行时断言，发布版建议

# linux only
unix:!macx{
    CONFIG(debug, debug|release) {
        LIBS += -L$$PWD/ThirdParty/QxOrm/lib/linux -lQxOrmd
        LIBS += -L$$PWD/ThirdParty/cryptopp564/lib/linux -lcryptopp564d
        LIBS += -L$$PWD/ThirdParty/ZXing/lib/linux -l"ZXing"
    } else {
        LIBS += -L$$PWD/ThirdParty/QxOrm/lib/linux -lQxOrm
        LIBS += -L$$PWD/ThirdParty/cryptopp564/lib/linux -lcryptopp564
        LIBS += -L$$PWD/ThirdParty/ZXing/lib/linux -l"ZXing"
    }
}

# windows only
win32 {
LIBS += -ladvapi32
    CONFIG(debug, debug|release) {
        LIBS += -L$$PWD/ThirdParty/QxOrm/lib/win64 -lQxOrmd
        LIBS += -L$$PWD/ThirdParty/cryptopp564/lib/win64 -lcryptopp
        LIBS += -L$$PWD/ThirdParty/ZXing/lib/win64/debug -l"ZXing"
    } else {
        LIBS += -L$$PWD/ThirdParty/QxOrm/lib/win64 -lQxOrm
        LIBS += -L$$PWD/ThirdParty/cryptopp564/lib/win64 -lcryptopp
        LIBS += -L$$PWD/ThirdParty/ZXing/lib/win64 -l"ZXing"
    }

RC_FILE += app.rc
}

msvc{
    QMAKE_CXXFLAGS += -utf-8
     QMAKE_CXXFLAGS += /utf-8
}

CONFIG (debug, debug|release) {
    DEFINES += LOG_LEVEL=0
} else {
    DEFINES += LOG_LEVEL=1
}

!contains(DEFINES, _QX_NO_PRECOMPILED_HEADER) {
    PRECOMPILED_HEADER = Database/Base/precompiled.h
}

# You can make your code fail to compile if it uses deprecated APIs.
# In order to do so, uncomment the following line.
#DEFINES += QT_DISABLE_DEPRECATED_BEFORE=0x060000    # disables all the APIs deprecated before Qt 6.0.0

INCLUDEPATH += Public
INCLUDEPATH += Public/Utils
INCLUDEPATH += Public/Utils/magic_enum

SOURCES += \
    Database/Base/APo.cpp \
    Database/Po/FittingPo.cpp \
    Database/Po/ItemPo.cpp \
    Database/Po/PeakPo.cpp \
    Database/Po/RangePo.cpp \
    Database/Po/RawDataPo.cpp \
    Database/Po/SampTypePo.cpp \
    Database/Po/SubItemPo.cpp \
    Database/QrPo/QrCtrl.cpp \
    Database/QrPo/QrModel.cpp \
    Database/jzg/JzgBaseInfo.cpp \
    Database/jzg/JzgCalibData.cpp \
    Database/jzg/JzgCardData.cpp \
    Database/jzg/JzgCtrl.cpp \
    Database/jzg/JzgItemInfo.cpp \
    Database/jzg/JzgTestPara.cpp \
    Middle/Control/MainCtrl.cpp \
    Middle/Delegate/ButtonDelegate.cpp \
    Middle/Delegate/ComboBoxDelegate.cpp \
    Middle/Delegate/DoubleSpinBoxDelegate.cpp \
    Middle/Delegate/EnumDelegate.cpp \
    Middle/Delegate/LineEditDelegate.cpp \
    Middle/Delegate/SpinBoxDelegate.cpp \
    Middle/Model/ItemModel.cpp \
    Middle/Model/RangeModel.cpp \
    Middle/Service/DataSrv.cpp \
    Public/Algorithm/Alg/AlgUtil.cpp \
    Public/Algorithm/Alg/CurveFitting.cpp \
    Public/Algorithm/Alg/Matrix.cpp \
    Public/Algorithm/Alg/Scale.cpp \
    Public/Algorithm/Fitting/ExpModel.cpp \
    Public/Algorithm/Fitting/HillModel.cpp \
    Public/Algorithm/Fitting/LogModel.cpp \
    Public/Algorithm/Fitting/Logist3PModel.cpp \
    Public/Algorithm/Fitting/MMFModel.cpp \
    Public/Algorithm/Fitting/PowerModel.cpp \
    Public/Algorithm/Fluor/MeasAlgoSrv.cpp \
    Public/Algorithm/Fluor/SignalAnalyzer.cpp \
    Public/CardReader/CardReader.cpp \
    Public/CardReader/HXW523.cpp \
    Public/ModelProxy/Model/PoModel.cpp \
    Public/ModelProxy/Proxy/TableViewProxy.cpp \
    Public/NetWork/TcpSocket.cpp \
    Public/QrCode/CalibrateParam.cpp \
    Public/QrCode/QrCodeCombo.cpp \
    Public/QrCode/QrCodeItem.cpp \
    Public/QrCode/QrCodeSrv.cpp \
    Public/Settings/DbgCfg.cpp \
    Public/Settings/LogCfg.cpp \
    Public/Settings/SysCfg.cpp \
    Public/Utils/Logger.cpp \
    Public/Utils/Util.cpp \
    Public/Widgets/ClickableLabel.cpp \
    Public/Widgets/NetWorkEdit.cpp \
    Public/Widgets/ToggleButton.cpp \
    Widgets/Dialog/InstrConnDlg.cpp \
    Widgets/Dialog/LoginDlg.cpp \
    Widgets/Dialog/NewItemDlg.cpp \
    Widgets/Graphics/ChartView.cpp \
    Widgets/Page/CalibPageWgt.cpp \
    Widgets/Page/CardPageWgt.cpp \
    Widgets/Page/DebugPageWgt.cpp \
    Widgets/Page/HomePageWgt.cpp \
    Widgets/Page/ItemPageWgt.cpp \
    Widgets/Page/MeasPageWgt.cpp \
    Widgets/Widget/CurveChartView.cpp \
    Widgets/Widget/RawDataChartView.cpp \
    Widgets/Widget/SubItemWgt.cpp \
    main.cpp \
    MainWindow.cpp

HEADERS += \
    Database/Base/APo.h \
    Database/Base/DbUtil.h \
    Database/Base/PoDef.h \
    Database/Base/export.h \
    Database/Base/precompiled.h \
    Database/Po/FittingPo.h \
    Database/Po/ItemPo.h \
    Database/Po/PeakPo.h \
    Database/Po/PoCleanup.h \
    Database/Po/RangePo.h \
    Database/Po/RawDataPo.h \
    Database/Po/SampTypePo.h \
    Database/Po/SubItemPo.h \
    Database/QrPo/ItemPoIO.h \
    Database/QrPo/QrCtrl.h \
    Database/QrPo/QrModel.h \
    Database/jzg/JzgBaseInfo.h \
    Database/jzg/JzgCalibData.h \
    Database/jzg/JzgCardData.h \
    Database/jzg/JzgCtrl.h \
    Database/jzg/JzgItemInfo.h \
    Database/jzg/JzgTestPara.h \
    Middle/Control/MainCtrl.h \
    Middle/Delegate/ButtonDelegate.h \
    Middle/Delegate/ComboBoxDelegate.h \
    Middle/Delegate/DoubleSpinBoxDelegate.h \
    Middle/Delegate/EnumDelegate.h \
    Middle/Delegate/LineEditDelegate.h \
    Middle/Delegate/NoEditDelegate.h \
    Middle/Delegate/SpinBoxDelegate.h \
    MainWindow.h \
    Middle/Model/ItemModel.h \
    Middle/Model/RangeModel.h \
    Middle/Service/DataSrv.h \
    Public/Algorithm/Alg/AlgUtil.h \
    Public/Algorithm/Alg/BaseType.h \
    Public/Algorithm/Alg/CurveFitting.h \
    Public/Algorithm/Alg/Matrix.h \
    Public/Algorithm/Alg/Scale.h \
    Public/Algorithm/Fitting/AlgoAgent.h \
    Public/Algorithm/Fitting/Exp5PModel.h \
    Public/Algorithm/Fitting/ExpModel.h \
    Public/Algorithm/Fitting/HillModel.h \
    Public/Algorithm/Fitting/Interface/FitModel.h \
    Public/Algorithm/Fitting/Interface/FittingEnumDef.h \
    Public/Algorithm/Fitting/LogModel.h \
    Public/Algorithm/Fitting/Logist3PModel.h \
    Public/Algorithm/Fitting/MMFModel.h \
    Public/Algorithm/Fitting/MultiLineModel.h \
    Public/Algorithm/Fitting/LineModel.h \
    Public/Algorithm/Fitting/Logist4PModel.h \
    Public/Algorithm/Fitting/Logist5PModel.h \
    Public/Algorithm/Fitting/Poly5PModel.h \
    Public/Algorithm/Fitting/PolyModel.h \
    Public/Algorithm/Fitting/PowerModel.h \
    Public/Algorithm/Fitting/SplineModel.h \
    Public/Algorithm/Fluor/MeasAlgoSrv.h \
    Public/Algorithm/Fluor/SignalAnalyzer.h \
    Public/CardReader/CardReader.h \
    Public/CardReader/HXW523.h \
    Public/ModelProxy/Model/PoModel.h \
    Public/ModelProxy/Model/PoModelFiled.h \
    Public/ModelProxy/Proxy/TableViewProxy.h \
    Public/NetWork/Frame/CDFactory.h \
    Public/NetWork/Frame/ICmdData.h \
    Public/NetWork/Frame/InstrDef.h \
    Public/NetWork/Protocol/CalibMeas.h \
    Public/NetWork/Protocol/ContiMeas.h \
    Public/NetWork/Protocol/HandShake.h \
    Public/NetWork/TcpSocket.h \
    Public/QrCode/CalibrateParam.h \
    Public/QrCode/GlobalEnum.h \
    Public/QrCode/QrCodeCombo.h \
    Public/QrCode/QrCodeItem.h \
    Public/QrCode/QrCodeSrv.h \
    Public/Settings/AppConfig.h \
    Public/Settings/DbgCfg.h \
    Public/Settings/EnumSets.h \
    Public/Settings/LogCfg.h \
    Public/Settings/SysCfg.h \
    Public/Utils/CharCode.h \
    Public/Utils/EnumString.h \
    Public/Utils/Logger.h \
    Public/Utils/MacrosLog.h \
    Public/Utils/Singleton.h \
    Public/Utils/Util.h \
    Public/Utils/magic_enum/magic_enum.hpp \
    Public/Utils/magic_enum/magic_enum_all.hpp \
    Public/Utils/magic_enum/magic_enum_containers.hpp \
    Public/Utils/magic_enum/magic_enum_flags.hpp \
    Public/Utils/magic_enum/magic_enum_format.hpp \
    Public/Utils/magic_enum/magic_enum_fuse.hpp \
    Public/Utils/magic_enum/magic_enum_iostream.hpp \
    Public/Utils/magic_enum/magic_enum_switch.hpp \
    Public/Utils/magic_enum/magic_enum_utility.hpp \
    Public/Widgets/ClickableLabel.h \
    Public/Widgets/NetWorkEdit.h \
    Public/Widgets/ToggleButton.h \
    Widgets/Dialog/InstrConnDlg.h \
    Widgets/Dialog/LoginDlg.h \
    Widgets/Dialog/NewItemDlg.h \
    Widgets/Graphics/ChartView.h \
    Widgets/Page/CalibPageWgt.h \
    Widgets/Page/CardPageWgt.h \
    Widgets/Page/DebugPageWgt.h \
    Widgets/Page/HomePageWgt.h \
    Widgets/Page/ItemPageWgt.h \
    Widgets/Page/MeasPageWgt.h \
    Widgets/Widget/CurveChartView.h \
    Widgets/Widget/IPageWidget.h \
    Widgets/Widget/RawDataChartView.h \
    Widgets/Widget/SubItemWgt.h

FORMS += \
    MainWindow.ui \
    Public/Widgets/NetWorkEdit.ui \
    Widgets/Dialog/InstrConnDlg.ui \
    Widgets/Dialog/LoginDlg.ui \
    Widgets/Dialog/NewItemDlg.ui \
    Widgets/Page/CalibPageWgt.ui \
    Widgets/Page/CardPageWgt.ui \
    Widgets/Page/DebugPageWgt.ui \
    Widgets/Page/HomePageWgt.ui \
    Widgets/Page/ItemPageWgt.ui \
    Widgets/Page/MeasPageWgt.ui \
    Widgets/Widget/CurveChartView.ui \
    Widgets/Widget/SubItemWgt.ui

# Default rules for deployment.
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target

RESOURCES += \
    res.qrc

DISTFILES +=
