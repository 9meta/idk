add_executable(vnc_overlay_demo WIN32 main.cpp)
target_link_libraries(vnc_overlay_demo PRIVATE vnc_imgui d3d11 dxgi dcomp)

target_compile_definitions(vnc_overlay_demo PRIVATE UNICODE _UNICODE)

include("${PROJECT_SOURCE_DIR}/cmake/Warnings.cmake")
vnc_set_cxx_standard(vnc_overlay_demo)
vnc_set_warnings(vnc_overlay_demo)
vnc_set_sanitizers(vnc_overlay_demo)
