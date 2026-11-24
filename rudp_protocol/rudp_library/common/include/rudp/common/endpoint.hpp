#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <variant>

namespace rudp::common {

    enum class AddressFamily : uint8_t {
        IPv4 = 4,
        IPv6 = 16,
    };

    template <AddressFamily Family>
    struct NetworkEndpointBase {
    public:
        static constexpr AddressFamily family = Family;
        static constexpr std::size_t address_size = static_cast<std::size_t>(
            Family
        );

        std::array<uint8_t, address_size> address_bytes{};
        uint16_t port = 0;

        static constexpr NetworkEndpointBase<Family> server_endpoint(
            std::uint16_t port
        ) {
            return NetworkEndpointBase<Family>{.port = port};
        }

        static constexpr NetworkEndpointBase<Family> client_endpoint() {
            return NetworkEndpointBase<Family>{};
        }

        static constexpr NetworkEndpointBase<Family> from_octets(
            std::uint8_t one,
            std::uint8_t two,
            std::uint8_t three,
            std::uint8_t four,
            std::uint16_t port
        )
            requires(Family == AddressFamily::IPv4)
        {
            return NetworkEndpointBase<Family>{
                .address_bytes = {one, two, three, four},
                .port = port
            };
        }

        bool operator==(const NetworkEndpointBase<Family>&) const = default;
    };

    using IPv4Endpoint = NetworkEndpointBase<AddressFamily::IPv4>;
    using IPv6Endpoint = NetworkEndpointBase<AddressFamily::IPv6>;

    class NetworkEndpoint {
    public:
        NetworkEndpoint(const IPv4Endpoint& endpoint)
            : real_value(endpoint) {}
        NetworkEndpoint(const IPv6Endpoint& endpoint)
            : real_value(endpoint) {}

        bool is_ipv4() const {
            return std::holds_alternative<IPv4Endpoint>(real_value);
        }
        bool is_ipv6() const {
            return std::holds_alternative<IPv6Endpoint>(real_value);
        }

        const IPv4Endpoint* as_ipv4() const {
            return std::get_if<IPv4Endpoint>(&real_value);
        }
        const IPv6Endpoint* as_ipv6() const {
            return std::get_if<IPv6Endpoint>(&real_value);
        }

        std::uint16_t port() const {
            auto visitor_get_port = [](const auto& endpoint) {
                return endpoint.port;
            };

            return std::visit(visitor_get_port, real_value);
        }

        template <typename F>
        decltype(auto) visit(F&& function) const {
            return std::visit(std::forward<F>(function), real_value);
        }

        bool operator==(const NetworkEndpoint&) const = default;

    private:
        std::variant<IPv4Endpoint, IPv6Endpoint> real_value;
    };

    std::string to_string(const NetworkEndpoint&);
}  // namespace rudp::common

template <rudp::common::AddressFamily Family>
struct std::hash<rudp::common::NetworkEndpointBase<Family>> {
    size_t operator()(
        const rudp::common::NetworkEndpointBase<Family>& endpoint
    ) const noexcept {
        std::size_t family_hash = static_cast<std::size_t>(endpoint.family);
        std::size_t port_hash = std::hash<uint16_t>{}(endpoint.port);

        std::size_t hash = port_hash ^ (family_hash << sizeof(endpoint.port));
        // We mix each byte's value into each bit we already have in hash by
        // multiplying it by value. Why 31: Its odd, its close to the power of 2
        // (31 = 32 - 1, or (hash << 5) - hash), and it's prime.
        for (uint8_t addr_byte : endpoint.address_bytes) {
            hash = (hash * 31) + addr_byte;
        }

        return hash;
    }
};

template <>
struct std::hash<rudp::common::NetworkEndpoint> {
    std::size_t operator()(
        const rudp::common::NetworkEndpoint& endpoint
    ) const noexcept {
        auto visitor_hash = [](const auto& inner_endpoint) {
            return std::hash<std::remove_cvref_t<decltype(inner_endpoint)>>{}(
                inner_endpoint
            );
        };

        return endpoint.visit(visitor_hash);
    }
};
