#include <gtest/gtest.h>

#include <limits>
#include <rudp/common/time.hpp>

using namespace rudp::common;

constexpr double TEN_IN_9 = 1'000'000'000;
constexpr double TEN_IN_6 = 1'000'000;
constexpr double TEN_IN_3 = 1'000;

TEST(FromMicrosends, BuildFromMicroseconds) {
    std::uint64_t source_microseconds = 9999;
    TimePoint point = from_microseconds(source_microseconds);

    EXPECT_EQ(
       point.time_since_epoch(),
       std::chrono::microseconds{source_microseconds}
    );
}

TEST(FromMicroseconds, NegativeMicroseconds) {
    int negative_microseconds = -1;
    TimePoint point = from_microseconds(negative_microseconds);
    std::uint64_t overflow = std::numeric_limits<std::uint64_t>::max();

    EXPECT_EQ(point.time_since_epoch(), std::chrono::microseconds{overflow});
}

TEST(ToMicroseconds, EpochTimeIsZero) {
    TimePoint epoch_point = TimePoint{
       std::chrono::duration_cast<Clock::duration>(Duration{0})
    };

    EXPECT_EQ(to_microseconds(epoch_point), 0);
}

TEST(ToMicroseconds, NegativeDurationPersists) {
    const int negative = -1;
    TimePoint epoch_point = TimePoint{
       std::chrono::duration_cast<Clock::duration>(Duration{negative})
    };

    EXPECT_EQ(to_microseconds(epoch_point), negative);
}

TEST(ToMicroseconds, MicrosecondsConsistent) {
    std::uint64_t microseconds = 9999;
    TimePoint epoch_point = TimePoint{
       std::chrono::duration_cast<Clock::duration>(Duration{microseconds})
    };

    EXPECT_EQ(to_microseconds(epoch_point), microseconds);
}

TEST(ToMicroseconds, CastsToMicroseconds) {
    std::uint64_t milliseconds = 10;
    TimePoint epoch_point = TimePoint{
       std::chrono::duration_cast<Clock::duration>(
          std::chrono::milliseconds{milliseconds}
       )
    };

    EXPECT_EQ(to_microseconds(epoch_point), milliseconds * 1000);
}

TEST(ToMicroseconds, RoundsAsFloor) {
    std::uint64_t nanoseconds = 10;
    std::uint64_t almost_mics = 999;
    std::uint64_t over_one_mics = 1010;
    TimePoint nanoseconds_point = TimePoint{
       std::chrono::duration_cast<Clock::duration>(
          std::chrono::nanoseconds{nanoseconds}
       )
    };
    TimePoint almost_mics_point = TimePoint{
       std::chrono::duration_cast<Clock::duration>(
          std::chrono::nanoseconds{almost_mics}
       )
    };
    TimePoint over_mics_point = TimePoint{
       std::chrono::duration_cast<Clock::duration>(
          std::chrono::nanoseconds{over_one_mics}
       )
    };

    EXPECT_EQ(to_microseconds(over_mics_point), 1);
    EXPECT_EQ(to_microseconds(almost_mics_point), 0);
    EXPECT_EQ(to_microseconds(nanoseconds_point), 0);
}

TEST(ToMilliseconds, EpochTimeIsZero) {
    TimePoint epoch_point = TimePoint{
       std::chrono::duration_cast<Clock::duration>(Duration{0})
    };

    EXPECT_EQ(to_milliseconds(epoch_point), 0);
}

TEST(ToMilliseconds, NegativeDurationPersists) {
    const int negative = -1000;
    TimePoint epoch_point = TimePoint{Duration{negative}};

    EXPECT_EQ(to_milliseconds(epoch_point), negative / 1000);
}

TEST(ToMilliseconds, MillisecondsConsistent) {
    std::uint64_t milliseconds = 999;
    TimePoint epoch_point = TimePoint{std::chrono::milliseconds{milliseconds}};

    EXPECT_EQ(to_milliseconds(epoch_point), milliseconds);
}

TEST(ToMilliseconds, CastsToMilliseconds) {
    std::uint64_t microseconds_count = 9000;
    TimePoint epoch_point = TimePoint{Duration{microseconds_count}};

    EXPECT_EQ(to_milliseconds(epoch_point), microseconds_count / 1000);
}

TEST(ToMilliseconds, RoundsAsFloor) {
    const std::uint64_t microseconds = 10;
    const std::uint64_t almost_int = 999;
    const std::uint64_t more_int = 1010;
    TimePoint from_microseconds = TimePoint{Duration{microseconds}};
    TimePoint from_almost_int = TimePoint{Duration{almost_int}};
    TimePoint from_more_int = TimePoint{Duration{more_int}};

    EXPECT_EQ(to_milliseconds(from_microseconds), 0);
    EXPECT_EQ(to_milliseconds(from_almost_int), 0);
    EXPECT_EQ(to_milliseconds(from_more_int), 1);
}

