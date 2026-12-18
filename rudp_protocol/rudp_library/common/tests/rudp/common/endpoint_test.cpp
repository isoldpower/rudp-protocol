#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <array>
#include <rudp/common/endpoint.hpp>

using namespace rudp::common;
using ::testing::ElementsAre;

namespace {

    class IPEndpointVersionedTest : public ::testing::Test {
    protected:
        IPEndpointVersionedTest()
            : ipv4_server(IPv4Endpoint::server_endpoint(999))
            , ipv6_server(IPv6Endpoint::server_endpoint(999))
            , ipv4_client(IPv4Endpoint::client_endpoint())
            , ipv6_client(IPv6Endpoint::client_endpoint()) {}

        IPEndpointBase<AddressFamily::IPv4> ipv4_server;
        IPEndpointBase<AddressFamily::IPv4> ipv4_client;
        IPEndpointBase<AddressFamily::IPv6> ipv6_server;
        IPEndpointBase<AddressFamily::IPv6> ipv6_client;
    };

    class IPEndpointTest : public ::testing::Test {
    protected:
        IPEndpointTest()
            : ipv4_wrapper(IPEndpoint(IPv4Endpoint::server_endpoint(999)))
            , ipv6_wrapper(IPEndpoint(IPv6Endpoint::server_endpoint(999))) {}

        IPEndpoint ipv4_wrapper;
        IPEndpoint ipv6_wrapper;
    };

    class IPEndpointBuilderTest : public ::testing::Test {
    protected:
        IPEndpointBuilder builder;
    };

    class SessionEndpointTest : public ::testing::Test {
    protected:
        SessionEndpoint endpoint;
        SessionEndpoint endpoint2;
    };

    class NetworkEndpointTest : public ::testing::Test {
    protected:
        NetworkEndpointTest()
            : session_endpoint(SessionEndpoint{.id = 999})
            , ip_endpoint(IPv4Endpoint::server_endpoint(999)) {}

        NetworkEndpoint session_endpoint;
        NetworkEndpoint ip_endpoint;
    };
}  // namespace

TEST(AddressFamily, FamilyVerboseCorrect) {
    EXPECT_EQ(address_family_verbose(AddressFamily::IPv4), "IPv4");
    EXPECT_EQ(address_family_verbose(AddressFamily::IPv6), "IPv6");
}

TEST(AddressFamily, VerboseFallsBackEmpty) {
    EXPECT_TRUE(address_family_verbose((AddressFamily)5).empty());
}

TEST(AddressFamily, ValueEqualsBitsCount) {
    EXPECT_EQ(static_cast<uint8_t>(AddressFamily::IPv4), 4);
    EXPECT_EQ(static_cast<uint8_t>(AddressFamily::IPv6), 16);
}

TEST_F(IPEndpointVersionedTest, AddressSizeComputesCorrectly) {
    EXPECT_EQ(ipv4_client.address_size, 4);
    EXPECT_EQ(ipv4_server.address_size, 4);
    EXPECT_EQ(ipv6_client.address_size, 16);
    EXPECT_EQ(ipv6_server.address_size, 16);
}

TEST_F(IPEndpointVersionedTest, AnyPortPreservesValue) {
    EXPECT_THAT(ipv4_server.port, 999);
    EXPECT_THAT(ipv6_server.port, 999);
}

TEST_F(IPEndpointVersionedTest, ServerEndpointAnyAddress) {
    EXPECT_THAT(ipv4_server.address_bytes, ElementsAre(0, 0, 0, 0));
    EXPECT_THAT(
       ipv6_server.address_bytes,
       ElementsAre(0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0)
    );
}

TEST_F(IPEndpointVersionedTest, ClientEndpointAnyPortAddress) {
    EXPECT_EQ(ipv4_client.port, 0);
    EXPECT_EQ(ipv6_client.port, 0);
    EXPECT_THAT(ipv4_client.address_bytes, ElementsAre(0, 0, 0, 0));
    EXPECT_THAT(
       ipv6_client.address_bytes,
       ElementsAre(0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0)
    );
}

