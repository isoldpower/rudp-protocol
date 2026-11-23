add_library(rudp_io STATIC src/rudp/platform/io/udp_link.cpp)

target_include_directories(rudp_io PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
target_link_libraries(rudp_io
    PUBLIC rudp_common
    PRIVATE cxx_setup)
