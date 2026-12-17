include_guard(GLOBAL)

set(VNC_IMGUI_TAG "v1.91.5" CACHE STRING "Dear ImGui tag")

function(vnc_add_imgui)
    if(TARGET vnc_imgui)
        return()
    endif()

    include(FetchContent)
    FetchContent_Declare(imgui
        GIT_REPOSITORY https://github.com/ocornut/imgui.git
        GIT_TAG "${VNC_IMGUI_TAG}"
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(imgui)

    add_library(vnc_imgui STATIC
        "${imgui_SOURCE_DIR}/imgui.cpp"
        "${imgui_SOURCE_DIR}/imgui_draw.cpp"
        "${imgui_SOURCE_DIR}/imgui_tables.cpp"
        "${imgui_SOURCE_DIR}/imgui_widgets.cpp"
        "${imgui_SOURCE_DIR}/backends/imgui_impl_win32.cpp"
        "${imgui_SOURCE_DIR}/backends/imgui_impl_dx11.cpp")

    target_include_directories(vnc_imgui PUBLIC
        "${imgui_SOURCE_DIR}"
        "${imgui_SOURCE_DIR}/backends")
    target_compile_definitions(vnc_imgui PUBLIC
        WIN32_LEAN_AND_MEAN NOMINMAX _UNICODE UNICODE)
    target_link_libraries(vnc_imgui PUBLIC d3d11 dxgi)

    if(MSVC)
        target_compile_options(vnc_imgui PRIVATE /W3 /utf-8)
    endif()
endfunction()
