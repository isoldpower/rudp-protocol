#include <format>
#include <rudp/platform/io/exceptions.hpp>

namespace rudp::platform::io {
    namespace {
        std::string build_socket_preamble(int source_errno) {
            return std::format("[Socket (ERRNO {})]", source_errno);
        }
    }  // namespace

    const char* IOErrorCategory::name() const noexcept {
        return "platform-io";
    }

    std::string IOErrorCategory::message(int error_code) const {
        switch (static_cast<IOErrorCode>(error_code)) {
            case IOErrorCode::NotImplemented:
                return "Operation is not implemented on this platform";
            case IOErrorCode::ContractViolation:
                return "Caller violated the API contract";
            case IOErrorCode::SocketInitialization:
                return "Socket initialization failed";
            case IOErrorCode::SocketModification:
                return "Failed to change socket options";
            case IOErrorCode::SocketBind:
                return "Failed to bind socket";
            case IOErrorCode::SocketSend:
                return "Failed to send over socket";
            case IOErrorCode::SocketReceive:
                return "Failed to receive on socket";
            case IOErrorCode::SocketCreate:
                return "Failed to create socket";
            case IOErrorCode::NotDefined:
                return "Object is not initialized";
            case IOErrorCode::NotReady:
                return "Object is not ready for this operation";
            case IOErrorCode::OpenQueueFailure:
                return "Failed to open event queue";
            case IOErrorCode::QueueRegistration:
                return "Failed to register link in event queue";
            case IOErrorCode::QueueWait:
                return "Failed to wait on event queue";
            case IOErrorCode::QueueMessageMalformed:
                return "Event queue reported a malformed event";
            case IOErrorCode::QueueWake:
                return "Failed to wake event queue";
            case IOErrorCode::PacketMalformed:
                return "Received packet is malformed";
            case IOErrorCode::UnknownException:
                break;
        }

        return "Unknown Platform IO error";
    }

    const std::error_category& io_category() noexcept {
        static const IOErrorCategory instance;
        return instance;
    }

    std::error_code make_error_code(IOErrorCode error) noexcept {
        return {static_cast<int>(error), io_category()};
    }

    SocketIOException::SocketIOException(int source_errno, std::error_code code)
        : IOException(code, build_socket_preamble(source_errno))
        , errno_value(source_errno) {}

    SocketIOException::SocketIOException(
       int source_errno,
       std::error_code code,
       const std::string& message
    )
        : IOException(code, build_socket_preamble(source_errno) + " " + message)
        , errno_value(source_errno) {}

    int SocketIOException::source_errno() const noexcept {
        return this->errno_value;
    }

    std::error_code SocketIOException::system_code() const noexcept {
        return {this->errno_value, std::system_category()};
    }
}  // namespace rudp::platform::io
