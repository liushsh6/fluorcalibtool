add_executable(ProjectDocumentUiTest "${PROJECT_SOURCE_DIR}/tests/ProjectDocumentUiTest.cpp")
set_target_properties(ProjectDocumentUiTest PROPERTIES AUTOMOC ON)
target_compile_features(ProjectDocumentUiTest PRIVATE cxx_std_17)
target_link_libraries(ProjectDocumentUiTest PRIVATE ${PROJECT_NAME}Core Qt5::Test)
add_test(NAME ProjectDocumentUiTest COMMAND ProjectDocumentUiTest)
set_tests_properties(ProjectDocumentUiTest PROPERTIES
    TIMEOUT 45 ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
