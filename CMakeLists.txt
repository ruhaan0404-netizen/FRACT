cmake_minimum_required(VERSION 3.16)
project(fract LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_compile_options(-Wall -Wextra -Wpedantic)

find_package(nlohmann_json CONFIG QUIET)
if(NOT nlohmann_json_FOUND)
    include(FetchContent)
    FetchContent_Declare(
        nlohmann_json
        URL https://github.com/nlohmann/json/releases/download/v3.11.3/json.tar.xz
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    )
    FetchContent_MakeAvailable(nlohmann_json)
endif()

find_package(GTest QUIET)
if(NOT GTest_FOUND)
    include(FetchContent)
    FetchContent_Declare(
        googletest
        URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.tar.gz
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    )
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)
endif()

add_library(fract_common STATIC
    src/common/utils.cpp
)
target_include_directories(fract_common PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)

add_library(fract_stats STATIC
    eval/stats/stats.cpp
)
target_include_directories(fract_stats PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/eval/stats)

add_executable(fract-exp
    eval/runner/main.cpp
    eval/runner/runner.cpp
    eval/runner/aa_analyzer.cpp
    eval/runner/adapters/aflpp_adapter.cpp
    eval/runner/adapters/libfuzzer_adapter.cpp
)
target_link_libraries(fract-exp PRIVATE
    fract_common
    fract_stats
    nlohmann_json::nlohmann_json
)

enable_testing()
add_executable(stats_test
    tests/stats_test.cpp
)
target_link_libraries(stats_test PRIVATE
    fract_stats
    GTest::gtest_main
)
include(GoogleTest)
gtest_discover_tests(stats_test)
