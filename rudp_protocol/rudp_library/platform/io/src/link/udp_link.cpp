#include <netinet/in.h>

#include "./base/socket_link.hpp"

namespace rudp::platform::io::detail {
    namespace {

        class UdpLink final : public SocketLink {
        public:
            explicit UdpLink(const common::IPEndpoint& local_endpoint) {}

            SendResult send_message(
               const common::NetworkEndpoint& destination,
               const common::AnonymousEnvelopeSet& messages
            ) override;

            ReceiveResult try_receive() override {}

            void attach_to(
               LinkPoller& poller,
               LinkListener& listener
            ) override {}

            void detach() override {}

            constexpr std::size_t max_payload() const override {}

            const common::NetworkEndpoint& local_endpoint() const override {}

        private:
        };
    }  // namespace

    std::unique_ptr<NetworkLink> __make_udp_link_unsafe(
       const common::IPEndpoint& local_endpoint
    ) {
        return std::make_unique<UdpLink>(local_endpoint);
    }

    UdpLink::UdpLink(const common::NetworkEndpoint& local)
        : ref_endpoint(local) {
        this->open_socket = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        if (this->open_socket < 0) {
            std::cout << "socket\n";
            this->throw_socket_error(errno);
        }

        if (!this->modify_socket_nonblock(this->open_socket)) {
            std::cout << "modify\n";
            this->throw_socket_error(errno);
        }

        this->local_binded = this->build_dual_address(local);
        int bind_result = ::bind(
           this->open_socket,
           &this->local_binded.container.address,
           this->local_binded.length
        );
        if (bind_result < 0) {
            std::cout << "binding\n";
            this->throw_socket_error(errno);
        }
    }

    UdpLink::~UdpLink() {
        if (this->open_socket >= 0) {
            ::close(this->open_socket);
        }
    }

    UdpLink::UdpLink(UdpLink&& other) noexcept
        : open_socket(std::exchange(other.open_socket, -1))
        , ref_endpoint(other.local_endpoint()) {}

    SendResult UdpLink::send_message(
       const common::NetworkEndpoint& destination,
       const common::AnonymousEnvelopeSet& messages
    ) {
        DualAddress destination_addr = this->build_dual_address(destination);
        msghdr message_header = this->build_send_header(
           destination_addr,
           messages
        );

        ssize_t result = ::sendmsg(this->open_socket, &message_header, 0);
        return SendResult{
           .status = result > 0 ? SendStatus::Sent : SendStatus::Failed,
        };
    }

    std::optional<ReceivedPacket> UdpLink::try_receive() {
        auto envelope_buffer = std::array<
           std::byte,
           std::bit_ceil(MAX_LINK_THROUGHPUT)
        >{};
        auto received_context = ReceivedUdpPacket{envelope_buffer};

        ssize_t result = ::recvmsg(
           this->open_socket,
           &received_context.message_header,
           0
        );

        if (result < 0) {
            return std::nullopt;
        }

        std::size_t bytes_received = static_cast<std::size_t>(result);
        return std::optional<ReceivedPacket>({
           .data = common::enclose_in_envelope(
              envelope_buffer.data(),
              bytes_received,
           ),
           .sender = this->build_endpoint(received_context.sender),
           .receiver = this->ref_endpoint,
        });
    }

    void UdpLink::attach_to(LinkPoller& poller, LinkListener& listener) {}

    void UdpLink::detach() {}

    constexpr std::size_t UdpLink::max_payload() const {
        // TODO: implement dynamic by-connection packet size expansion (ping
        // connection with large packet, expand if ACK received).
        return SAFE_LINK_THROUGHPUT;
    }

    const common::NetworkEndpoint& UdpLink::local_endpoint() const {
        return this->ref_endpoint;
    }

    common::NetworkEndpoint UdpLink::build_endpoint(
       const DualAddress& address
    ) {
        if (address.container.storage.ss_family == AF_INET) {
            sockaddr_in reference_addr = address.container.ipv4;

            return common::NetworkEndpoint(
               common::IPv4Endpoint{
                  .address_bytes = std::bit_cast<
                     decltype(common::IPv4Endpoint::address_bytes)
                  >(reference_addr.sin_addr.s_addr),
                  .port = ntohs(reference_addr.sin_port),
               }
            );
        }

        sockaddr_in6 reference_addr = address.container.ipv6;
        return common::NetworkEndpoint(
           common::IPv6Endpoint{
              .address_bytes = std::bit_cast<
                 decltype(common::IPv6Endpoint::address_bytes)
              >(reference_addr.sin6_addr),
              .port = ntohs(reference_addr.sin6_port),
           }
        );
    }

    msghdr UdpLink::build_send_header(
       DualAddress& address,
       const common::AnonymousEnvelopeSet& messages
    ) {
        if (!common::is_set_within_boundary(messages)) {
            throw std::length_error(
               std::format(
                  "too many messages in a single envelope set. Maximum "
                  "allowed {}, got {}",
                  common::MAX_ENVELOPE_SET_SIZE,
                  messages.size()
               )
            );
        }

        std::array<iovec, common::MAX_ENVELOPE_SET_SIZE> iovectors{};
        for (std::size_t i = 0; i < messages.size(); ++i) {
            iovectors[i].iov_base = const_cast<std::byte*>(messages[i].data());
            iovectors[i].iov_len = messages[i].size();
        }

        // TODO: Utilize msg_controllen for additional packet metadata.
        return msghdr{
           .msg_name = &address.container.address,
           .msg_namelen = address.length,
           .msg_iov = iovectors.data(),
           .msg_iovlen = static_cast<int>(messages.size()),
           .msg_controllen = 0,
           .msg_flags = 0,
        };
    }

    bool UdpLink::modify_socket_nonblock(SocketType socket_fd) {
        if (socket_fd < 0) {
            return false;
        }

#ifdef _WIN32
        u_long mode = 1;
        return ioctlsocket(socket_fd, FIONBIO, &mode);
#else
        int flags = ::fcntl(socket_fd, F_GETFL, 0);
        if (flags < 0) {
            return false;
        } else {
            return ::fcntl(socket_fd, F_SETFL, flags | O_NONBLOCK) >= 0;
        }
#endif
    }

    void UdpLink::throw_socket_error(int error_code) {
        switch (error_code) {
            case EACCES:
                throw exceptions::IoPermissionException(
                   error_code,
                   "Permission to create a socket of the specified type "
                   "and/or "
                   "protocol is denied"
                );
            case EAFNOSUPPORT:
            case EINVAL:
            case EPROTONOSUPPORT:
                throw exceptions::IoInternalException(
                   error_code,
                   "Implementation error occured"
                );
            case EMFILE:
                throw exceptions::IoLimitException(
                   error_code,
                   "The per-process limit on the number of open file "
                   "descriptors "
                   "has been reached."
                );
            case ENOBUFS:
            case ENOMEM:
                throw exceptions::IoMemoryException(
                   error_code,
                   "Insufficient memory is available. The socket cannot "
                   "be "
                   "created until sufficient resources are freed."
                );
            default:
                throw exceptions::IoException(
                   error_code,
                   "Anonymous exception occured.",
                   "See code implementations"
                );
        }
    }

}  // namespace rudp::platform::io::detail
