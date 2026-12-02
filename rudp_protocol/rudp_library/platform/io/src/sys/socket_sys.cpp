#include "./socket_sys.hpp"

namespace rudp::platform::io::sys {

    PacketInterpreter::PacketInterpreter(common::AddressFamily family)
        : address_family(family)
        , receive_buffer({}) {}

    EnvelopeReceiveBuffer& PacketInterpreter::get_receiver() {
        return this->receive_buffer;
    }

    SocketSendResult::SocketSendResult(const SuccessSend& data)
        : real_value(data) {}
    SocketSendResult::SocketSendResult(const ErrorSend& data)
        : real_value(data) {}

    SocketSendResult SocketSendResult::with_error(SendErrorCode error_code) {
        return SocketSendResult(ErrorSend{.error_code = error_code});
    }
    SocketSendResult SocketSendResult::with_success(common::TimePoint sent_at) {
        return SocketSendResult(SuccessSend{.sent_at = sent_at});
    }

    const ErrorSend* SocketSendResult::error() const {
        return std::get_if<ErrorSend>(&this->real_value);
    }

    const SuccessSend* SocketSendResult::success() const {
        return std::get_if<SuccessSend>(&this->real_value);
    }

    bool SocketSendResult::is_sent() const {
        auto retrieve_sent = [](auto& result) { return result.is_sent; };

        return std::visit(retrieve_sent, this->real_value);
    }

    SocketReceiveResult::SocketReceiveResult(const SocketPacket& packet)
        : packet(packet) {}

    SocketReceiveResult::SocketReceiveResult(SocketPacketNoData)
        : packet(SocketPacketNoData{}) {}

    SocketReceiveResult::SocketReceiveResult(ReceiveErrorCode error)
        : packet(error) {}

    SocketReceiveResult SocketReceiveResult::no_data() {
        return SocketReceiveResult{SocketPacketNoData{}};
    }

    SocketReceiveResult SocketReceiveResult::with_data(
       const SocketPacket& packet
    ) {
        return SocketReceiveResult{packet};
    }

    SocketReceiveResult SocketReceiveResult::with_error(
       ReceiveErrorCode error
    ) {
        return SocketReceiveResult{error};
    }

    std::optional<ReceiveErrorCode> SocketReceiveResult::error() const {
        if (auto* e = std::get_if<ReceiveErrorCode>(&this->packet)) {
            return *e;
        }

        return std::nullopt;
    }

    bool SocketReceiveResult::is_empty() const {
        return std::holds_alternative<SocketPacketNoData>(this->packet);
    }

    const SocketPacket* SocketReceiveResult::as_data() const {
        return std::get_if<SocketPacket>(&this->packet);
    }

    Socket::Socket(Socket&& other) noexcept
        : socket_handle(std::exchange(other.socket_handle, invalid_handle))
        , kind(other.kind)
        , family(other.family)
        , local(std::move(other.local))
        , interpreter(std::move(other.interpreter)) {}

    Socket& Socket::operator=(Socket&& other) noexcept {
        if (this != &other) {
            this->close_if_open();
            this->socket_handle = std::exchange(
               other.socket_handle,
               invalid_handle
            );
            this->kind = other.kind;
            this->family = other.family;
            this->local = std::move(other.local);
            this->interpreter = std::move(other.interpreter);
        }

        return *this;
    }

    Socket::~Socket() {
        this->close_if_open();
    }
}  // namespace rudp::platform::io::sys
