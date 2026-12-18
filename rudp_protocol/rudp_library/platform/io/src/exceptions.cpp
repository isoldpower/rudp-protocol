#include <format>
#include <optional>
#include <rudp/platform/io/exceptions.hpp>
#include <type_traits>
#include <utility>

namespace rudp::platform::io {
    namespace {
        // IOErrorCode is backed by a narrow integer, and static_cast from int
        // wraps modulo its range (257 -> 1). Reject such values up front so
        // they can never alias a real code.
        std::optional<IOErrorCode> to_io_error_code(int error_code) {
            if (!std::in_range<std::underlying_type_t<IOErrorCode>>(
                   error_code
                )) {
                return std::nullopt;
            }

            return static_cast<IOErrorCode>(error_code);
        }

        std::string build_socket_preamble(int source_errno) {
            return std::format("[Socket (ERRNO {})]", source_errno);
        }
    }  // namespace

    const char* IOErrorCategory::name() const noexcept {
        return "platform-io";
    }

    std::string IOErrorCategory::message(int error_code) const {
        const std::optional<IOErrorCode> code = to_io_error_code(error_code);
        if (!code.has_value()) {
            return "Unknown Platform IO error";
        }

        switch (*code) {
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

    std::error_condition IOErrorCategory::default_error_condition(
       int error_code
    ) const noexcept {
        const std::optional<IOErrorCode> code = to_io_error_code(error_code);
        if (!code.has_value()) {
            return {error_code, *this};
        }

        switch (*code) {
            case IOErrorCode::NotImplemented:
                return std::make_error_condition(
                   std::errc::function_not_supported
                );
            case IOErrorCode::ContractViolation:
            case IOErrorCode::NotReady:
                return std::make_error_condition(std::errc::invalid_argument);
            case IOErrorCode::NotDefined:
                return std::make_error_condition(
                   std::errc::bad_file_descriptor
                );
            case IOErrorCode::QueueMessageMalformed:
            case IOErrorCode::PacketMalformed:
                return std::make_error_condition(std::errc::bad_message);
            case IOErrorCode::SocketInitialization:
            case IOErrorCode::SocketModification:
            case IOErrorCode::SocketBind:
            case IOErrorCode::SocketSend:
            case IOErrorCode::SocketReceive:
            case IOErrorCode::SocketCreate:
            case IOErrorCode::OpenQueueFailure:
            case IOErrorCode::QueueRegistration:
            case IOErrorCode::QueueWait:
            case IOErrorCode::QueueWake:
            case IOErrorCode::UnknownException:
                break;
        }

        return {error_code, *this};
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
