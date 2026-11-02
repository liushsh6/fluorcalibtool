cmake_minimum_required(VERSION 3.16)
project(CalibCrossPlatformCore LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
enable_testing()

set(CALIB_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../src")
add_executable(calib-portable-core CalibPortableCoreTest.cpp)
add_executable(calib-result-adversarial CalibResultAdversarialTest.cpp)
add_executable(calib-mmf-inverse MMFInversePortableTest.cpp)
add_executable(calib-inverse-extremes InverseExtremesTest.cpp)
add_executable(calib-inverse-input ModelInverseInvalidInputTest.cpp
    "${CALIB_ROOT}/database/calibfit/codec/NoWire.cpp")
add_executable(calib-pure-models
    PureModelRuntime.cpp
    "${CALIB_ROOT}/database/calibfit/codec/NoWire.cpp"
    "${CALIB_ROOT}/database/calibfit/legacy/AlgUtil.cpp"
    "${CALIB_ROOT}/database/calibfit/legacy/Matrix.cpp"
    "${CALIB_ROOT}/database/calibfit/legacy/Scale.cpp")
add_library(calib-model-headers OBJECT PureModelHeaders.cpp)

target_include_directories(calib-pure-models PRIVATE "${CALIB_ROOT}")
target_compile_definitions(calib-pure-models PRIVATE CALIBFIT_DIAG_POLY)
target_include_directories(calib-inverse-input PRIVATE "${CALIB_ROOT}")
target_include_directories(calib-model-headers PRIVATE "${CALIB_ROOT}")
foreach(target calib-portable-core calib-result-adversarial calib-mmf-inverse calib-inverse-extremes calib-inverse-input calib-pure-models calib-model-headers)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /utf-8)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra)
    endif()
endforeach()

# Debug is deliberate: the portable standalone runtime uses assert() as
# its test framework. NDEBUG would silently disable the regression checks.
if(CMAKE_BUILD_TYPE STREQUAL "Release" OR CMAKE_BUILD_TYPE STREQUAL "MinSizeRel")
    message(FATAL_ERROR "Compile portable regression with Debug / asserts enabled")
endif()

add_test(NAME PortableCoreNumerics COMMAND calib-portable-core)
add_test(NAME MalformedParametersAndFailureAtomicity COMMAND calib-result-adversarial)
add_test(NAME MMFInverseDirectionsAndBoundaries COMMAND calib-mmf-inverse)
add_test(NAME InverseFiniteWideDomain COMMAND calib-inverse-extremes)
add_test(NAME InverseRejectsNonfiniteInputs COMMAND calib-inverse-input)
add_test(NAME ThirteenModelsWithoutWireOrHeap COMMAND calib-pure-models)
