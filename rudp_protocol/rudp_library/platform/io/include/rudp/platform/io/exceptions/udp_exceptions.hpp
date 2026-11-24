#pragma once

#include <cstdint>
#include <string>

namespace rudp::platform::io::exceptions {

    enum class UdpExceptionCode : std::uint8_t {
        UNKNOWN_ADDRESS_TYPE = 0,
        ANONYMOUS_EXCEPTION = 255,
    };

    class UdpException : public std::runtime_error {
    public:
        UdpException(UdpExceptionCode error_code, const std::string& message);

    private:
        UdpExceptionCode error_code;
    };

    class UdpUnknownAddressException : public UdpException {
    public:
        UdpUnknownAddressException(const std::string& message);
    };
}  // namespace rudp::platform::io::exceptions
