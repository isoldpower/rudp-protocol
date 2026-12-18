#include <gtest/gtest.h>

#include <memory>
#include <optional>
#include <rudp/platform/io/exceptions.hpp>
#include <rudp/platform/io/factories.hpp>
#include <rudp/platform/io/link_poller.hpp>
#include <set>
#include <thread>
#include <vector>

#include "./link_factories.hpp"

namespace rudp::platform::io::tests {

    INSTANTIATE_TEST_SUITE_P(
       Native,
       PollerContractTest,
       all_link_factories(),
       factory_name
    );

    namespace {
        constexpr auto PROMPT = 1000ms;
        constexpr auto SHORT_WAIT = 60ms;

        class NativePollerTest : public ::testing::Test {
        protected:
            RecordingListener listener;
            std::unique_ptr<LinkPoller> poller = make_link_poller();
        };
    }  // namespace

    TEST_F(NativePollerTest, RejectsLinkWithoutNativeHandle) {
        HandleOnlyLink link(invalid_handle);

        EXPECT_TRUE(throws_io_error(
           [&] { (void)poller->add_to_bus(link, listener); },
           IOErrorCode::ContractViolation
        ));
    }

    TEST_F(NativePollerTest, DispatchesMoreReadyLinksThanOneEventBatch) {
        constexpr std::size_t link_count = 100;
        const auto factory = udp_factory(common::AddressFamily::IPv4);
        const auto sender = factory.make_link();

        std::vector<std::unique_ptr<NetworkLink>> links;
        std::vector<PollerRegistration> registrations;
        for (std::size_t i = 0; i < link_count; i++) {
            links.push_back(factory.make_link());
            registrations.push_back(
               poller->add_to_bus(*links.back(), listener)
            );
        }
        listener.on_readable_hook = [](NetworkLink& link) { drain(link); };
        for (const auto& link : links) {
            send_text(*sender, loopback_of(*link), "fan-out");
        }

        std::this_thread::sleep_for(100ms);

        std::size_t waits = 0;
        const auto deadline = std::chrono::steady_clock::now() + 2s;
        while (
           listener.readable_count < link_count &&
           std::chrono::steady_clock::now() < deadline
        ) {
            poller->wait(PROMPT);
            waits++;
        }
        EXPECT_GE(waits, 2U) << "all links fit in one batch; test is too small";

        const std::set<const NetworkLink*> unique(
           listener.readable_links.begin(),
           listener.readable_links.end()
        );
        EXPECT_EQ(unique.size(), link_count);
        EXPECT_EQ(listener.readable_count, link_count)
           << "every link must be dispatched exactly once";
    }

    TEST_F(NativePollerTest, ReusedDescriptorNeverReachesStaleListener) {
        const auto factory = udp_factory(common::AddressFamily::IPv4);
        const auto sender = factory.make_link();

        auto stale_link = factory.make_link();
        const NativeHandle stale_handle = stale_link->native_handle();
        const auto stale_registration = poller->add_to_bus(
           *stale_link,
           listener
        );
        stale_link.reset();

        const auto fresh_link = factory.make_link();
        if (fresh_link->native_handle() != stale_handle) {
            GTEST_SKIP() << "OS did not reuse the descriptor number";
        }
        send_text(*sender, loopback_of(*fresh_link), "fresh");

        poller->wait(SHORT_WAIT);

        EXPECT_EQ(listener.total(), 0U)
           << "unregistered link reached a destroyed link's listener";
    }

    TEST_F(NativePollerTest, StaleRegistrationDoesNotDetachReusedDescriptor) {
        const auto factory = udp_factory(common::AddressFamily::IPv4);
        const auto sender = factory.make_link();
        RecordingListener stale_listener;

        auto stale_link = factory.make_link();
        const NativeHandle stale_handle = stale_link->native_handle();
        std::optional<PollerRegistration> stale_registration;
        stale_registration.emplace(
           poller->add_to_bus(*stale_link, stale_listener)
        );
        stale_link.reset();

        const auto fresh_link = factory.make_link();
        if (fresh_link->native_handle() != stale_handle) {
            GTEST_SKIP() << "OS did not reuse the descriptor number";
        }
        const auto fresh_registration = poller->add_to_bus(
           *fresh_link,
           listener
        );

        stale_registration.reset();
        send_text(*sender, loopback_of(*fresh_link), "fresh");
        poller->wait(PROMPT);

        EXPECT_EQ(stale_listener.total(), 0U);
        ASSERT_EQ(listener.readable_count, 1U);
        EXPECT_EQ(listener.readable_links.front(), fresh_link.get());
    }
}  // namespace rudp::platform::io::tests
