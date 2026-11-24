#include <iostream>
#include <rudp/platform/io/exceptions/socket_exceptions.hpp>

namespace rudp::platform::io::exceptions {

    IoException::IoException(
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

    int IoException::get_status_code() const noexcept {
        return status_code;
    }

    std::string IoException::get_manual_reference() const noexcept {
        return this->docs_url;
    }

    const char* IoException::what() const noexcept {
        return coded_message.c_str();
    }

    IoPermissionException::IoPermissionException(
        int status_code,
        const std::string& message
    )
        : IoException(
              status_code,
              message,
              "https://man7.org/linux/man-pages/man2/socket.2.html"
          ) {}

    IoInternalException::IoInternalException(
        int status_code,
        const std::string& message
    )
        : IoException(status_code, message, "Code implementations") {}

    IoLimitException::IoLimitException(
        int status_code,
        const std::string& message
    )
        : IoException(
              status_code,
              message,
              "https://www.kernel.org/doc/html/latest/admin-guide/sysctl/"
              "fs.html#file-max-file-nr"
          ) {}

    IoMemoryException::IoMemoryException(
        int status_code,
        const std::string& message
    )
        : IoException(
              status_code,
              message,
              "https://man7.org/linux/man-pages/man2/socket.2.html"
          ) {}

}  // namespace rudp::platform::io::exceptions
