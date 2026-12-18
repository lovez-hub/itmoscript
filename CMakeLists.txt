cmake_minimum_required(VERSION 3.20)
project(itmoscript LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(${PROJECT_NAME} bin/main.cpp lib/interpreter.cpp)
target_include_directories(${PROJECT_NAME} PRIVATE . lib)

option(BUILD_TESTING "Build unit tests" OFF)
if(BUILD_TESTING)
    enable_testing()
    find_package(GTest CONFIG REQUIRED)
    add_executable(unit_tests
        lib/interpreter.cpp
        tests/list_test.cpp
        tests/operators_test.cpp
        tests/regression_test.cpp
        tests/scope_test.cpp
        tests/stdlib_test.cpp
        tests/string_test.cpp
    )
    target_include_directories(unit_tests PRIVATE . lib)
    target_link_libraries(unit_tests PRIVATE GTest::gtest_main)
    add_test(NAME unit_tests COMMAND unit_tests)
    add_test(NAME script_input COMMAND ${CMAKE_COMMAND}
        -DRUNNER=$<TARGET_FILE:itmoscript>
        -P ${CMAKE_CURRENT_SOURCE_DIR}/tests/read.cmake)
endif()
