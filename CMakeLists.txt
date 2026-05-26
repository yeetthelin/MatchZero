cmake_minimum_required(VERSION 3.20)

project(MatchZero LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(FetchContent)

add_library(matchzero_order_book src/order_book.cpp)
target_include_directories(matchzero_order_book PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_options(matchzero_order_book PRIVATE -Wall -Wextra -Wpedantic)

option(BUILD_TESTS "Build unit tests" ON)

if(BUILD_TESTS)
    FetchContent_Declare(
        googletest
        URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.zip
    )
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)

    enable_testing()

    add_executable(order_book_tests tests/order_book_test.cpp)
    target_link_libraries(order_book_tests PRIVATE matchzero_order_book GTest::gtest_main)
    target_include_directories(order_book_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/src)
    target_compile_options(order_book_tests PRIVATE -Wall -Wextra -Wpedantic)

    include(GoogleTest)
    gtest_discover_tests(order_book_tests)
endif()
