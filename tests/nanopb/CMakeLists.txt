cmake_minimum_required(VERSION 3.16)
project(FluorNanopbCompile LANGUAGES C CXX)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
# This executable uses assert() as its test framework. In optimized
# Release-like CMake modes, -DNDEBUG would silently skip all checks.
if(CMAKE_BUILD_TYPE MATCHES "^(Release|RelWithDebInfo|MinSizeRel)$")
  message(FATAL_ERROR "MCU calibration regression must run with assertions enabled")
endif()
if(NOT DEFINED NANOPB_ROOT OR NOT DEFINED NANOPB_GENERATED)
  message(FATAL_ERROR "NANOPB_ROOT and NANOPB_GENERATED required")
endif()
set(SRCPATH "${CMAKE_CURRENT_SOURCE_DIR}/../../src")
add_executable(McuCalibModelTest
  McuCalibModelTest.cpp
  "${SRCPATH}/database/calibfit/codec/ModelSerialization.cpp"
  "${SRCPATH}/database/calibfit/legacy/AlgUtil.cpp"
  "${SRCPATH}/database/calibfit/legacy/Matrix.cpp"
  "${SRCPATH}/database/calibfit/legacy/Scale.cpp"
  "${NANOPB_GENERATED}/fitting.pb.c"
  "${NANOPB_ROOT}/pb_common.c"
  "${NANOPB_ROOT}/pb_decode.c"
  "${NANOPB_ROOT}/pb_encode.c")
target_include_directories(McuCalibModelTest PRIVATE
  "${SRCPATH}" "${NANOPB_ROOT}" "${NANOPB_GENERATED}")
if(CALIB_MCU_STRICT AND CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(McuCalibModelTest PRIVATE
    -O2 -fno-exceptions -fno-rtti -ffunction-sections -fdata-sections)
  target_link_options(McuCalibModelTest PRIVATE -Wl,--gc-sections)
endif()
enable_testing()
add_test(NAME McuCalibModelTest COMMAND McuCalibModelTest)
