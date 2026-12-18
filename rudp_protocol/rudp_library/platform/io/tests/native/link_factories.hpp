#pragma once

#include <rudp/common/endpoint.hpp>
#include <rudp/platform/io/factories.hpp>
#include <rudp/platform/io/network_link.hpp>

#include "../contract_fixtures.hpp"

namespace rudp::platform::io::tests {

    inline common::IPEndpoint loopback(common::AddressFamily family, int port) {
        common::IPEndpointBuilder builder;
        builder.set_port(port);
        if (family == common::AddressFamily::IPv4) {
            builder.with_ipv4_loopback();
        } else {
            builder.with_ipv6_loopback();
        }

        return builder.build();
    }

    inline common::NetworkEndpoint loopback_of(const NetworkLink& link) {
        const common::IPEndpoint* local = link.local_endpoint().as_ip();

        return loopback(local->get_family(), local->port());
    }

    inline common::IPEndpoint wildcard(common::AddressFamily family) {
        if (family == common::AddressFamily::IPv4) {
            return common::IPv4Endpoint::server_endpoint(0);
        }

        return common::IPv6Endpoint::server_endpoint(0);
    }

    inline LinkFactory udp_factory(common::AddressFamily family) {
        return LinkFactory{
           .name = family == common::AddressFamily::IPv4 ? "UdpIPv4"
                                                         : "UdpIPv6",
           .make_link = [family] { return make_udp_link(wildcard(family)); },
           .address_of = loopback_of,
        };
    }

    inline LinkFactory raw_factory(common::AddressFamily family) {
        return LinkFactory{
           .name = family == common::AddressFamily::IPv4 ? "RawIPv4"
                                                         : "RawIPv6",
           .make_link = [family] { return make_raw_link(wildcard(family)); },
           .address_of = loopback_of,
        };
    }

    inline auto all_link_factories() {
        return ::testing::Values(
           udp_factory(common::AddressFamily::IPv4),
           udp_factory(common::AddressFamily::IPv6),
           raw_factory(common::AddressFamily::IPv4),
           raw_factory(common::AddressFamily::IPv6)
        );
    }
}  // namespace rudp::platform::io::tests
