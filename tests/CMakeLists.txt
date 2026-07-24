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
