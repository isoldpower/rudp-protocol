#include <sys/socket.h>
#include <unistd.h>

#include <cerrno>
#include <rudp/platform/io/exceptions.hpp>

#include "../socket_sys.hpp"
#include "../xplatform/native_socket_types.hpp"
#include "./socket_types.hpp"

namespace rudp::platform::io::internal::sys {

    namespace {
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
            switch (kind) {
                case SocketKind::UDP:
                    return std::make_unique<UDPSocketWorker>(handle);
                case SocketKind::Raw:
                    return std::make_unique<RawSocketWorker>(handle);
            }

            throw IOException(
               make_error_code(IOErrorCode::NotImplemented),
               "Failed to create worker for socket that is neither UDP nor Raw"
            );
        }

        bool is_would_block(int source_errno) {
            return source_errno == EAGAIN || source_errno == EWOULDBLOCK;
        }

        SendErrorCode errno_to_send_code(int source_errno) {
            if (is_would_block(source_errno) || source_errno == ENOBUFS) {
                return SendErrorCode::WouldBlock;
            }

            switch (source_errno) {
                case EMSGSIZE:
                    return SendErrorCode::TooLarge;
                case EHOSTUNREACH:
                case ENETUNREACH:
                case EHOSTDOWN:
                case ENETDOWN:
                case ECONNREFUSED:
                    return SendErrorCode::PeerUnreachable;
                default:
                    return SendErrorCode::Unknown;
            }
        }

        ReceiveErrorCode errno_to_receive_code(int source_errno) {
            switch (source_errno) {
                case EMSGSIZE:
                    return ReceiveErrorCode::TooLarge;
                case EHOSTUNREACH:
                case ENETUNREACH:
                case ECONNREFUSED:
                    return ReceiveErrorCode::PeerUnreachable;
                default:
                    return ReceiveErrorCode::Unknown;
            }
        }

