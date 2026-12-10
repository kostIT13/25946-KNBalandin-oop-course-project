cmake_minimum_required(VERSION 3.20)
project(TournamentBoard LANGUAGES CXX)

add_library(tournament_core STATIC
    src/domain/entries.cpp src/domain/bracket.cpp src/domain/group_stage.cpp
    src/domain/results.cpp src/domain/series.cpp src/domain/schedule.cpp src/domain/standings.cpp
    src/storage/store.cpp src/storage/legacy.cpp src/storage/schema.cpp)
target_include_directories(tournament_core PUBLIC src/domain src/storage)
target_compile_features(tournament_core PUBLIC cxx_std_17)

add_executable(tournament_server
    src/main.cpp
    src/app/application.cpp src/app/actions.cpp src/app/json.cpp src/app/conflicts.cpp
    src/server/http.cpp)
target_include_directories(tournament_server PRIVATE src/app src/server)
find_package(Threads REQUIRED)
target_link_libraries(tournament_server PRIVATE tournament_core Threads::Threads)

function(tournament_warnings target)
    set_target_properties(${target} PROPERTIES CXX_EXTENSIONS OFF)
    if(MSVC)
        target_compile_options(${target} PRIVATE /W4 /utf-8)
    else()
        target_compile_options(${target} PRIVATE -Wall -Wextra -Wpedantic)
    endif()
endfunction()
tournament_warnings(tournament_core)
tournament_warnings(tournament_server)

if(WIN32)
    target_link_libraries(tournament_server PRIVATE ws2_32)
endif()
if(MINGW)
    target_link_options(tournament_server PRIVATE -municode)
endif()
if(MSVC)
    target_compile_definitions(tournament_core PRIVATE USE_WINSQLITE)
    target_link_libraries(tournament_core PRIVATE winsqlite3)
else()
    find_package(SQLite3 REQUIRED)
    target_link_libraries(tournament_core PRIVATE SQLite::SQLite3)
endif()

add_custom_target(copy_web ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/web" "$<TARGET_FILE_DIR:tournament_server>/web"
    VERBATIM)
add_dependencies(tournament_server copy_web)

option(BUILD_TESTING "Build the tournament test suite" OFF)
include(CTest)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
