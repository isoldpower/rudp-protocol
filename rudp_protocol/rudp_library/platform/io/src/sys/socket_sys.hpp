#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <rudp/common/endpoint.hpp>
#include <rudp/common/envelope.hpp>
#include <rudp/common/time.hpp>

#include "./status_codes.hpp"

namespace rudp::platform::io::sys {

    constexpr std::size_t MAX_LINK_THROUGHPUT = 1500;
    constexpr std::size_t SAFE_LINK_THROUGHPUT = 1200;

    enum class SocketKind : uint8_t { UDP = 0, Raw = 1 };

    using NativeHandle = std::intptr_t;

    constexpr NativeHandle invalid_handle = -1;

    using EnvelopeReceiveBuffer = std::array<
       std::byte,
       std::bit_ceil(MAX_LINK_THROUGHPUT)
    >;

    struct SuccessSend {
    public:
        bool is_sent = true;
        common::TimePoint sent_at;
    };

    struct ErrorSend {
    public:
        bool is_sent = false;
        SendErrorCode error_code;
    };

    struct SocketSendResult {
    public:
        explicit SocketSendResult(const SuccessSend& data);
        explicit SocketSendResult(const ErrorSend& data);

        static SocketSendResult with_error(SendErrorCode error_code);
        static SocketSendResult with_success(common::TimePoint sent_at);

        const ErrorSend* error() const;
        const SuccessSend* success() const;

        bool is_sent() const;

    private:
        std::variant<SuccessSend, ErrorSend> real_value;
    };

    struct ResolvedSocketPacket {
    public:
        common::AnonymousEnvelope header_bytes;
        common::AnonymousEnvelope body_bytes;
    };

    struct SocketPacket {
    public:
        common::IPEndpoint sender;
        common::IPEndpoint receiver;
        ResolvedSocketPacket receive_buffer;
    };

    class PacketInterpreter {
    public:
        virtual ~PacketInterpreter() = default;
        explicit PacketInterpreter(common::AddressFamily family);

        virtual ResolvedSocketPacket resolve_buffer(
           std::size_t bytes_received
        ) const = 0;

        EnvelopeReceiveBuffer& get_receiver();

    protected:
        const common::AddressFamily address_family;
        EnvelopeReceiveBuffer receive_buffer;
    };

    struct SocketPacketNoData {};

    class SocketReceiveResult {
    public:
        explicit SocketReceiveResult(const SocketPacket& packet);
        explicit SocketReceiveResult(SocketPacketNoData);
        explicit SocketReceiveResult(ReceiveErrorCode error_code);

        static SocketReceiveResult no_data();
        static SocketReceiveResult with_data(const SocketPacket& packet);
        static SocketReceiveResult with_error(ReceiveErrorCode error_code);

        std::optional<ReceiveErrorCode> error() const;
        bool is_empty() const;
        const SocketPacket* as_data() const;

    private:
        std::variant<SocketPacket, SocketPacketNoData, ReceiveErrorCode> packet;
    };

    class Socket {
    public:
        Socket() = delete;
        ~Socket();

        Socket(Socket&& other) noexcept;
        Socket& operator=(Socket&& other) noexcept;
        Socket(const Socket&) = delete;
        Socket& operator=(const Socket&) = delete;

        static Socket open_udp_socket(common::AddressFamily family);
        static Socket open_raw_socket(common::AddressFamily family);

        void bind_socket(const common::IPEndpoint& local);
        SocketSendResult send_over_socket(
           const common::IPEndpoint& destination,
           const common::AnonymousEnvelopeSet& message_pieces
        );
        SocketReceiveResult receive_on_socket();

        void close_if_open();

        [[nodiscard]] NativeHandle get_handle() const;
        [[nodiscard]] std::optional<common::IPEndpoint> get_local() const;
        [[nodiscard]] bool binded() const;

    private:
        SocketKind kind;
        common::AddressFamily family;
        NativeHandle socket_handle = invalid_handle;

        std::optional<common::IPEndpoint> local;
        std::unique_ptr<PacketInterpreter> interpreter;

        Socket(
           SocketKind kind,
           NativeHandle handle,
           common::AddressFamily family
        );
    };
}  // namespace rudp::platform::io::sys
