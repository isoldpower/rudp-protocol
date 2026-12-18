#include "./socket_link.hpp"

#include <optional>
#include <rudp/platform/io/exceptions.hpp>
#include <utility>
#include <vector>

namespace rudp::platform::io::internal {

    namespace {
        sys::Socket bind_to(
           sys::Socket socket,
           const common::IPEndpoint& local
        ) {
            socket.bind_socket(local);
            return socket;
        }

        SendStatus to_send_status(sys::SendErrorCode code) {
            switch (code) {
                case sys::SendErrorCode::WouldBlock:
                    return SendStatus::WouldBlock;
                case sys::SendErrorCode::PeerUnreachable:
                    return SendStatus::PeerUnreachable;
                case sys::SendErrorCode::TooLarge:
                    return SendStatus::MessageTooLarge;
                case sys::SendErrorCode::Unknown:
                    break;
            }

            return SendStatus::Failed;
        }

        std::error_code to_error_code(const sys::ReceiveError& error) {
            if (error.system_error != 0) {
                return {error.system_error, std::system_category()};
            }

            return make_error_code(IOErrorCode::PacketMalformed);
        }

        common::IPEndpoint bound_endpoint(const sys::Socket& socket) {
            std::optional<common::IPEndpoint> endpoint = socket.get_local();
            if (!endpoint.has_value()) {
                throw IOException(
                   make_error_code(IOErrorCode::NotReady),
                   "Socket has no local endpoint after bind"
                );
            }

            return *endpoint;
        }
    }  // namespace

    SocketLink::SocketLink(
       sys::Socket socket,
       const common::IPEndpoint& local_endpoint
    )
        : bound_socket(bind_to(std::move(socket), local_endpoint))
        , local(bound_endpoint(this->bound_socket)) {}

    SendResult SocketLink::send_message(
       const common::NetworkEndpoint& destination,
       const common::AnonymousEnvelopeSet& messages
    ) {
        const common::IPEndpoint* ip_destination = destination.as_ip();
        if (ip_destination == nullptr) {
            return SendResult{
               .status = SendStatus::PeerUnreachable,
               .error = std::make_error_code(
                  std::errc::address_family_not_supported
               ),
            };
        }

        const sys::SocketSendResult send_result = this->bound_socket
                                                     .send_over_socket(
                                                        *ip_destination,
                                                        messages
                                                     );
        if (send_result.is_sent()) {
            return SendResult{.status = SendStatus::Sent, .error = {}};
        }

        const sys::SendError* error = send_result.error();
        return SendResult{
           .status = to_send_status(error->code),
           .error = {error->system_error, std::system_category()},
        };
    }

    ReceiveResult SocketLink::try_receive() {
        auto receive_result = this->bound_socket.receive_on_socket();

        if (receive_result.is_empty()) {
            return ReceiveResult{
               .message = std::nullopt,
               .status = ReceiveStatus::Empty,
               .error = {}
            };
        }

        if (const sys::ReceiveError* error = receive_result.error()) {
            return ReceiveResult{
               .message = std::nullopt,
               .status = ReceiveStatus::Failed,
               .error = to_error_code(*error),
            };
        }

        const sys::SocketPacket* packet = receive_result.as_data();
        const common::AnonymousEnvelope body = packet->receive_buffer
                                                  .body_bytes;
        return ReceiveResult{
           .message =
              ReceivedPacket{
                 .data = std::vector<std::byte>(body.begin(), body.end()),
                 .sender = packet->sender,
                 .receiver = packet->receiver,
              },
           .status = ReceiveStatus::Received,
           .error = {},
        };
    }

    std::size_t SocketLink::max_payload() const {
        return sys::SAFE_LINK_THROUGHPUT;
    }

    const common::NetworkEndpoint& SocketLink::local_endpoint() const {
        return this->local;
    }

    NativeHandle SocketLink::native_handle() const {
        return this->bound_socket.get_handle();
    }
}  // namespace rudp::platform::io::internal
