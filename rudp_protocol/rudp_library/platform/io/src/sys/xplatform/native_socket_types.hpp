#pragma once

#include <cstddef>
#include <memory>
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

namespace rudp::platform::io::internal::sys {

    constexpr int IPPROTO_EXPERIMENTAL = 253;
    constexpr std::size_t IPV4_MIN_HEADER_SIZE = 20;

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

        [[nodiscard]] std::optional<common::IPEndpoint> to_ip_endpoint() const;
    };

    class UDPPacketInterpreter : public PacketInterpreter {
    public:
        explicit UDPPacketInterpreter(common::AddressFamily family);

        std::optional<ResolvedSocketPacket> resolve_buffer(
           std::size_t bytes_received
        ) const override;
    };

    class RawPacketInterpreter : public PacketInterpreter {
    public:
        explicit RawPacketInterpreter(common::AddressFamily family);

        std::optional<ResolvedSocketPacket> resolve_buffer(
           std::size_t bytes_received
        ) const override;

    private:
        std::optional<std::size_t> header_length(
           std::size_t bytes_received
        ) const;
    };

    std::unique_ptr<PacketInterpreter> build_interpreter(
       SocketKind socket_kind,
       common::AddressFamily family
    );

}  // namespace rudp::platform::io::internal::sys
