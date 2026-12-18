#include "./webrtc_link.hpp"

#include <rudp/platform/io/factories.hpp>

namespace rudp::platform::io {

    std::unique_ptr<NetworkLink> make_webrtc_link(
       const common::NetworkEndpoint& local_endpoint
    ) {
        return std::make_unique<internal::WebRTCLink>(local_endpoint);
    }

    internal::WebRTCLink::WebRTCLink(
       const common::NetworkEndpoint& local_endpoint
    )
        : WebLink(local_endpoint) {}
}  // namespace rudp::platform::io
