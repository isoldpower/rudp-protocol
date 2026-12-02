#include <fcntl.h>
#include <unistd.h>

#include <rudp/platform/io/exceptions.hpp>

#include "../socket_sys.hpp"
#include "../xplatform/native_socket_types.hpp"
#include "./socket_types.hpp"

namespace rudp::platform::io::sys {

    namespace detail {
        constexpr int fd(NativeHandle handle) {
            return static_cast<int>(handle);
        }

        constexpr int family_to_proto(common::AddressFamily family) {
            return family == common::AddressFamily::IPv4 ? AF_INET : AF_INET6;
        }

        std::unique_ptr<SocketWorker> build_worker(
           SocketKind kind,
           int handle
        ) {
            if (kind == SocketKind::UDP) {
                return std::make_unique<UDPSocketWorker>(handle);
            } else if (kind == SocketKind::Raw) {
                return std::make_unique<RawSocketWorker>(handle);
            }

            throw IOException(
               make_error_code(IOErrorCode::NotImplemented),
               "Failed to create worker for socket that is neither UDP nor Raw"
            );
        }

        std::optional<SendErrorCode> errno_to_send_code(int source_errno) {
            switch (source_errno) {
                case EAGAIN:
                    return SendErrorCode::WouldBlock;
                case EINTR:
                    return SendErrorCode::Interrupted;
                case EMSGSIZE:
                    return SendErrorCode::TooLarge;
                case EHOSTUNREACH:
                case ENETUNREACH:
                case ECONNREFUSED:
                    return SendErrorCode::PeerUnreachable;

                default:
                    return std::nullopt;
            }
        }

        std::optional<ReceiveErrorCode> errno_to_receive_code(
           int source_errno
        ) {
            switch (source_errno) {
                case EINTR:
                    return ReceiveErrorCode::Interrupted;
                case EMSGSIZE:
                    return ReceiveErrorCode::TooLarge;
                case EHOSTUNREACH:
                case ENETUNREACH:
                case ECONNREFUSED:
                    return ReceiveErrorCode::PeerUnreachable;

                default:
                    return std::nullopt;
            }
        }

    }  // namespace detail

    Socket Socket::open_udp_socket(common::AddressFamily family) {
        int ip_family = detail::family_to_proto(family);
        int open_socket = ::socket(ip_family, SOCK_DGRAM, IPPROTO_UDP);
        if (open_socket < 0) {
            throw SocketIOException(
               errno,
               make_error_code(IOErrorCode::SocketCreate),
               "Error occured while trying to open UDP socket"
            );
        }

        return Socket(SocketKind::UDP, open_socket, family);
    }

    Socket Socket::open_raw_socket(common::AddressFamily family) {
        int ip_family = detail::family_to_proto(family);
        int open_socket = ::socket(ip_family, SOCK_RAW, IPPROTO_EXPERIMENTAL);
        if (open_socket < 0) {
            throw SocketIOException(
               errno,
               make_error_code(IOErrorCode::SocketCreate),
               "Error occured while trying to open Raw socket"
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
        , local(std::nullopt) {
        try {
            this->interpreter = build_interpreter(kind, family);
            SocketWorker::modify_socket_nonblock(
               detail::fd(this->socket_handle)
            );
        } catch (...) {
            this->close_if_open();
            throw;
        }
    }

    void Socket::bind_socket(const common::IPEndpoint& local_endpoint) {
        if (this->socket_handle == invalid_handle) {
            throw IOException(
               make_error_code(IOErrorCode::NotDefined),
               "Trying to bind OS socket to non-initialized ::Socket"
            );
        } else if (this->binded()) {
            throw IOException(
               make_error_code(IOErrorCode::SocketBind),
               "Socket is already binded"
            );
        } else if (
           local_endpoint.is_ipv4() != (family == common::AddressFamily::IPv4)
        ) {
            throw IOException(
               make_error_code(IOErrorCode::SocketBind),
               "Mismatch between Socket's and Endpoint's AddressFamilies"
            );
        }

        std::unique_ptr<SocketWorker> worker = detail::build_worker(
           this->kind,
           detail::fd(this->socket_handle)
        );
        DualAddress address = worker->prepare_socket(local_endpoint);
        if (
           ::bind(
              detail::fd(this->socket_handle),
              &address.container.address,
              address.length
           ) < 0
        ) {
            throw SocketIOException(
               errno,
               make_error_code(IOErrorCode::SocketBind),
               "Failed to bind socket to the address"
            );
        } else {
            this->local = local_endpoint;
        }
    }

    SocketSendResult Socket::send_over_socket(
       const common::IPEndpoint& endpoint,
       const common::AnonymousEnvelopeSet& message_pieces
    ) {
        if (!this->binded()) {
            throw IOException(
               make_error_code(IOErrorCode::NotDefined),
               "Trying to send over unbinded socket"
            );
        }

        DualAddress destination_addr = SocketWorker::check_valid_address(
           DualAddress::from_ip_endpoint(endpoint)
        );
        SendIPPacket send_packet(destination_addr, message_pieces);
        auto result = ::sendmsg(
           detail::fd(this->socket_handle),
           &send_packet.message_header,
           0
        );

        if (result < 0) {
            if (auto send_code = detail::errno_to_send_code(errno)) {
                return SocketSendResult::with_error(*send_code);
            } else {
                throw SocketIOException(
                   errno,
                   make_error_code(IOErrorCode::SocketSend),
                   "Failed to send message over socket"
                );
            }
        }

        return SocketSendResult::with_success(common::Clock::now());
    }

    SocketReceiveResult Socket::receive_on_socket() {
        if (!this->binded()) {
            throw IOException(
               make_error_code(IOErrorCode::SocketReceive),
               "Tried receiving message over unbinded socket"
            );
        } else if (this->socket_handle == invalid_handle) {
            throw IOException(
               make_error_code(IOErrorCode::NotDefined),
               "Trying to receive on non-initialized ::Socket"
            );
        }

        auto received_context = ReceivedIPPacket(
           this->interpreter->get_receiver()
        );
        ssize_t result = ::recvmsg(
           detail::fd(this->socket_handle),
           &received_context.message_header,
           0
        );

        int recv_error = errno;
        if (result == 0 || (result < 0 && recv_error == EAGAIN)) {
            return SocketReceiveResult::no_data();
        } else if (result < 0) {
            if (auto result = detail::errno_to_receive_code(recv_error)) {
                return SocketReceiveResult::with_error(*result);
            } else {
                throw SocketIOException(
                   recv_error,
                   make_error_code(IOErrorCode::SocketReceive),
                   "Failed to receive message over socket"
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
            ::close(detail::fd(this->socket_handle));
            this->socket_handle = invalid_handle;
        }
    }

    std::optional<common::IPEndpoint> Socket::get_local() const {
        return this->local;
    }

    bool Socket::binded() const {
        bool has_local = this->local.has_value();
        bool valid_socket = this->socket_handle != invalid_handle;

        return has_local && valid_socket;
    }

    NativeHandle Socket::get_handle() const {
        return this->socket_handle;
    }

}  // namespace rudp::platform::io::sys
