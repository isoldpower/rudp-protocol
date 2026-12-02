#include "./socket_types.hpp"

#include <format>

namespace rudp::platform::io::sys {

    namespace detail {
        inline std::size_t checked_size(
           const common::AnonymousEnvelopeSet& messages
        ) {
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
    }  // namespace detail

    ReceivedIPPacket::ReceivedIPPacket(std::span<std::byte> buffer)
        : buffer_vector{
             .iov_base = buffer.data(),
             .iov_len = buffer.size(),
          }
        , message_header{
             .msg_name = &sender.container.storage,
             .msg_namelen = sizeof(sender.container.storage),
             .msg_iov = &buffer_vector,
             .msg_iovlen = 1,
          } {}

    SendIPPacket::SendIPPacket(
       DualAddress& address,
       const common::AnonymousEnvelopeSet& messages
    )
        : buffer_vectors{}
        , destination(address)
        , message_header{
             .msg_name = &destination.container.address,
             .msg_namelen = destination.length,
             .msg_iov = buffer_vectors.data(),
             .msg_iovlen = static_cast<decltype(msghdr{}.msg_iovlen)>(
                detail::checked_size(messages)
             ),
             .msg_controllen = 0,
             .msg_flags = 0,
          } {
        for (std::size_t i = 0; i < messages.size(); ++i) {
            buffer_vectors[i].iov_base = const_cast<std::byte*>(
               messages[i].data()
            );
            buffer_vectors[i].iov_len = messages[i].size();
        }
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

    void SocketWorker::modify_socket_nonblock(int socket_handle) {
        if (socket_handle < 0) {
            throw IOException(
               make_error_code(IOErrorCode::SocketModification),
               "Received socket handle is not a real socket handle"
            );
        }

        int flags = ::fcntl(socket_handle, F_GETFL, 0);
        if (flags < 0) {
            throw SocketIOException(
               errno,
               make_error_code(IOErrorCode::SocketModification),
               "Failed to retrieve socket flags"
            );
        }

        if (::fcntl(socket_handle, F_SETFL, flags | O_NONBLOCK) < 0) {
            throw SocketIOException(
               errno,
               make_error_code(IOErrorCode::SocketModification),
               "Failed to modify socket flags to nonblock"
            );
        }
    }

    UDPSocketWorker::UDPSocketWorker(int socket_handle)
        : SocketWorker(socket_handle) {}

    DualAddress UDPSocketWorker::prepare_socket(
       const common::IPEndpoint& local_endpoint
    ) {
        auto build_result = DualAddress::from_ip_endpoint(local_endpoint);
        DualAddress dual_address = this->check_valid_address(build_result);

        if (local_endpoint.is_ipv6()) {
            int error_code = 0;
            if (!this->enable_simplex_ipv6(dual_address, error_code)) {
                throw SocketIOException(
                   error_code,
                   make_error_code(IOErrorCode::SocketModification),
                   "Failed to enable single-address mode on IPv6 "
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
            int is_simplex = 1;
            int set_result = ::setsockopt(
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
        DualAddress dual_address = this->check_valid_address(build_result);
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
}  // namespace rudp::platform::io::sys
