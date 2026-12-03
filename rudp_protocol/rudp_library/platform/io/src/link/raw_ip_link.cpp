#include "./raw_ip_link.hpp"

#include <rudp/platform/io/factories.hpp>

namespace rudp::platform::io {

    std::unique_ptr<NetworkLink> make_raw_link(
       const common::IPEndpoint& local_endpoint
    ) {
        return std::make_unique<internal::RawIPLink>(local_endpoint);
    }

    internal::RawIPLink::RawIPLink(const common::IPEndpoint& local_endpoint)
        : SocketLink(
             sys::Socket::open_raw_socket(local_endpoint.get_family()),
             local_endpoint
          ) {}
}  // namespace rudp::platform::io
