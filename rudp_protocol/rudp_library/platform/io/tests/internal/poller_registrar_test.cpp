#include <gtest/gtest.h>

#include <rudp/platform/io/detail/registration_key.hpp>

#include "../test_helpers.hpp"
#include "poller/poller_types.hpp"

namespace rudp::platform::io::tests {

    namespace {
        constexpr LinkId LINK_A = 10;
        constexpr LinkId LINK_B = 11;

        class PollerRegistrarTest : public ::testing::Test {
        protected:
            internal::PollerRegistrar registrar;
            HandleOnlyLink link_a{LINK_A};
            HandleOnlyLink link_b{LINK_B};
            RecordingListener listener_a;
            RecordingListener listener_b;

            detail::RegistrationKey key_of(LinkId link_id) {
                return detail::RegistrationKey{
                   .link_id = link_id,
                   .generation = registrar.find(link_id)->generation,
                };
            }
        };
    }  // namespace

    TEST_F(PollerRegistrarTest, FindUnknownLinkReturnsNull) {
        EXPECT_EQ(registrar.find(LINK_A), nullptr);
    }

    TEST_F(PollerRegistrarTest, RegisteredEventIsFindable) {
        const auto diff = registrar.register_event(LINK_A, link_a, listener_a);

        const auto* entry = registrar.find(LINK_A);
        ASSERT_NE(entry, nullptr);
        EXPECT_EQ(&entry->link.get(), &link_a);
        EXPECT_EQ(&entry->reactions.get(), &listener_a);
        EXPECT_EQ(entry->generation, diff.inserted->second.generation);
        EXPECT_FALSE(diff.previous.has_value());
    }

    TEST_F(PollerRegistrarTest, GenerationsAreNonZeroAndStrictlyIncreasing) {
        const auto first = registrar.register_event(LINK_A, link_a, listener_a)
                              .inserted->second.generation;
        const auto second = registrar.register_event(LINK_B, link_b, listener_b)
                               .inserted->second.generation;
        const auto third = registrar.register_event(LINK_A, link_a, listener_b)
                              .inserted->second.generation;

        EXPECT_NE(first, detail::RegistrationKey::empty().generation)
           << "generation 0 is reserved for empty registration keys";
        EXPECT_LT(first, second);
        EXPECT_LT(second, third);
    }

    TEST_F(PollerRegistrarTest, ReRegistrationReplacesAndReportsPrevious) {
        const auto original = registrar
                                 .register_event(LINK_A, link_a, listener_a)
                                 .inserted->second.generation;

        const auto diff = registrar.register_event(LINK_A, link_a, listener_b);

        ASSERT_TRUE(diff.previous.has_value());
        EXPECT_EQ(diff.previous->generation, original);
        EXPECT_EQ(&diff.previous->reactions.get(), &listener_a);
        EXPECT_EQ(&registrar.find(LINK_A)->reactions.get(), &listener_b);
    }

    TEST_F(PollerRegistrarTest, RollbackOfFreshRegistrationErasesIt) {
        const auto diff = registrar.register_event(LINK_A, link_a, listener_a);

        registrar.rollback(diff);

        EXPECT_EQ(registrar.find(LINK_A), nullptr);
    }

    TEST_F(PollerRegistrarTest, RollbackOfReplacementRestoresPrevious) {
        registrar.register_event(LINK_A, link_a, listener_a);
        const auto original = key_of(LINK_A);

        const auto diff = registrar.register_event(LINK_A, link_a, listener_b);
        registrar.rollback(diff);

        const auto* entry = registrar.find(LINK_A);
        ASSERT_NE(entry, nullptr);
        EXPECT_EQ(entry->generation, original.generation);
        EXPECT_EQ(&entry->reactions.get(), &listener_a);
        EXPECT_TRUE(registrar.unregister(original))
           << "restored entry must still be removable by its original key";
    }

    TEST_F(PollerRegistrarTest, RollbackDoesNotTouchOtherLinks) {
        registrar.register_event(LINK_B, link_b, listener_b);
        const auto diff = registrar.register_event(LINK_A, link_a, listener_a);

        registrar.rollback(diff);

        EXPECT_NE(registrar.find(LINK_B), nullptr);
    }

    TEST_F(PollerRegistrarTest, UnregisterWithMatchingKeyRemoves) {
        registrar.register_event(LINK_A, link_a, listener_a);

        EXPECT_TRUE(registrar.unregister(key_of(LINK_A)));
        EXPECT_EQ(registrar.find(LINK_A), nullptr);
    }

    TEST_F(PollerRegistrarTest, UnregisterTwiceFailsSecondTime) {
        registrar.register_event(LINK_A, link_a, listener_a);
        const auto key = key_of(LINK_A);

        EXPECT_TRUE(registrar.unregister(key));
        EXPECT_FALSE(registrar.unregister(key));
    }

    TEST_F(PollerRegistrarTest, UnregisterWithStaleGenerationIsRejected) {
        registrar.register_event(LINK_A, link_a, listener_a);
        const auto stale = key_of(LINK_A);
        registrar.register_event(LINK_A, link_a, listener_b);

        EXPECT_FALSE(registrar.unregister(stale));
        ASSERT_NE(registrar.find(LINK_A), nullptr);
        EXPECT_EQ(&registrar.find(LINK_A)->reactions.get(), &listener_b);
    }

    TEST_F(PollerRegistrarTest, UnregisterUnknownOrEmptyKeyIsRejected) {
        EXPECT_FALSE(registrar.unregister(detail::RegistrationKey::empty()));
        EXPECT_FALSE(
           registrar.unregister({.link_id = LINK_A, .generation = 1})
        );
    }

    TEST_F(
       PollerRegistrarTest,
       ReRegistrationAfterUnregisterGetsNewGeneration
    ) {
        registrar.register_event(LINK_A, link_a, listener_a);
        const auto first = key_of(LINK_A);
        ASSERT_TRUE(registrar.unregister(first));

        registrar.register_event(LINK_A, link_a, listener_a);

        EXPECT_NE(
           key_of(LINK_A).generation,
           first.generation
        ) << "an old PollerRegistration must not be able to detach the new one";
        EXPECT_FALSE(registrar.unregister(first));
    }
}  // namespace rudp::platform::io::tests
