add_library(vnc_core STATIC
    src/cache.cpp
    src/offsets.cpp
    src/patterns.cpp
    src/pe.cpp
    src/reader.cpp
    src/sso_string.cpp)
add_library(vnc::core ALIAS vnc_core)

set_target_properties(vnc_core PROPERTIES
    CXX_STANDARD 20
    CXX_STANDARD_REQUIRED YES
    CXX_EXTENSIONS NO)

target_include_directories(vnc_core PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_compile_definitions(vnc_core PUBLIC VNC_VERSION="${VNC_VERSION}")

if(WIN32)
    target_link_libraries(vnc_core PRIVATE bcrypt)
else()
    find_package(OpenSSL REQUIRED COMPONENTS Crypto)
    target_link_libraries(vnc_core PRIVATE OpenSSL::Crypto)
endif()

if(MSVC)
    target_compile_definitions(vnc_core PUBLIC
        UNICODE _UNICODE WIN32_LEAN_AND_MEAN NOMINMAX)
endif()

include("${PROJECT_SOURCE_DIR}/cmake/Warnings.cmake")
vnc_set_warnings(vnc_core)
vnc_set_sanitizers(vnc_core)
