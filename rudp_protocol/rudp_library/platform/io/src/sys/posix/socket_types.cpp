#include "./socket_types.hpp"

#include <format>

namespace rudp::platform::io::sys {

    namespace detail {
        inline std::size_t checked_size(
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
            throw SocketException(
               socket_error_cast(SocketErrorCode::UNSUPPORTED_ADDRESS_TYPE),
               "Received endpoint address passed neither IPv4 nor IPv6 "
               "checks"
            );
        }

        return address.value();
    }

    bool SocketWorker::modify_socket_nonblock(int socket_handle) {
        if (socket_handle < 0) {
            return false;
        }

        int flags = ::fcntl(socket_handle, F_GETFL, 0);
        if (flags < 0) {
            return false;
        }

        return ::fcntl(socket_handle, F_SETFL, flags | O_NONBLOCK) >= 0;
    }

    UDPSocketWorker::UDPSocketWorker(int socket_handle)
        : SocketWorker(socket_handle) {}

    DualAddress UDPSocketWorker::prepare_socket(
       const common::IPEndpoint& local_endpoint
    ) {
        auto build_result = DualAddress::from_ip_endpoint(local_endpoint);
        DualAddress dual_address = this->check_valid_address(build_result);

        if (
           local_endpoint.is_ipv6() && !this->enable_simplex_ipv6(dual_address)
        ) {
            throw SocketException(
               socket_error_cast(SocketErrorCode::IPV6_DUAL_PERSISTS),
               std::format(
                  "Error while trying to switch IPv6 socket from Dual "
                  "Mode "
                  "to "
                  "Simplex Mode ({})",
                  errno
               )
            );
        }

        return dual_address;
    }

    bool UDPSocketWorker::enable_simplex_ipv6(DualAddress& address) {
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
        clear_all_ports(dual_address);

        return dual_address;
    }

    void RawSocketWorker::clear_all_ports(DualAddress& address) {
        if (address.container.storage.ss_family == AF_INET) {
            address.container.ipv4.sin_port = 0;
        } else if (address.container.storage.ss_family == AF_INET6) {
            address.container.ipv6.sin6_port = 0;
        }
    }
}  // namespace rudp::platform::io::sys
