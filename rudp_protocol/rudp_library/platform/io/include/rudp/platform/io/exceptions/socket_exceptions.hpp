#pragma once

#include <iostream>
#include <string>

namespace rudp::platform::io::exceptions {

    class IoException : public std::runtime_error {
    public:
        IoException(
            int status_code,
            const std::string& message,
            const std::string& docs_url
        )
            : std::runtime_error(message)
            , status_code(status_code)
            , docs_url(docs_url) {
            this->coded_message = std::format(
                "{} {}: {}\n\t See details at: {}",
                "ERROR",
                std::to_string(status_code),
                message,
                docs_url
            );
        }

        int get_status_code() const noexcept {
            return status_code;
        }

        virtual std::string get_manual_reference() const noexcept {
            return this->docs_url;
        }

        const char* what() const noexcept override {
            return coded_message.c_str();
        }

    private:
        int status_code;
        std::string coded_message;
        std::string docs_url;
    };

    class IoPermissionException : public IoException {
    public:
        IoPermissionException(int status_code, const std::string& message)
            : IoException(
                  status_code,
                  message,
                  "https://man7.org/linux/man-pages/man2/socket.2.html"
              ) {}
    };

    class IoInternalException : public IoException {
    public:
        IoInternalException(int status_code, const std::string& message)
            : IoException(status_code, message, "Code implementations") {}
    };

    class IoLimitException : public IoException {
    public:
        IoLimitException(int status_code, const std::string& message)
            : IoException(
                  status_code,
                  message,
                  "https://www.kernel.org/doc/html/latest/admin-guide/sysctl/"
                  "fs.html#file-max-file-nr"
              ) {}
    };

    class IoMemoryException : public IoException {
    public:
        IoMemoryException(int status_code, const std::string& message)
            : IoException(
                  status_code,
                  message,
                  "https://man7.org/linux/man-pages/man2/socket.2.html",
              ) {}
    };
}  // namespace rudp::platform::io::exceptions
