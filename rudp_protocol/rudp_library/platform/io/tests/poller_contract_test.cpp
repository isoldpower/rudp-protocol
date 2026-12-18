#include <gtest/gtest.h>

#include <chrono>
#include <memory>
#include <optional>
#include <rudp/common/time.hpp>
#include <rudp/platform/io/factories.hpp>
#include <rudp/platform/io/link_poller.hpp>
#include <stdexcept>
#include <thread>
#include <utility>
#include <vector>

#include "./contract_fixtures.hpp"

namespace rudp::platform::io::tests {

    namespace {
        constexpr auto PROMPT = 1000ms;
        constexpr auto SHORT_WAIT = 60ms;
        constexpr auto SHORT_WAIT_FLOOR = 45ms;
    }  // namespace

    TEST_P(PollerContractTest, WaitWithoutRegistrationsHonoursTimeout) {
        const auto elapsed = time_of([&] { poller->wait(SHORT_WAIT); });

        EXPECT_GE(elapsed, SHORT_WAIT_FLOOR);
        EXPECT_LT(elapsed, PROMPT);
    }

    TEST_P(PollerContractTest, WaitTimesOutWithoutTraffic) {
        const auto registration = poller->add_to_bus(*receiver, listener);

        const auto elapsed = time_of([&] { poller->wait(SHORT_WAIT); });

        EXPECT_GE(elapsed, SHORT_WAIT_FLOOR);
        EXPECT_LT(elapsed, PROMPT);
        EXPECT_EQ(listener.total(), 0U);
    }

    TEST_P(PollerContractTest, ZeroTimeoutDoesNotBlock) {
        const auto registration = poller->add_to_bus(*receiver, listener);

        const auto elapsed = time_of([&] {
            poller->wait(common::Duration::zero());
        });

        EXPECT_LT(elapsed, 30ms);
        EXPECT_EQ(listener.total(), 0U);
    }

    TEST_P(PollerContractTest, NegativeTimeoutBehavesLikeZero) {
        const auto registration = poller->add_to_bus(*receiver, listener);

        std::chrono::milliseconds elapsed{};
        ASSERT_NO_THROW(elapsed = time_of([&] { poller->wait(-5ms); }));
        EXPECT_LT(elapsed, 30ms);
    }

    TEST_P(PollerContractTest, WaitBlocksUntilDataArrives) {
        const auto registration = poller->add_to_bus(*receiver, listener);

        std::thread late_sender([&] {
            std::this_thread::sleep_for(50ms);
            send_to_receiver();
        });
        const auto elapsed = time_of([&] { poller->wait(5s); });
        late_sender.join();

        EXPECT_EQ(listener.readable_count, 1U);
        EXPECT_LT(elapsed, PROMPT);
    }

    TEST_P(PollerContractTest, WakeBeforeWaitReturnsImmediately) {
        const auto registration = poller->add_to_bus(*receiver, listener);

        poller->wake();
        const auto elapsed = time_of([&] { poller->wait(5s); });

        EXPECT_LT(elapsed, PROMPT);
        EXPECT_EQ(listener.total(), 0U) << "wake must not reach listeners";
    }

    TEST_P(PollerContractTest, WakeIsConsumedByOneWait) {
        poller->wake();
        poller->wait(5s);

        const auto elapsed = time_of([&] { poller->wait(SHORT_WAIT); });

        EXPECT_GE(elapsed, SHORT_WAIT_FLOOR) << "wake fired more than once";
    }

    TEST_P(PollerContractTest, RepeatedWakesCoalesce) {
        poller->wake();
        poller->wake();
        poller->wake();
        poller->wait(5s);

        const auto elapsed = time_of([&] { poller->wait(SHORT_WAIT); });

        EXPECT_GE(elapsed, SHORT_WAIT_FLOOR);
    }

    TEST_P(PollerContractTest, WakeFromAnotherThreadInterruptsWait) {
        std::thread waker([&] {
            std::this_thread::sleep_for(50ms);
            poller->wake();
        });
        const auto elapsed = time_of([&] { poller->wait(std::nullopt); });
        waker.join();

        EXPECT_LT(elapsed, PROMPT);
    }

    TEST_P(PollerContractTest, NotifiesReadableWithSourceLink) {
        const auto registration = poller->add_to_bus(*receiver, listener);
        send_to_receiver();

        poller->wait(PROMPT);

        ASSERT_EQ(listener.readable_count, 1U);
        EXPECT_EQ(listener.readable_links.front(), receiver.get());
        EXPECT_EQ(listener.error_count, 0U);
        EXPECT_EQ(listener.interrupt_count, 0U);
    }

    TEST_P(PollerContractTest, ReadinessIsLevelTriggered) {
        const auto registration = poller->add_to_bus(*receiver, listener);
        send_to_receiver();

        poller->wait(PROMPT);
        poller->wait(common::Duration::zero());
        EXPECT_EQ(listener.readable_count, 2U)
           << "undrained link must be reported again";

        drain(*receiver);
        poller->wait(SHORT_WAIT);
        EXPECT_EQ(listener.readable_count, 2U)
           << "drained link must not be reported";
    }

