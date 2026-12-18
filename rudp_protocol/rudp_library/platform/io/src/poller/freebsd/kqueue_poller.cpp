#include <fcntl.h>
#include <sys/event.h>
#include <sys/time.h>
#include <sys/types.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstdint>
#include <ctime>
#include <memory>
#include <optional>
#include <rudp/platform/io/exceptions.hpp>
#include <rudp/platform/io/factories.hpp>
#include <rudp/platform/io/link_poller.hpp>
#include <span>

#include "../poller_types.hpp"

namespace rudp::platform::io {
    namespace {

        using kevent_t = struct kevent;

        constexpr int invalid_kqueue = -1;
        constexpr std::uintptr_t wake_identifier = 0;

        struct PollTimeout {
        public:
            std::optional<std::timespec> timeout;

            static PollTimeout from_duration(
               std::optional<common::Duration> duration
            ) {
                if (!duration.has_value()) {
                    return PollTimeout{.timeout = std::nullopt};
                }

                const common::Duration clamped = std::max(
                   *duration,
                   common::Duration::zero()
                );
                return PollTimeout{.timeout = common::to_timespec(clamped)};
            }

            [[nodiscard]] const std::timespec* get() const {
                return this->timeout.has_value() ? &*this->timeout : nullptr;
            }
        };

        class KqueuePoller final : public LinkPoller {
        public:
            KqueuePoller();
            ~KqueuePoller() override;

            KqueuePoller(const KqueuePoller&) = delete;
            KqueuePoller& operator=(const KqueuePoller&) = delete;
            KqueuePoller(KqueuePoller&&) = delete;
            KqueuePoller& operator=(KqueuePoller&&) = delete;

            [[nodiscard]] PollerRegistration add_to_bus(
               NetworkLink& link,
               LinkListener& listener
            ) override;
            void wait(std::optional<common::Duration> timeout) override;
            void wake() override;

        protected:
            void remove_from_bus(
               detail::RegistrationKey registration
            ) noexcept override;

        private:
            int kqueue_handle{invalid_kqueue};
            std::array<kevent_t, internal::EVENTS_BUFFER_WIDTH> events_buffer{};
            internal::PollerRegistrar registrar;

            void add_wake_trigger() const;
            void dispatch(const kevent_t& received);
            void close_if_open() noexcept;

            static int open_kqueue();
        };

        KqueuePoller::KqueuePoller() {
            try {
                this->kqueue_handle = open_kqueue();
                this->add_wake_trigger();
            } catch (...) {
                this->close_if_open();
                throw;
            }
        }

        KqueuePoller::~KqueuePoller() {
            this->close_if_open();
        }

        PollerRegistration KqueuePoller::add_to_bus(
           NetworkLink& link,
           LinkListener& listener
        ) {
            const LinkId link_id = link.native_handle();
            if (link_id == invalid_handle) {
                throw IOException(
                   make_error_code(IOErrorCode::ContractViolation),
                   "Link has no native handle and can't be polled by kqueue"
                );
            }

            auto diff = this->registrar.register_event(link_id, link, listener);
            const detail::Generation generation = diff.inserted->second
                                                     .generation;

            kevent_t event{};
            EV_SET(
               &event,
               static_cast<std::uintptr_t>(link_id),
               EVFILT_READ,
               EV_ADD,
               0,
               0,
               reinterpret_cast<void*>(generation)
            );
            if (
               ::kevent(this->kqueue_handle, &event, 1, nullptr, 0, nullptr) < 0
            ) {
                const int kevent_error = errno;
                this->registrar.rollback(diff);
                throw SocketIOException(
                   kevent_error,
                   make_error_code(IOErrorCode::QueueRegistration),
                   "Couldn't attach link to kqueue"
                );
            }

            return this->make_registration(link_id, generation);
        }

        void KqueuePoller::remove_from_bus(
           detail::RegistrationKey registration
        ) noexcept {
            if (!this->registrar.unregister(registration)) {
                return;
            }

            kevent_t event{};
            EV_SET(
               &event,
               static_cast<std::uintptr_t>(registration.link_id),
               EVFILT_READ,
               EV_DELETE,
               0,
               0,
               nullptr
            );
            ::kevent(this->kqueue_handle, &event, 1, nullptr, 0, nullptr);
        }

