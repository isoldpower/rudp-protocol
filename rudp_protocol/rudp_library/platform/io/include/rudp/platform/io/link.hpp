#pragma once

#include <cstdint>
#include <optional>
#include <rudp/common/endpoint.hpp>
#include <rudp/common/envelope.hpp>
#include <rudp/common/time.hpp>

#ifdef _WIN32
#include <winsock2.h>
using SocketType = SOCKET;
#else
#include <fcntl.h>
#include <unistd.h>
using SocketType = int;
#endif

namespace rudp::platform::io {

    class LinkListener;
    class NetworkLink;

    using NativeHandle = std::intptr_t;

    struct ReceivedPacket {
    public:
        common::AnonymousEnvelope data;
        common::NetworkEndpoint sender;
        common::NetworkEndpoint receiver;
    };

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

    struct ExposedNetworkLink {
    public:
        NativeHandle handle;
        NetworkLink& link;

        bool operator==(const ExposedNetworkLink& other) {
            return this->handle == other.handle;
        }
    };

    class LinkPoller {
    public:
        virtual ~LinkPoller() = default;

        virtual void add_to_bus(
            ExposedNetworkLink link,
            LinkListener& listener
        ) = 0;
        virtual void remove_from_bus(NativeHandle link) = 0;
        virtual void wait(std::optional<common::Duration> timeout) = 0;
    };

    class LinkListener {
    public:
        virtual ~LinkListener() = default;

        virtual void on_readable(NetworkLink& source_link) = 0;
        virtual void on_error(
            NetworkLink& source_link,
            std::error_code error_code
        ) = 0;
    };

    class NetworkLink {
    public:
        virtual ~NetworkLink() = default;

        virtual SendResult send_message(
            const common::NetworkEndpoint& destination,
            const common::AnonymousEnvelopeSet& message
        ) = 0;
        virtual std::optional<ReceivedPacket> try_receive() = 0;

        virtual void attach_to(LinkPoller& poller, LinkListener& listener) = 0;
        virtual void detach() = 0;

        virtual constexpr std::size_t max_payload() const = 0;
        virtual const common::NetworkEndpoint& local_endpoint() const = 0;
    };
}  // namespace rudp::platform::io
