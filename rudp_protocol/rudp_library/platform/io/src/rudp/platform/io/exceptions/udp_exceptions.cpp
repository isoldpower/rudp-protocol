#include <rudp/platform/io/exceptions/udp_exceptions.hpp>

namespace rudp::platform::io::exceptions {

    UdpException::UdpException(
        UdpExceptionCode error_code,
        const std::string& message
    )
        : std::runtime_error(message)
        , error_code(error_code) {}

    UdpUnknownAddressException::UdpUnknownAddressException(
        const std::string& message
    )
        : UdpException(UdpExceptionCode::UNKNOWN_ADDRESS_TYPE, message) {}
}  // namespace rudp::platform::io::exceptions
