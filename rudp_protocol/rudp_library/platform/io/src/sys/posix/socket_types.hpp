#pragma once

#include <sys/socket.h>
#include <sys/uio.h>

#include <array>
#include <cstdint>
#include <optional>
#include <rudp/common/envelope.hpp>
#include <span>

#include "../xplatform/native_socket_types.hpp"

namespace rudp::platform::io::internal::sys {

    constexpr std::size_t CONTROL_BUFFER_SIZE = 128;

    struct ReceivedIPPacket {
    public:
        DualAddress sender{};
        iovec buffer_vector{};
        alignas(cmsghdr) std::array<std::byte, CONTROL_BUFFER_SIZE> control{};
        msghdr message_header{};

        explicit ReceivedIPPacket(std::span<std::byte> buffer);

        [[nodiscard]] std::optional<common::IPEndpoint> destination(
           std::uint16_t local_port
        ) const;

        ~ReceivedIPPacket() = default;
        ReceivedIPPacket(const ReceivedIPPacket&) = delete;
        ReceivedIPPacket& operator=(const ReceivedIPPacket&) = delete;
        ReceivedIPPacket(ReceivedIPPacket&&) = delete;
        ReceivedIPPacket& operator=(ReceivedIPPacket&&) = delete;
    };

    struct SendIPPacket {
    public:
        std::array<iovec, common::MAX_ENVELOPE_SET_SIZE> buffer_vectors{};
        DualAddress destination{};
        msghdr message_header{};

        explicit SendIPPacket(
           const DualAddress& address,
           const common::AnonymousEnvelopeSet& messages
        );

        ~SendIPPacket() = default;
        SendIPPacket(const SendIPPacket&) = delete;
        SendIPPacket& operator=(const SendIPPacket&) = delete;
        SendIPPacket(SendIPPacket&&) = delete;
        SendIPPacket& operator=(SendIPPacket&&) = delete;
    };

    class SocketWorker {
    public:
        explicit SocketWorker(int socket_handle);
        virtual ~SocketWorker() = default;

        SocketWorker(const SocketWorker&) = delete;
        SocketWorker& operator=(const SocketWorker&) = delete;
        SocketWorker(SocketWorker&&) = delete;
        SocketWorker& operator=(SocketWorker&&) = delete;

        virtual DualAddress prepare_socket(
           const common::IPEndpoint& local_endpoint
        ) = 0;

        static DualAddress check_valid_address(
           std::optional<DualAddress> address
        );

        static void configure_descriptor(int socket_handle);

        static void enable_destination_info(
           int socket_handle,
           common::AddressFamily family
        );

    protected:
        int socket_handle;
    };

    class UDPSocketWorker : public SocketWorker {
    public:
        explicit UDPSocketWorker(int socket_handle);

        DualAddress prepare_socket(
           const common::IPEndpoint& local_endpoint
        ) override;

    private:
        bool enable_simplex_ipv6(DualAddress& address, int& error_code);
    };

    class RawSocketWorker : public SocketWorker {
    public:
        explicit RawSocketWorker(int socket_handle);

        DualAddress prepare_socket(
           const common::IPEndpoint& local_endpoint
        ) override;

    private:
        bool clear_all_ports(DualAddress& address);
    };

}  // namespace rudp::platform::io::internal::sys