TEST_F(IPEndpointVersionedTest, FromOctetsOrderCorrect) {
    auto octets_endpoint = IPv4Endpoint::from_octets(1, 2, 3, 4, 5);
    EXPECT_THAT(octets_endpoint.address_bytes, ElementsAre(1, 2, 3, 4));
    EXPECT_EQ(octets_endpoint.port, 5);
}

TEST_F(IPEndpointVersionedTest, CompareTwoEndpointsByValue) {
    EXPECT_EQ(IPv4Endpoint::client_endpoint(), ipv4_client);
    EXPECT_EQ(IPv6Endpoint::client_endpoint(), ipv6_client);
    EXPECT_NE(IPv4Endpoint::server_endpoint(-1), ipv4_server);
    EXPECT_NE(IPv6Endpoint::server_endpoint(-1), ipv6_server);
    EXPECT_NE(ipv6_server, ipv6_client);
    EXPECT_NE(ipv4_server, ipv4_client);
}

TEST_F(IPEndpointTest, PreserveIPEndpointIdentity) {
    EXPECT_TRUE(ipv4_wrapper.is_ipv4());
    EXPECT_FALSE(ipv4_wrapper.is_ipv6());
    EXPECT_FALSE(ipv6_wrapper.is_ipv4());
    EXPECT_TRUE(ipv6_wrapper.is_ipv6());
}

TEST_F(IPEndpointTest, PreservePortAndAddressBytes) {
    const auto* wrapper_as_ipv4 = ipv4_wrapper.as_ipv4();
    const auto* wrapper_as_ipv6 = ipv6_wrapper.as_ipv6();

    ASSERT_NE(wrapper_as_ipv4, nullptr);
    ASSERT_NE(wrapper_as_ipv6, nullptr);
    EXPECT_THAT(wrapper_as_ipv4->address_bytes, ElementsAre(0, 0, 0, 0));
    EXPECT_THAT(
       wrapper_as_ipv6->address_bytes,
       ElementsAre(0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0)
    );
    EXPECT_EQ(ipv4_wrapper.port(), 999);
    EXPECT_EQ(ipv6_wrapper.port(), 999);
    EXPECT_EQ(ipv4_wrapper.port(), wrapper_as_ipv4->port);
    EXPECT_EQ(ipv6_wrapper.port(), wrapper_as_ipv6->port);
}

TEST_F(IPEndpointTest, PreserveFamilyAddress) {
    EXPECT_EQ(ipv4_wrapper.get_family(), AddressFamily::IPv4);
    EXPECT_EQ(ipv6_wrapper.get_family(), AddressFamily::IPv6);
}

TEST_F(IPEndpointTest, VisitAddressBytes) {
    auto visit_address_callback = [](const auto& endpoint) {
        return std::span{
           endpoint.address_bytes.data(),
           endpoint.address_bytes.size(),
        };
    };

    EXPECT_THAT(
       ipv4_wrapper.visit(visit_address_callback),
       ElementsAre(0, 0, 0, 0)
    );
    EXPECT_THAT(
       ipv6_wrapper.visit(visit_address_callback),
       ElementsAre(0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0)
    );
}

TEST_F(IPEndpointBuilderTest, BuildsWildcardIpv4OnEmpty) {
    auto endpoint = builder.build();
    EXPECT_TRUE(endpoint.is_ipv4());

    const auto* ipv4_endpoint = endpoint.as_ipv4();
    EXPECT_EQ(ipv4_endpoint->port, 0);
    EXPECT_THAT(ipv4_endpoint->address_bytes, ElementsAre(0, 0, 0, 0));
}

