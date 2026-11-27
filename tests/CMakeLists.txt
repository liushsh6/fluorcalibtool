include("${PROJECT_SOURCE_DIR}/src/database/calibfit/sources.cmake")
find_package(Python3 REQUIRED COMPONENTS Interpreter)
if(MSVC)
    add_compile_options(/utf-8)
endif()

function(add_core_test name)
    add_executable(${name} ${ARGN})
    set_target_properties(${name} PROPERTIES AUTOMOC ON)
    target_compile_features(${name} PRIVATE cxx_std_17)
    target_link_libraries(${name} PRIVATE ${PROJECT_NAME}Core Qt5::Test)
    add_test(NAME ${name} COMMAND ${name})
endfunction()

add_executable(LoggerTest LoggerTest.cpp "${PROJECT_SOURCE_DIR}/src/public/utils/Logger.cpp")
target_link_libraries(LoggerTest PRIVATE Qt5::Core)
target_include_directories(LoggerTest PRIVATE "${PROJECT_SOURCE_DIR}/src")
add_test(NAME LoggerUserDirectoryTest COMMAND LoggerTest)
add_test(NAME LoggerOpenFailureTest COMMAND LoggerTest --blocked)

add_executable(AppPathsTest AppPathsTest.cpp "${PROJECT_SOURCE_DIR}/src/public/settings/AppPaths.cpp")
set_target_properties(AppPathsTest PROPERTIES AUTOMOC ON)
target_link_libraries(AppPathsTest PRIVATE Qt5::Core Qt5::Test)
target_include_directories(AppPathsTest PRIVATE "${PROJECT_SOURCE_DIR}/src" "${PROJECT_SOURCE_DIR}/src/public")
add_test(NAME AppPathsTest COMMAND AppPathsTest)

protobuf_generate_cpp(DEVICE_TEST_PROTO_SRCS DEVICE_TEST_PROTO_HDRS
    "${PROJECT_SOURCE_DIR}/src/database/calibfit/proto/signal.proto")
add_executable(DeviceServerTest DeviceServerTest.cpp
    "${PROJECT_SOURCE_DIR}/src/public/network/DeviceServer.cpp"
    "${PROJECT_SOURCE_DIR}/src/public/network/CmdFrame.cpp"
    ${DEVICE_TEST_PROTO_SRCS} ${DEVICE_TEST_PROTO_HDRS})
set_target_properties(DeviceServerTest PROPERTIES AUTOMOC ON)
target_compile_features(DeviceServerTest PRIVATE cxx_std_17)
target_link_libraries(DeviceServerTest PRIVATE Qt5::Core Qt5::Network Qt5::Test protobuf::libprotobuf)
target_include_directories(DeviceServerTest PRIVATE "${PROJECT_SOURCE_DIR}/src"
    "${PROJECT_SOURCE_DIR}/src/public" "${CMAKE_CURRENT_BINARY_DIR}")
add_test(NAME DeviceServerTest COMMAND DeviceServerTest)
set_tests_properties(DeviceServerTest PROPERTIES TIMEOUT 45)

protobuf_generate_cpp(CALIB_TEST_PROTO_SRCS CALIB_TEST_PROTO_HDRS
    "${PROJECT_SOURCE_DIR}/src/database/calibfit/proto/fitting.proto")
