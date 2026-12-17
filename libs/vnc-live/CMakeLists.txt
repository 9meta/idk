add_library(vnc_live STATIC src/driver.cpp)
add_library(vnc::live ALIAS vnc_live)

target_link_libraries(vnc_live PUBLIC vnc::core vnc::proto)

set_target_properties(vnc_live PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED YES
    CXX_EXTENSIONS NO)

target_include_directories(vnc_live PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include")

include("${PROJECT_SOURCE_DIR}/cmake/Warnings.cmake")
vnc_set_warnings(vnc_live)
vnc_set_sanitizers(vnc_live)
