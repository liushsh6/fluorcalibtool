cmake_minimum_required(VERSION 3.16)
project(FluorCalibrationRegression LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
include(CTest)
find_package(Qt5 5.15 REQUIRED COMPONENTS Core Test)
find_package(Protobuf REQUIRED)
set(SOURCE_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../src")
protobuf_generate_cpp(CALIB_PROTO_SRCS CALIB_PROTO_HDRS
  "${SOURCE_ROOT}/database/calibfit/proto/fitting.proto")
add_library(CalibLegacy STATIC
  "${SOURCE_ROOT}/database/calibfit/legacy/AlgUtil.cpp"
  "${SOURCE_ROOT}/database/calibfit/legacy/Matrix.cpp"
  "${SOURCE_ROOT}/database/calibfit/legacy/Scale.cpp")
target_include_directories(CalibLegacy PUBLIC "${SOURCE_ROOT}")
target_compile_features(CalibLegacy PUBLIC cxx_std_17)
foreach(test_target CalibModelRangeTest CalibModelRobustnessTest CalibModelFitMatrixTest)
  add_executable(${test_target}
    "${CMAKE_CURRENT_SOURCE_DIR}/../${test_target}.cpp"
    "${SOURCE_ROOT}/database/calibfit/codec/ModelSerialization.cpp"
    ${CALIB_PROTO_SRCS} ${CALIB_PROTO_HDRS})
  target_link_libraries(${test_target} PRIVATE
    CalibLegacy Qt5::Core Qt5::Test ${Protobuf_LIBRARIES})
  target_include_directories(${test_target} PRIVATE
    "${SOURCE_ROOT}" "${CMAKE_CURRENT_BINARY_DIR}"
    ${Protobuf_INCLUDE_DIRS})
  add_test(NAME ${test_target} COMMAND ${test_target})
endforeach()
