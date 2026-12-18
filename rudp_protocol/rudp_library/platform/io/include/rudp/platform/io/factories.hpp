#pragma once

#include <memory>
#include <rudp/common/endpoint.hpp>
#include <rudp/platform/io/link_poller.hpp>
#include <rudp/platform/io/network_link.hpp>

namespace rudp::platform::io {

    std::unique_ptr<NetworkLink> make_udp_link(
       const common::IPEndpoint& local_endpoint
    );

    std::unique_ptr<NetworkLink> make_raw_link(
       const common::IPEndpoint& local_endpoint
    );

    std::unique_ptr<NetworkLink> make_webrtc_link(
       const common::NetworkEndpoint& local_endpoint
    );

    std::unique_ptr<NetworkLink> make_webtransport_link(
       const common::NetworkEndpoint& local_endpoint
    );

    std::unique_ptr<LinkPoller> make_link_poller();
}  // namespace rudp::platform::io
