add_executable(vnc_pe_inspector WIN32 main.cpp inspector.cpp)
target_link_libraries(vnc_pe_inspector PRIVATE vnc::live vnc_imgui d3d11 dxgi user32 gdi32 comdlg32 shell32)

target_compile_definitions(vnc_pe_inspector PRIVATE UNICODE _UNICODE)

include("${PROJECT_SOURCE_DIR}/cmake/Warnings.cmake")
vnc_set_cxx_standard(vnc_pe_inspector)
vnc_set_warnings(vnc_pe_inspector)
vnc_set_sanitizers(vnc_pe_inspector)
