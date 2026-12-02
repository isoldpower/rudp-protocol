#include "../sys/socket_sys.hpp"
#include "./base/socket_link.hpp"

namespace rudp::platform::io {
    namespace detail {

        class UdpLink final : public SocketLink {
        public:
            explicit UdpLink(const common::IPEndpoint& local_endpoint);

            ReceiveResult try_receive() override;
            SendResult send_message(
               const common::NetworkEndpoint& destination,
               const common::AnonymousEnvelopeSet& messages
            ) override;

            constexpr std::size_t max_payload() const override;
            const common::NetworkEndpoint& local_endpoint() const override;

        private:
            common::NetworkEndpoint local;
        };
    }  // namespace detail

    std::unique_ptr<NetworkLink> make_udp_link(
       const common::IPEndpoint& local_endpoint
    ) {
        return std::make_unique<detail::UdpLink>(local_endpoint);
    }

    detail::UdpLink::UdpLink(const common::IPEndpoint& local_endpoint)
        : SocketLink(sys::Socket::open_udp_socket(local_endpoint.get_family()))
        , local(local_endpoint) {
        this->binded_socket.bind_socket(local_endpoint);
        this->local = *this->binded_socket.get_local();
    }

    SendResult detail::UdpLink::send_message(
       const common::NetworkEndpoint& destination,
       const common::AnonymousEnvelopeSet& messages
    ) {
        if (!destination.is_ip()) {
            return SendResult{
               .status = SendStatus::PeerUnreachable,
               .error = {0, std::system_category()}
            };
        }

        auto send_result = this->binded_socket.send_over_socket(
           *destination.as_ip(),
           messages
        );

        if (send_result.is_sent()) {
            return SendResult{.status = SendStatus::Sent, .error = {}};
        } else {
            auto* error_result = send_result.error();
            return SendResult{
               .status = SendStatus::Failed,
               .error = {
                  static_cast<int>(error_result->error_code),
                  std::system_category()
               }
            };
        }
    }

    ReceiveResult detail::UdpLink::try_receive() {
        auto receive_result = this->binded_socket.receive_on_socket();

        if (receive_result.is_empty()) {
            return ReceiveResult{
               .message = std::nullopt,
               .status = ReceiveStatus::Empty,
               .error = {}
            };
        } else if (
           auto receive_error = receive_result.error();
           receive_error.has_value()
        ) {
            return ReceiveResult{
               .message = std::nullopt,
               .status = ReceiveStatus::Closed,
               .error = {
                  static_cast<int>(receive_error.value()),
                  std::system_category()
               }
            };
        }

        auto* receive_data = receive_result.as_data();
        return ReceiveResult{
           .message =
              ReceivedPacket{
                 .data = receive_data->receive_buffer.body_bytes,
                 .sender = receive_data->sender,
                 .receiver = receive_data->receiver
              },
           .status = ReceiveStatus::Received,
           .error = {}
        };
    }

    constexpr std::size_t detail::UdpLink::max_payload() const {
        return sys::SAFE_LINK_THROUGHPUT;
    }

    const common::NetworkEndpoint& detail::UdpLink::local_endpoint() const {
        return local;
    }

}  // namespace rudp::platform::io
