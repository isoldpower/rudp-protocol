#pragma once

#include <cstddef>
#include <optional>
#include <rudp/common/endpoint.hpp>
#include <rudp/common/envelope.hpp>

#include "../socket_sys.hpp"

#if defined(_WIN32)
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <netinet/in.h>
#include <sys/socket.h>
#endif

namespace rudp::platform::io::sys {

    constexpr int IPPROTO_EXPERIMENTAL = 253;
    constexpr std::size_t UDP_HEADER_SIZE = 8;
    constexpr std::size_t HEADER_SIZE_IPV4 = 20;
    constexpr std::size_t HEADER_SIZE_IPV6 = 40;

    struct DualAddress {
    public:
        union {
            sockaddr_storage storage;
            sockaddr address;
            sockaddr_in ipv4;
            sockaddr_in6 ipv6;
        } container;
        socklen_t length;

        static std::optional<DualAddress> from_ip_endpoint(
           const common::IPEndpoint& endpoint
        );

        static common::IPEndpoint to_ip_endpoint(const DualAddress& address);
        common::IPEndpoint to_ip_endpoint() const;
    };

    class UDPPacketInterpreter : public PacketInterpreter {
    public:
        UDPPacketInterpreter(common::AddressFamily family);

        ResolvedSocketPacket resolve_buffer(
           std::size_t bytes_received
        ) const override;
    };

    class RawPacketInterpreter : public PacketInterpreter {
    public:
        RawPacketInterpreter(common::AddressFamily family);

        ResolvedSocketPacket resolve_buffer(
           std::size_t bytes_received
        ) const override;

    private:
        std::size_t get_header_length() const;
    };

    std::unique_ptr<PacketInterpreter> build_interpreter(
       SocketKind socket_kind,
       common::AddressFamily family
    ) noexcept;

}  // namespace rudp::platform::io::sys
