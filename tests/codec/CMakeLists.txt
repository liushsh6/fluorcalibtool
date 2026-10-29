cmake_minimum_required(VERSION 3.16)
project(CalibrationWireParity LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(SOURCE_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../src")
set(FITTING_PROTO "${SOURCE_ROOT}/database/calibfit/proto/fitting.proto")
if(CALIB_USE_NANOPB)
  if(NOT NANOPB_ROOT OR NOT NANOPB_GENERATED)
    message(FATAL_ERROR "NANOPB_ROOT and NANOPB_GENERATED are required")
  endif()
  add_executable(CalibWireFingerprint
    WireFingerprint.cpp
    "${NANOPB_GENERATED}/fitting.pb.c"
    "${NANOPB_ROOT}/pb_common.c"
    "${NANOPB_ROOT}/pb_encode.c")
  target_include_directories(CalibWireFingerprint PRIVATE
    "${NANOPB_GENERATED}" "${NANOPB_ROOT}")
else()
  find_package(Protobuf REQUIRED)
  protobuf_generate_cpp(FITTING_SRCS FITTING_HDRS "${FITTING_PROTO}")
  add_executable(CalibWireFingerprint
    WireFingerprint.cpp ${FITTING_SRCS} ${FITTING_HDRS})
  target_link_libraries(CalibWireFingerprint PRIVATE protobuf::libprotobuf)
  target_include_directories(CalibWireFingerprint PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
endif()
target_include_directories(CalibWireFingerprint PRIVATE "${SOURCE_ROOT}")
