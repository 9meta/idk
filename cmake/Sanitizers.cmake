include_guard(GLOBAL)

option(VNC_SANITIZE "Enable ASan + UBSan on non-MSVC builds" OFF)

function(vnc_set_sanitizers target)
    if(NOT VNC_SANITIZE)
        return()
    endif()
    if(MSVC)
        target_compile_options(${target} PRIVATE /fsanitize=address)
    else()
        target_compile_options(${target} PRIVATE
            -fsanitize=address,undefined
            -fno-omit-frame-pointer
            -fno-sanitize-recover=undefined)
        target_link_options(${target} PRIVATE -fsanitize=address,undefined)
    endif()
endfunction()
