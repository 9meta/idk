cmake_minimum_required(VERSION 3.24)

project(worship_hub
    VERSION 1.0.0
    DESCRIPTION "Worship Hub: portable PE core, driver backend and applications"
    LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE RelWithDebInfo CACHE STRING "Build type" FORCE)
endif()

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

option(VNC_BUILD_TESTS "Build the test suite" ON)
option(VNC_BUILD_APPS "Build CLI apps" ON)
option(VNC_BUILD_GUI "Build Windows GUI apps (inspector, overlay, launcher)" ON)
option(VNC_BUILD_DRIVER "Build the WDK driver when MSVC + WDK are available" OFF)
option(VNC_STRICT_WARNINGS "Enable the strict warning set" ON)
option(VNC_WERROR "Treat warnings as errors" OFF)

include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/Warnings.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/Sanitizers.cmake")

set(VNC_VERSION "${PROJECT_VERSION}")

if(WIN32 AND VNC_BUILD_GUI)
    include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/ImGui.cmake")
    vnc_add_imgui()
endif()

add_subdirectory(libs/vnc-proto)
add_subdirectory(libs/vnc-core)
add_subdirectory(libs/vnc-game)

if(VNC_BUILD_APPS)
    add_subdirectory(apps/dumper)
endif()

if(WIN32)
    add_subdirectory(libs/vnc-live)

    if(VNC_BUILD_GUI)
        add_subdirectory(apps/pe-inspector)
        add_subdirectory(apps/overlay-demo)
        add_subdirectory(apps/launcher)
    endif()
elseif(VNC_BUILD_GUI)
    message(STATUS "GUI apps skipped: they require Windows (driver, DComp, ImGui).")
endif()

if(VNC_BUILD_DRIVER)
    if(WIN32)
        add_subdirectory(driver)
    else()
        message(STATUS "VncDrv skipped: VNC_BUILD_DRIVER requires Windows + WDK.")
    endif()
endif()

if(VNC_BUILD_TESTS)
    enable_testing()
    include(CTest)
    add_subdirectory(tests)
endif()
