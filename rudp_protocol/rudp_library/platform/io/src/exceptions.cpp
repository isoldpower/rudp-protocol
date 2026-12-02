#include <format>
#include <rudp/platform/io/exceptions.hpp>

namespace rudp::platform::io {
    namespace {
        constexpr std::string build_socket_preamble(int source_errno) {
            return std::format("[Socket (ERRNO {})]", source_errno);
        }
    }  // namespace

    const char* IOErrorCategory::name() const noexcept {
        return "platform-io";
    }

    std::string IOErrorCategory::message(int error_code) const {
        switch (static_cast<IOErrorCode>(error_code)) {
            case IOErrorCode::UnknownException:
            default:
                return "Unknown Platform IO error";
        }
    }

    const std::error_category& io_category() noexcept {
        static IOErrorCategory instance;
        return instance;
    }

    std::error_code make_error_code(IOErrorCode error) noexcept {
        return {static_cast<int>(error), io_category()};
    }

    SocketIOException::SocketIOException(int source_errno, std::error_code code)
        : IOException(code, build_socket_preamble(source_errno)) {}

    SocketIOException::SocketIOException(
       int source_errno,
       std::error_code code,
       std::string message
    )
        : IOException(code, build_socket_preamble(source_errno) + message) {}
}  // namespace rudp::platform::io
