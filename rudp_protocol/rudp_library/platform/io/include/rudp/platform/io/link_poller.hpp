#pragma once

#include <memory>
#include <optional>
#include <rudp/common/time.hpp>
#include <rudp/platform/io/detail/registration_key.hpp>
#include <rudp/platform/io/network_link.hpp>
#include <system_error>

namespace rudp::platform::io {

    class PollerRegistration;
    class LinkPoller;

    class LinkListener {
    public:
        virtual ~LinkListener() = default;

        virtual void on_interrupted(NetworkLink& /*source_link*/) {}
        virtual void on_readable(NetworkLink& source_link) = 0;
        virtual void on_error(
           NetworkLink& source_link,
           std::error_code error_code
        ) = 0;

    protected:
        LinkListener() = default;
        LinkListener(const LinkListener&) = default;
        LinkListener& operator=(const LinkListener&) = default;
        LinkListener(LinkListener&&) = default;
        LinkListener& operator=(LinkListener&&) = default;
    };

    class LinkPoller {
    public:
        virtual ~LinkPoller() = default;

        LinkPoller(LinkPoller&&) = delete;
        LinkPoller& operator=(LinkPoller&&) = delete;
        LinkPoller(const LinkPoller&) = delete;
        LinkPoller& operator=(const LinkPoller&) = delete;

        [[nodiscard]] virtual PollerRegistration add_to_bus(
           NetworkLink& link,
           LinkListener& listener
        ) = 0;

        virtual void wait(std::optional<common::Duration> timeout) = 0;
        virtual void wake() = 0;

    protected:
        LinkPoller();

        PollerRegistration make_registration(
           LinkId registrar_key,
           detail::Generation generation
        );

        [[nodiscard]] std::weak_ptr<detail::LinkPollerToken>
        liveness() const noexcept;

        virtual void remove_from_bus(
           detail::RegistrationKey registration
        ) noexcept = 0;

    private:
        std::shared_ptr<detail::LinkPollerToken> self_token;

        friend class PollerRegistration;
    };

    class PollerRegistration {
    public:
        ~PollerRegistration();

        PollerRegistration(PollerRegistration&& other) noexcept;
        PollerRegistration& operator=(PollerRegistration&& other) noexcept;
        PollerRegistration(const PollerRegistration&) = delete;
        PollerRegistration& operator=(const PollerRegistration&) = delete;

    private:
        PollerRegistration(
           std::weak_ptr<detail::LinkPollerToken> poller_token,
           detail::RegistrationKey registration
        );

        std::weak_ptr<detail::LinkPollerToken> poller_token;
        detail::RegistrationKey registration;

        void try_detach_link() noexcept;

        friend class LinkPoller;
    };
}  // namespace rudp::platform::io
