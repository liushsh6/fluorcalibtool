QT       += core gui charts network serialport

greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

# this will make all Makefile includes to absolute paths
QMAKE_PROJECT_DEPTH = 0

DEFINES += _QX_ENABLE_SQLITE_FOREIGN_KEYS_ON

CONFIG += c++17

DEFINES += _BUILDING
INCLUDEPATH += $$PWD/Ext/QxOrm/include
INCLUDEPATH += $$PWD/Ext/cryptopp564/include
INCLUDEPATH += $$PWD/Ext/ZXing/include
include($$PWD/Ext/QxOrm/QxOrm.pri)

# linux only
unix:!macx{
    CONFIG(debug, debug|release) {
        LIBS += -L$$PWD/Ext/QxOrm/lib/linux -lQxOrmd
        LIBS += -L$$PWD/Ext/cryptopp564/lib/linux -lcryptopp564d
        LIBS += -L$$PWD/Ext/ZXing/lib/linux -l"ZXing"
    } else {
        LIBS += -L$$PWD/Ext/QxOrm/lib/linux -lQxOrm
        LIBS += -L$$PWD/Ext/cryptopp564/lib/linux -lcryptopp564
        LIBS += -L$$PWD/Ext/ZXing/lib/linux -l"ZXing"
    }
}

