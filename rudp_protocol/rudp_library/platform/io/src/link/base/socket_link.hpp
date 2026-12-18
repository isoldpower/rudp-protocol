#pragma once

#include <rudp/platform/io/network_link.hpp>

#include "../../sys/socket_sys.hpp"

namespace rudp::platform::io::internal {

    class SocketLink : public NetworkLink {
    public:
        SocketLink(
           sys::Socket socket,
           const common::IPEndpoint& local_endpoint
        );

        SendResult send_message(
           const common::NetworkEndpoint& destination,
           const common::AnonymousEnvelopeSet& messages
        ) override;
        ReceiveResult try_receive() override;

        std::size_t max_payload() const override;
        const common::NetworkEndpoint& local_endpoint() const override;
        NativeHandle native_handle() const override;

    private:
        sys::Socket bound_socket;
        common::NetworkEndpoint local;
    };
}  // namespace rudp::platform::io::internal
