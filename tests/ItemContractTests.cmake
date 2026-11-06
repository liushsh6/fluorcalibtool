protobuf_generate_cpp(ITEM_LIMIT_TEST_PROTO_SRCS ITEM_LIMIT_TEST_PROTO_HDRS
    "${PROJECT_SOURCE_DIR}/src/database/calibfit/proto/item.proto"
    "${PROJECT_SOURCE_DIR}/src/database/calibfit/proto/package.proto"
    "${PROJECT_SOURCE_DIR}/src/database/calibfit/proto/fitting.proto")
add_executable(ItemLimitsTest "${PROJECT_SOURCE_DIR}/tests/ItemLimitsTest.cpp"
    ${ITEM_LIMIT_TEST_PROTO_SRCS} ${ITEM_LIMIT_TEST_PROTO_HDRS}
    "${PROJECT_SOURCE_DIR}/src/public/utils/base45/base45.c")
target_compile_features(ItemLimitsTest PRIVATE cxx_std_17)
target_include_directories(ItemLimitsTest PRIVATE "${PROJECT_SOURCE_DIR}/src"
    "${CMAKE_CURRENT_BINARY_DIR}" "${PROJECT_SOURCE_DIR}/src/public/utils/base45")
target_link_libraries(ItemLimitsTest PRIVATE protobuf::libprotobuf ZLIB::ZLIB)
add_test(NAME ItemLimitsTest COMMAND ItemLimitsTest)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
add_test(NAME ItemLimitsGeneratedTest COMMAND "${Python3_EXECUTABLE}"
    "${PROJECT_SOURCE_DIR}/tools/generate-item-limits.py" --check)
