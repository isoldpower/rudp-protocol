#include "./poller_types.hpp"

namespace rudp::platform::io {

    RegisteredEvent RegisteredEvent::from_listener(
       LinkListener& listener,
       NetworkLink& link
    ) {
        return RegisteredEvent{.reactions = listener, .link = link};
    }

    PollTimeout PollTimeout::from_duration(
       std::optional<common::Duration> duration
    ) {
        if (duration.has_value()) {
            timespec_t wait_timeout;
            common::Duration timeout_value = duration.value();
            wait_timeout = common::to_timespec(timeout_value);

            return PollTimeout{.timeout = wait_timeout};
        }

        return PollTimeout{.timeout = std::nullopt};
    }

    timespec_t* PollTimeout::get() {
        return timeout.has_value() ? &*this->timeout : nullptr;
    }
}  // namespace rudp::platform::io
