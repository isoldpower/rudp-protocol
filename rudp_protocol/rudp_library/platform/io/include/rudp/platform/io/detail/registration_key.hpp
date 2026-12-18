#pragma once

#include <cstdint>
#include <rudp/platform/io/network_link.hpp>

namespace rudp::platform::io {

    class LinkPoller;

    namespace detail {
        using Generation = std::uintptr_t;

        struct LinkPollerToken {
        public:
            LinkPoller* source_ref;
        };

        struct RegistrationKey {
        public:
            LinkId link_id;
            Generation generation;

            static RegistrationKey empty();
        };
    }  // namespace detail
}  // namespace rudp::platform::io