    TEST_P(PollerContractTest, DispatchesEachLinkToItsOwnListener) {
        auto other_link = make_link();
        RecordingListener other_listener;
        listener.on_readable_hook = [](NetworkLink& link) { drain(link); };
        other_listener.on_readable_hook = listener.on_readable_hook;

        const auto first = poller->add_to_bus(*receiver, listener);
        const auto second = poller->add_to_bus(*other_link, other_listener);
        send_to_receiver();
        send_text(*sender, address_of(*other_link), "other");

        poller->wait(PROMPT);
        poller->wait(SHORT_WAIT);

        ASSERT_EQ(listener.readable_links.size(), 1U);
        EXPECT_EQ(listener.readable_links.front(), receiver.get());
        ASSERT_EQ(other_listener.readable_links.size(), 1U);
        EXPECT_EQ(other_listener.readable_links.front(), other_link.get());
    }

    TEST_P(PollerContractTest, SharedListenerSeesEveryLink) {
        auto other_link = make_link();
        listener.on_readable_hook = [](NetworkLink& link) { drain(link); };

        const auto first = poller->add_to_bus(*receiver, listener);
        const auto second = poller->add_to_bus(*other_link, listener);
        send_to_receiver();
        send_text(*sender, address_of(*other_link), "other");

        poller->wait(PROMPT);
        poller->wait(SHORT_WAIT);

        EXPECT_EQ(listener.readable_count, 2U);
        EXPECT_NE(listener.readable_links.at(0), listener.readable_links.at(1));
    }

    TEST_P(PollerContractTest, LinkMayBeRegisteredInSeveralPollers) {
        auto other_poller = make_link_poller();
        RecordingListener other_listener;

        const auto first = poller->add_to_bus(*receiver, listener);
        const auto second = other_poller->add_to_bus(*receiver, other_listener);
        send_to_receiver();

        poller->wait(PROMPT);
        other_poller->wait(PROMPT);

        EXPECT_EQ(listener.readable_count, 1U);
        EXPECT_EQ(other_listener.readable_count, 1U);
    }

    TEST_P(PollerContractTest, ListenerExceptionPropagatesAndPollerRecovers) {
        const auto registration = poller->add_to_bus(*receiver, listener);
        listener.on_readable_hook = [](NetworkLink& /*link*/) {
            throw std::runtime_error("listener failure");
        };
        send_to_receiver();

        EXPECT_THROW(poller->wait(PROMPT), std::runtime_error);

        listener.on_readable_hook = nullptr;
        poller->wait(PROMPT);
        EXPECT_EQ(listener.readable_count, 2U);
    }

    TEST_P(PollerContractTest, DroppedRegistrationStopsNotifications) {
        {
            const auto registration = poller->add_to_bus(*receiver, listener);
        }
        send_to_receiver();

        poller->wait(SHORT_WAIT);

        EXPECT_EQ(listener.total(), 0U);
    }

    TEST_P(PollerContractTest, LinkCanBeRegisteredAgainAfterDrop) {
        {
            const auto registration = poller->add_to_bus(*receiver, listener);
        }
        const auto registration = poller->add_to_bus(*receiver, listener);
        send_to_receiver();

        poller->wait(PROMPT);

        EXPECT_EQ(listener.readable_count, 1U);
    }

    TEST_P(PollerContractTest, RegistrationMayOutlivePoller) {
        std::optional<PollerRegistration> registration;
        registration.emplace(poller->add_to_bus(*receiver, listener));

        poller.reset();
        EXPECT_NO_FATAL_FAILURE(registration.reset());

        send_to_receiver();
        EXPECT_TRUE(receive_within(*receiver).ok()) << "link must stay usable";
    }

    TEST_P(PollerContractTest, MovedRegistrationKeepsLinkRegistered) {
        std::optional<PollerRegistration> original;
        original.emplace(poller->add_to_bus(*receiver, listener));

        std::optional<PollerRegistration> moved;
        moved.emplace(std::move(*original));
        original.reset();

        send_to_receiver();
        poller->wait(PROMPT);
        EXPECT_EQ(listener.readable_count, 1U);

        drain(*receiver);
        moved.reset();
        send_to_receiver();
        poller->wait(SHORT_WAIT);
        EXPECT_EQ(listener.readable_count, 1U);
    }

    TEST_P(PollerContractTest, MoveAssignmentDetachesPreviousLink) {
        auto other_link = make_link();
        listener.on_readable_hook = [](NetworkLink& link) { drain(link); };

        auto target = poller->add_to_bus(*receiver, listener);
        auto source = poller->add_to_bus(*other_link, listener);
        target = std::move(source);

        send_to_receiver();
        send_text(*sender, address_of(*other_link), "other");
        poller->wait(PROMPT);
        poller->wait(SHORT_WAIT);

        ASSERT_EQ(listener.readable_links.size(), 1U);
        EXPECT_EQ(listener.readable_links.front(), other_link.get());
    }

