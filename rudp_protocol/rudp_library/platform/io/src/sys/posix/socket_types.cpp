#include "./socket_types.hpp"

#include <fcntl.h>
#include <netinet/in.h>

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <format>
#include <rudp/platform/io/exceptions.hpp>

namespace rudp::platform::io::internal::sys {

    namespace {
        std::size_t checked_size(const common::AnonymousEnvelopeSet& messages) {
            if (!common::is_set_within_boundary(messages)) {
                throw IOException(
                   make_error_code(IOErrorCode::ContractViolation),
                   std::format(
                      "too many messages in a single envelope set. Maximum "
                      "allowed {}, got {}",
                      common::MAX_ENVELOPE_SET_SIZE,
                      messages.size()
                   )
                );
            }
            return messages.size();
        }

        void add_descriptor_flag(
           int socket_handle,
           int get_command,
           int set_command,
           int flag,
           const char* description
        ) {
            const int flags = ::fcntl(socket_handle, get_command, 0);
            if (flags < 0) {
                throw SocketIOException(
                   errno,
                   make_error_code(IOErrorCode::SocketModification),
                   std::format("Failed to retrieve {} flags", description)
                );
            }

            if (::fcntl(socket_handle, set_command, flags | flag) < 0) {
                throw SocketIOException(
                   errno,
                   make_error_code(IOErrorCode::SocketModification),
                   std::format("Failed to set {} flag", description)
                );
            }
        }
    }  // namespace

    ReceivedIPPacket::ReceivedIPPacket(std::span<std::byte> buffer) {
        this->buffer_vector.iov_base = buffer.data();
        this->buffer_vector.iov_len = buffer.size();

        this->message_header.msg_name = &this->sender.container.storage;
        this->message_header.msg_namelen = sizeof(
           this->sender.container.storage
        );
        this->message_header.msg_iov = &this->buffer_vector;
        this->message_header.msg_iovlen = 1;
        this->message_header.msg_control = this->control.data();
        this->message_header
           .msg_controllen = static_cast<decltype(msghdr{}.msg_controllen)>(
           this->control.size()
        );
    }

    std::optional<common::IPEndpoint> ReceivedIPPacket::destination(
       std::uint16_t local_port
    ) const {
        if (this->message_header.msg_flags & MSG_CTRUNC) {
            return std::nullopt;
        }

        msghdr header = this->message_header;
        for (
           cmsghdr* message = CMSG_FIRSTHDR(&header); message != nullptr;
           message = CMSG_NXTHDR(&header, message)
        ) {
            if (
               message->cmsg_level == IPPROTO_IP &&
               message->cmsg_type == IP_PKTINFO
            ) {
                in_pktinfo info{};
                std::memcpy(&info, CMSG_DATA(message), sizeof(info));

                common::IPv4Endpoint endpoint{};
                std::memcpy(
                   endpoint.address_bytes.data(),
                   &info.ipi_addr,
                   endpoint.address_bytes.size()
                );
                endpoint.port = local_port;
                return endpoint;
            }

            if (
               message->cmsg_level == IPPROTO_IPV6 &&
               message->cmsg_type == IPV6_PKTINFO
            ) {
                in6_pktinfo info{};
                std::memcpy(&info, CMSG_DATA(message), sizeof(info));

                common::IPv6Endpoint endpoint{};
                std::memcpy(
                   endpoint.address_bytes.data(),
                   &info.ipi6_addr,
                   endpoint.address_bytes.size()
                );
                endpoint.port = local_port;
                if (IN6_IS_ADDR_LINKLOCAL(&info.ipi6_addr)) {
                    endpoint.scope_id = info.ipi6_ifindex;
                }
                return endpoint;
            }
        }

        return std::nullopt;
    }

    SendIPPacket::SendIPPacket(
       const DualAddress& address,
       const common::AnonymousEnvelopeSet& messages
    )
        : destination(address) {
        const std::size_t pieces = checked_size(messages);
        std::ranges::transform(
           messages,
           this->buffer_vectors.begin(),
           [](const common::AnonymousEnvelope& piece) {
               return iovec{
                  // NOLINTNEXTLINE(cppcoreguidelines-pro-type-const-cast)
                  .iov_base = const_cast<std::byte*>(piece.data()),
                  .iov_len = piece.size(),
               };
           }
        );

        const std::size_t vector_count = pieces == 0 ? 1 : pieces;

        this->message_header.msg_name = &this->destination.container.address;
        this->message_header.msg_namelen = this->destination.length;
        this->message_header.msg_iov = this->buffer_vectors.data();
        this->message_header
           .msg_iovlen = static_cast<decltype(msghdr{}.msg_iovlen)>(
           vector_count
        );
    }

