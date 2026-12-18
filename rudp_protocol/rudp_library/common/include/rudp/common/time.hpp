#pragma once

#include <chrono>
#include <cstdint>
#include <ctime>

namespace rudp::common {

    using Clock = std::chrono::steady_clock;
    using TimePoint = Clock::time_point;
    using Duration = std::chrono::microseconds;
    using DurationMs = std::chrono::milliseconds;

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

    constexpr std::uint64_t to_milliseconds(TimePoint time_point) {
        auto since_epoch = time_point.time_since_epoch();
        auto duration = std::chrono::duration_cast<DurationMs>(since_epoch);

        return duration.count();
    }

    constexpr std::timespec to_timespec(Duration duration) {
        auto seconds = std::chrono::duration_cast<std::chrono::seconds>(
           duration
        );
        auto nanoseconds = std::chrono::duration_cast<std::chrono::nanoseconds>(
           duration - seconds
        );

        return std::timespec{
           .tv_sec = static_cast<std::time_t>(seconds.count()),
           .tv_nsec = static_cast<long>(nanoseconds.count()),
        };
    }
}  // namespace rudp::common
