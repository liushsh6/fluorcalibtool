find_package(Qt5 5.15 REQUIRED COMPONENTS
    Core Gui Widgets Charts Network SerialPort Sql Svg LinguistTools)
if(BUILD_TESTING)
    find_package(Qt5 5.15 REQUIRED COMPONENTS Test)
endif()
find_package(Protobuf 3.21 REQUIRED)
find_package(ZLIB REQUIRED)
find_package(QxOrm 1.5 REQUIRED CONFIG)
find_package(ZXing 2.1 REQUIRED CONFIG)
