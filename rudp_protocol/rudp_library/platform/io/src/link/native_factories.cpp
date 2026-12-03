#include <rudp/platform/io/exceptions.hpp>
#include <rudp/platform/io/factories.hpp>

namespace rudp::platform::io {

    std::unique_ptr<NetworkLink> make_webrtc_link(
       const common::NetworkEndpoint& /*local_endpoint*/
    ) {
        throw IOException(
           make_error_code(IOErrorCode::NotImplemented),
           "WebRTC links are only available in the browser"
        );
    }

    std::unique_ptr<NetworkLink> make_webtransport_link(
       const common::NetworkEndpoint& /*local_endpoint*/
    ) {
        throw IOException(
           make_error_code(IOErrorCode::NotImplemented),
           "WebTransport links are only available in the browser"
        );
    }
}  // namespace rudp::platform::io
