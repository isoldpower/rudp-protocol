#include "./webtransport_link.hpp"

#include <rudp/platform/io/factories.hpp>

namespace rudp::platform::io {

    std::unique_ptr<NetworkLink> make_webtransport_link(
       const common::NetworkEndpoint& local_endpoint
    ) {
        return std::make_unique<internal::WebTransportLink>(local_endpoint);
    }

    internal::WebTransportLink::WebTransportLink(
       const common::NetworkEndpoint& local_endpoint
    )
        : WebLink(local_endpoint) {}
}  // namespace rudp::platform::io
