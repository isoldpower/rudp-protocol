#include <rudp/platform/io/factories.hpp>

#include "./base/socket_link.hpp"

namespace rudp::platform::io::detail {
    namespace {

        class RawIPLink final : public SocketLink {};
    }  // namespace

    std::unique_ptr<NetworkLink> __make_raw_link_unsafe(
        const common::NetworkEndpoint& local_endpoint
    ) {
        return {nullptr};
    }
}  // namespace rudp::platform::io::detail
