#include <rudp/platform/io/link_poller.hpp>

namespace rudp::platform::io {

    PollerRegistration::PollerRegistration(
       LinkPoller* poller,
       NetworkLink& link
    )
        : poller(poller)
        , link(&link) {}

    PollerRegistration::~PollerRegistration() {
        if (this->poller) {
            this->poller->remove_from_bus(*link);
        }
    }

    PollerRegistration::PollerRegistration(PollerRegistration&& other) noexcept
        : poller(std::exchange(other.poller, nullptr))
        , link(other.link) {}

    PollerRegistration& PollerRegistration::operator=(
       PollerRegistration&& other
    ) noexcept {
        if (this != &other) {
            this->poller = std::exchange(other.poller, nullptr);
            this->link = other.link;
        }

        return *this;
    }

    LinkId LinkPoller::resolve_handle(NetworkLink& link) {
        return link.native_handle();
    }

}  // namespace rudp::platform::io
