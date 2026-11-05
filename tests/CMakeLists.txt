include("${PROJECT_SOURCE_DIR}/src/database/calibfit/sources.cmake")

add_executable(LoggerTest
    LoggerTest.cpp
    "${PROJECT_SOURCE_DIR}/src/public/utils/Logger.cpp"
)
target_link_libraries(LoggerTest PRIVATE Qt5::Core)
target_include_directories(LoggerTest PRIVATE "${PROJECT_SOURCE_DIR}/src")
add_test(NAME LoggerUserDirectoryTest COMMAND LoggerTest)
add_test(NAME LoggerOpenFailureTest COMMAND LoggerTest --blocked)

add_executable(AppPathsTest
    AppPathsTest.cpp
    "${PROJECT_SOURCE_DIR}/src/public/settings/AppPaths.cpp"
)
set_target_properties(AppPathsTest PROPERTIES AUTOMOC ON)
target_link_libraries(AppPathsTest PRIVATE Qt5::Core Qt5::Test)
target_include_directories(AppPathsTest PRIVATE
    "${PROJECT_SOURCE_DIR}/src"
    "${PROJECT_SOURCE_DIR}/src/public"
)
add_test(NAME AppPathsTest COMMAND AppPathsTest)

protobuf_generate_cpp(DEVICE_TEST_PROTO_SRCS DEVICE_TEST_PROTO_HDRS
    "${PROJECT_SOURCE_DIR}/src/database/calibfit/proto/signal.proto"
)
add_executable(DeviceServerTest
    DeviceServerTest.cpp
    "${PROJECT_SOURCE_DIR}/src/public/network/DeviceServer.cpp"
    "${PROJECT_SOURCE_DIR}/src/public/network/CmdFrame.cpp"
    ${DEVICE_TEST_PROTO_SRCS} ${DEVICE_TEST_PROTO_HDRS}
)
set_target_properties(DeviceServerTest PROPERTIES AUTOMOC ON)
target_compile_features(DeviceServerTest PRIVATE cxx_std_17)
target_link_libraries(DeviceServerTest PRIVATE
    Qt5::Core Qt5::Network Qt5::Test protobuf::libprotobuf
)
target_include_directories(DeviceServerTest PRIVATE
    "${PROJECT_SOURCE_DIR}/src"
    "${PROJECT_SOURCE_DIR}/src/public"
    "${CMAKE_CURRENT_BINARY_DIR}"
)
if(MSVC)
    target_compile_options(DeviceServerTest PRIVATE /utf-8)
endif()
add_test(NAME DeviceServerTest COMMAND DeviceServerTest)
set_tests_properties(DeviceServerTest PROPERTIES TIMEOUT 45)

