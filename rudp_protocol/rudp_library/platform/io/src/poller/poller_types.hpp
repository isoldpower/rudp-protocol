#pragma once

#include <cstddef>
#include <functional>
#include <optional>
#include <rudp/platform/io/detail/registration_key.hpp>
#include <rudp/platform/io/link_poller.hpp>
#include <rudp/platform/io/network_link.hpp>
#include <unordered_map>

namespace rudp::platform::io::internal {

    constexpr std::size_t EVENTS_BUFFER_WIDTH = 64;

    struct RegisteredEvent {
    public:
        std::reference_wrapper<LinkListener> reactions;
        std::reference_wrapper<NetworkLink> link;
        detail::Generation generation;
    };

    class PollerRegistrar {
    public:
        using Dictionary = std::unordered_map<LinkId, RegisteredEvent>;

        struct Diff {
        public:
            Dictionary::iterator inserted;
            std::optional<RegisteredEvent> previous;
        };

        Diff register_event(
           LinkId link_id,
           NetworkLink& link,
           LinkListener& listener
        );

        void rollback(const Diff& diff) noexcept;

        bool unregister(const detail::RegistrationKey& registration) noexcept;

        RegisteredEvent* find(LinkId link_id) noexcept;

    private:
        detail::Generation counter{1};
        Dictionary entries;
    };

}  // namespace rudp::platform::io::internal
