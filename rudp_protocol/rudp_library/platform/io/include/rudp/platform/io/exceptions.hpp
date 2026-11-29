#pragma once

#include <string>

namespace rudp::platform::io {

    class IoException : public std::runtime_error {
    public:
        IoException(
           int status_code,
           const std::string& message,
           const std::string& docs_url
        );

        int get_status_code() const noexcept;
        virtual std::string get_manual_reference() const noexcept;
        const char* what() const noexcept override;

    private:
        int status_code;
        std::string coded_message;
        std::string docs_url;
    };

    class IoPermissionException : public IoException {
    public:
        IoPermissionException(int status_code, const std::string& message);
    };

    class IoInternalException : public IoException {
    public:
        IoInternalException(int status_code, const std::string& message);
    };

    class IoLimitException : public IoException {
    public:
        IoLimitException(int status_code, const std::string& message);
    };

    class IoMemoryException : public IoException {
    public:
        IoMemoryException(int status_code, const std::string& message);
    };

    class SocketException : public std::runtime_error {
    public:
        SocketException(uint8_t error_code, const std::string& message);

    private:
        std::string coded_message;
        uint8_t error_code;
    };

    class PollerException : public std::runtime_error {
    public:
        PollerException(uint8_t error_code, const std::string& message);

    private:
        std::string coded_message;
        uint8_t error_code;
    };
}  // namespace rudp::platform::io