protobuf_generate_cpp(CALIB_TEST_PROTO_SRCS CALIB_TEST_PROTO_HDRS
    "${PROJECT_SOURCE_DIR}/src/database/calibfit/proto/fitting.proto"
)
# The algorithm code is limited to C++11 so firmware can share it. Generated
# protobuf code is not ours to restrict, so it builds separately.
add_library(CalibProtoObjects OBJECT ${CALIB_TEST_PROTO_SRCS} ${CALIB_TEST_PROTO_HDRS})
target_compile_features(CalibProtoObjects PRIVATE cxx_std_17)
target_link_libraries(CalibProtoObjects PRIVATE protobuf::libprotobuf)
target_include_directories(CalibProtoObjects PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")

add_executable(CalibCpp11Check
    portable/CalibCpp11Check.cpp
    ${CALIBFIT_SOURCES}
    $<TARGET_OBJECTS:CalibProtoObjects>
)
set_target_properties(CalibCpp11Check PROPERTIES
    CXX_STANDARD 11
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)
target_link_libraries(CalibCpp11Check PRIVATE protobuf::libprotobuf)
target_include_directories(CalibCpp11Check PRIVATE "${PROJECT_SOURCE_DIR}/src")
target_include_directories(CalibCpp11Check SYSTEM PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
if(NOT MSVC)
    target_compile_options(CalibCpp11Check PRIVATE -pedantic-errors)
endif()
add_test(NAME CalibCpp11Check COMMAND CalibCpp11Check)

add_executable(CalibPortableTest
    portable/CalibPortableTest.cpp
    ${CALIBFIT_PORTABLE_SOURCES}
)
set_target_properties(CalibPortableTest PROPERTIES
    CXX_STANDARD 11
    CXX_STANDARD_REQUIRED ON
    CXX_EXTENSIONS OFF
)
target_include_directories(CalibPortableTest PRIVATE "${PROJECT_SOURCE_DIR}/src")
if(NOT MSVC)
    target_compile_options(CalibPortableTest PRIVATE -pedantic-errors -fno-exceptions -fno-rtti)
endif()
add_test(NAME CalibPortableTest COMMAND CalibPortableTest)

add_executable(CalibModelRangeTest
    CalibModelRangeTest.cpp
    ${CALIBFIT_SOURCES}
    ${CALIB_TEST_PROTO_SRCS}
    ${CALIB_TEST_PROTO_HDRS}
)
set_target_properties(CalibModelRangeTest PROPERTIES AUTOMOC ON)
target_compile_features(CalibModelRangeTest PRIVATE cxx_std_17)
target_link_libraries(CalibModelRangeTest PRIVATE
    Qt5::Core Qt5::Test protobuf::libprotobuf
)
target_include_directories(CalibModelRangeTest PRIVATE
    "${PROJECT_SOURCE_DIR}/src"
    "${CMAKE_CURRENT_BINARY_DIR}"
)
if(MSVC)
    target_compile_options(CalibModelRangeTest PRIVATE /utf-8)
endif()
add_test(NAME CalibModelRangeTest COMMAND CalibModelRangeTest)

add_executable(PeakFormulaTest
    PeakFormulaTest.cpp
    "${PROJECT_SOURCE_DIR}/src/public/widgets/FormulaCfgWgt.cpp"
    "${PROJECT_SOURCE_DIR}/src/public/widgets/FormulaCfgWgt.ui"
    "${PROJECT_SOURCE_DIR}/src/database/calibfit/fluor/SignalAnalyzer.cpp"
)
set_target_properties(PeakFormulaTest PROPERTIES AUTOMOC ON AUTOUIC ON)
target_compile_features(PeakFormulaTest PRIVATE cxx_std_17)
target_link_libraries(PeakFormulaTest PRIVATE Qt5::Widgets Qt5::Test)
target_include_directories(PeakFormulaTest PRIVATE "${PROJECT_SOURCE_DIR}/src")
if(MSVC)
    target_compile_options(PeakFormulaTest PRIVATE /utf-8)
endif()
add_test(NAME PeakFormulaTest COMMAND PeakFormulaTest)

protobuf_generate_cpp(PEAK_CODEC_PROTO_SRCS PEAK_CODEC_PROTO_HDRS
    "${PROJECT_SOURCE_DIR}/src/database/calibfit/proto/item.proto"
    "${PROJECT_SOURCE_DIR}/src/database/calibfit/proto/package.proto"
)
target_sources(PeakFormulaTest PRIVATE
    ${PEAK_CODEC_PROTO_SRCS} ${PEAK_CODEC_PROTO_HDRS}
    ${CALIB_TEST_PROTO_SRCS} ${CALIB_TEST_PROTO_HDRS}
    "${PROJECT_SOURCE_DIR}/src/public/utils/base45/base45.c"
)
target_include_directories(PeakFormulaTest PRIVATE
    "${CMAKE_CURRENT_BINARY_DIR}"
    "${PROJECT_SOURCE_DIR}/src/public/utils/base45"
)
target_link_libraries(PeakFormulaTest PRIVATE protobuf::libprotobuf ZLIB::ZLIB)

add_executable(PeakPageTest PeakPageTest.cpp)
set_target_properties(PeakPageTest PROPERTIES AUTOMOC ON)
target_compile_features(PeakPageTest PRIVATE cxx_std_17)
target_link_libraries(PeakPageTest PRIVATE ${PROJECT_NAME}Core Qt5::Test)
add_test(NAME PeakPageTest COMMAND PeakPageTest)
set_tests_properties(PeakPageTest PROPERTIES TIMEOUT 45)

add_executable(SharedCalibrationTest SharedCalibrationTest.cpp)
set_target_properties(SharedCalibrationTest PROPERTIES AUTOMOC ON)
target_compile_features(SharedCalibrationTest PRIVATE cxx_std_17)
target_link_libraries(SharedCalibrationTest PRIVATE ${PROJECT_NAME}Core Qt5::Test)
add_test(NAME SharedCalibrationTest COMMAND SharedCalibrationTest)

add_executable(CalibrationConfigDlgTest CalibrationConfigDlgTest.cpp)
set_target_properties(CalibrationConfigDlgTest PROPERTIES AUTOMOC ON)
target_compile_features(CalibrationConfigDlgTest PRIVATE cxx_std_17)
target_link_libraries(CalibrationConfigDlgTest PRIVATE ${PROJECT_NAME}Core Qt5::Test)
add_test(NAME CalibrationConfigDlgTest COMMAND CalibrationConfigDlgTest)
set_tests_properties(CalibrationConfigDlgTest PROPERTIES TIMEOUT 45)

add_executable(NormalRangeTest NormalRangeTest.cpp)
set_target_properties(NormalRangeTest PROPERTIES AUTOMOC ON)
target_compile_features(NormalRangeTest PRIVATE cxx_std_17)
target_link_libraries(NormalRangeTest PRIVATE ${PROJECT_NAME}Core Qt5::Test)
add_test(NAME NormalRangeTest COMMAND NormalRangeTest)
set_tests_properties(NormalRangeTest PROPERTIES TIMEOUT 45)

# Match the application smoke test's platform/plugin setup on each host.
if(APPLE)
    set(_peak_test_platform "cocoa")
elseif(WIN32)
    set(_peak_test_platform "windows")
else()
    set(_peak_test_platform "offscreen")
endif()
set(_peak_test_environment "QT_QPA_PLATFORM=${_peak_test_platform}")
if(WIN32)
    list(APPEND _peak_test_environment
        "QT_PLUGIN_PATH=${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/plugins")
    set_property(TEST DeviceServerTest PeakFormulaTest PeakPageTest NormalRangeTest CalibrationConfigDlgTest PROPERTY ENVIRONMENT_MODIFICATION
        "PATH=path_list_prepend:${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/bin")
endif()
set_tests_properties(PeakFormulaTest PeakPageTest NormalRangeTest CalibrationConfigDlgTest PROPERTIES ENVIRONMENT "${_peak_test_environment}")

# UI regression: Designer-defined chart space and dynamic breakpoint rows.
add_executable(SegmentConfigDlgTest SegmentConfigDlgTest.cpp)
set_target_properties(SegmentConfigDlgTest PROPERTIES AUTOMOC ON)
target_compile_features(SegmentConfigDlgTest PRIVATE cxx_std_17)
target_link_libraries(SegmentConfigDlgTest PRIVATE ${PROJECT_NAME}Core Qt5::Test)
add_test(NAME SegmentConfigDlgTest COMMAND SegmentConfigDlgTest)
set_tests_properties(SegmentConfigDlgTest PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=${_peak_test_platform}"
    TIMEOUT 45)
if(WIN32)
    set_property(TEST SegmentConfigDlgTest PROPERTY ENVIRONMENT_MODIFICATION
        "PATH=path_list_prepend:${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/bin")
endif()

# QxOrm must create the definitive V4 SQLite structure, with no FK/trigger.
add_executable(SchemaV4Test SchemaV4Test.cpp)
set_target_properties(SchemaV4Test PROPERTIES AUTOMOC ON)
target_compile_features(SchemaV4Test PRIVATE cxx_std_17)
target_link_libraries(SchemaV4Test PRIVATE ${PROJECT_NAME}Core Qt5::Test)
add_test(NAME SchemaV4Test COMMAND SchemaV4Test)

find_package(Python3 QUIET COMPONENTS Interpreter)
if(Python3_Interpreter_FOUND)
    set(V4_REFERENCE_DB "${PROJECT_BINARY_DIR}/database_shared_v4_reference.db")
    add_custom_target(export-firmware-schema
        COMMAND ${CMAKE_COMMAND} -E rm -f "${V4_REFERENCE_DB}"
        COMMAND $<TARGET_FILE:SchemaV4Test> --create "${V4_REFERENCE_DB}"
        COMMAND "${Python3_EXECUTABLE}"
                "${PROJECT_SOURCE_DIR}/tools/export_schema_v4.py"
                "${V4_REFERENCE_DB}" "${PROJECT_SOURCE_DIR}/mcu/schema_v4.sql"
        DEPENDS SchemaV4Test
        WORKING_DIRECTORY "${PROJECT_BINARY_DIR}"
        COMMENT "Export QxOrm V4 SQLite schema for STM32H7"
        VERBATIM)
endif()
