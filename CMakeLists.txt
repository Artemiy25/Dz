cmake_minimum_required(VERSION 3.16)
project(SosRescue VERSION 2.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(ENABLE_COVERAGE "Build with gcov instrumentation" OFF)
option(BUILD_TESTING "Build unit tests" ON)

if(ENABLE_COVERAGE)
    add_compile_options(--coverage -O0 -g)
    add_link_options(--coverage)
endif()

add_executable(sos_rescue sos.cpp)
target_compile_options(sos_rescue PRIVATE -Wall -Wextra -Wpedantic)

if(BUILD_TESTING)
    enable_testing()
    include(FetchContent)
    FetchContent_Declare(
        googletest
        GIT_REPOSITORY https://github.com/google/googletest.git
        GIT_TAG        v1.14.0
        GIT_SHALLOW    TRUE
    )
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)

    add_executable(sos_tests tests/tests.cpp)
    target_link_libraries(sos_tests PRIVATE GTest::gtest_main)
    target_compile_definitions(sos_tests PRIVATE
        TEST_DATA_DIR="${CMAKE_CURRENT_SOURCE_DIR}/data")

    include(GoogleTest)
    gtest_discover_tests(sos_tests)
endif()
