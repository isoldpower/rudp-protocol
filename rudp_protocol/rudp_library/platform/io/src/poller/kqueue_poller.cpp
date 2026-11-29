#include <sys/event.h>
#include <sys/time.h>
#include <sys/types.h>
#include <unistd.h>

#include <array>
#include <cerrno>
#include <memory>
#include <optional>
#include <rudp/platform/io/exceptions.hpp>
#include <rudp/platform/io/factories.hpp>
#include <rudp/platform/io/link_poller.hpp>
#include <system_error>
#include <unordered_map>

#include "./poller_types.hpp"

namespace rudp::platform::io::detail {
    namespace {
        constexpr std::size_t EVENTS_BUFFER_WIDTH = 64;
        constexpr int WAKE_IDENTIFIER = -99;

        using kevent_t = struct kevent;
        using timespec_t = struct timespec;

        struct RegisteredEvent {
        public:
            kevent_t source_event;
            BindedLinkListener reactions;

            static RegisteredEvent from_listener(
               const BindedLinkListener& listener
            ) {
                return RegisteredEvent{
                   .source_event = kevent_t{},
                   .reactions = listener
                };
            }
        };

        class KqueuePoller final : public LinkPoller {
        public:
            ~KqueuePoller() override;
            KqueuePoller();

            KqueuePoller(const KqueuePoller&) = delete;
            KqueuePoller& operator=(const KqueuePoller&) = delete;

            void add_to_bus(NetworkLink& link, LinkListener& listener) override;
            void remove_from_bus(NetworkLink& link) override;
            void wait(std::optional<common::Duration> timeout) override;
            void wake() override;

        private:
            std::unordered_map<LinkId, RegisteredEvent> registrar_map{};
            std::array<kevent_t, EVENTS_BUFFER_WIDTH> events_buffer{};
            int kqueue_handle;

            void add_wake_trigger();
            void handle_received_event(
               RegisteredEvent& event,
               kevent_t& received
            );
        };

        KqueuePoller::~KqueuePoller() {
            if (this->kqueue_handle != -1) {
                ::close(this->kqueue_handle);
            }
        }

        KqueuePoller::KqueuePoller()
            : kqueue_handle(kqueue()) {
            if (this->kqueue_handle == -1) {
                throw PollerException(
                   poller_error_cast(PollerErrorCode::NOT_ENOUGH_MEMORY),
                   "Error occured while trying to allocate kqueue socket "
                   "for polling"
                );
            }

            this->add_wake_trigger();
        }

        void KqueuePoller::add_to_bus(
           NetworkLink& link,
           LinkListener& listener
        ) {
            auto [iterator, success] = this->registrar_map.emplace(
               this->resolve_handle(link),
               RegisteredEvent(RegisteredEvent::from_listener({listener, link}))
            );

            if (!success) {
                throw PollerException(
                   poller_error_cast(PollerErrorCode::ALREADY_REGISTERED),
                   "Error occured while trying to initialize new queue' socket "
                   "listener"
                );
            }

            auto& [link_id, registered_event] = *iterator;
            kevent_t* source_event = &registered_event.source_event;
            EV_SET(source_event, link_id, EVFILT_READ, EV_ADD, 0, 0, nullptr);

            auto bound_result = kevent(
               this->kqueue_handle,
               source_event,
               1,
               nullptr,
               0,
               nullptr
            );
            if (bound_result == -1) {
                this->registrar_map.erase(iterator);
                throw PollerException(
                   poller_error_cast(PollerErrorCode::CREATE_EVENT_ERROR),
                   "Error occured while trying to attach kevent to kqueue "
                   "socket"
                );
            }
        }

