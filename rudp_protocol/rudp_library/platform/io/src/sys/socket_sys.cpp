#include "./socket_sys.hpp"

#include <utility>

namespace rudp::platform::io::internal::sys {

    PacketInterpreter::PacketInterpreter(common::AddressFamily family)
        : address_family(family)
        , receive_buffer({}) {}

    EnvelopeReceiveBuffer& PacketInterpreter::get_receiver() {
        return this->receive_buffer;
    }

    SocketSendResult::SocketSendResult(std::optional<SendError> failure)
        : failure(failure) {}

    SocketSendResult SocketSendResult::success() {
        return SocketSendResult(std::nullopt);
    }

    SocketSendResult SocketSendResult::with_error(
       SendErrorCode code,
       int system_error
    ) {
        return SocketSendResult(
           SendError{.code = code, .system_error = system_error}
        );
    }

    bool SocketSendResult::is_sent() const {
        return !this->failure.has_value();
    }

    const SendError* SocketSendResult::error() const {
        return this->failure.has_value() ? &*this->failure : nullptr;
    }

    SocketReceiveResult::SocketReceiveResult(Value value)
        : value(std::move(value)) {}

    SocketReceiveResult SocketReceiveResult::no_data() {
        return SocketReceiveResult(std::monostate{});
    }

    SocketReceiveResult SocketReceiveResult::with_data(
       const SocketPacket& packet
    ) {
        return SocketReceiveResult(packet);
    }

    SocketReceiveResult SocketReceiveResult::with_error(
       ReceiveErrorCode code,
       int system_error
    ) {
        return SocketReceiveResult(
           ReceiveError{.code = code, .system_error = system_error}
        );
    }

    bool SocketReceiveResult::is_empty() const {
        return std::holds_alternative<std::monostate>(this->value);
    }

    const SocketPacket* SocketReceiveResult::as_data() const {
        return std::get_if<SocketPacket>(&this->value);
    }

    const ReceiveError* SocketReceiveResult::error() const {
        return std::get_if<ReceiveError>(&this->value);
    }

    Socket::Socket(Socket&& other) noexcept
        : kind(other.kind)
        , family(other.family)
        , socket_handle(std::exchange(other.socket_handle, invalid_handle))
        , local(std::move(other.local))
        , interpreter(std::move(other.interpreter)) {}

    Socket& Socket::operator=(Socket&& other) noexcept {
        if (this != &other) {
            this->close_if_open();
            this->kind = other.kind;
            this->family = other.family;
            this->socket_handle = std::exchange(
               other.socket_handle,
               invalid_handle
            );
            this->local = std::move(other.local);
            this->interpreter = std::move(other.interpreter);
        }

        return *this;
    }

    Socket::~Socket() {
        this->close_if_open();
    }

    std::optional<common::IPEndpoint> Socket::get_local() const {
        return this->local;
    }

    bool Socket::bound() const {
        return this->local.has_value() && this->socket_handle != invalid_handle;
    }

    NativeHandle Socket::get_handle() const {
        return this->socket_handle;
    }
}  // namespace rudp::platform::io::internal::sys
