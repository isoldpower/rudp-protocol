#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <rudp/common/endpoint.hpp>
#include <rudp/common/envelope.hpp>
#include <variant>

namespace rudp::platform::io::sys {

    enum class SocketErrorCode : uint8_t {
        FAILED_OPEN_SOCKET = 1,
        CANT_MODIFY_NONBLOCK = 2,
        UNSUPPORTED_ADDRESS_TYPE = 3,
        FAILED_TO_BIND = 4,
        IPV6_DUAL_PERSISTS = 5,
        PERMISSION_DENIED = 6,
        SOCKET_IS_BUSY = 7,
        SOCKET_AF_MISMATCH = 8,
        SOCKET_CANT_SEND = 9,
        SOCKET_FAILED_RECEIVE = 10,
        MUST_BE_BINDED = 11,

        UNKNOWN_SOCKET_ERROR = 255
    };

    enum class SocketKind : uint8_t { UDP = 0, Raw = 1 };

    constexpr std::size_t MAX_LINK_THROUGHPUT = 1500;
    constexpr std::size_t SAFE_LINK_THROUGHPUT = 1200;

    using NativeHandle = std::intptr_t;

    constexpr NativeHandle invalid_handle = -1;

    using EnvelopeReceiveBuffer = std::array<
       std::byte,
       std::bit_ceil(MAX_LINK_THROUGHPUT)
    >;

    constexpr uint8_t socket_error_cast(SocketErrorCode code) {
        return static_cast<uint8_t>(code);
    }

    struct SocketSendResult {
    public:
        bool is_sent;
        std::optional<SocketErrorCode> error_code;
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
        explicit SocketReceiveResult(SocketErrorCode error);

        static SocketReceiveResult no_data();
        static SocketReceiveResult with_data(const SocketPacket& packet);
        static SocketReceiveResult with_error(SocketErrorCode error);

        std::optional<SocketErrorCode> error() const;
        bool is_empty() const;
        const SocketPacket* as_data() const;

    private:
        std::variant<SocketPacket, SocketPacketNoData, SocketErrorCode> packet;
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
