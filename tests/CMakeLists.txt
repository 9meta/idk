include("${PROJECT_SOURCE_DIR}/cmake/Warnings.cmake")
include("${PROJECT_SOURCE_DIR}/cmake/Sanitizers.cmake")

set(VNC_FIXTURE_DIR "${PROJECT_SOURCE_DIR}/fixtures")

function(vnc_add_test name source)
    add_executable(${name} ${source})
    target_link_libraries(${name} PRIVATE vnc::core)
    target_include_directories(${name} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
    vnc_set_cxx_standard(${name})
    vnc_set_warnings(${name})
    vnc_set_sanitizers(${name})
    add_test(NAME ${name} COMMAND ${name})
    set_tests_properties(${name} PROPERTIES LABELS "core")
endfunction()

vnc_add_test(vnc_reader_tests reader_tests.cpp)
vnc_add_test(vnc_pe_tests pe_tests.cpp)
vnc_add_test(vnc_pattern_tests pattern_tests.cpp)
vnc_add_test(vnc_offsets_tests offsets_tests.cpp)
vnc_add_test(vnc_sso_tests sso_tests.cpp)
vnc_add_test(vnc_cache_tests cache_tests.cpp)
vnc_add_test(vnc_fixture_file_tests fixture_file_tests.cpp)
target_compile_definitions(vnc_fixture_file_tests PRIVATE VNC_FIXTURE_DIR="${VNC_FIXTURE_DIR}")

add_executable(vnc_game_tests game_tests.cpp)
target_link_libraries(vnc_game_tests PRIVATE vnc::game)
target_include_directories(vnc_game_tests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}")
vnc_set_cxx_standard(vnc_game_tests)
vnc_set_warnings(vnc_game_tests)
vnc_set_sanitizers(vnc_game_tests)
add_test(NAME vnc_game_tests COMMAND vnc_game_tests)
set_tests_properties(vnc_game_tests PROPERTIES LABELS "core")

add_executable(vnc_proto_tests proto_tests.c)
set_target_properties(vnc_proto_tests PROPERTIES
    C_STANDARD 11
    C_STANDARD_REQUIRED YES
    C_EXTENSIONS NO)
target_link_libraries(vnc_proto_tests PRIVATE vnc::proto)
vnc_set_warnings(vnc_proto_tests)
add_test(NAME vnc_proto_tests COMMAND vnc_proto_tests)
set_tests_properties(vnc_proto_tests PROPERTIES LABELS "proto")