TEST_F(IPEndpointBuilderTest, BuildsIpv6) {
    auto endpoint = builder.with_ipv6({1})->set_port(999)->build();
    EXPECT_TRUE(endpoint.is_ipv6());

    const auto* ipv6_endpoint = endpoint.as_ipv6();
    EXPECT_EQ(ipv6_endpoint->port, 999);
    EXPECT_THAT(
       ipv6_endpoint->address_bytes,
       ElementsAre(1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0)
    );
}

TEST_F(IPEndpointBuilderTest, LoopbackBuildsProperAddress) {
    auto endpoint = builder.with_ipv6_loopback()->set_port(999)->build();
    EXPECT_TRUE(endpoint.is_ipv6());

    const auto* ipv6_endpoint = endpoint.as_ipv6();
    EXPECT_EQ(ipv6_endpoint->port, 999);
    EXPECT_THAT(
       ipv6_endpoint->address_bytes,
       ElementsAre(0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1)
    );
}

TEST_F(IPEndpointBuilderTest, ValuesResetEachBuild) {
    auto endpoint = builder.with_ipv6({1})->set_port(999)->build();
    auto endpoint2 = builder.build();
    EXPECT_TRUE(endpoint.is_ipv6());
    EXPECT_TRUE(endpoint2.is_ipv4());

    const auto* ipv6_endpoint = endpoint.as_ipv6();
    const auto* ipv4_endpoint = endpoint2.as_ipv4();
    EXPECT_EQ(ipv6_endpoint->port, 999);
    EXPECT_EQ(ipv4_endpoint->port, 0);
    EXPECT_THAT(
       ipv6_endpoint->address_bytes,
       ElementsAre(1, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0)
    );
    EXPECT_THAT(ipv4_endpoint->address_bytes, ElementsAre(0, 0, 0, 0));
}

TEST_F(IPEndpointBuilderTest, MultipleAddressesSingleBuilder) {
    auto endpoint = builder.with_ipv6_loopback()->set_port(999)->build();
    auto endpoint2 = builder.with_ipv4_loopback()->build();
    EXPECT_TRUE(endpoint.is_ipv6());
    EXPECT_TRUE(endpoint2.is_ipv4());

    const auto* ipv6_endpoint = endpoint.as_ipv6();
    const auto* ipv4_endpoint = endpoint2.as_ipv4();
    EXPECT_EQ(ipv6_endpoint->port, 999);
    EXPECT_EQ(ipv4_endpoint->port, 0);
    EXPECT_THAT(
       ipv6_endpoint->address_bytes,
       ElementsAre(0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1)
    );
    EXPECT_THAT(ipv4_endpoint->address_bytes, ElementsAre(127, 0, 0, 1));
}

TEST_F(SessionEndpointTest, DefaultIdZero) {
    EXPECT_EQ(endpoint.id, 0);
}

TEST_F(SessionEndpointTest, CompareSessionEndpoints) {
    EXPECT_EQ(endpoint, endpoint2);

    endpoint2.id = 999;
    EXPECT_NE(endpoint, endpoint2);
}

TEST_F(NetworkEndpointTest, PreservesSessionValue) {
    EXPECT_TRUE(session_endpoint.is_session());
    EXPECT_FALSE(session_endpoint.is_ip());

    const auto* endpoint = session_endpoint.as_session();
    EXPECT_EQ(endpoint->id, 999);
}

TEST_F(NetworkEndpointTest, PreservesIPValue) {
    EXPECT_FALSE(ip_endpoint.is_session());
    EXPECT_TRUE(ip_endpoint.is_ip());

    const auto* endpoint = ip_endpoint.as_ip();
    EXPECT_TRUE(endpoint->is_ipv4());
    const auto* ipv4_endpoint = endpoint->as_ipv4();
    EXPECT_EQ(ipv4_endpoint->port, 999);
    EXPECT_THAT(ipv4_endpoint->address_bytes, ElementsAre(0, 0, 0, 0));
}
