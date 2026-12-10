add_executable(tournament_tests cpp/main.cpp cpp/domain_cases.cpp cpp/storage_cases.cpp)
target_link_libraries(tournament_tests PRIVATE tournament_core)
tournament_warnings(tournament_tests)

function(register_case suite name)
    add_test(NAME "${suite}.${name}" COMMAND tournament_tests "${name}")
    set_tests_properties("${suite}.${name}" PROPERTIES LABELS "${suite}" TIMEOUT 20)
endfunction()

register_case(domain admission_and_replacement)
register_case(domain knockout_brackets_and_byes)
register_case(domain correction_requires_current_confirmation)
register_case(domain league_pairs_and_standings)
register_case(domain groups_reseed_playoffs)
register_case(domain series_and_forfeits)
register_case(domain schedule_validation)
register_case(storage rollback)
register_case(storage restart_and_read_only)
register_case(storage import_text_once)

find_package(Python3 3.8 REQUIRED COMPONENTS Interpreter)
foreach(scenario IN ITEMS test_organizer_workflow test_conflicting_schedule test_spectator_routes test_migration_from_v2)
    add_test(NAME "http.${scenario}"
        COMMAND ${CMAKE_COMMAND} -E env "TOURNAMENT_SERVER=$<TARGET_FILE:tournament_server>"
            ${Python3_EXECUTABLE} -B -m unittest -v "test_http.HttpCases.${scenario}")
    set_tests_properties("http.${scenario}" PROPERTIES
        LABELS http TIMEOUT 30 WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/http")
endforeach()

find_program(TOURNAMENT_NODE node)
if(TOURNAMENT_NODE)
    execute_process(COMMAND "${TOURNAMENT_NODE}" --version
        OUTPUT_VARIABLE node_version OUTPUT_STRIP_TRAILING_WHITESPACE)
    if(node_version MATCHES "^v([0-9]+)" AND CMAKE_MATCH_1 GREATER_EQUAL 18)
        add_test(NAME frontend.csv_export COMMAND "${TOURNAMENT_NODE}" --test
            "${CMAKE_CURRENT_SOURCE_DIR}/frontend/export.test.cjs")
        set_tests_properties(frontend.csv_export PROPERTIES LABELS frontend TIMEOUT 20)
    endif()
endif()
