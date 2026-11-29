#pragma once

#include <rudp/common/time.hpp>
#include <rudp/platform/io/network_link.hpp>
#include <system_error>

namespace rudp::platform::io {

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

    class BindedLinkListener {
    public:
        BindedLinkListener(LinkListener& listener, NetworkLink& link)
            : listener(listener)
            , source_link(link) {}

        void on_interrupted() {
            this->listener.on_interrupted(this->source_link);
        }

        void on_readable() {
            this->listener.on_readable(this->source_link);
        }

        void on_error(std::error_code error_code) {
            this->listener.on_error(this->source_link, std::move(error_code));
        }

    private:
        LinkListener& listener;
        NetworkLink& source_link;
    };

    class LinkPoller {
    public:
        virtual ~LinkPoller() = default;

        virtual void add_to_bus(NetworkLink& link, LinkListener& listener) = 0;
        virtual void remove_from_bus(NetworkLink& link) = 0;
        virtual void wait(std::optional<common::Duration> timeout) = 0;
        virtual void wake() = 0;

    protected:
        LinkId resolve_handle(NetworkLink& link) {
            return link.native_handle();
        }
    };
}  // namespace rudp::platform::io