    SocketWorker::SocketWorker(int socket_handle)
        : socket_handle(socket_handle) {}

    DualAddress SocketWorker::check_valid_address(
       std::optional<DualAddress> address
    ) {
        if (!address.has_value()) {
            throw IOException(
               make_error_code(IOErrorCode::NotImplemented),
               "Received endpoint address is driven by unknown address type"
            );
        }

        return address.value();
    }

    void SocketWorker::configure_descriptor(int socket_handle) {
        if (socket_handle < 0) {
            throw IOException(
               make_error_code(IOErrorCode::SocketModification),
               "Received socket handle is not a real socket handle"
            );
        }

        add_descriptor_flag(
           socket_handle,
           F_GETFL,
           F_SETFL,
           O_NONBLOCK,
           "non-blocking"
        );
        add_descriptor_flag(
           socket_handle,
           F_GETFD,
           F_SETFD,
           FD_CLOEXEC,
           "close-on-exec"
        );
    }

    void SocketWorker::enable_destination_info(
       int socket_handle,
       common::AddressFamily family
    ) {
        const int enabled = 1;
        const int level = family == common::AddressFamily::IPv4 ? IPPROTO_IP
                                                                : IPPROTO_IPV6;
        const int option = family == common::AddressFamily::IPv4
                              ? IP_PKTINFO
                              : IPV6_RECVPKTINFO;

        if (
           ::setsockopt(
              socket_handle,
              level,
              option,
              &enabled,
              sizeof(enabled)
           ) < 0
        ) {
            throw SocketIOException(
               errno,
               make_error_code(IOErrorCode::SocketModification),
               "Failed to enable destination address reporting"
            );
        }
    }

    UDPSocketWorker::UDPSocketWorker(int socket_handle)
        : SocketWorker(socket_handle) {}

    DualAddress UDPSocketWorker::prepare_socket(
       const common::IPEndpoint& local_endpoint
    ) {
        auto build_result = DualAddress::from_ip_endpoint(local_endpoint);
        DualAddress dual_address = check_valid_address(build_result);

        if (local_endpoint.is_ipv6()) {
            int error_code = 0;
            if (!this->enable_simplex_ipv6(dual_address, error_code)) {
                throw SocketIOException(
                   error_code,
                   make_error_code(IOErrorCode::SocketModification),
                   "Failed to enable single-address mode on IPv6"
                );
            }
        }

        return dual_address;
    }

    bool UDPSocketWorker::enable_simplex_ipv6(
       DualAddress& address,
       int& error_code
    ) {
        if (
           this->socket_handle >= 0 &&
           address.container.storage.ss_family == AF_INET6
        ) {
            const int is_simplex = 1;
            const int set_result = ::setsockopt(
               this->socket_handle,
               IPPROTO_IPV6,
               IPV6_V6ONLY,
               &is_simplex,
               sizeof(is_simplex)
            );

            error_code = errno;
            return set_result >= 0;
        }

        return false;
    }

    RawSocketWorker::RawSocketWorker(int socket_handle)
        : SocketWorker(socket_handle) {}

    DualAddress RawSocketWorker::prepare_socket(
       const common::IPEndpoint& local_endpoint
    ) {
        auto build_result = DualAddress::from_ip_endpoint(local_endpoint);
        DualAddress dual_address = check_valid_address(build_result);
        if (!clear_all_ports(dual_address)) {
            throw IOException(
               make_error_code(IOErrorCode::ContractViolation),
               "Address structure with both IPv4 and IPv6 memory addresses "
               "empty"
            );
        }

        return dual_address;
    }

    bool RawSocketWorker::clear_all_ports(DualAddress& address) {
        switch (address.container.storage.ss_family) {
            case AF_INET:
                address.container.ipv4.sin_port = 0;
                return true;
            case AF_INET6:
                address.container.ipv6.sin6_port = 0;
                return true;
            default:
                return false;
        }
    }
}  // namespace rudp::platform::io::internal::sys
