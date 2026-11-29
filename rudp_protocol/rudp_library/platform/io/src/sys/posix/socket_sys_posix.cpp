#include <fcntl.h>
#include <unistd.h>

#include <format>
#include <rudp/platform/io/exceptions.hpp>

#include "../native_socket_types.hpp"
#include "../socket_sys.hpp"
#include "./socket_types.hpp"

namespace rudp::platform::io::sys {

    namespace {
        SocketErrorCode open_socket_error_code() {
            return (errno == EPERM || errno == EACCES)
                      ? SocketErrorCode::PERMISSION_DENIED
                      : SocketErrorCode::FAILED_OPEN_SOCKET;
        }

        SocketErrorCode send_error_code() {
            switch (errno) {
                case EPERM:
                    return SocketErrorCode::PERMISSION_DENIED;
                default:
                    return SocketErrorCode::SOCKET_CANT_SEND;
            }
        }

        constexpr int fd(NativeHandle handle) {
            return static_cast<int>(handle);
        }
    }  // namespace

    Socket Socket::open_udp_socket(common::AddressFamily family) {
        int address_family = family == common::AddressFamily::IPv4 ? AF_INET
                                                                   : AF_INET6;
        int open_socket = ::socket(address_family, SOCK_DGRAM, IPPROTO_UDP);
        if (open_socket < 0) {
            throw SocketException(
               socket_error_cast(open_socket_error_code()),
               "Error occured while trying to open UDP socket"
            );
        }

        return Socket(SocketKind::UDP, open_socket, family);
    }

    Socket Socket::open_raw_socket(common::AddressFamily family) {
        int address_family = family == common::AddressFamily::IPv4 ? AF_INET
                                                                   : AF_INET6;
        int open_socket = ::socket(
           address_family,
           SOCK_RAW,
           IPPROTO_EXPERIMENTAL
        );
        if (open_socket < 0) {
            throw SocketException(
               socket_error_cast(open_socket_error_code()),
               "Error occured while trying to open Raw IP socket"
            );
        }

        return Socket(SocketKind::Raw, open_socket, family);
    }

    Socket::Socket(
       SocketKind kind,
       NativeHandle handle,
       common::AddressFamily family
    )
        : socket_handle(handle)
        , kind(kind)
        , family(family)
        , local(std::nullopt)
        , interpreter(build_interpreter(kind, family)) {
        if (!SocketWorker::modify_socket_nonblock(fd(this->socket_handle))) {
            int modify_errno = errno;
            ::close(fd(socket_handle));

            throw SocketException(
               socket_error_cast(SocketErrorCode::CANT_MODIFY_NONBLOCK),
               std::format(
                  "Error while trying to modify open socket flags ({})",
                  modify_errno
               )
            );
        }
    }

    void Socket::bind_socket(const common::IPEndpoint& local_endpoint) {
        if (this->local.has_value()) {
            throw SocketException(
               socket_error_cast(SocketErrorCode::SOCKET_IS_BUSY),
               "Trying to bind the socket that is already occupied by another "
               "endpoint"
            );
        } else if (
           local_endpoint.is_ipv4() != (family == common::AddressFamily::IPv4)
        ) {
            throw SocketException(
               socket_error_cast(SocketErrorCode::SOCKET_AF_MISMATCH),
               "Mismatch between Socket's and Endpoint's AddressFamilies"
            );
        }

        std::unique_ptr<SocketWorker> worker;
        if (this->kind == SocketKind::UDP) {
            worker = std::make_unique<UDPSocketWorker>(fd(this->socket_handle));
        } else if (this->kind == SocketKind::Raw) {
            worker = std::make_unique<RawSocketWorker>(fd(this->socket_handle));
        }

        DualAddress address = worker->prepare_socket(local_endpoint);
        ssize_t bind_result = ::bind(
           fd(this->socket_handle),
           &address.container.address,
           address.length
        );
        if (bind_result < 0) {
            throw SocketException(
               socket_error_cast(SocketErrorCode::FAILED_TO_BIND),
               std::format(
                  "Error number {} occured while trying to bind the socket "
                  "to address",
                  errno
               )
            );
        }

        this->local = local_endpoint;
    }

    SocketSendResult Socket::send_over_socket(
       const common::IPEndpoint& endpoint,
       const common::AnonymousEnvelopeSet& message_pieces
    ) {
        auto build_result = DualAddress::from_ip_endpoint(endpoint);
        DualAddress destination_addr = SocketWorker::check_valid_address(
           build_result
        );

        SendIPPacket send_packet(destination_addr, message_pieces);
        ssize_t result = ::sendmsg(
           fd(this->socket_handle),
           &send_packet.message_header,
           0
        );
        std::optional<SocketErrorCode> send_error;
        if (result > 0) {
            send_error = std::nullopt;
        } else {
            send_error = std::optional<SocketErrorCode>{send_error_code()};
        }

        return SocketSendResult{
           .is_sent = result > 0,
           .error_code = send_error
        };
    }

    SocketReceiveResult Socket::receive_on_socket() {
        if (!this->local.has_value()) {
            return SocketReceiveResult::with_error(
               SocketErrorCode::MUST_BE_BINDED
            );
        }

        auto received_context = ReceivedIPPacket{
           this->interpreter->get_receiver()
        };
        ssize_t result = ::recvmsg(
           fd(this->socket_handle),
           &received_context.message_header,
           0
        );

        if (result < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                return SocketReceiveResult::no_data();
            } else {
                return SocketReceiveResult::with_error(
                   SocketErrorCode::SOCKET_FAILED_RECEIVE
                );
            }
        }

        return SocketReceiveResult::with_data(
           SocketPacket{
              .sender = DualAddress::to_ip_endpoint(received_context.sender),
              .receiver = this->local.value(),
              .receive_buffer = this->interpreter->resolve_buffer(
                 static_cast<std::size_t>(result)
              )
           }
        );
    };

    void Socket::close_if_open() {
        if (this->socket_handle != invalid_handle) {
            ::close(fd(this->socket_handle));
        }
    }

    std::optional<common::IPEndpoint> Socket::get_local() const {
        return this->local;
    }

    bool Socket::binded() const {
        return (
           this->local.has_value() && this->socket_handle != invalid_handle
        );
    }

    NativeHandle Socket::get_handle() const {
        return this->socket_handle;
    }

}  // namespace rudp::platform::io::sys