TEST(IntegrityScenarios, ToPointAndBackEqual) {
    const int microseconds_count = 999;
    const int negative_count = -1;
    TimePoint time_point = from_microseconds(microseconds_count);
    TimePoint negative_point = from_microseconds(negative_count);

    EXPECT_EQ(to_microseconds(time_point), microseconds_count);
    EXPECT_EQ(to_microseconds(negative_point), negative_count);
}

TEST(IntegrityScenarios, CapableOfUint64) {
    const std::uint64_t large_uint64 = -1;
    TimePoint time_point = from_microseconds(large_uint64);

    EXPECT_EQ(to_microseconds(time_point), large_uint64);
}

TEST(ToTimespec, FromZeroDuration) {
    Duration zero_duration{0};
    auto timespec = to_timespec(zero_duration);

    EXPECT_EQ(timespec.tv_sec, 0);
    EXPECT_EQ(timespec.tv_nsec, 0);
}

TEST(ToTimespec, ZeroDurationsEqual) {
    auto zero_mics = std::chrono::microseconds{0};
    auto zero_mills = std::chrono::milliseconds{0};

    auto mics_timespec = to_timespec(zero_mics);
    auto mills_timespec = to_timespec(zero_mills);
    EXPECT_EQ(mics_timespec.tv_nsec, mills_timespec.tv_nsec);
    EXPECT_EQ(mics_timespec.tv_sec, mills_timespec.tv_sec);
}

TEST(ToTimespec, PartialsConvertToNano) {
    int mills_count = 50;
    int micros_count = 30;
    auto some_mills = std::chrono::milliseconds{mills_count};
    auto some_mics = std::chrono::microseconds{micros_count};

    auto mixed_timespec = to_timespec(some_mills + some_mics);
    EXPECT_EQ(
       mixed_timespec.tv_nsec,
       (mills_count * TEN_IN_6) + (micros_count * TEN_IN_3)
    );
}

TEST(ToTimespec, PartialsWrapToSeconds) {
    int mills_count = 990;
    int micros_count = 11050;
    double nanosecs_count = (mills_count * TEN_IN_6) +
                            (micros_count * TEN_IN_3);
    int expected_sec = static_cast<int>(nanosecs_count / TEN_IN_9);
    int expected_nsec = static_cast<int>(
       nanosecs_count - (expected_sec * TEN_IN_9)
    );
    auto mills_partial = std::chrono::milliseconds(mills_count);
    auto micros_partial = std::chrono::microseconds(micros_count);

    auto mixed_timespec = to_timespec(mills_partial + micros_partial);
    EXPECT_EQ(mixed_timespec.tv_nsec, expected_nsec);
    EXPECT_EQ(mixed_timespec.tv_sec, expected_sec);
}

TEST(ToTimespec, NegativeValuesPersist) {
    auto mills_count = std::chrono::milliseconds{-1};
    auto micros_count = std::chrono::microseconds{-1};

    auto mixed_timespec = to_timespec(mills_count + micros_count);
    EXPECT_EQ(mixed_timespec.tv_nsec, (-1 * TEN_IN_3) + (-1 * TEN_IN_6));
}

TEST(ToTimespec, NegativesWrapToSeconds) {
    int mills_count = -990;
    int micros_count = -11050;
    double nanosecs_count = (mills_count * TEN_IN_6) +
                            (micros_count * TEN_IN_3);
    int expected_sec = static_cast<int>(nanosecs_count / TEN_IN_9);
    int expected_nsec = static_cast<int>(
       nanosecs_count - (expected_sec * TEN_IN_9)
    );
    auto mills_partial = std::chrono::milliseconds(mills_count);
    auto micros_partial = std::chrono::microseconds(micros_count);

    auto mixed_timespec = to_timespec(mills_partial + micros_partial);
    EXPECT_EQ(mixed_timespec.tv_nsec, expected_nsec);
    EXPECT_EQ(mixed_timespec.tv_sec, expected_sec);
}

TEST(ToTimespec, ResultNonConst) {
    auto timespec = to_timespec(std::chrono::milliseconds{990});
    timespec.tv_nsec += static_cast<std::time_t>(5 * TEN_IN_6);
    timespec.tv_sec += static_cast<std::time_t>(5);

    EXPECT_EQ(timespec.tv_nsec, 995 * TEN_IN_6);
    EXPECT_EQ(timespec.tv_sec, 5);
}
