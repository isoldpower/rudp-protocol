#include <gtest/gtest.h>

#include <rudp/platform/io/detail/registration_key.hpp>
#include <rudp/platform/io/network_link.hpp>
#include <type_traits>

namespace rudp::platform::io::tests {

    TEST(RegistrationKey, EmptyKeyUsesInvalidHandleAndZeroGeneration) {
        const detail::RegistrationKey key = detail::RegistrationKey::empty();

        EXPECT_EQ(key.link_id, invalid_handle);
        EXPECT_EQ(key.generation, 0U);
    }

    TEST(RegistrationKey, IsTriviallyCopyable) {
        EXPECT_TRUE(std::is_trivially_copyable_v<detail::RegistrationKey>);
        EXPECT_TRUE(
           std::is_nothrow_copy_constructible_v<detail::RegistrationKey>
        );
    }

    TEST(RegistrationKey, CopyPreservesFields) {
        const auto first_key = detail::RegistrationKey{
           .link_id = 1,
           .generation = 2,
        };
        const detail::RegistrationKey copy_key = first_key;

        EXPECT_EQ(copy_key.link_id, 1);
        EXPECT_EQ(copy_key.generation, 2U);
    }
}  // namespace rudp::platform::io::tests
