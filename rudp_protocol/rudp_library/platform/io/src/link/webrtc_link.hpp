#pragma once

#include "./base/web_link.hpp"

namespace rudp::platform::io::internal {

    class WebRTCLink final : public WebLink {
    public:
        explicit WebRTCLink(const common::NetworkEndpoint& local_endpoint);
    };
}  // namespace rudp::platform::io::internal
