include(FetchContent)
if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()

find_package(GTest 1.17 QUIET CONFIG)
if(NOT TARGET GTest::gtest_main)
    set(gtest_force_shared_crt ON CACHE BOOL "Use the same MSVC runtime as Tournament Board" FORCE)
    set(BUILD_GMOCK OFF CACHE BOOL "Build GoogleTest without GoogleMock" FORCE)
    set(INSTALL_GTEST OFF CACHE BOOL "Do not install test dependencies" FORCE)
    FetchContent_Declare(googletest
        URL https://codeload.github.com/google/googletest/tar.gz/refs/tags/v1.17.0
        DOWNLOAD_NAME googletest-1.17.0.tar.gz
        URL_HASH SHA256=65fab701d9829d38cb77c14acdc431d2108bfdbf8979e40eb8ae567edf10b27c)
    FetchContent_MakeAvailable(googletest)
endif()

find_package(nlohmann_json 3.12 QUIET CONFIG)
if(NOT TARGET nlohmann_json::nlohmann_json)
    set(JSON_BuildTests OFF CACHE BOOL "Do not register dependency tests" FORCE)
    FetchContent_Declare(nlohmann_json
        URL https://codeload.github.com/nlohmann/json/tar.gz/refs/tags/v3.12.0
        DOWNLOAD_NAME nlohmann-json-3.12.0.tar.gz
        URL_HASH SHA256=4b92eb0c06d10683f7447ce9406cb97cd4b453be18d7279320f7b2f025c10187)
    FetchContent_MakeAvailable(nlohmann_json)
endif()

find_package(Python3 3.8 REQUIRED COMPONENTS Interpreter)
find_program(TOURNAMENT_NODE node)
set(frontend_source "")
if(TOURNAMENT_NODE)
    execute_process(COMMAND "${TOURNAMENT_NODE}" --version
        OUTPUT_VARIABLE node_version OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(node_version MATCHES "^v([0-9]+)" AND CMAKE_MATCH_1 GREATER_EQUAL 18)
        set(frontend_source cpp/frontend_cases.cpp)
    endif()
endif()

add_executable(tournament_tests
    cpp/domain_cases.cpp cpp/storage_cases.cpp cpp/http_cases.cpp cpp/test_support.cpp
    ${frontend_source})
target_include_directories(tournament_tests PRIVATE "${CMAKE_CURRENT_BINARY_DIR}/$<CONFIG>")
target_link_libraries(tournament_tests PRIVATE tournament_core GTest::gtest_main nlohmann_json::nlohmann_json)
tournament_warnings(tournament_tests)
add_dependencies(tournament_tests tournament_server)

file(GENERATE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/$<CONFIG>/test_paths.hpp" CONTENT
"#pragma once
namespace tests::paths {
inline constexpr const char* server = R\"paths($<TARGET_FILE:tournament_server>)paths\";
inline constexpr const char* python = R\"paths(${Python3_EXECUTABLE})paths\";
inline constexpr const char* node = R\"paths(${TOURNAMENT_NODE})paths\";
inline constexpr const char* httpDriver = R\"paths(${CMAKE_CURRENT_SOURCE_DIR}/http/driver.py)paths\";
inline constexpr const char* csvDriver = R\"paths(${CMAKE_CURRENT_SOURCE_DIR}/frontend/driver.cjs)paths\";
}
")

include(GoogleTest)
function(register_google_suite suite source)
    gtest_add_tests(TARGET tournament_tests SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/${source}"
        TEST_LIST cases)
    set_tests_properties(${cases} PROPERTIES LABELS "${suite}" TIMEOUT 40)
endfunction()

register_google_suite(domain cpp/domain_cases.cpp)
register_google_suite(storage cpp/storage_cases.cpp)
register_google_suite(http cpp/http_cases.cpp)
if(frontend_source)
    register_google_suite(frontend "${frontend_source}")
endif()
