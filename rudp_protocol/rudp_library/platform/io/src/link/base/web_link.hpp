#pragma once

#include <cstddef>
#include <rudp/platform/io/network_link.hpp>

namespace rudp::platform::io::internal {

    constexpr std::size_t SAFE_WEB_THROUGHPUT = 1200;

    class WebLink : public NetworkLink {
    public:
        explicit WebLink(const common::NetworkEndpoint& local_endpoint);

        SendResult send_message(
           const common::NetworkEndpoint& destination,
           const common::AnonymousEnvelopeSet& messages
        ) override;
        ReceiveResult try_receive() override;

        std::size_t max_payload() const override;
        const common::NetworkEndpoint& local_endpoint() const override;

    private:
        common::NetworkEndpoint local;
    };
}  // namespace rudp::platform::io::internal
