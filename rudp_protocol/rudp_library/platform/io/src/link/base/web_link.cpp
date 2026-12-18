#include "./web_link.hpp"

#include <rudp/platform/io/exceptions.hpp>

namespace rudp::platform::io::internal {

    namespace {
        [[noreturn]] void throw_not_implemented() {
            throw IOException(
               make_error_code(IOErrorCode::NotImplemented),
               "Browser links are not implemented yet"
            );
        }
    }  // namespace

    WebLink::WebLink(const common::NetworkEndpoint& local_endpoint)
        : local(local_endpoint) {}

    SendResult WebLink::send_message(
       const common::NetworkEndpoint& /*destination*/,
       const common::AnonymousEnvelopeSet& /*messages*/
    ) {
        throw_not_implemented();
    }

    ReceiveResult WebLink::try_receive() {
        throw_not_implemented();
    }

    std::size_t WebLink::max_payload() const {
        return SAFE_WEB_THROUGHPUT;
    }

    const common::NetworkEndpoint& WebLink::local_endpoint() const {
        return this->local;
    }
}  // namespace rudp::platform::io::internal
