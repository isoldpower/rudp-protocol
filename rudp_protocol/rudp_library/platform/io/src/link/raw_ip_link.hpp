#pragma once

#include "./base/socket_link.hpp"

namespace rudp::platform::io::internal {

    class RawIPLink final : public SocketLink {
    public:
        explicit RawIPLink(const common::IPEndpoint& local_endpoint);
    };
}  // namespace rudp::platform::io::internal
