#pragma once

#include <cstdint>

namespace rudp::platform::io::internal::sys {

    enum class ReceiveErrorCode : std::uint8_t {
        PeerUnreachable = 1,
        TooLarge = 2,
        Malformed = 3,

        Unknown = 255,
    };

    enum class SendErrorCode : std::uint8_t {
        WouldBlock = 1,
        PeerUnreachable = 2,
        TooLarge = 3,

        Unknown = 255,
    };
}  // namespace rudp::platform::io::internal::sys