        int open_descriptor(
           common::AddressFamily family,
           int type,
           int protocol,
           const char* description
        ) {
            const int handle = ::socket(
               family_to_proto(family),
               type,
               protocol
            );
            if (handle < 0) {
                throw SocketIOException(
                   errno,
                   make_error_code(IOErrorCode::SocketCreate),
                   description
                );
            }

            return handle;
        }
    }  // namespace

    Socket Socket::open_udp_socket(common::AddressFamily family) {
        const int handle = open_descriptor(
           family,
           SOCK_DGRAM,
           IPPROTO_UDP,
           "Error occurred while trying to open UDP socket"
        );

        return {SocketKind::UDP, family, handle};
    }

    Socket Socket::open_raw_socket(common::AddressFamily family) {
        const int handle = open_descriptor(
           family,
           SOCK_RAW,
           IPPROTO_EXPERIMENTAL,
           "Error occurred while trying to open Raw socket"
        );

        return {SocketKind::Raw, family, handle};
    }

    Socket::Socket(
       SocketKind kind,
       common::AddressFamily family,
       NativeHandle handle
    )
        : kind(kind)
        , family(family)
        , socket_handle(handle)
        , local(std::nullopt) {
        try {
            this->interpreter = build_interpreter(kind, family);
            SocketWorker::configure_descriptor(fd(this->socket_handle));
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
        }
        if (this->bound()) {
            throw IOException(
               make_error_code(IOErrorCode::SocketBind),
               "Socket is already bound"
            );
        }
        if (local_endpoint.get_family() != this->family) {
            throw IOException(
               make_error_code(IOErrorCode::SocketBind),
               "Mismatch between Socket's and Endpoint's AddressFamilies"
            );
        }

        std::unique_ptr<SocketWorker> worker = build_worker(
           this->kind,
           fd(this->socket_handle)
        );
        const DualAddress address = worker->prepare_socket(local_endpoint);
        SocketWorker::enable_destination_info(
           fd(this->socket_handle),
           this->family
        );
        if (
           ::bind(
              fd(this->socket_handle),
              &address.container.address,
              address.length
           ) < 0
        ) {
            throw SocketIOException(
               errno,
               make_error_code(IOErrorCode::SocketBind),
               "Failed to bind socket to the address"
            );
        }

        DualAddress bound_address{};
        bound_address.length = sizeof(bound_address.container.storage);
        if (
           ::getsockname(
              fd(this->socket_handle),
              &bound_address.container.address,
              &bound_address.length
           ) < 0
        ) {
            throw SocketIOException(
               errno,
               make_error_code(IOErrorCode::SocketBind),
               "Failed to read the address the socket was bound to"
            );
        }

        std::optional<common::IPEndpoint> bound_endpoint = bound_address
                                                              .to_ip_endpoint();
        if (!bound_endpoint.has_value()) {
            throw IOException(
               make_error_code(IOErrorCode::SocketBind),
               "Socket was bound to an address of unknown family"
            );
        }

        this->local = *bound_endpoint;
    }

    SocketSendResult Socket::send_over_socket(
       const common::IPEndpoint& endpoint,
       const common::AnonymousEnvelopeSet& message_pieces
    ) const {
        if (!this->bound()) {
            throw IOException(
               make_error_code(IOErrorCode::NotReady),
               "Trying to send over a socket that is not bound"
            );
        }

        const DualAddress destination_addr = SocketWorker::check_valid_address(
           DualAddress::from_ip_endpoint(endpoint)
        );
        const SendIPPacket send_packet(destination_addr, message_pieces);

        ssize_t result = 0;
        do {
            result = ::sendmsg(
               fd(this->socket_handle),
               &send_packet.message_header,
               0
            );
        } while (result < 0 && errno == EINTR);

        if (result < 0) {
            const int send_error = errno;
            return SocketSendResult::with_error(
               errno_to_send_code(send_error),
               send_error
            );
        }

        return SocketSendResult::success();
    }

    SocketReceiveResult Socket::receive_on_socket() {
        if (!this->bound() || !this->local.has_value()) {
            throw IOException(
               make_error_code(IOErrorCode::NotReady),
               "Trying to receive on a socket that is not bound"
            );
        }
        const common::IPEndpoint bound_local = *this->local;

        ReceivedIPPacket received_context(this->interpreter->get_receiver());

        ssize_t result = 0;
        do {
            result = ::recvmsg(
               fd(this->socket_handle),
               &received_context.message_header,
               0
            );
        } while (result < 0 && errno == EINTR);

        if (result < 0) {
            const int recv_error = errno;
            if (is_would_block(recv_error)) {
                return SocketReceiveResult::no_data();
            }

            return SocketReceiveResult::with_error(
               errno_to_receive_code(recv_error),
               recv_error
            );
        }

        if (received_context.message_header.msg_flags & MSG_TRUNC) {
            return SocketReceiveResult::with_error(
               ReceiveErrorCode::TooLarge,
               EMSGSIZE
            );
        }

        std::optional<common::IPEndpoint> sender = received_context.sender
                                                      .to_ip_endpoint();
        std::optional<ResolvedSocketPacket>
           resolved = this->interpreter->resolve_buffer(
              static_cast<std::size_t>(result)
           );
        if (!sender.has_value() || !resolved.has_value()) {
            return SocketReceiveResult::with_error(
               ReceiveErrorCode::Malformed,
               0
            );
        }

        return SocketReceiveResult::with_data(
           SocketPacket{
              .sender = *sender,
              .receiver = received_context.destination(bound_local.port())
                             .value_or(bound_local),
              .receive_buffer = *resolved,
           }
        );
    }

    void Socket::close_if_open() noexcept {
        if (this->socket_handle != invalid_handle) {
            ::close(fd(this->socket_handle));
            this->socket_handle = invalid_handle;
        }
    }

}  // namespace rudp::platform::io::internal::sys