add_library(CalibProtoObjects OBJECT ${CALIB_TEST_PROTO_SRCS} ${CALIB_TEST_PROTO_HDRS})
target_compile_features(CalibProtoObjects PRIVATE cxx_std_17)
target_link_libraries(CalibProtoObjects PRIVATE protobuf::libprotobuf)
target_include_directories(CalibProtoObjects PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")

add_executable(CalibCpp11Check portable/CalibCpp11Check.cpp ${CALIBFIT_SOURCES}
    $<TARGET_OBJECTS:CalibProtoObjects>)
set_target_properties(CalibCpp11Check PROPERTIES CXX_STANDARD 11 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_link_libraries(CalibCpp11Check PRIVATE protobuf::libprotobuf)
target_include_directories(CalibCpp11Check PRIVATE "${PROJECT_SOURCE_DIR}/src")
target_include_directories(CalibCpp11Check SYSTEM PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
if(NOT MSVC)
    target_compile_options(CalibCpp11Check PRIVATE -pedantic-errors)
endif()
add_test(NAME CalibCpp11Check COMMAND CalibCpp11Check)

add_executable(CalibModelTextTest CalibModelTextTest.cpp
    "${PROJECT_SOURCE_DIR}/src/database/calibfit/iface/ModelText.cpp")
target_compile_features(CalibModelTextTest PRIVATE cxx_std_11)
target_include_directories(CalibModelTextTest PRIVATE "${PROJECT_SOURCE_DIR}/src")
add_test(NAME CalibModelTextTest COMMAND CalibModelTextTest)

add_executable(CalibPortableTest portable/CalibPortableTest.cpp ${CALIBFIT_PORTABLE_SOURCES})
set_target_properties(CalibPortableTest PROPERTIES CXX_STANDARD 11 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_include_directories(CalibPortableTest PRIVATE "${PROJECT_SOURCE_DIR}/src")
if(NOT MSVC)
    target_compile_options(CalibPortableTest PRIVATE -pedantic-errors -fno-exceptions -fno-rtti)
endif()
add_test(NAME CalibPortableTest COMMAND CalibPortableTest)

add_executable(PeakAlgorithmsTest portable/PeakAlgorithmsTest.cpp)
set_target_properties(PeakAlgorithmsTest PROPERTIES CXX_STANDARD 11 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_include_directories(PeakAlgorithmsTest PRIVATE "${PROJECT_SOURCE_DIR}/src")
add_test(NAME PeakAlgorithmsTest COMMAND PeakAlgorithmsTest)

add_executable(VendorFloatTest portable/VendorFloatTest.cpp)
set_target_properties(VendorFloatTest PROPERTIES CXX_STANDARD 11 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
target_include_directories(VendorFloatTest PRIVATE "${PROJECT_SOURCE_DIR}/src")
add_test(NAME VendorFloatTest COMMAND VendorFloatTest)

foreach(contract ModelDomainContractTest NonlinearDiagnosticsTest CalibrationContractTest
                 NonlinearAccuracyTest FourParameterRegressionTest Exp5PRegressionTest
                 ELISASigmoidRegressionTest ELISAHillRegressionTest
                 ELISA4CompatibilityTest ELISAPolynomialRegressionTest
                 ConcentrationResolutionRegressionTest Richards5PRegressionTest)
    add_executable(${contract} portable/${contract}.cpp ${CALIBFIT_PORTABLE_SOURCES})
    set_target_properties(${contract} PROPERTIES CXX_STANDARD 11 CXX_STANDARD_REQUIRED ON CXX_EXTENSIONS OFF)
    target_include_directories(${contract} PRIVATE "${PROJECT_SOURCE_DIR}/src")
    if(NOT MSVC)
        target_compile_options(${contract} PRIVATE -pedantic-errors -fno-exceptions -fno-rtti)
    endif()
    add_test(NAME ${contract} COMMAND ${contract})
endforeach()

add_executable(CalibModelRangeTest CalibModelRangeTest.cpp)
set_target_properties(CalibModelRangeTest PROPERTIES AUTOMOC ON)
target_link_libraries(CalibModelRangeTest PRIVATE ItemData Qt5::Test)
add_test(NAME CalibModelRangeTest COMMAND CalibModelRangeTest)

add_executable(HelpSupportTest HelpSupportTest.cpp
    "${PROJECT_SOURCE_DIR}/src/public/utils/HelpSupport.cpp")
set_target_properties(HelpSupportTest PROPERTIES AUTOMOC ON)
target_compile_features(HelpSupportTest PRIVATE cxx_std_17)
target_include_directories(HelpSupportTest PRIVATE "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(HelpSupportTest PRIVATE Qt5::Core Qt5::Test ZLIB::ZLIB)
add_test(NAME HelpSupportTest COMMAND HelpSupportTest)

add_core_test(PeakFormulaTest PeakFormulaTest.cpp)
add_core_test(RawDataChartViewTest RawDataChartViewTest.cpp)
add_core_test(StripRangeWgtTest StripRangeWgtTest.cpp)
add_core_test(MeasurementWorkflowTest MeasurementWorkflowTest.cpp)
set_tests_properties(MeasurementWorkflowTest PROPERTIES TIMEOUT 90)
add_core_test(ItemInfoHtmlRendererTest ItemInfoHtmlRendererTest.cpp)
# Keep the former dialog's regression tests as a comparison baseline.
# The production application only uses the inline calibration workspace.
add_core_test(SegmentConfigDlgTest SegmentConfigDlgTest.cpp
    "${PROJECT_SOURCE_DIR}/src/widgets/dialog/SegmentConfigDlg.cpp"
    "${PROJECT_SOURCE_DIR}/src/widgets/dialog/SegmentConfigDlg.h"
    "${PROJECT_SOURCE_DIR}/src/widgets/dialog/SegmentConfigDlg.ui")
set_target_properties(SegmentConfigDlgTest PROPERTIES AUTOUIC ON)
add_core_test(CurveChartViewTest CurveChartViewTest.cpp)
add_core_test(QrCodeSrvTest QrCodeSrvTest.cpp)
foreach(test ItemRepositoryTest ItemEditSessionTest PoRelationsTest)
    add_executable(${test} ${test}.cpp)
    set_target_properties(${test} PROPERTIES AUTOMOC ON)
    target_link_libraries(${test} PRIVATE ItemData Qt5::Test)
    add_test(NAME ${test} COMMAND ${test})
endforeach()
add_executable(SchemaV2Test SchemaV2Test.cpp)
target_link_libraries(SchemaV2Test PRIVATE ItemData)
add_test(NAME SchemaV2Test COMMAND SchemaV2Test)
add_test(NAME SchemaExportTest COMMAND "${Python3_EXECUTABLE}"
    "${PROJECT_SOURCE_DIR}/tests/SchemaExportTest.py" $<TARGET_FILE:SchemaV2Test>
    "${PROJECT_SOURCE_DIR}/tools/export-schema.py"
    "${PROJECT_SOURCE_DIR}/mcu/schema_v2.sql")
set(V2_REFERENCE_DB "${PROJECT_BINARY_DIR}/database_v2_reference.db")
add_custom_target(export-firmware-schema
    COMMAND ${CMAKE_COMMAND} -E rm -f "${V2_REFERENCE_DB}"
    COMMAND $<TARGET_FILE:SchemaV2Test> --create "${V2_REFERENCE_DB}"
    COMMAND "${Python3_EXECUTABLE}" "${PROJECT_SOURCE_DIR}/tools/export-schema.py"
            "${V2_REFERENCE_DB}" "${PROJECT_SOURCE_DIR}/mcu/schema_v2.sql"
    DEPENDS SchemaV2Test VERBATIM)

foreach(fragment ItemPoTests ItemContractTests ItemPackageTests
                 CalibrationDocumentUiTests ProjectDocumentUiTests MeasDocumentUiTests)
    include("${fragment}.cmake")
endforeach()

add_executable(TranslationTest TranslationTest.cpp)
target_link_libraries(TranslationTest PRIVATE ${PROJECT_NAME}Core Qt5::Widgets)
add_test(NAME TranslationChineseTest COMMAND TranslationTest)
add_test(NAME TranslationEnglishTest COMMAND TranslationTest --english)

# vcpkg's macOS Qt build provides Cocoa, not the offscreen QPA plugin.
# UI tests use Qt non-native dialogs for reliable unattended automation.
if(APPLE)
    set(_test_platform cocoa)
elseif(WIN32)
    set(_test_platform windows)
else()
    set(_test_platform offscreen)
endif()
get_property(_tests DIRECTORY PROPERTY TESTS)
foreach(test IN LISTS _tests)
    set_property(TEST ${test} PROPERTY ENVIRONMENT "QT_QPA_PLATFORM=${_test_platform}")
    if(WIN32)
        set_property(TEST ${test} APPEND PROPERTY ENVIRONMENT
            "QT_PLUGIN_PATH=${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/plugins")
        set_property(TEST ${test} PROPERTY ENVIRONMENT_MODIFICATION
            "PATH=path_list_prepend:${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/bin")
    endif()
endforeach()

