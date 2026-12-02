#pragma once

#include <rudp/common/time.hpp>
#include <rudp/platform/io/network_link.hpp>
#include <system_error>

namespace rudp::platform::io {

    class PollerRegistration;

    class LinkListener {
    public:
        virtual ~LinkListener() = default;

        virtual void on_interrupted(NetworkLink& source_link) {}
        virtual void on_readable(NetworkLink& source_link) = 0;
        virtual void on_error(
           NetworkLink& source_link,
           std::error_code error_code
        ) = 0;
    };

    class LinkPoller {
    public:
        virtual ~LinkPoller() = default;

        [[nodiscard]] virtual PollerRegistration add_to_bus(
           NetworkLink& link,
           LinkListener& listener
        ) = 0;
        virtual void wait(std::optional<common::Duration> timeout) = 0;
        virtual void wake() = 0;

    protected:
        LinkId get_handle(NetworkLink& link);

        virtual void remove_from_bus(NetworkLink& link) noexcept = 0;
        friend PollerRegistration;

        LinkId resolve_handle(NetworkLink& link);
    };

    class PollerRegistration {
    public:
        PollerRegistration(LinkPoller* poller, NetworkLink& link);
        ~PollerRegistration();

        PollerRegistration(PollerRegistration&& other) noexcept;
        PollerRegistration& operator=(PollerRegistration&& other) noexcept;
        PollerRegistration(const PollerRegistration&) = delete;
        PollerRegistration& operator=(const PollerRegistration&) = delete;

    private:
        LinkPoller* poller;
        NetworkLink* link;
    };

}  // namespace rudp::platform::io
