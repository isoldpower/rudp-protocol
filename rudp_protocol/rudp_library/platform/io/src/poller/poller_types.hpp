#pragma once

#include <cstdint>

namespace rudp::platform::io {

    enum class PollerErrorCode : uint8_t {
        NOT_ENOUGH_MEMORY = 0,
        NO_PERMISSION = 1,
        IDENTIFIER_MISMATCH = 2,
        MEMORY_CORRUPTION = 3,
        CREATE_EVENT_ERROR = 4,
        NOT_REGISTERED = 5,
        DELETE_EVENT_ERROR = 6,
        RECEIVED_ERROR_FLAG = 7,
        WAIT_FAILED = 8,
        ALREADY_REGISTERED = 9,
        WAKE_BIND_FAILED = 10,
        COULDNT_WAKE = 11,

        UNKNOWN_ERROR = 255
    };

    constexpr uint8_t poller_error_cast(PollerErrorCode error_code) {
        return static_cast<uint8_t>(error_code);
    }
}  // namespace rudp::platform::io
