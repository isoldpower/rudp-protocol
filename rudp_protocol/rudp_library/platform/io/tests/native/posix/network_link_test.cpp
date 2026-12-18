#include <fcntl.h>
#include <gtest/gtest.h>

#include <cerrno>
#include <functional>
#include <rudp/common/endpoint.hpp>
#include <rudp/platform/io/exceptions.hpp>
#include <rudp/platform/io/factories.hpp>
#include <string>

#include "../link_factories.hpp"

namespace rudp::platform::io::tests {

    namespace {
        constexpr auto IPv4 = common::AddressFamily::IPv4;
        constexpr auto IPv6 = common::AddressFamily::IPv6;

        int thrown_errno(const std::function<void()>& action) {
            try {
                action();
            } catch (const SocketIOException& error) {
                return error.source_errno();
            } catch (const std::exception& error) {
                ADD_FAILURE()
                   << "expected SocketIOException, got: " << error.what();
                return 0;
            }

            ADD_FAILURE() << "expected SocketIOException, nothing thrown";
            return 0;
        }

        class PosixUdpLinkTest
            : public ::testing::TestWithParam<common::AddressFamily> {
        protected:
            [[nodiscard]] static std::unique_ptr<NetworkLink> make_link() {
                return make_udp_link(wildcard(GetParam()));
            }
        };
    }  // namespace

    INSTANTIATE_TEST_SUITE_P(
       Posix,
       PosixUdpLinkTest,
       ::testing::Values(IPv4, IPv6),
       [](const auto& info) {
           return std::string(common::address_family_verbose(info.param));
       }
    );

    TEST_P(PosixUdpLinkTest, DescriptorIsNonBlockingAndCloseOnExec) {
        const auto link = make_link();
        const int descriptor = static_cast<int>(link->native_handle());

        ASSERT_GE(descriptor, 0);
        EXPECT_NE(::fcntl(descriptor, F_GETFL) & O_NONBLOCK, 0);
        EXPECT_NE(::fcntl(descriptor, F_GETFD) & FD_CLOEXEC, 0);
    }

    TEST_P(PosixUdpLinkTest, DestructionClosesDescriptor) {
        auto link = make_link();
        const int descriptor = static_cast<int>(link->native_handle());

        link.reset();

        errno = 0;
        EXPECT_EQ(::fcntl(descriptor, F_GETFD), -1);
        EXPECT_EQ(errno, EBADF);
    }

    TEST_P(PosixUdpLinkTest, BindToPortInUseReportsEaddrinuse) {
        const auto first = make_link();
        const int port = first->local_endpoint().as_ip()->port();

        EXPECT_EQ(
           thrown_errno([&] {
               (void)make_udp_link(loopback(GetParam(), port));
           }),
           EADDRINUSE
        );
    }

    TEST(PosixUdpLinkBinding, BindToForeignAddressReportsEaddrnotavail) {
        const auto foreign = common::IPv4Endpoint::from_octets(192, 0, 2, 1, 0);

        EXPECT_EQ(
           thrown_errno([&] { (void)make_udp_link(foreign); }),
           EADDRNOTAVAIL
        );
    }
}  // namespace rudp::platform::io::tests
