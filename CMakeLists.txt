cmake_minimum_required(VERSION 3.20)
project(TournamentBoard LANGUAGES CXX)

add_executable(tournament_server src/main.cpp src/http.cpp src/tournament.cpp)
target_compile_features(tournament_server PRIVATE cxx_std_17)
set_target_properties(tournament_server PROPERTIES CXX_EXTENSIONS OFF)
if(MSVC)
    target_compile_options(tournament_server PRIVATE /W4 /utf-8)
else()
    target_compile_options(tournament_server PRIVATE -Wall -Wextra -Wpedantic)
endif()
if(WIN32)
    target_link_libraries(tournament_server PRIVATE ws2_32)
endif()

add_custom_target(copy_web ALL
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        "${CMAKE_CURRENT_SOURCE_DIR}/web" "$<TARGET_FILE_DIR:tournament_server>/web"
    VERBATIM)
add_dependencies(tournament_server copy_web)
