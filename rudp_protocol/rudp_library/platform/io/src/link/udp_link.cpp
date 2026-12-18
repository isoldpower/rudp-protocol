#include "./udp_link.hpp"

#include <rudp/platform/io/factories.hpp>

namespace rudp::platform::io {

    std::unique_ptr<NetworkLink> make_udp_link(
       const common::IPEndpoint& local_endpoint
    ) {
        return std::make_unique<internal::UdpLink>(local_endpoint);
    }

    internal::UdpLink::UdpLink(const common::IPEndpoint& local_endpoint)
        : SocketLink(
             sys::Socket::open_udp_socket(local_endpoint.get_family()),
             local_endpoint
          ) {}
}  // namespace rudp::platform::io
