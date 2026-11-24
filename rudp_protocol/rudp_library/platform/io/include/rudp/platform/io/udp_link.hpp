#pragma once

#include <sys/socket.h>
#if defined(__has_include) && __has_include(<unistd.h>)
#include <netinet/in.h>
#include <unistd.h>
#elif defined(_WIN32)
#include <winsock2.h>
#endif

#include <cstddef>
#include <rudp/common/endpoint.hpp>
#include <rudp/platform/io/link.hpp>

namespace rudp::platform::io {

    constexpr std::size_t MAX_LINK_THROUGHPUT = 1500;
    constexpr std::size_t SAFE_LINK_THROUGHPUT = 1200;
    constexpr std::size_t UDP_HEADER_SIZE = 8;
    constexpr std::size_t HEADER_SIZE_IPV4 = 20;
    constexpr std::size_t HEADER_SIZE_IPV6 = 40;

    struct DualAddress {
    public:
        union {
            sockaddr_storage storage;
            sockaddr address;
            sockaddr_in ipv4;
            sockaddr_in6 ipv6;
        } container;
        socklen_t length;
    };

    struct ReceivedUdpPacket {
    public:
        DualAddress sender{};
        iovec buffer_vector{};
        msghdr message_header{};

        explicit ReceivedUdpPacket(std::span<std::byte> buffer)
            : buffer_vector{
                  .iov_base = buffer.data(),
                  .iov_len = buffer.size(),
              }
            , message_header{
                  .msg_name = &sender.container.storage,
                  .msg_namelen = sizeof(sender.container.storage),
                  .msg_iov = &buffer_vector,
                  .msg_iovlen = 1,
              } {}

        ReceivedUdpPacket(const ReceivedUdpPacket&) = delete;
        ReceivedUdpPacket& operator=(const ReceivedUdpPacket&) = delete;
    };

    class UdpLink : public NetworkLink {
    public:
        explicit UdpLink(const common::NetworkEndpoint& endpoint);
        ~UdpLink() override;

        UdpLink(const UdpLink&) = delete;
        UdpLink& operator=(const UdpLink&) = delete;
        UdpLink(UdpLink&& other) noexcept;
        UdpLink& operator=(UdpLink&&) = delete;

        SendResult send_message(
            const common::NetworkEndpoint& destination,
            const common::AnonymousEnvelopeSet& messages
        ) override;
        std::optional<ReceivedPacket> try_receive() override;

        void attach_to(LinkPoller& poller, LinkListener& listener) override;
        void detach() override;

        constexpr std::size_t max_payload() const override;
        const common::NetworkEndpoint& local_endpoint() const override;

    private:
        SocketType open_socket;
        DualAddress local_binded;
        const common::NetworkEndpoint& ref_endpoint;

        bool modify_socket_nonblock(SocketType target_socket);
        void throw_socket_error(int error_code);

        common::NetworkEndpoint build_endpoint(const DualAddress& address);
        DualAddress build_dual_address(const common::NetworkEndpoint& endpoint);
        msghdr build_send_header(
            DualAddress& address,
            const common::AnonymousEnvelopeSet& messages
        );
    };
}  // namespace rudp::platform::io
