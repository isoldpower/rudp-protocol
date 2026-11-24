add_library(rudp_io STATIC 
    # Link implementations
    src/rudp/platform/io/udp_link.cpp

    # Exceptions implementation files
    src/rudp/platform/io/exceptions/socket_exceptions.cpp
    src/rudp/platform/io/exceptions/udp_exceptions.cpp)

target_include_directories(rudp_io 
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include"
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(rudp_io
    PUBLIC rudp_common
    PRIVATE cxx_setup)
