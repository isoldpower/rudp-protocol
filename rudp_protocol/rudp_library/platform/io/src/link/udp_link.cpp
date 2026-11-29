#include <netinet/in.h>

#include "../sys/socket_sys.hpp"
#include "./base/socket_link.hpp"

namespace rudp::platform::io::detail {
    namespace {

        class UdpLink final : public SocketLink {
        public:
            explicit UdpLink(const common::IPEndpoint& local_endpoint)
                : SocketLink(
                     sys::Socket::open_udp_socket(local_endpoint.get_family())
                  )
                , local(local_endpoint) {
                this->binded_socket.bind_socket(local_endpoint);
                this->local = *this->binded_socket.get_local();
            }

            SendResult send_message(
               const common::NetworkEndpoint& destination,
               const common::AnonymousEnvelopeSet& messages
            ) override {
                if (!destination.is_ip()) {
                    return SendResult{
                       .status = SendStatus::PeerUnreachable,
                       .error = {0, std::system_category()}
                    };
                }

                auto ip_destination = destination.as_ip();
                auto send_result = this->binded_socket.send_over_socket(
                   *ip_destination,
                   messages
                );

                if (send_result.is_sent) {
                    return SendResult{.status = SendStatus::Sent, .error = {}};
                } else {
                    return SendResult{
                       .status = SendStatus::Failed,
                       .error = {
                          static_cast<int>(*send_result.error_code),
                          std::system_category()
                       }
                    };
                }
            }

            ReceiveResult try_receive() override {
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

            constexpr std::size_t max_payload() const override {
                return sys::SAFE_LINK_THROUGHPUT;
            }

            const common::NetworkEndpoint& local_endpoint() const override {
                return local;
            }

        private:
            common::NetworkEndpoint local;
        };
    }  // namespace

    std::unique_ptr<NetworkLink> __make_udp_link_unsafe(
       const common::IPEndpoint& local_endpoint
    ) {
        return std::make_unique<UdpLink>(local_endpoint);
    }
}  // namespace rudp::platform::io::detail
