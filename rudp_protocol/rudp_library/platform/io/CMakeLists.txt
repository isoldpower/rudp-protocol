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
        tests/exceptions_test.cpp
        tests/link_contract_test.cpp
        tests/poller_contract_test.cpp
        tests/detail/registration_key_test.cpp
        tests/internal/poller_registrar_test.cpp)

    # White-box tests (tests/internal) reach into implementation headers.
    target_include_directories(rudp_io_tests PRIVATE
        "${CMAKE_CURRENT_SOURCE_DIR}/src")

    if (EMSCRIPTEN)
        target_sources(rudp_io_tests PRIVATE
            tests/web/link_poller_test.cpp
            tests/web/network_link_test.cpp)
    else()
        # Any non-browser backend: tests that only use the public API.
        target_sources(rudp_io_tests PRIVATE
            tests/native/link_poller_test.cpp
            tests/native/network_link_test.cpp)

        if (NOT WIN32)
            # POSIX-only (raw descriptors, fcntl, errno values).
            target_sources(rudp_io_tests PRIVATE
                tests/native/posix/link_poller_test.cpp
                tests/native/posix/network_link_test.cpp)
        else ()
            # Windows-only (Winsock handles, WSA error codes).
            target_sources(rudp_io_tests PRIVATE
                tests/native/windows/link_poller_test.cpp
                tests/native/windows/network_link_test.cpp)
        endif()
    endif()

    target_link_libraries(rudp_io_tests PRIVATE
        GTest::gtest_main
        GTest::gmock
        rudp_io
        cxx_setup)

    include(GoogleTest)
    gtest_discover_tests(rudp_io_tests)
endif()

target_link_libraries(rudp_io
    PUBLIC rudp_common
    PRIVATE cxx_setup)
