#include <sys/event.h>
#include <sys/time.h>
#include <sys/types.h>
#include <unistd.h>

#include <cerrno>
#include <memory>
#include <optional>
#include <rudp/platform/io/exceptions.hpp>
#include <rudp/platform/io/factories.hpp>
#include <rudp/platform/io/link_poller.hpp>

#include "../poller_types.hpp"

namespace rudp::platform::io {
    namespace detail {

        using LinkHandleResolver = std::function<LinkId(NetworkLink&)>;
        using RegistrarDictionary = std::unordered_map<LinkId, RegisteredEvent>;
        using RegistrarIterator = RegistrarDictionary::iterator;

        class PollerRegistrar {
        public:
            PollerRegistrar(LinkHandleResolver resolver);

            RegistrarIterator register_event(
               NetworkLink& link,
               LinkListener& listener
            );

            std::optional<RegistrarIterator> unregister(
               RegistrarIterator iterator
            );
            std::optional<RegistrarIterator> unregister(LinkId identificator);

            std::optional<RegistrarIterator> find_by_id(LinkId identificator);

        private:
            LinkHandleResolver resolver;
            RegistrarDictionary registrar_map{};
        };

        class KqueuePoller final : public LinkPoller {
        public:
            ~KqueuePoller() override;
            KqueuePoller();

            KqueuePoller(const KqueuePoller&) = delete;
            KqueuePoller& operator=(const KqueuePoller&) = delete;

            [[nodiscard]] PollerRegistration add_to_bus(
               NetworkLink& link,
               LinkListener& listener
            ) override;
            void wait(std::optional<common::Duration> timeout) override;
            void wake() override;

        private:
            int kqueue_handle;
            std::array<kevent_t, EVENTS_BUFFER_WIDTH> events_buffer{};
            std::unique_ptr<PollerRegistrar> registrar;

            void remove_from_bus(NetworkLink& link) noexcept override;

            void add_wake_trigger();
            void try_handle_message(kevent_t& received);
            LinkHandleResolver build_handle_resolver();
            void close_if_open();
            int open_kqueue();
        };
    }  // namespace detail

    std::unique_ptr<LinkPoller> make_link_poller() {
        return std::make_unique<detail::KqueuePoller>();
    }

    detail::PollerRegistrar::PollerRegistrar(
       std::function<LinkId(NetworkLink&)> resolver
    )
        : resolver(resolver) {}

    detail::RegistrarIterator detail::PollerRegistrar::register_event(
       NetworkLink& link,
       LinkListener& listener
    ) {
        auto [iterator, success] = this->registrar_map.emplace(
           this->resolver(link),
           RegisteredEvent(RegisteredEvent::from_listener(listener, link))
        );

        if (!success) {
            throw IOException(
               make_error_code(IOErrorCode::QueueRegistration),
               "Related link is already registered in the poller"
            );
        }

        return iterator;
    }

    std::optional<detail::RegistrarIterator> detail::PollerRegistrar::
       unregister(detail::RegistrarIterator iterator) {
        auto erased = this->registrar_map.erase(iterator);
        if (erased == this->registrar_map.end()) {
            return std::nullopt;
        }

        return erased;
    }

    std::optional<detail::RegistrarIterator> detail::PollerRegistrar::
       unregister(LinkId identificator) {
        auto iterator = this->registrar_map.find(identificator);
        if (iterator == this->registrar_map.end()) {
            return std::nullopt;
        }

        return this->unregister(iterator);
    }

    std::optional<detail::RegistrarIterator> detail::PollerRegistrar::
       find_by_id(LinkId identificator) {
        auto iterator = this->registrar_map.find(identificator);
        if (iterator == this->registrar_map.end()) {
            return std::nullopt;
        }

        return iterator;
    }

    detail::KqueuePoller::~KqueuePoller() {
        this->close_if_open();
    }

    detail::KqueuePoller::KqueuePoller() {
        try {
            this->kqueue_handle = this->open_kqueue();
            this->registrar = std::make_unique<detail::PollerRegistrar>(
               this->build_handle_resolver()
            );
            this->add_wake_trigger();
        } catch (...) {
            this->close_if_open();
            throw;
        }
    }

