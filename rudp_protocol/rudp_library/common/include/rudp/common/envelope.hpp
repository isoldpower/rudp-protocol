#pragma once

#include <cstddef>
#include <span>

namespace rudp::common {

    using AnonymousEnvelope = std::span<const std::byte>;
    using AnonymousEnvelopeSet = std::span<const AnonymousEnvelope>;

    static constexpr std::size_t MAX_ENVELOPE_SET_SIZE = 8;

    constexpr bool is_set_within_boundary(const AnonymousEnvelopeSet& set) {
        return set.size() <= MAX_ENVELOPE_SET_SIZE;
    }

}  // namespace rudp::common
