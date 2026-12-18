#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <rudp/common/endpoint.hpp>
#include <rudp/platform/io/exceptions.hpp>
#include <rudp/platform/io/factories.hpp>
#include <system_error>

#include "./link_factories.hpp"

namespace rudp::platform::io::tests {

    INSTANTIATE_TEST_SUITE_P(
       Native,
       LinkContractTest,
       all_link_factories(),
       factory_name
    );

    namespace {
        constexpr auto IPv4 = common::AddressFamily::IPv4;
        constexpr auto IPv6 = common::AddressFamily::IPv6;

        constexpr std::size_t RECEIVE_BUFFER_SIZE = 2048;
        constexpr std::size_t IPV6_MIN_MTU_PAYLOAD = 1232;

        SendResult send_bytes(
           NetworkLink& from,
           const common::NetworkEndpoint& to,
           std::size_t size
        ) {
            const auto payload = make_payload(size, 3);
            const auto envelopes = std::to_array(
               {common::AnonymousEnvelope{payload}}
            );

            return from.send_message(to, envelopes);
        }

        class UdpLinkTest
            : public ::testing::TestWithParam<common::AddressFamily> {
        protected:
            [[nodiscard]] static std::unique_ptr<NetworkLink> make_link() {
                return make_udp_link(wildcard(GetParam()));
            }
        };
    }  // namespace

    INSTANTIATE_TEST_SUITE_P(
       Native,
       UdpLinkTest,
       ::testing::Values(IPv4, IPv6),
       [](const auto& info) {
           return std::string(common::address_family_verbose(info.param));
       }
    );

    TEST_P(UdpLinkTest, BindsToEphemeralPortOfRequestedFamily) {
        const auto link = make_link();
        const common::IPEndpoint* local = link->local_endpoint().as_ip();

        ASSERT_NE(local, nullptr);
        EXPECT_EQ(local->get_family(), GetParam());
        EXPECT_NE(local->port(), 0);
    }

    TEST_P(UdpLinkTest, BindsToExplicitLoopbackAddress) {
        const auto link = make_udp_link(loopback(GetParam(), 0));
        const common::IPEndpoint* local = link->local_endpoint().as_ip();

        ASSERT_NE(local, nullptr);
        EXPECT_EQ(*local, loopback(GetParam(), local->port()));
    }

    TEST_P(UdpLinkTest, BindToPortInUseThrows) {
        const auto first = make_link();
        const int port = first->local_endpoint().as_ip()->port();

        EXPECT_TRUE(throws_io_error(
           [&] { (void)make_udp_link(loopback(GetParam(), port)); },
           IOErrorCode::SocketBind
        ));
    }

    TEST(UdpLinkBinding, BindToForeignAddressThrows) {
        const auto foreign = common::IPv4Endpoint::from_octets(192, 0, 2, 1, 0);

        EXPECT_TRUE(throws_io_error(
           [&] { (void)make_udp_link(foreign); },
           IOErrorCode::SocketBind
        ));
    }

    TEST(UdpLinkBinding, IPv6WildcardDoesNotClaimIPv4Port) {
        const auto ipv6_link = make_udp_link(wildcard(IPv6));
        const int port = ipv6_link->local_endpoint().as_ip()->port();

        EXPECT_NO_THROW(
           (void)make_udp_link(common::IPv4Endpoint::server_endpoint(port))
        ) << "IPv6 links must be IPV6_V6ONLY";
    }

    TEST_P(UdpLinkTest, MaxPayloadFitsIPv6MinimumMtu) {
        const auto link = make_link();

        EXPECT_GT(link->max_payload(), 0U);
        EXPECT_LE(link->max_payload(), IPV6_MIN_MTU_PAYLOAD);
    }

    TEST_P(UdpLinkTest, DatagramFillingReceiveBufferArrivesIntact) {
        const auto sender = make_link();
        const auto receiver = make_link();
        const auto payload = make_payload(RECEIVE_BUFFER_SIZE, 3);

        ASSERT_TRUE(
           send_bytes(*sender, loopback_of(*receiver), payload.size()).ok()
        );

        const ReceiveResult packet = receive_within(*receiver);
        ASSERT_TRUE(packet.ok());
        EXPECT_TRUE(std::ranges::equal(packet.message->data, payload));
    }

    TEST_P(UdpLinkTest, DatagramLargerThanReceiveBufferIsReportedThenDropped) {
        const auto sender = make_link();
        const auto receiver = make_link();

        ASSERT_TRUE(
           send_bytes(*sender, loopback_of(*receiver), RECEIVE_BUFFER_SIZE + 1)
              .ok()
        );

        const ReceiveResult truncated = receive_within(*receiver);
        EXPECT_EQ(truncated.status, ReceiveStatus::Failed);
        EXPECT_FALSE(truncated.message.has_value());
        EXPECT_EQ(truncated.error, std::errc::message_size);

        EXPECT_EQ(receiver->try_receive().status, ReceiveStatus::Empty)
           << "truncated datagram must be consumed";

        send_text(*sender, loopback_of(*receiver), "after");
        const ReceiveResult next = receive_within(*receiver);
        ASSERT_TRUE(next.ok()) << "link must stay usable after truncation";
        EXPECT_EQ(to_text(next.message->data), "after");
    }

    TEST_P(UdpLinkTest, OversizedSendReportsMessageTooLarge) {
        const auto sender = make_link();
        const auto receiver = make_link();

        const SendResult result = send_bytes(
           *sender,
           loopback_of(*receiver),
           70'000
        );

        EXPECT_EQ(result.status, SendStatus::MessageTooLarge);
        EXPECT_EQ(result.error, std::errc::message_size);
    }

    TEST_P(UdpLinkTest, SendToOtherAddressFamilyFailsWithoutThrowing) {
        const auto sender = make_link();
        const auto other_family = GetParam() == IPv4 ? IPv6 : IPv4;

        SendResult result;
        ASSERT_NO_THROW(
           result = send_bytes(*sender, loopback(other_family, 9), 4)
        );

        EXPECT_FALSE(result.ok());
        EXPECT_TRUE(result.error) << "failed send must carry an error code";
    }

    TEST(NativeFactories, BrowserLinksAreNotImplemented) {
        const common::NetworkEndpoint local{common::IPv4Endpoint{}};

        EXPECT_TRUE(throws_io_error(
           [&] { (void)make_webrtc_link(local); },
           IOErrorCode::NotImplemented
        ));
        EXPECT_TRUE(throws_io_error(
           [&] { (void)make_webtransport_link(local); },
           IOErrorCode::NotImplemented
        ));
    }
}  // namespace rudp::platform::io::tests
