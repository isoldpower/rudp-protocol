#pragma once

#include <array>
#include <cstddef>
#include <span>
#include <stdexcept>

namespace rudp::common {

    using AnonymousEnvelope = std::span<const std::byte>;
    using AnonymousEnvelopeSet = std::span<const AnonymousEnvelope>;

    static constexpr std::size_t MAX_ENVELOPE_SET_SIZE = 8;

    constexpr bool is_set_within_boundary(const AnonymousEnvelopeSet& set) {
        return set.size() <= MAX_ENVELOPE_SET_SIZE;
    }

    template <std::size_t ArraySize>
    AnonymousEnvelope enclose_in_envelope(
       const std::array<std::byte, ArraySize>& source_array,
       std::size_t desired_size,
       std::size_t from = 0
    ) {
        if (from > ArraySize || desired_size > ArraySize - from) {
            throw std::out_of_range(
               "Desired envelope size exceeds source buffer boundaries."
            );
        }

        return AnonymousEnvelope{source_array.data() + from, desired_size};
    }

}  // namespace rudp::common
