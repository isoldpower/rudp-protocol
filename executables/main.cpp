#include <cstddef>
#include <iostream>
#include <rudp/common/endpoint.hpp>
#include <string>

auto main() -> int {
    auto test_endpoint = rudp::common::NetworkEndpoint(
        rudp::common::IPv4Endpoint{
            .address_bytes = {192, 153, 122, 122},
            .port = 7000,
        }
    );

    std::cout << std::format(
        "Is IPv4: {}\nIs IPv6: {}\n",
        test_endpoint.is_ipv4(),
        test_endpoint.is_ipv6()
    );

    return 0;
}
