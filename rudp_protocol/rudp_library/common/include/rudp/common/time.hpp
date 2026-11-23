#pragma once

#include <chrono>
#include <cstdint>

namespace rudp::common {

    using Clock = std::chrono::steady_clock;
    using TimePoint = Clock::time_point;
    using Duration = std::chrono::microseconds;

    constexpr std::uint64_t to_microseconds(TimePoint time_point) {
        auto since_epoch = time_point.time_since_epoch();
        auto duration = std::chrono::duration_cast<Duration>(since_epoch);

        return duration.count();
    }

    constexpr TimePoint from_microseconds(std::uint64_t microseconds_count) {
        return TimePoint{std::chrono::duration_cast<Clock::duration>(
            Duration{microseconds_count}
        )};
    }
}  // namespace rudp::common
