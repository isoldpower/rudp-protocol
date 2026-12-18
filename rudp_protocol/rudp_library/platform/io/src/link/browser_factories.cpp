#include <rudp/platform/io/exceptions.hpp>
#include <rudp/platform/io/factories.hpp>

namespace rudp::platform::io {

    std::unique_ptr<NetworkLink> make_udp_link(
       const common::IPEndpoint& /*local_endpoint*/
    ) {
        throw IOException(
           make_error_code(IOErrorCode::NotImplemented),
           "UDP links are not available in the browser"
        );
    }

    std::unique_ptr<NetworkLink> make_raw_link(
       const common::IPEndpoint& /*local_endpoint*/
    ) {
        throw IOException(
           make_error_code(IOErrorCode::NotImplemented),
           "Raw IP links are not available in the browser"
        );
    }
}  // namespace rudp::platform::io
