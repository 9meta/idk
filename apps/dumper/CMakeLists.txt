add_executable(vnc_dump main.cpp)
target_link_libraries(vnc_dump PRIVATE vnc::core)

if(WIN32)
    target_link_libraries(vnc_dump PRIVATE vnc::live)
    target_compile_definitions(vnc_dump PRIVATE VNC_HAVE_LIVE=1)
endif()

include("${PROJECT_SOURCE_DIR}/cmake/Warnings.cmake")
vnc_set_cxx_standard(vnc_dump)
vnc_set_warnings(vnc_dump)
vnc_set_sanitizers(vnc_dump)
