#include "./native_socket_types.hpp"

#include <format>
#include <stdexcept>

namespace rudp::platform::io::sys {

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
#if defined(__APPLE__) || defined(__FreeBSD__)
            address.container.ipv6.sin6_len = sizeof(sockaddr_in6);
#endif
            address.length = sizeof(sockaddr_in6);
        } else {
            return std::nullopt;
        }

        return std::move(address);
    }

    common::IPEndpoint DualAddress::to_ip_endpoint(const DualAddress& address) {
        return address.to_ip_endpoint();
    }

    common::IPEndpoint DualAddress::to_ip_endpoint() const {
        if (this->container.storage.ss_family == AF_INET) {
            sockaddr_in reference_addr = this->container.ipv4;

            return common::IPEndpoint(
               common::IPv4Endpoint{
                  .address_bytes = std::bit_cast<
                     decltype(common::IPv4Endpoint::address_bytes)
                  >(reference_addr.sin_addr.s_addr),
                  .port = ntohs(reference_addr.sin_port),
               }
            );
        }

        sockaddr_in6 reference_addr = this->container.ipv6;
        return common::IPEndpoint(
           common::IPv6Endpoint{
              .address_bytes = std::bit_cast<
                 decltype(common::IPv6Endpoint::address_bytes)
              >(reference_addr.sin6_addr),
              .port = ntohs(reference_addr.sin6_port),
           }
        );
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

            default:
                throw std::logic_error(
                   std::format(
                      "Encountered unimplemented socket kind: {}",
                      static_cast<uint8_t>(socket_kind)
                   )
                );
        }
    }

    UDPPacketInterpreter::UDPPacketInterpreter(common::AddressFamily family)
        : PacketInterpreter(family) {}

    std::optional<ResolvedSocketPacket> UDPPacketInterpreter::resolve_buffer(
       int bytes_received
    ) const {
        if (bytes_received < 0) {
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
       int bytes_received
    ) const {
        if (bytes_received < 0) {
            return std::nullopt;
        }

        const std::size_t header_size = this->get_header_length();
        return ResolvedSocketPacket{
           .header_bytes = common::enclose_in_envelope(
              this->receive_buffer,
              header_size,
              0
           ),
           .body_bytes = common::enclose_in_envelope(
              this->receive_buffer,
              bytes_received - header_size,
              header_size
           )
        };
    }

    std::size_t RawPacketInterpreter::get_header_length() const {
        switch (this->address_family) {
            case common::AddressFamily::IPv6: {
                return 0;
            }
            case common::AddressFamily::IPv4: {
                std::size_t first_byte = std::to_integer<std::size_t>(
                   this->receive_buffer[0]
                );

                std::size_t lower_four_bits = first_byte & 0x0F;
                return lower_four_bits * 4;
            }
            default: {
                throw std::logic_error(
                   "Unknown address family. Could not read its packet "
                   "structure."
                );
            }
        };
    }
}  // namespace rudp::platform::io::sys
