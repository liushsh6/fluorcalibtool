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
add_executable(CalibModelRangeTest
    CalibModelRangeTest.cpp
    "${PROJECT_SOURCE_DIR}/src/database/calibfit/codec/ModelSerialization.cpp"
    "${PROJECT_SOURCE_DIR}/src/database/calibfit/legacy/AlgUtil.cpp"
    "${PROJECT_SOURCE_DIR}/src/database/calibfit/legacy/Matrix.cpp"
    "${PROJECT_SOURCE_DIR}/src/database/calibfit/legacy/Scale.cpp"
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

# Independent regression suite: numeric edge cases and model/codec invariants.
add_executable(CalibModelRobustnessTest
    CalibModelRobustnessTest.cpp
    "${PROJECT_SOURCE_DIR}/src/database/calibfit/codec/ModelSerialization.cpp"
    "${PROJECT_SOURCE_DIR}/src/database/calibfit/legacy/AlgUtil.cpp"
    "${PROJECT_SOURCE_DIR}/src/database/calibfit/legacy/Matrix.cpp"
    "${PROJECT_SOURCE_DIR}/src/database/calibfit/legacy/Scale.cpp"
    ${CALIB_TEST_PROTO_SRCS} ${CALIB_TEST_PROTO_HDRS}
)
set_target_properties(CalibModelRobustnessTest PROPERTIES AUTOMOC ON)
target_compile_features(CalibModelRobustnessTest PRIVATE cxx_std_17)
target_link_libraries(CalibModelRobustnessTest PRIVATE Qt5::Core Qt5::Test protobuf::libprotobuf)
target_include_directories(CalibModelRobustnessTest PRIVATE
    "${PROJECT_SOURCE_DIR}/src" "${CMAKE_CURRENT_BINARY_DIR}")
if(MSVC)
    target_compile_options(CalibModelRobustnessTest PRIVATE /utf-8)
endif()
add_test(NAME CalibModelRobustnessTest COMMAND CalibModelRobustnessTest)

add_executable(CalibModelFitMatrixTest
    CalibModelFitMatrixTest.cpp
    "${PROJECT_SOURCE_DIR}/src/database/calibfit/codec/ModelSerialization.cpp"
    "${PROJECT_SOURCE_DIR}/src/database/calibfit/legacy/AlgUtil.cpp"
    "${PROJECT_SOURCE_DIR}/src/database/calibfit/legacy/Matrix.cpp"
    "${PROJECT_SOURCE_DIR}/src/database/calibfit/legacy/Scale.cpp"
    ${CALIB_TEST_PROTO_SRCS} ${CALIB_TEST_PROTO_HDRS}
)
set_target_properties(CalibModelFitMatrixTest PROPERTIES AUTOMOC ON)
target_compile_features(CalibModelFitMatrixTest PRIVATE cxx_std_17)
target_link_libraries(CalibModelFitMatrixTest PRIVATE Qt5::Core Qt5::Test protobuf::libprotobuf)
target_include_directories(CalibModelFitMatrixTest PRIVATE
    "${PROJECT_SOURCE_DIR}/src" "${CMAKE_CURRENT_BINARY_DIR}")
if(MSVC)
    target_compile_options(CalibModelFitMatrixTest PRIVATE /utf-8)
endif()
add_test(NAME CalibModelFitMatrixTest COMMAND CalibModelFitMatrixTest)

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
    set_property(TEST DeviceServerTest PeakFormulaTest PeakPageTest PROPERTY ENVIRONMENT_MODIFICATION
        "PATH=path_list_prepend:${VCPKG_INSTALLED_DIR}/${VCPKG_TARGET_TRIPLET}/bin")
endif()
set_tests_properties(PeakFormulaTest PeakPageTest PROPERTIES ENVIRONMENT "${_peak_test_environment}")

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
