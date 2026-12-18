#pragma once

#include <array>
#include <cstddef>
#include <span>
#include <stdexcept>
#include <string_view>

namespace rudp::common {

    using AnonymousEnvelope = std::span<const std::byte>;
    using AnonymousEnvelopeSet = std::span<const AnonymousEnvelope>;

    template <std::size_t Count>
    using EnvelopeArray = std::array<AnonymousEnvelope, Count>;

    static constexpr std::size_t MAX_ENVELOPE_SET_SIZE = 8;

    constexpr bool is_set_within_boundary(const AnonymousEnvelopeSet& set) {
        return set.size() <= MAX_ENVELOPE_SET_SIZE;
    }

    template <std::size_t Length>
    auto enclose_text(
       const char (&literal)[Length]  // NOLINT(*-avoid-c-arrays)
    ) {
        return std::as_bytes(std::span{literal, Length - 1});
    }

    inline AnonymousEnvelope enclose_text(std::string_view text) {
        return std::as_bytes(std::span{text.data(), text.size()});
    }

    void enclose_text(std::string&&) = delete;

    template <typename... Texts>
    EnvelopeArray<sizeof...(Texts)> enclose_texts_in_set(Texts&&... texts) {
        return {enclose_text(std::forward<Texts>(texts))...};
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

    template <std::size_t ArraySize>
    AnonymousEnvelope enclose_in_envelope(
       const std::array<std::byte, ArraySize>& source_array
    ) {
        return enclose_in_envelope<ArraySize>(
           source_array,
           source_array.size(),
           0
        );
    }

    template <std::size_t... ArraySize>
    std::array<AnonymousEnvelope, sizeof...(ArraySize)> enclose_in_envelope_set(
       const std::array<std::byte, ArraySize>&... source_arrays
    ) {
        return {AnonymousEnvelope{source_arrays}...};
    }

    template <std::size_t... ArraySize>
    std::array<AnonymousEnvelope, sizeof...(ArraySize)> enclose_in_envelope_set(
       const std::array<char, ArraySize>&... source_arrays
    ) {
        return {AnonymousEnvelope{
           std::span{source_arrays.data(), source_arrays.size()},
        }...};
    }

    inline std::string_view unpack_to_string(AnonymousEnvelope& envelope) {
        return std::string_view{
           reinterpret_cast<const char*>(envelope.data()),
           envelope.size()
        };
    }

}  // namespace rudp::common
