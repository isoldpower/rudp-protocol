#include "./native_socket_types.hpp"

#include <bit>
#include <rudp/platform/io/exceptions.hpp>

namespace rudp::platform::io::internal::sys {

    std::optional<DualAddress> DualAddress::from_ip_endpoint(
       const common::IPEndpoint& endpoint
    ) {
        DualAddress address{.container = {}, .length = 0};

        if (endpoint.is_ipv4()) {
            const common::IPv4Endpoint* ipv4_endpoint = endpoint.as_ipv4();

            address.container.ipv4.sin_family = AF_INET;
            address.container.ipv4.sin_port = htons(ipv4_endpoint->port);
            address.container.ipv4.sin_addr = std::bit_cast<in_addr>(
               ipv4_endpoint->address_bytes
            );
#if defined(__APPLE__) || defined(__FreeBSD__)
            address.container.ipv4.sin_len = sizeof(sockaddr_in);
#endif
            address.length = sizeof(sockaddr_in);
        } else if (endpoint.is_ipv6()) {
            const common::IPv6Endpoint* ipv6_endpoint = endpoint.as_ipv6();

            address.container.ipv6.sin6_family = AF_INET6;
            address.container.ipv6.sin6_port = htons(ipv6_endpoint->port);
            address.container.ipv6.sin6_addr = std::bit_cast<in6_addr>(
               ipv6_endpoint->address_bytes
            );
            address.container.ipv6.sin6_scope_id = ipv6_endpoint->scope_id;
#if defined(__APPLE__) || defined(__FreeBSD__)
            address.container.ipv6.sin6_len = sizeof(sockaddr_in6);
#endif
            address.length = sizeof(sockaddr_in6);
        } else {
            return std::nullopt;
        }

        return address;
    }

    std::optional<common::IPEndpoint> DualAddress::to_ip_endpoint() const {
        switch (this->container.storage.ss_family) {
            case AF_INET: {
                const sockaddr_in& reference_addr = this->container.ipv4;

                return common::IPEndpoint(
                   common::IPv4Endpoint{
                      .address_bytes = std::bit_cast<
                         decltype(common::IPv4Endpoint::address_bytes)
                      >(reference_addr.sin_addr),
                      .port = ntohs(reference_addr.sin_port),
                   }
                );
            }
            case AF_INET6: {
                const sockaddr_in6& reference_addr = this->container.ipv6;

                return common::IPEndpoint(
                   common::IPv6Endpoint{
                      .address_bytes = std::bit_cast<
                         decltype(common::IPv6Endpoint::address_bytes)
                      >(reference_addr.sin6_addr),
                      .port = ntohs(reference_addr.sin6_port),
                      .scope_id = reference_addr.sin6_scope_id,
                   }
                );
            }
            default:
                return std::nullopt;
        }
    }

    UDPPacketInterpreter::UDPPacketInterpreter(common::AddressFamily family)
        : PacketInterpreter(family) {}

    std::optional<ResolvedSocketPacket> UDPPacketInterpreter::resolve_buffer(
       std::size_t bytes_received
    ) const {
        if (bytes_received > this->receive_buffer.size()) {
            return std::nullopt;
        }

        return ResolvedSocketPacket{
           .header_bytes = common::AnonymousEnvelope{},
           .body_bytes = common::enclose_in_envelope(
              this->receive_buffer,
              bytes_received
           )
        };
    }

    RawPacketInterpreter::RawPacketInterpreter(common::AddressFamily family)
        : PacketInterpreter(family) {}

    std::optional<ResolvedSocketPacket> RawPacketInterpreter::resolve_buffer(
       std::size_t bytes_received
    ) const {
        if (bytes_received > this->receive_buffer.size()) {
            return std::nullopt;
        }

        std::optional<std::size_t> header_size = this->header_length(
           bytes_received
        );
        if (!header_size.has_value()) {
            return std::nullopt;
        }

        return ResolvedSocketPacket{
           .header_bytes = common::enclose_in_envelope(
              this->receive_buffer,
              *header_size,
              0
           ),
           .body_bytes = common::enclose_in_envelope(
              this->receive_buffer,
              bytes_received - *header_size,
              *header_size
           )
        };
    }

    std::optional<std::size_t> RawPacketInterpreter::header_length(
       std::size_t bytes_received
    ) const {
        switch (this->address_family) {
            case common::AddressFamily::IPv6:
                return 0;
            case common::AddressFamily::IPv4: {
                if (bytes_received < IPV4_MIN_HEADER_SIZE) {
                    return std::nullopt;
                }

                auto first_byte = std::to_integer<std::size_t>(
                   this->receive_buffer.front()
                );
                const std::size_t version = first_byte >> 4;
                std::size_t header_size = (first_byte & 0x0F) * 4;
                if (
                   version != 4 || header_size < IPV4_MIN_HEADER_SIZE ||
                   header_size > bytes_received
                ) {
                    return std::nullopt;
                }

                return header_size;
            }
        }

        return std::nullopt;
    }

    std::unique_ptr<PacketInterpreter> build_interpreter(
       SocketKind socket_kind,
       common::AddressFamily family
    ) {
        switch (socket_kind) {
            case SocketKind::UDP:
                return std::make_unique<UDPPacketInterpreter>(family);
            case SocketKind::Raw:
                return std::make_unique<RawPacketInterpreter>(family);
        }

        throw IOException(
           make_error_code(IOErrorCode::NotImplemented),
           "No packet interpreter for this socket kind"
        );
    }

}  // namespace rudp::platform::io::internal::sys
