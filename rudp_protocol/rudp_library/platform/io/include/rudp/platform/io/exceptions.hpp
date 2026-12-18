#pragma once

#include <cstdint>
#include <string>
#include <system_error>
#include <type_traits>

namespace rudp::platform::io {

    enum class IOErrorCode : std::uint8_t {
        NotImplemented = 1,
        ContractViolation = 2,
        SocketInitialization = 3,
        SocketModification = 4,
        SocketBind = 5,
        SocketSend = 6,
        SocketReceive = 7,
        SocketCreate = 8,
        NotDefined = 9,
        NotReady = 10,
        OpenQueueFailure = 11,
        QueueRegistration = 12,
        QueueWait = 13,
        QueueMessageMalformed = 14,
        QueueWake = 15,
        PacketMalformed = 16,

        UnknownException = 255,
    };

    class IOErrorCategory : public std::error_category {
    public:
        const char* name() const noexcept override;
        std::string message(int error_code) const override;
        std::error_condition default_error_condition(
           int error_code
        ) const noexcept override;
    };

    const std::error_category& io_category() noexcept;
    std::error_code make_error_code(IOErrorCode error) noexcept;

    class IOException : public std::system_error {
    public:
        using std::system_error::system_error;
    };

    class SocketIOException : public IOException {
    public:
        SocketIOException(int source_errno, std::error_code code);
        SocketIOException(
           int source_errno,
           std::error_code code,
           const std::string& message
        );

        [[nodiscard]] int source_errno() const noexcept;
        [[nodiscard]] std::error_code system_code() const noexcept;

    private:
        int errno_value;
    };
}  // namespace rudp::platform::io

namespace std {
    template <>
    struct is_error_code_enum<rudp::platform::io::IOErrorCode> : true_type {};
}  // namespace std
