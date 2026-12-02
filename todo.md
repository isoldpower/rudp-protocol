# P0 — Bugs, leaks, UB

  - [x] src/sys/socket_sys.hpp:65 and src/sys/posix/socket_types.hpp:40: PacketInterpreter and SocketWorker have no virtual
     destructor, yet both are deleted through a base unique_ptr. That's UB (clang -Wdelete-abstract-non-virtual-dtor).
  - [x] src/sys/posix/socket_sys_posix.cpp:198: close_if_open() doesn't reset the handle. Calling it and then running the
     destructor closes twice, and the second close may hit an fd the OS has already reused.
  - [x] socket_sys_posix.cpp:66-88: the fd leaks if build_interpreter or make_unique throws during member init. Only the
     nonblock-failure path closes it.
  - [x] src/poller/kqueue_poller.cpp:72-83: the kqueue fd leaks if add_wake_trigger() throws, because the destructor never
     runs.
  5. Poller lifetime gap: the registrar holds NetworkwLink&. If a link is destroyed without remove_from_bus, that
     reference dangles. Then the fd gets reused, so you get either a false ALREADY_REGISTERED or callbacks into a dead
     link (use-after-free).
  6. kqueue_poller.cpp:145-148: delete_error is captured but never used. errno is read after erase(), which may have
     overwritten it. EBADF after a closed fd isn't tolerated.
  7. Error codes are wrong: udp_link.cpp:43,67 puts SocketErrorCode into std::system_category, so .message() reports
     unrelated errno text (9 becomes EBADF, 10 becomes ECHILD). The real errno is lost in the sys layer.
  8. udp_link.cpp:26: a non-IP destination returns a failure status but error code 0, which means "success".
  9. udp_link.cpp:17 and socket_sys_posix.cpp:130: the stored local endpoint is the requested one, not the one actually
     bound (no getsockname). Client links therefore report port 0, and receiver is wrong for wildcard binds.
  10. socket_sys_posix.cpp:149: result > 0 treats a valid 0-byte datagram as a failure and then reads a stale errno.
  11. socket_sys_posix.cpp:171-185: receive doesn't handle EINTR and doesn't check MSG_TRUNC. A datagram over 2048 B is
      silently truncated and returned as valid.
  12. native_socket_types.cpp:111-149: in the raw interpreter, bytes_received - header_size underflows on short packets.
      IHL isn't validated, and buffer[0] is read even when 0 bytes arrived. The result is an exception escaping the
      receive path.
  13. native_socket_types.cpp:48-71: to_ip_endpoint treats every family that isn't AF_INET as IPv6 without checking.
      IPv6 scope_id/flowinfo are dropped, so link-local addresses don't work.
  14. The send path throws: length_error for more than 8 envelopes, and SocketException from check_valid_address. The
      API reports errors through SendResult, so these exceptions escape send_message.
  15. src/link/raw_ip_link.cpp:11: the definition takes a NetworkEndpoint but the declaration takes an IPEndpoint. That
      creates a separate overload, so the declared function is undefined and make_raw_link fails to link. RawIPLink is
      also abstract and final (clang warns).
  16. CMakeLists.txt:45: target_soruces is a typo, so CMake configure fails on Linux. The Linux branch is also missing
      posix/socket_types.cpp. The epoll, wsapoll, browser and Windows sys files are empty, which leaves symbols
      undefined. Each platform needs either a stub or an explicit "unsupported" error.
  17. socket_sys_posix.cpp:106-113: worker is null for an unknown SocketKind, which leads to a null dereference.
  18. kqueue add_to_bus doesn't reject links whose handle is invalid_handle (the default native_handle()).
  19. kqueue wait() doesn't validate negative timeouts, so they end up as an EINVAL exception.
  20. Sockets are opened without close-on-exec, so their fds leak into child processes.
  21. __make_* names use a double underscore, which is reserved for the implementation.

  # P1 — Error handling

  - Unify the exception hierarchy. SocketException and PollerException don't derive from IoException, and the
    IoException family is unused (its docs URLs are Linux man pages or "Code implementations").
  - SocketException and PollerException build coded_message but never override what(), so it's never shown. error_code
    has no getter.
  - Keep errno as a std::error_code for open, bind, nonblock and kevent failures, not only inside message text.
    NOT_ENOUGH_MEMORY is raised for every kqueue() failure, including EMFILE.
  - Map errno to SendStatus: EAGAIN to WouldBlock, EMSGSIZE to MessageTooLarge, EHOSTUNREACH/ENETUNREACH/ECONNREFUSED to
    PeerUnreachable.
  - Every receive error becomes Closed, and Busy is never produced. Separate transient errors from fatal ones.
  - If the internal SocketErrorCode/PollerErrorCode stay, they need their own std::error_category.
  - Decide what happens when a listener callback throws: today it escapes wait() in the middle of an event batch.
  - Remove or use the unused enum values: IDENTIFIER_MISMATCH, MEMORY_CORRUPTION, RECEIVED_ERROR_FLAG, UNKNOWN_*.
  - DualAddress::from_ip_endpoint returns an optional but can never fail, so check_valid_address and
    UNSUPPORTED_ADDRESS_TYPE only cover an impossible case.

  # P2 — Structure and clarity

  Namespaces
  - Four schemes are mixed: io (exceptions, PollerErrorCode, WebLink), io::detail (links, pollers), io::sys (sockets)
    and io::sys::detail (an inline helper in a .cpp that should be an anonymous namespace). Pick one rule for public,
    internal and OS-layer code.
  - NativeHandle and invalid_handle are defined twice, in io and in io::sys. Keep one.

  Includes
  - socket_link.hpp:4 includes a private header as <sys/socket_sys.hpp>, which clashes with system <sys/...> headers.
    Other files use "../sys/...". Unify the style, and consider renaming the sys/ directory.
  - udp_link.cpp:1 includes <netinet/in.h> in a file shared across platforms, which breaks Windows.
  - Several headers only compile thanks to transitive includes:
    - exceptions.hpp: <stdexcept>, <cstdint>
    - network_link.hpp: <optional>, <system_error>
    - link_poller.hpp: <optional>
    - factories.hpp: <memory>
    - socket_sys.hpp: <array>, <bit>, <memory>
    - native_socket_types.cpp: <bit>, <arpa/inet.h>
  - posix/socket_types.hpp includes <fcntl.h>, which it doesn't use, and is missing <sys/uio.h>.
  - raw_ip_link.cpp and kqueue_poller.cpp include the public factories.hpp, which pulls in <iostream>, only to get the
    detail declarations.

  Splitting and moving
  - socket_sys.hpp mixes error codes, result types, the interpreter base and Socket. Split it.
  - native_socket_types.hpp mixes DualAddress, the interpreters and protocol constants. Split address conversion from
    packet parsing. Its name is also easy to confuse with posix/socket_types.hpp.
  - The SocketWorker hierarchy heap-allocates a polymorphic object on every bind just to call one function. Its static
    helpers (check_valid_address, modify_socket_nonblock) don't belong to the class and should be free helpers.
  - PacketInterpreter holds parsing logic and the receive buffer but is owned by Socket. Parsing belongs in the link
    layer.
  - BindedLinkListener is an implementation detail sitting in a public header. Move it to src/; users never touch it.
  - RegisteredEvent keeps a full kevent only for deletion, though it can be rebuilt when needed.
  - poller_types.hpp puts an internal enum in the public namespace.

  Helpers and duplication
  - open_udp_socket and open_raw_socket are nearly identical, and the AddressFamily to AF_* conversion is duplicated.
    Extract helpers.
  - DualAddress::to_ip_endpoint exists as both a static and a member function.
  - SocketSendResult{is_sent, optional error} stores the same state twice.
  - SocketReceiveResult has both public constructors and static factories. Keep one.
  - The sin_len #if is duplicated, and __APPLE__||__FreeBSD__ misses the other BSDs that CMake already selects.
  - Handle casts are scattered: fd(), the uintptr_t kevent ident, and WAKE_IDENTIFIER = -99 typed as int. Use one
    conversion helper.

  Minor
  - Member init order doesn't match declaration order in Socket (constructor and move constructor), SocketException and
    PollerException.
  - return std::move(address) blocks copy elision, std::move(error_code) does nothing, and auto event_object = 
    events_buffer[i] makes a copy.
  - Naming: "binded" should be "bound" (binded_socket, binded(), MUST_BE_BINDED). enable_simplex_ipv6 would read better
    as a v6only name. "occured" is misspelled in error messages.
  - Unused code: HEADER_SIZE_IPV4/6, UDP_HEADER_SIZE, Socket::binded(), IoPermission/Limit/Memory/InternalException.
  - SocketLink::native_handle() is a public override of a private base virtual. Keep it private.
  - Empty placeholder files (web_link.cpp, webrtc_link.cpp, …), and WebLink is in the wrong namespace.
  - Undocumented behaviour: only wake() is safe to call from another thread, since the registrar map isn't synchronized.
    ReceivedPacket.data points into an internal buffer and is only valid until the next try_receive.
  - The io target has no tests.
