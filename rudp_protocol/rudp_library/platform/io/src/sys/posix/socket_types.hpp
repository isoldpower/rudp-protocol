#pragma once

#include <fcntl.h>

#include <rudp/common/envelope.hpp>
#include <rudp/platform/io/exceptions.hpp>
#include <span>

#include "../xplatform/native_socket_types.hpp"

namespace rudp::platform::io::sys {

    struct ReceivedIPPacket {
    public:
        DualAddress sender{};
        iovec buffer_vector{};
        msghdr message_header{};

        explicit ReceivedIPPacket(std::span<std::byte> buffer);

        ReceivedIPPacket(const ReceivedIPPacket&) = delete;
        ReceivedIPPacket& operator=(const ReceivedIPPacket&) = delete;
    };

    struct SendIPPacket {
    public:
        std::array<iovec, common::MAX_ENVELOPE_SET_SIZE> buffer_vectors{};
        DualAddress destination{};
        msghdr message_header{};

        explicit SendIPPacket(
           DualAddress& address,
           const common::AnonymousEnvelopeSet& messages
        );

        SendIPPacket(const SendIPPacket&) = delete;
        SendIPPacket& operator=(const SendIPPacket&) = delete;
    };

    class SocketWorker {
    public:
        explicit SocketWorker(int socket_handle);
        virtual ~SocketWorker() = default;

        virtual DualAddress prepare_socket(
           const common::IPEndpoint& local_endpoint
        ) = 0;

        static DualAddress check_valid_address(
           std::optional<DualAddress> address
        );

        static void modify_socket_nonblock(int socket_handle);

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

}  // namespace rudp::platform::io::sys
