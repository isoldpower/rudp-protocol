add_library(rudp_io STATIC)

# Header files. Everything in 'include/' is a public API, 
# headers in 'src/' are implementation-specific and are PRIVATE.
target_include_directories(rudp_io 
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include"
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")

# Common files related to all platforms.
target_sources(rudp_io PRIVATE
    src/exceptions.cpp)

if (EMSCRIPTEN)
    # WebAssembly-specific linkage process.
    target_sources(rudp_io PRIVATE
        src/link/base/web_link.cpp
        src/link/webrtc_link.cpp
        src/link/webtransport_link.cpp
        src/poller/browser_poller.cpp)
else()
    # Native-shared implementation files.
    target_sources(rudp_io PRIVATE
        src/link/base/socket_link.cpp
        src/link/udp_link.cpp
        src/link/raw_ip_link.cpp
        src/sys/native_socket_types.cpp
        src/sys/socket_sys.cpp)

    if(WIN32)
        # Windows-specific linkage process.
        target_sources(rudp_io PRIVATE
            src/sys/windows/socket_sys_windows.cpp
            src/poller/wsapoll_poller.cpp)

        target_link_libraries(rudp_io PRIVATE ws2_32)
    elseif(APPLE OR CMAKE_SYSTEM_NAME MATCHES "BSD")
        # Apple and BSD-driven OS linkage process.
        target_sources(rudp_io PRIVATE
            src/sys/posix/socket_sys_posix.cpp
            src/sys/posix/socket_types.cpp
            src/poller/kqueue_poller.cpp)
    else()
        # Linux-specific linkage process.
        target_soruces(rudp_io PRIVATE
            src/sys/posix/socket_sys_posix.cpp
            src/poller/epoll_poller.cpp)
    endif()
endif()

target_link_libraries(rudp_io
    PUBLIC rudp_common
    PRIVATE cxx_setup)