        void KqueuePoller::wait(std::optional<common::Duration> timeout) {
            const PollTimeout poll_timeout = PollTimeout::from_duration(
               timeout
            );
            const int events_count = ::kevent(
               this->kqueue_handle,
               nullptr,
               0,
               this->events_buffer.data(),
               static_cast<int>(this->events_buffer.size()),
               poll_timeout.get()
            );

            if (events_count < 0) {
                const int wait_error = errno;
                if (wait_error == EINTR) {
                    return;
                }

                throw SocketIOException(
                   wait_error,
                   make_error_code(IOErrorCode::QueueWait),
                   "Error occurred while waiting on kqueue"
                );
            }

            auto alive = this->liveness();
            const auto ready_count = static_cast<std::size_t>(events_count);
            const std::span<const kevent_t> ready(
               this->events_buffer.data(),
               ready_count
            );
            for (const kevent_t received : ready) {
                if (alive.expired()) {
                    break;
                }
                if (received.filter == EVFILT_USER) {
                    continue;
                }

                this->dispatch(received);
            }
        }

        void KqueuePoller::wake() {
            kevent_t event{};
            EV_SET(
               &event,
               wake_identifier,
               EVFILT_USER,
               0,
               NOTE_TRIGGER,
               0,
               nullptr
            );

            if (
               ::kevent(this->kqueue_handle, &event, 1, nullptr, 0, nullptr) < 0
            ) {
                throw SocketIOException(
                   errno,
                   make_error_code(IOErrorCode::QueueWake),
                   "Failed to wake the kqueue poller. Event was not sent"
                );
            }
        }

        void KqueuePoller::add_wake_trigger() const {
            kevent_t event{};
            EV_SET(
               &event,
               wake_identifier,
               EVFILT_USER,
               EV_ADD | EV_CLEAR,
               0,
               0,
               nullptr
            );

            if (
               ::kevent(this->kqueue_handle, &event, 1, nullptr, 0, nullptr) < 0
            ) {
                throw SocketIOException(
                   errno,
                   make_error_code(IOErrorCode::QueueWake),
                   "Error occurred while trying to bind wake signal to kqueue"
                );
            }
        }

        void KqueuePoller::dispatch(const kevent_t& received) {
            auto link_id = static_cast<LinkId>(received.ident);
            const internal::RegisteredEvent* entry = this->registrar.find(
               link_id
            );
            auto generation = reinterpret_cast<detail::Generation>(
               received.udata
            );
            if (entry == nullptr || entry->generation != generation) {
                return;
            }

            const internal::RegisteredEvent event = *entry;
            LinkListener& listener = event.reactions.get();
            NetworkLink& link = event.link.get();

            if (received.flags & EV_ERROR) {
                std::error_code error;
                if (received.data != 0) {
                    error = std::error_code(
                       static_cast<int>(received.data),
                       std::system_category()
                    );
                } else {
                    error = make_error_code(IOErrorCode::QueueMessageMalformed);
                }

                listener.on_error(link, error);
            } else if (received.flags & EV_EOF) {
                listener.on_interrupted(link);
            } else if (received.filter == EVFILT_READ) {
                listener.on_readable(link);
            }
        }

        void KqueuePoller::close_if_open() noexcept {
            if (this->kqueue_handle != invalid_kqueue) {
                ::close(this->kqueue_handle);
                this->kqueue_handle = invalid_kqueue;
            }
        }

        int KqueuePoller::open_kqueue() {
            const int handle = ::kqueue();
            if (handle < 0) {
                throw SocketIOException(
                   errno,
                   make_error_code(IOErrorCode::OpenQueueFailure),
                   "Error occurred while trying to allocate kqueue"
                );
            }

            if (::fcntl(handle, F_SETFD, FD_CLOEXEC) < 0) {
                const int fcntl_error = errno;
                ::close(handle);
                throw SocketIOException(
                   fcntl_error,
                   make_error_code(IOErrorCode::OpenQueueFailure),
                   "Failed to mark kqueue close-on-exec"
                );
            }

            return handle;
        }
    }  // namespace

    std::unique_ptr<LinkPoller> make_link_poller() {
        return std::make_unique<KqueuePoller>();
    }
}  // namespace rudp::platform::io
