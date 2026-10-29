cmake_minimum_required(VERSION 3.16)
project(CalibNumericalDifferential LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(NOT DEFINED CALIB_SRC_ROOT)
  message(FATAL_ERROR "CALIB_SRC_ROOT must point to the source tree's src directory")
endif()
find_package(Protobuf REQUIRED)
protobuf_generate_cpp(MODEL_PROTO_SRCS MODEL_PROTO_HDRS
  "${CALIB_SRC_ROOT}/database/calibfit/proto/fitting.proto")
add_executable(CalibFingerprint
  "${CMAKE_CURRENT_SOURCE_DIR}/CalibFingerprint.cpp"
  "${CALIB_SRC_ROOT}/database/calibfit/legacy/AlgUtil.cpp"
  "${CALIB_SRC_ROOT}/database/calibfit/legacy/Matrix.cpp"
  "${CALIB_SRC_ROOT}/database/calibfit/legacy/Scale.cpp"
  ${MODEL_PROTO_SRCS} ${MODEL_PROTO_HDRS})
if(EXISTS "${CALIB_SRC_ROOT}/database/calibfit/codec/ModelSerialization.cpp")
  target_sources(CalibFingerprint PRIVATE
    "${CALIB_SRC_ROOT}/database/calibfit/codec/ModelSerialization.cpp")
endif()
target_include_directories(CalibFingerprint PRIVATE
  "${CALIB_SRC_ROOT}" "${CMAKE_CURRENT_BINARY_DIR}" ${Protobuf_INCLUDE_DIRS})
target_link_libraries(CalibFingerprint PRIVATE protobuf::libprotobuf)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(CalibFingerprint PRIVATE -ffp-contract=off)
endif()