        void KqueuePoller::remove_from_bus(NetworkLink& link) {
            auto identifier = this->resolve_handle(link);
            auto iterator = this->registrar_map.find(identifier);
            if (iterator == this->registrar_map.end()) {
                throw PollerException(
                   poller_error_cast(PollerErrorCode::NOT_REGISTERED),
                   "Could not find an event related to specified network link"
                );
            }

            auto& [link_id, registered_event] = *iterator;
            kevent_t* source_event = &registered_event.source_event;
            source_event->flags = EV_DELETE;
            int delete_result = kevent(
               this->kqueue_handle,
               source_event,
               1,
               nullptr,
               0,
               nullptr
            );
            int delete_error = errno;

            registrar_map.erase(iterator);
            if (delete_result == -1 && errno != ENOENT) {
                throw PollerException(
                   poller_error_cast(PollerErrorCode::DELETE_EVENT_ERROR),
                   "Failed to delete a kqueue event from related queue"
                );
            }
        }

        void KqueuePoller::wait(std::optional<common::Duration> timeout) {
            timespec_t wait_timeout;
            timespec_t* timeout_ref = nullptr;
            if (timeout.has_value()) {
                common::Duration timeout_value = timeout.value();
                wait_timeout = common::to_timespec(timeout_value);
                timeout_ref = &wait_timeout;
            }

            int events_count = kevent(
               this->kqueue_handle,
               nullptr,
               0,
               this->events_buffer.data(),
               this->events_buffer.size(),
               timeout_ref
            );
            if (events_count < 0) {
                if (errno == EINTR) {
                    return;
                }

                throw PollerException(
                   poller_error_cast(PollerErrorCode::WAIT_FAILED),
                   std::error_code{errno, std::system_category()}.message()
                );
            }

            for (int i = 0; i < events_count; i++) {
                auto event_object = this->events_buffer[i];
                if (event_object.filter == EVFILT_USER) {
                    continue;
                }

                auto iterator = this->registrar_map.find(event_object.ident);
                if (iterator != this->registrar_map.end()) {
                    auto& [ident, registered_event] = *iterator;
                    this->handle_received_event(registered_event, event_object);
                }
            }
        }

        void KqueuePoller::wake() {
            kevent_t wake_event{};
            EV_SET(
               &wake_event,
               WAKE_IDENTIFIER,
               EVFILT_USER,
               0,
               NOTE_TRIGGER,
               0,
               nullptr
            );

            int bind_result = ::kevent(
               this->kqueue_handle,
               &wake_event,
               1,
               nullptr,
               0,
               nullptr
            );
            if (bind_result < 0) {
                throw PollerException(
                   poller_error_cast(PollerErrorCode::COULDNT_WAKE),
                   "Failed to wake the kqueue poller. Event was not sent"
                );
            }
        }

        void KqueuePoller::add_wake_trigger() {
            kevent_t wake_event{};
            EV_SET(
               &wake_event,
               WAKE_IDENTIFIER,
               EVFILT_USER,
               EV_ADD | EV_CLEAR,
               0,
               0,
               nullptr
            );

            auto bind_result = ::kevent(
               this->kqueue_handle,
               &wake_event,
               1,
               nullptr,
               0,
               nullptr
            );
            if (bind_result < 0) {
                throw PollerException(
                   poller_error_cast(PollerErrorCode::WAKE_BIND_FAILED),
                   "Error occured while trying to bind wake signal to the "
                   "kqueue"
                );
            }
        }

        void KqueuePoller::handle_received_event(
           RegisteredEvent& event,
           kevent_t& received
        ) {
            if (received.flags & EV_ERROR) {
                std::error_code receive_error(
                   static_cast<int>(received.data),
                   std::system_category()
                );

                event.reactions.on_error(receive_error);
            } else if (received.flags & EV_EOF) {
                event.reactions.on_interrupted();
            } else if (received.filter == EVFILT_READ) {
                event.reactions.on_readable();
            }
        }
    }  // namespace

    std::unique_ptr<LinkPoller> __make_poller_unsafe() {
        return std::make_unique<KqueuePoller>();
    }
}  // namespace rudp::platform::io::detail
