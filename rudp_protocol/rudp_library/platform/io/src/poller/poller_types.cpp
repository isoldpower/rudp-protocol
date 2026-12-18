#include "./poller_types.hpp"

namespace rudp::platform::io::internal {

    PollerRegistrar::Diff PollerRegistrar::register_event(
       LinkId link_id,
       NetworkLink& link,
       LinkListener& listener
    ) {
        std::optional<RegisteredEvent> previous = std::nullopt;
        if (const RegisteredEvent* existing = this->find(link_id)) {
            previous = *existing;
        }

        auto [iterator, inserted] = this->entries.insert_or_assign(
           link_id,
           RegisteredEvent{
              .reactions = listener,
              .link = link,
              .generation = this->counter++
           }
        );

        return Diff{.inserted = iterator, .previous = previous};
    }

    void PollerRegistrar::rollback(const Diff& diff) noexcept {
        if (diff.previous.has_value()) {
            diff.inserted->second = *diff.previous;
        } else {
            this->entries.erase(diff.inserted);
        }
    }

    bool PollerRegistrar::unregister(
       const detail::RegistrationKey& registration
    ) noexcept {
        auto iterator = this->entries.find(registration.link_id);
        if (
           iterator == this->entries.end() ||
           iterator->second.generation != registration.generation
        ) {
            return false;
        }

        this->entries.erase(iterator);
        return true;
    }

    RegisteredEvent* PollerRegistrar::find(LinkId link_id) noexcept {
        auto iterator = this->entries.find(link_id);
        return iterator == this->entries.end() ? nullptr : &iterator->second;
    }

}  // namespace rudp::platform::io::internal
