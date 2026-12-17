add_library(vnc_proto INTERFACE)
add_library(vnc::proto ALIAS vnc_proto)

target_include_directories(vnc_proto INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}/include")

target_compile_features(vnc_proto INTERFACE cxx_std_20)
