add_executable(worship_launcher WIN32
    main.cpp
    app.cpp
    config.cpp
    licensing.cpp
    platform.cpp
    settings.cpp)

target_link_libraries(worship_launcher PRIVATE winhttp ole32 shell32 user32 gdi32 msimg32)

target_compile_definitions(worship_launcher PRIVATE UNICODE _UNICODE)

include("${PROJECT_SOURCE_DIR}/cmake/Warnings.cmake")
vnc_set_cxx_standard(worship_launcher)
vnc_set_warnings(worship_launcher)
