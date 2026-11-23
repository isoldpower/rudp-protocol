#pragma once

#include <sys/socket.h>

#include <cstddef>
#include <rudp/common/endpoint.hpp>
#include <rudp/platform/io/link.hpp>

namespace rudp::platform::io {

    struct DualAddress {
    public:
        union {
            sockaddr_storage storage;
            sockaddr address;
            sockaddr_in ipv4;
            sockaddr_in6 ipv6;
        } container;
        socklen_t length;
    };

    class UdpLink : public NetworkLink {
    public:
        UdpLink();

        void send_message(
            const common::NetworkEndpoint& destination,
            const common::AnonymousEnvelopeSet& messages
        ) override;
        std::optional<ReceivedPacket> try_receive() override;

        void attach_to(LinkPoller& poller, LinkListener& listener) override;
        void detach() override;

        std::size_t max_payload() override;
        common::NetworkEndpoint local_endpoint() override;

    private:
        int open_socket;
        DualAddress local_binded;

        void throw_socket_error(int error_code);
        DualAddress build_dual_address(const common::NetworkEndpoint& endpoint);
        msghdr build_message_header(
            DualAddress& address,
            const common::AnonymousEnvelopeSet& messages
        );
    };
}  // namespace rudp::platform::io
