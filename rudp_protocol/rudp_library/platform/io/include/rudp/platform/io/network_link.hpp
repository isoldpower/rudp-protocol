#pragma once

#include <rudp/common/endpoint.hpp>
#include <rudp/common/envelope.hpp>
#include <rudp/common/time.hpp>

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
        Received = 0,
        Empty = 1,
        Busy = 2,
        Closed = 3,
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

    using NativeHandle = std::intptr_t;
    using LinkId = std::intptr_t;

    constexpr NativeHandle invalid_handle = -1;

    class NetworkLink {
    public:
        virtual ~NetworkLink() = default;
        NetworkLink() = default;

        virtual SendResult send_message(
           const common::NetworkEndpoint& destination,
           const common::AnonymousEnvelopeSet& message
        ) = 0;
        virtual ReceiveResult try_receive() = 0;

        virtual constexpr std::size_t max_payload() const = 0;
        virtual const common::NetworkEndpoint& local_endpoint() const = 0;

    private:
        virtual NativeHandle native_handle() const {
            return invalid_handle;
        }
        friend class LinkPoller;
    };
}  // namespace rudp::platform::io
