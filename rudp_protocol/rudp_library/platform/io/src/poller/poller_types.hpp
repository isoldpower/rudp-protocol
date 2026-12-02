#pragma once

#include <cstddef>
#include <rudp/platform/io/link_poller.hpp>
#include <rudp/platform/io/network_link.hpp>

namespace rudp::platform::io {

    constexpr std::size_t EVENTS_BUFFER_WIDTH = 64;
    constexpr int WAKE_IDENTIFIER = -99;

    using kevent_t = struct kevent;
    using timespec_t = struct timespec;

    struct RegisteredEvent {
    public:
        LinkListener& reactions;
        NetworkLink& link;

        static RegisteredEvent from_listener(
           LinkListener& listener,
           NetworkLink& link
        );
    };

    struct PollTimeout {
    public:
        std::optional<timespec_t> timeout;

        static PollTimeout from_duration(
           std::optional<common::Duration> duration
        );

        [[nodiscard]] timespec_t* get();
    };

}  // namespace rudp::platform::io