    TEST_P(PollerContractTest, MoveAssignmentFromHuskDetachesTarget) {
        auto other_link = make_link();
        auto target = poller->add_to_bus(*receiver, listener);
        auto source = poller->add_to_bus(*other_link, listener);
        auto sink = std::move(source);

        target = std::move(source);
        send_to_receiver();
        poller->wait(SHORT_WAIT);

        EXPECT_EQ(listener.readable_count, 0U);
    }

    TEST_P(PollerContractTest, SelfMoveAssignmentKeepsRegistration) {
        auto registration = poller->add_to_bus(*receiver, listener);
        auto& alias = registration;

        registration = std::move(alias);
        send_to_receiver();
        poller->wait(PROMPT);

        EXPECT_EQ(listener.readable_count, 1U);
    }

    TEST_P(PollerContractTest, ReRegistrationReplacesListener) {
        RecordingListener replacement;
        const auto first = poller->add_to_bus(*receiver, listener);
        const auto second = poller->add_to_bus(*receiver, replacement);
        send_to_receiver();

        poller->wait(PROMPT);

        EXPECT_EQ(listener.total(), 0U);
        EXPECT_EQ(replacement.readable_count, 1U);
    }

    TEST_P(PollerContractTest, StaleRegistrationDoesNotDetachReplacement) {
        RecordingListener replacement;
        std::optional<PollerRegistration> stale;
        stale.emplace(poller->add_to_bus(*receiver, listener));
        const auto current = poller->add_to_bus(*receiver, replacement);

        stale.reset();
        send_to_receiver();
        poller->wait(PROMPT);

        EXPECT_EQ(replacement.readable_count, 1U);
    }

    TEST_P(PollerContractTest, DroppingReplacementDoesNotRestoreStaleListener) {
        RecordingListener replacement;
        const auto stale = poller->add_to_bus(*receiver, listener);
        {
            const auto current = poller->add_to_bus(*receiver, replacement);
        }

        send_to_receiver();
        poller->wait(SHORT_WAIT);

        EXPECT_EQ(listener.total(), 0U);
        EXPECT_EQ(replacement.total(), 0U);
    }

    TEST_P(PollerContractTest, LinkDestroyedBeforeRegistrationIsSilent) {
        auto doomed_link = make_link();
        RecordingListener doomed_listener;
        std::optional<PollerRegistration> registration;
        registration.emplace(poller->add_to_bus(*doomed_link, doomed_listener));

        doomed_link.reset();
        poller->wait(SHORT_WAIT);
        registration.reset();
        poller->wait(common::Duration::zero());

        EXPECT_EQ(doomed_listener.total(), 0U);
    }

    TEST_P(PollerContractTest, ListenerMayDropItsRegistrationDuringCallback) {
        std::optional<PollerRegistration> registration;
        listener.on_readable_hook = [&](NetworkLink& /*link*/) {
            registration.reset();
        };
        registration.emplace(poller->add_to_bus(*receiver, listener));
        send_to_receiver();

        poller->wait(PROMPT);
        poller->wait(SHORT_WAIT);

        EXPECT_EQ(listener.readable_count, 1U);
    }

    TEST_P(PollerContractTest, ListenerMayRegisterLinksDuringCallback) {
        constexpr std::size_t extra_links = 32;
        std::vector<std::unique_ptr<NetworkLink>> links;
        std::vector<PollerRegistration> registrations;
        RecordingListener late_listener;

        listener.on_readable_hook = [&](NetworkLink& link) {
            drain(link);
            if (!links.empty()) {
                return;
            }
            for (std::size_t i = 0; i < extra_links; i++) {
                links.push_back(make_link());
                registrations.push_back(
                   poller->add_to_bus(*links.back(), late_listener)
                );
            }
        };
        const auto registration = poller->add_to_bus(*receiver, listener);
        send_to_receiver();
        poller->wait(PROMPT);
        ASSERT_EQ(links.size(), extra_links);

        send_text(*sender, address_of(*links.back()), "late");
        poller->wait(PROMPT);

        EXPECT_EQ(late_listener.readable_count, 1U);
        ASSERT_FALSE(late_listener.readable_links.empty());
        EXPECT_EQ(late_listener.readable_links.front(), links.back().get());
    }

    TEST_P(PollerContractTest, ListenerMayDestroyPollerDuringCallback) {
        auto other_link = make_link();
        listener.on_readable_hook = [&](NetworkLink& /*link*/) {
            poller.reset();
        };
        std::optional<PollerRegistration> first;
        std::optional<PollerRegistration> second;
        first.emplace(poller->add_to_bus(*receiver, listener));
        second.emplace(poller->add_to_bus(*other_link, listener));

        send_to_receiver();
        send_text(*sender, address_of(*other_link), "other");
        poller->wait(PROMPT);

        EXPECT_EQ(poller, nullptr);
        EXPECT_EQ(listener.readable_count, 1U)
           << "dispatch must stop once the poller is gone";
        first.reset();
        second.reset();
    }
}  // namespace rudp::platform::io::tests
