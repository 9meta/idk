add_library(vnc_game STATIC
    src/aim.cpp
    src/resolver.cpp
    src/rig.cpp
    src/snapshot.cpp
    src/trigger.cpp)
add_library(vnc::game ALIAS vnc_game)

target_link_libraries(vnc_game PUBLIC vnc::core)

set_target_properties(vnc_game PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED YES
    CXX_EXTENSIONS NO)

target_include_directories(vnc_game PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include")

include("${PROJECT_SOURCE_DIR}/cmake/Warnings.cmake")
vnc_set_warnings(vnc_game)
vnc_set_sanitizers(vnc_game)
