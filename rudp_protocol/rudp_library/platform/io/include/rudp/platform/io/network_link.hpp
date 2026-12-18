#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <rudp/common/endpoint.hpp>
#include <rudp/common/envelope.hpp>
#include <system_error>
#include <vector>

namespace rudp::platform::io {

    using NativeHandle = std::intptr_t;
    using LinkId = std::intptr_t;

    constexpr NativeHandle invalid_handle = -1;

    enum class SendStatus : std::uint8_t {
        Sent,
        WouldBlock,
        PeerUnreachable,
        MessageTooLarge,
        Failed,
    };

    struct SendResult {
    public:
        SendStatus status = SendStatus::Failed;
        std::error_code error;

        bool ok() const {
            return this->status == SendStatus::Sent;
        }
    };

    enum class ReceiveStatus : std::uint8_t {
        Received = 0,
        Empty = 1,
        Busy = 2,
        Closed = 3,
        Failed = 4,
    };

    struct ReceivedPacket {
    public:
        std::vector<std::byte> data;
        common::NetworkEndpoint sender;
        common::NetworkEndpoint receiver;
    };

    struct ReceiveResult {
    public:
        std::optional<ReceivedPacket> message;
        ReceiveStatus status = ReceiveStatus::Empty;
        std::error_code error;

        bool ok() const {
            return this->status == ReceiveStatus::Received;
        }
    };

    class NetworkLink {
    public:
        virtual ~NetworkLink() = default;
        NetworkLink() = default;

        NetworkLink(const NetworkLink&) = delete;
        NetworkLink& operator=(const NetworkLink&) = delete;
        NetworkLink(NetworkLink&&) = delete;
        NetworkLink& operator=(NetworkLink&&) = delete;

        virtual SendResult send_message(
           const common::NetworkEndpoint& destination,
           const common::AnonymousEnvelopeSet& message
        ) = 0;
        virtual ReceiveResult try_receive() = 0;

        virtual constexpr std::size_t max_payload() const = 0;

        virtual const common::NetworkEndpoint& local_endpoint() const = 0;

        virtual NativeHandle native_handle() const {
            return invalid_handle;
        }
    };
}  // namespace rudp::platform::io
