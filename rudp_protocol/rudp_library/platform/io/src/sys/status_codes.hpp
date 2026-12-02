#pragma once

#include <cstdint>

namespace rudp::platform::io::sys {

    enum class ReceiveErrorCode : uint8_t {
        Interrupted = 1,
        PeerUnreachable = 2,
        TooLarge = 3,

        Unknown = 255,
    };

    enum class SendErrorCode : uint8_t {
        WouldBlock = 1,
        Interrupted = 2,
        PeerUnreachable = 3,
        TooLarge = 4,

        Unknown = 255,
    };
}  // namespace rudp::platform::io::sys
