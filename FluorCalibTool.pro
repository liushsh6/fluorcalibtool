QT       += core gui charts network

greaterThan(QT_MAJOR_VERSION, 4): QT += widgets

# this will make all Makefile includes to absolute paths
QMAKE_PROJECT_DEPTH = 0


CONFIG += c++17

DEFINES += _BUILDING
INCLUDEPATH += $$PWD/Ext/QxOrm/include
include($$PWD/Ext/QxOrm/QxOrm.pri)

# linux only
unix:!macx{
    CONFIG(debug, debug|release) {
        LIBS += -L$$PWD/Ext/QxOrm/lib/linux -lQxOrmd
    } else {
        LIBS += -L$$PWD/Ext/QxOrm/lib/linux -lQxOrm
    }
}

# windows only
win32 {
    CONFIG(debug, debug|release) {
        LIBS += -L$$PWD/Ext/QxOrm/lib/win32 -lQxOrmd
    } else {
        LIBS += -L$$PWD/Ext/QxOrm/lib/win32 -lQxOrm
    }
}

!contains(DEFINES, _QX_NO_PRECOMPILED_HEADER) {
    PRECOMPILED_HEADER = Database/Base/precompiled.h
}

# You can make your code fail to compile if it uses deprecated APIs.
# In order to do so, uncomment the following line.
#DEFINES += QT_DISABLE_DEPRECATED_BEFORE=0x060000    # disables all the APIs deprecated before Qt 6.0.0

SOURCES += \
    Database/Base/APo.cpp \
    Database/Po/CalibDataPo.cpp \
    Database/Po/ItemGroupPo.cpp \
    Database/Po/ItemPo.cpp \
    Database/Po/PeakValuePo.cpp \
    Database/Po/RangePo.cpp \
    MVD/Delegate/ButtonDelegate.cpp \
    MVD/Delegate/EnumDelegate.cpp \
    MVD/Delegate/LineEditDelegate.cpp \
    MVD/Delegate/SpinBoxDelegate.cpp \
    MVD/Model/IGroupModel.cpp \
    Public/Common/GlobalData.cpp \
    Public/NetWork/TcpSocket.cpp \
    Public/Widgets/NetWorkEdit.cpp \
    Public/Widgets/ToggleButton.cpp \
    Widgets/Dialog/InstrConnDlg.cpp \
    Widgets/Graphics/ChartView.cpp \
    Widgets/Page/CalibPageWgt.cpp \
    Widgets/Page/CardPageWgt.cpp \
    Widgets/Page/EditPageWgt.cpp \
    Widgets/Page/HomePageWgt.cpp \
    Widgets/Reagent/ItemWgt.cpp \
    Widgets/Dialog/NewProjectDlg.cpp \
    main.cpp \
    MainWindow.cpp

HEADERS += \
    Database/Base/APo.h \
    Database/Base/DbUtil.h \
    Database/Base/export.h \
    Database/Base/precompiled.h \
    Database/Po/CalibDataPo.h \
    Database/Po/ItemGroupPo.h \
    Database/Po/ItemPo.h \
    Database/Po/PeakValuePo.h \
    Database/Po/RangePo.h \
    MVD/Delegate/ButtonDelegate.h \
    MVD/Delegate/EnumDelegate.h \
    MVD/Delegate/LineEditDelegate.h \
    MVD/Delegate/SpinBoxDelegate.h \
    MVD/Model/IGroupModel.h \
    MainWindow.h \
    Public/Common/GlobalData.h \
    Public/NetWork/Frame/CDFactory.h \
    Public/NetWork/Frame/ICmdData.h \
    Public/NetWork/Frame/InstrDef.h \
    Public/NetWork/Protocol/ContiMeas.h \
    Public/NetWork/Protocol/HandShake.h \
    Public/NetWork/TcpSocket.h \
    Public/Utils/MacrosLog.h \
    Public/Utils/Singleton.h \
    Public/Widgets/NetWorkEdit.h \
    Public/Widgets/ToggleButton.h \
    Widgets/Dialog/InstrConnDlg.h \
    Widgets/Graphics/ChartView.h \
    Widgets/Page/CalibPageWgt.h \
    Widgets/Page/CardPageWgt.h \
    Widgets/Page/EditPageWgt.h \
    Widgets/Page/HomePageWgt.h \
    Widgets/Reagent/ItemWgt.h \
    Widgets/Dialog/NewProjectDlg.h

FORMS += \
    MainWindow.ui \
    Public/Widgets/NetWorkEdit.ui \
    Widgets/Dialog/InstrConnDlg.ui \
    Widgets/Page/CalibPageWgt.ui \
    Widgets/Page/CardPageWgt.ui \
    Widgets/Page/EditPageWgt.ui \
    Widgets/Page/HomePageWgt.ui \
    Widgets/Reagent/ItemWgt.ui \
    Widgets/Dialog/NewProjectDlg.ui

# Default rules for deployment.
qnx: target.path = /tmp/$${TARGET}/bin
else: unix:!android: target.path = /opt/$${TARGET}/bin
!isEmpty(target.path): INSTALLS += target

RESOURCES += \
    res.qrc
