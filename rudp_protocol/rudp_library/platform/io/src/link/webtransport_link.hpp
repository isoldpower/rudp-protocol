#pragma once

#include "./base/web_link.hpp"

namespace rudp::platform::io::internal {

    class WebTransportLink final : public WebLink {
    public:
        explicit WebTransportLink(
           const common::NetworkEndpoint& local_endpoint
        );
    };
}  // namespace rudp::platform::io::internal
