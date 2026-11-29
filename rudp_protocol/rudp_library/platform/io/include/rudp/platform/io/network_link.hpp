#pragma once

#include <rudp/common/endpoint.hpp>
#include <rudp/common/envelope.hpp>
#include <rudp/common/time.hpp>

namespace rudp::platform::io {

    class LinkPoller;
    class LinkListener;

}  // namespace rudp::platform::io

namespace rudp::platform::io {

    enum class SendStatus : uint8_t {
        Sent,
        WouldBlock,
        PeerUnreachable,
        MessageTooLarge,
        Failed,
    };

    struct SendResult {
    public:
        SendStatus status;
        std::error_code error;

        bool ok() const {
            return this->status == SendStatus::Sent;
        }
    };

    enum class ReceiveStatus : uint8_t {
        Received,
        Empty,
        Busy,
        Closed,
    };

    struct ReceivedPacket {
    public:
        common::AnonymousEnvelope data;
        common::NetworkEndpoint sender;
        common::NetworkEndpoint receiver;
    };

    struct ReceiveResult {
    public:
        std::optional<ReceivedPacket> message;
        ReceiveStatus status;
        std::error_code error;

        bool ok() const {
            return this->status == ReceiveStatus::Received;
        }
    };

    using LinkId = std::intptr_t;

    class NetworkLink {
    public:
        virtual ~NetworkLink() = default;

        virtual SendResult send_message(
           const common::NetworkEndpoint& destination,
           const common::AnonymousEnvelopeSet& message
        ) = 0;
        virtual ReceiveResult try_receive() = 0;

        virtual void attach_to(LinkPoller& poller, LinkListener& listener) = 0;
        virtual void detach() = 0;

        virtual LinkId identifier() const = 0;
        virtual constexpr std::size_t max_payload() const = 0;
        virtual const common::NetworkEndpoint& local_endpoint() const = 0;
    };
}  // namespace rudp::platform::io