    PollerRegistration detail::KqueuePoller::add_to_bus(
       NetworkLink& link,
       LinkListener& listener
    ) {
        auto iterator = this->registrar->register_event(link, listener);
        kevent_t event{};
        EV_SET(&event, iterator->first, EVFILT_READ, EV_ADD, 0, 0, nullptr);

        if (kevent(this->kqueue_handle, &event, 1, nullptr, 0, nullptr) < 0) {
            this->registrar->unregister(iterator);
            throw SocketIOException(
               errno,
               make_error_code(IOErrorCode::QueueRegistration),
               "Couldnt attach kevent to kqueue socket"
            );
        }

        return PollerRegistration(this, link);
    }

    void detail::KqueuePoller::remove_from_bus(NetworkLink& link) noexcept {
        auto identifier = this->resolve_handle(link);
        auto iterator = this->registrar->unregister(identifier);
        if (!iterator.has_value()) {
            return;
        }

        auto& [link_id, _] = *iterator.value();
        kevent_t event{};
        EV_SET(&event, link_id, EVFILT_READ, EV_DELETE, 0, 0, nullptr);
        ::kevent(this->kqueue_handle, &event, 1, nullptr, 0, nullptr);
    }

    void detail::KqueuePoller::wait(std::optional<common::Duration> timeout) {
        auto poll_timeout = PollTimeout::from_duration(timeout);
        int events_count = ::kevent(
           this->kqueue_handle,
           nullptr,
           0,
           this->events_buffer.data(),
           this->events_buffer.size(),
           poll_timeout.get()
        );

        int wait_error = errno;
        if (events_count < 0 && wait_error != EINTR) {
            throw SocketIOException(
               wait_error,
               make_error_code(IOErrorCode::QueueWait),
               "Error occured while trying to receive message on socket"
            );
        }

        for (int i = 0; i < events_count; i++) {
            auto event_object = this->events_buffer[i];
            if (event_object.filter == EVFILT_USER) {
                continue;
            }

            this->try_handle_message(event_object);
        }
    }

    void detail::KqueuePoller::wake() {
        kevent_t event{};
        EV_SET(
           &event,
           WAKE_IDENTIFIER,
           EVFILT_USER,
           0,
           NOTE_TRIGGER,
           0,
           nullptr
        );

        if (::kevent(this->kqueue_handle, &event, 1, nullptr, 0, nullptr) < 0) {
            throw SocketIOException(
               errno,
               make_error_code(IOErrorCode::QueueWake),
               "Failed to wake the kqueue poller. Event was not sent"
            );
        }
    }

    void detail::KqueuePoller::add_wake_trigger() {
        kevent_t event{};
        EV_SET(
           &event,
           WAKE_IDENTIFIER,
           EVFILT_USER,
           EV_ADD | EV_CLEAR,
           0,
           0,
           nullptr
        );

        if (::kevent(this->kqueue_handle, &event, 1, nullptr, 0, nullptr) < 0) {
            throw SocketIOException(
               errno,
               make_error_code(IOErrorCode::QueueWake),
               "Error occured while trying to bind wake signal to kqueue"
            );
        }
    }

    detail::LinkHandleResolver detail::KqueuePoller::build_handle_resolver() {
        return [this](auto&&... args) {
            return this->resolve_handle(std::forward<decltype(args)>(args)...);
        };
    }

    void detail::KqueuePoller::try_handle_message(kevent_t& received) {
        auto message_id = static_cast<LinkId>(received.ident);
        auto iterator = this->registrar->find_by_id(message_id);
        if (!iterator.has_value()) {
            return;
        }

        auto& [link_id, event] = *iterator.value();
        if (received.flags & EV_ERROR) {
            event.reactions.on_error(
               event.link,
               make_error_code(IOErrorCode::QueueMessageMalformed)
            );
        } else if (received.flags & EV_EOF) {
            event.reactions.on_interrupted(event.link);
        } else if (received.filter == EVFILT_READ) {
            event.reactions.on_readable(event.link);
        }
    }

    void detail::KqueuePoller::close_if_open() {
        if (this->kqueue_handle != -1) {
            ::close(this->kqueue_handle);
            this->kqueue_handle = -1;
        }
    }

    int detail::KqueuePoller::open_kqueue() {
        int open_code = kqueue();
        if (open_code < 0) {
            throw SocketIOException(
               errno,
               make_error_code(IOErrorCode::OpenQueueFailure),
               "Error occured while trying to allocate kqueue socket"
            );
        }

        return open_code;
    }
}  // namespace rudp::platform::io
