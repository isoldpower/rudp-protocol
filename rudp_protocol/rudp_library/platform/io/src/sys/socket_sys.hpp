#pragma once

#include <array>
#include <bit>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <rudp/common/endpoint.hpp>
#include <rudp/common/envelope.hpp>
#include <rudp/platform/io/network_link.hpp>
#include <variant>

#include "./status_codes.hpp"

namespace rudp::platform::io::internal::sys {

    constexpr std::size_t MAX_LINK_THROUGHPUT = 1500;
    constexpr std::size_t SAFE_LINK_THROUGHPUT = 1200;

    enum class SocketKind : std::uint8_t { UDP = 0, Raw = 1 };

    using EnvelopeReceiveBuffer = std::array<
       std::byte,
       std::bit_ceil(MAX_LINK_THROUGHPUT)
    >;

    struct SendError {
    public:
        SendErrorCode code;
        int system_error;
    };

    class SocketSendResult {
    public:
        static SocketSendResult success();
        static SocketSendResult with_error(
           SendErrorCode code,
           int system_error
        );

        [[nodiscard]] bool is_sent() const;
        [[nodiscard]] const SendError* error() const;

    private:
        explicit SocketSendResult(std::optional<SendError> failure);

        std::optional<SendError> failure;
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

    struct ReceiveError {
    public:
        ReceiveErrorCode code;
        int system_error;
    };

    class PacketInterpreter {
    public:
        virtual ~PacketInterpreter() = default;
        explicit PacketInterpreter(common::AddressFamily family);

        PacketInterpreter(const PacketInterpreter&) = delete;
        PacketInterpreter& operator=(const PacketInterpreter&) = delete;
        PacketInterpreter(PacketInterpreter&&) = delete;
        PacketInterpreter& operator=(PacketInterpreter&&) = delete;

        virtual std::optional<ResolvedSocketPacket> resolve_buffer(
           std::size_t bytes_received
        ) const = 0;

        EnvelopeReceiveBuffer& get_receiver();

    protected:
        common::AddressFamily address_family;
        EnvelopeReceiveBuffer receive_buffer{{}};
    };

    class SocketReceiveResult {
    public:
        static SocketReceiveResult no_data();
        static SocketReceiveResult with_data(const SocketPacket& packet);
        static SocketReceiveResult with_error(
           ReceiveErrorCode code,
           int system_error
        );

        [[nodiscard]] bool is_empty() const;
        [[nodiscard]] const SocketPacket* as_data() const;
        [[nodiscard]] const ReceiveError* error() const;

    private:
        using Value = std::variant<std::monostate, SocketPacket, ReceiveError>;

        explicit SocketReceiveResult(Value value);

        Value value;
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
           const common::IPEndpoint& endpoint,
           const common::AnonymousEnvelopeSet& message_pieces
        ) const;

        SocketReceiveResult receive_on_socket();

        void close_if_open() noexcept;

        [[nodiscard]] NativeHandle get_handle() const;
        [[nodiscard]] std::optional<common::IPEndpoint> get_local() const;
        [[nodiscard]] bool bound() const;

    private:
        SocketKind kind;
        common::AddressFamily family;
        NativeHandle socket_handle = invalid_handle;

        std::optional<common::IPEndpoint> local;
        std::unique_ptr<PacketInterpreter> interpreter;

        Socket(
           SocketKind kind,
           common::AddressFamily family,
           NativeHandle handle
        );
    };
}  // namespace rudp::platform::io::internal::sys
