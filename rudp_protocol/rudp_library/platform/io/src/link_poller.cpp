#include <rudp/platform/io/link_poller.hpp>
#include <utility>

namespace rudp::platform::io {

    LinkPoller::LinkPoller()
        : self_token(
             std::make_shared<detail::LinkPollerToken>(
                detail::LinkPollerToken{.source_ref = this}
             )
          ) {}

    PollerRegistration LinkPoller::make_registration(
       LinkId registrar_key,
       detail::Generation generation
    ) {
        return PollerRegistration(
           this->self_token,
           detail::RegistrationKey{
              .link_id = registrar_key,
              .generation = generation
           }
        );
    }

    std::weak_ptr<detail::LinkPollerToken> LinkPoller::
       liveness() const noexcept {
        return this->self_token;
    }

    PollerRegistration::PollerRegistration(
       std::weak_ptr<detail::LinkPollerToken> poller_token,
       detail::RegistrationKey registration
    )
        : poller_token(std::move(poller_token))
        , registration(registration) {}

    PollerRegistration::~PollerRegistration() {
        this->try_detach_link();
    }

    PollerRegistration::PollerRegistration(PollerRegistration&& other) noexcept
        : poller_token(std::move(other.poller_token))
        , registration(
             std::exchange(other.registration, detail::RegistrationKey::empty())
          ) {}

    PollerRegistration& PollerRegistration::operator=(
       PollerRegistration&& other
    ) noexcept {
        if (this != &other) {
            this->try_detach_link();
            this->registration = std::exchange(
               other.registration,
               detail::RegistrationKey::empty()
            );
            this->poller_token = std::move(other.poller_token);
        }

        return *this;
    }

    void PollerRegistration::try_detach_link() noexcept {
        if (
           auto token = this->poller_token.lock();
           token && this->registration.link_id != invalid_handle
        ) {
            token->source_ref->remove_from_bus(this->registration);
        }
    }

}  // namespace rudp::platform::io
