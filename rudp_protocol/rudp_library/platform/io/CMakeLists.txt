add_library(rudp_io STATIC)

# Header files. Everything in 'include/' is a public API, 
# headers in 'src/' are implementation-specific and are PRIVATE.
target_include_directories(rudp_io 
    PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include"
    PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/src")

# Common files related to all platforms.
target_sources(rudp_io PRIVATE
    src/exceptions.cpp
    src/link_poller.cpp
    src/registration_key.cpp
    src/poller/poller_types.cpp)

if (EMSCRIPTEN)
    # WebAssembly-specific linkage process.
    target_sources(rudp_io PRIVATE
        src/poller/browser/browser_poller.cpp
        src/link/browser_factories.cpp
        src/link/base/web_link.cpp
        src/link/webrtc_link.cpp
        src/link/webtransport_link.cpp)
else()
    # Native-shared implementation files.
    target_sources(rudp_io PRIVATE
        src/link/base/socket_link.cpp
        src/link/udp_link.cpp
        src/link/raw_ip_link.cpp
        src/link/native_factories.cpp
        src/sys/xplatform/native_socket_types.cpp
        src/sys/socket_sys.cpp)

    if(WIN32)
        # Windows-specific linkage process.
        target_sources(rudp_io PRIVATE
            src/sys/windows/socket_sys_windows.cpp
            src/poller/windows/wsapoll_poller.cpp)

        target_link_libraries(rudp_io PRIVATE ws2_32)
    elseif(APPLE OR CMAKE_SYSTEM_NAME MATCHES "BSD")
        # Apple and BSD-driven OS linkage process.
        target_sources(rudp_io PRIVATE
            src/sys/posix/socket_sys_posix.cpp
            src/sys/posix/socket_types.cpp
            src/poller/freebsd/kqueue_poller.cpp)

        # Exposes RFC 3542 IPv6 socket options (IPV6_RECVPKTINFO, IPV6_PKTINFO).
        if (APPLE)
            target_compile_definitions(rudp_io PRIVATE __APPLE_USE_RFC_3542)
        endif()
    else()
        # Linux-specific linkage process.
        target_sources(rudp_io PRIVATE
            src/sys/posix/socket_sys_posix.cpp
            src/sys/posix/socket_types.cpp
            src/poller/linux/epoll_poller.cpp)
    endif()
endif()

if (BUILD_TESTING)
    add_executable(rudp_io_tests
        tests/main_test.cpp)

    if (NOT EMSCRIPTEN)
        if (WIN32)
            target_sources(rudp_io_tests PRIVATE
                tests/windows_test.cpp)
        elseif (APPLE OR CMAKE_SYSTEM_NAME MATCHES "BSD")
            target_sources(rudp_io_tests PRIVATE
                tests/apple_test.cpp)
        else()
            target_sources(rudp_io_tests PRIVATE
                tests/linux_test.cpp)
        endif()
    endif()

    target_link_libraries(rudp_io_tests PRIVATE
        GTest::gtest_main
        rudp_io
        cxx_setup)

    include(GoogleTest)
    gtest_discover_tests(rudp_io_tests)
endif()

target_link_libraries(rudp_io
    PUBLIC rudp_common
    PRIVATE cxx_setup)