# windows only
win32 {
LIBS += -ladvapi32
    CONFIG(debug, debug|release) {
        LIBS += -L$$PWD/Ext/QxOrm/lib/win64 -lQxOrmd
        LIBS += -L$$PWD/Ext/cryptopp564/lib/win64 -lcryptopp
        LIBS += -L$$PWD/Ext/ZXing/lib/win64/debug -l"ZXing"
    } else {
        LIBS += -L$$PWD/Ext/QxOrm/lib/win64 -lQxOrm
        LIBS += -L$$PWD/Ext/cryptopp564/lib/win64 -lcryptopp
        LIBS += -L$$PWD/Ext/ZXing/lib/win64 -l"ZXing"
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
    Database/Po/ItemPo.cpp \
    Database/Po/PeakPo.cpp \
    Database/Po/RangePo.cpp \
    Database/Po/SampPo.cpp \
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
    Middle/Model/IGroupModel.cpp \
    Middle/Service/DataSrv.cpp \
    Public/CalAlgo/Abs/ACalAlgo.cpp \
    Public/CalAlgo/Alg/AlgUtil.cpp \
    Public/CalAlgo/Alg/CurveFitting.cpp \
    Public/CalAlgo/Alg/Matrix.cpp \
    Public/CalAlgo/Alg/Scale.cpp \
    Public/CalAlgo/Detail/CalDetail.cpp \
    Public/CalAlgo/Linear/Linear1P.cpp \
    Public/CalAlgo/Linear/Linear2P.cpp \
    Public/CalAlgo/MeasAlgoSrv.cpp \
    Public/CalAlgo/Nonlinear/Agent/NonlinearAgent.cpp \
    Public/CalAlgo/Nonlinear/Impl/Exp5P.cpp \
    Public/CalAlgo/Nonlinear/Impl/Logic4P.cpp \
    Public/CalAlgo/Nonlinear/Impl/Logic5P.cpp \
    Public/CalAlgo/Nonlinear/Impl/Poly5P.cpp \
    Public/CalAlgo/SignalAnalyzer.cpp \
    Public/CalAlgo/Srv/CalAlgoAgent.cpp \
    Public/CalAlgo/Srv/CalAlgoFactory.cpp \
    Public/CalAlgo/Srv/CalAlgoSrv.cpp \
    Public/CardReader/CardReader.cpp \
    Public/CardReader/HXW523.cpp \
    Public/NetWork/TcpSocket.cpp \
    Public/QrCode/CalibrateParam.cpp \
    Public/QrCode/QrCodeCombo.cpp \
    Public/QrCode/QrCodeItem.cpp \
    Public/QrCode/QrCodeSrv.cpp \
    Public/Widgets/NetWorkEdit.cpp \
    Public/Widgets/ToggleButton.cpp \
    Widgets/Dialog/InstrConnDlg.cpp \
    Widgets/Dialog/LoginDlg.cpp \
    Widgets/Graphics/ChartView.cpp \
    Widgets/Page/CalibPageWgt.cpp \
    Widgets/Page/CardPageWgt.cpp \
    Widgets/Page/DebugPageWgt.cpp \
    Widgets/Page/EditPageWgt.cpp \
    Widgets/Page/HomePageWgt.cpp \
    Widgets/Page/MeasPageWgt.cpp \
    Widgets/Reagent/CalibGraphWgt.cpp \
    Widgets/Reagent/ItemEditWgt.cpp \
    Widgets/Dialog/NewProjectDlg.cpp \
    main.cpp \
    MainWindow.cpp

HEADERS += \
    Database/Base/APo.h \
    Database/Base/DbUtil.h \
    Database/Base/PoDef.h \
    Database/Base/export.h \
    Database/Base/precompiled.h \
    Database/Po/ItemPo.h \
    Database/Po/PeakPo.h \
    Database/Po/RangePo.h \
    Database/Po/SampPo.h \
    Database/Po/SampTypePo.h \
    Database/Po/SubItemPo.h \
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
    Middle/Model/IGroupModel.h \
    MainWindow.h \
    Middle/Service/DataSrv.h \
    Public/CalAlgo/Abs/ACalAlgo.h \
    Public/CalAlgo/Abs/ICalAlgo.h \
    Public/CalAlgo/Abs/ICalAlgoCreator.h \
    Public/CalAlgo/Alg/AlgUtil.h \
    Public/CalAlgo/Alg/BaseType.h \
    Public/CalAlgo/Alg/CurveFitting.h \
    Public/CalAlgo/Alg/Matrix.h \
    Public/CalAlgo/Alg/Scale.h \
    Public/CalAlgo/Detail/CalDetail.h \
    Public/CalAlgo/Linear/Linear1P.h \
    Public/CalAlgo/Linear/Linear2P.h \
    Public/CalAlgo/MeasAlgoSrv.h \
    Public/CalAlgo/Nonlinear/Agent/NonlinearAgent.h \
    Public/CalAlgo/Nonlinear/Impl/Exp5P.h \
    Public/CalAlgo/Nonlinear/Impl/Logic4P.h \
    Public/CalAlgo/Nonlinear/Impl/Logic5P.h \
    Public/CalAlgo/Nonlinear/Impl/Poly5P.h \
    Public/CalAlgo/SignalAnalyzer.h \
    Public/CalAlgo/Srv/CalAlgoAgent.h \
    Public/CalAlgo/Srv/CalAlgoFactory.h \
    Public/CalAlgo/Srv/CalAlgoSrv.h \
    Public/CardReader/CardReader.h \
    Public/CardReader/HXW523.h \
    Public/Common/GlobalEnum.h \
    Public/NetWork/Frame/CDFactory.h \
    Public/NetWork/Frame/ICmdData.h \
    Public/NetWork/Frame/InstrDef.h \
    Public/NetWork/Protocol/CalibMeas.h \
    Public/NetWork/Protocol/ContiMeas.h \
    Public/NetWork/Protocol/HandShake.h \
    Public/NetWork/TcpSocket.h \
    Public/QrCode/CalibrateParam.h \
    Public/QrCode/QrCodeCombo.h \
    Public/QrCode/QrCodeItem.h \
    Public/QrCode/QrCodeSrv.h \
    Public/Utils/CharCode.h \
    Public/Utils/EnumString.h \
    Public/Utils/MacrosLog.h \
    Public/Utils/Singleton.h \
    Public/Utils/magic_enum/magic_enum.hpp \
    Public/Utils/magic_enum/magic_enum_all.hpp \
    Public/Utils/magic_enum/magic_enum_containers.hpp \
    Public/Utils/magic_enum/magic_enum_flags.hpp \
    Public/Utils/magic_enum/magic_enum_format.hpp \
    Public/Utils/magic_enum/magic_enum_fuse.hpp \
    Public/Utils/magic_enum/magic_enum_iostream.hpp \
    Public/Utils/magic_enum/magic_enum_switch.hpp \
    Public/Utils/magic_enum/magic_enum_utility.hpp \
    Public/Widgets/NetWorkEdit.h \
    Public/Widgets/ToggleButton.h \
    Widgets/Dialog/InstrConnDlg.h \
    Widgets/Dialog/LoginDlg.h \
    Widgets/Graphics/ChartView.h \
    Widgets/Page/CalibPageWgt.h \
    Widgets/Page/CardPageWgt.h \
    Widgets/Page/DebugPageWgt.h \
    Widgets/Page/EditPageWgt.h \
    Widgets/Page/HomePageWgt.h \
    Widgets/Page/MeasPageWgt.h \
    Widgets/Reagent/CalibGraphWgt.h \
    Widgets/Reagent/ItemEditWgt.h \
    Widgets/Dialog/NewProjectDlg.h

FORMS += \
    MainWindow.ui \
    Public/Widgets/NetWorkEdit.ui \
    Widgets/Dialog/InstrConnDlg.ui \
    Widgets/Dialog/LoginDlg.ui \
    Widgets/Page/CalibPageWgt.ui \
    Widgets/Page/CardPageWgt.ui \
    Widgets/Page/DebugPageWgt.ui \
    Widgets/Page/EditPageWgt.ui \
    Widgets/Page/HomePageWgt.ui \
    Widgets/Page/MeasPageWgt.ui \
    Widgets/Reagent/CalibGraphWgt.ui \
    Widgets/Reagent/ItemEditWgt.ui \
    Widgets/Dialog/NewProjectDlg.ui

# Default rules for deployment.
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target

RESOURCES += \
    res.qrc

DISTFILES += \
    Res/trigger.sql
