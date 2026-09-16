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

protobuf_generate_cpp(CALIB_TEST_PROTO_SRCS CALIB_TEST_PROTO_HDRS
    "${PROJECT_SOURCE_DIR}/src/database/calibfit/proto/fitting.proto"
)
add_executable(CalibModelRangeTest
    CalibModelRangeTest.cpp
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
