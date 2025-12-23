cmake_minimum_required(VERSION 3.10)

# Add Google Test to the project
include(FetchContent)

FetchContent_Declare(
  googletest
  GIT_REPOSITORY https://github.com/google/googletest.git
  GIT_TAG release-1.12.1
)

FetchContent_MakeAvailable(googletest)

# Add test executable
add_executable(csvtui_tests
    test/csv_buffer_test.cpp
    test/csv_model_test.cpp
    test/csv_controller_test.cpp
    test/csv_view_test.cpp
    test/integration_test.cpp
)

# Link test executable with the main code and testing libraries
target_link_libraries(csvtui_tests
    PRIVATE
    gtest_main
    gmock
    csvtui
    ftxui::screen
    ftxui::dom
    ftxui::component
    pthread
)

# Enable testing
enable_testing()

# Add test to CTest
add_test(NAME csvtui_tests COMMAND csvtui_tests)