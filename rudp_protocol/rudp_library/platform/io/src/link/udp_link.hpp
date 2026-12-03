#pragma once

#include "./base/socket_link.hpp"

namespace rudp::platform::io::internal {

    class UdpLink final : public SocketLink {
    public:
        explicit UdpLink(const common::IPEndpoint& local_endpoint);
    };
}  // namespace rudp::platform::io::internal
