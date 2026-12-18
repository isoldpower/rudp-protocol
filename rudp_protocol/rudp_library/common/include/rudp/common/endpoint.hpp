#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>

namespace rudp::common {

    constexpr std::size_t BITS_IN_BYTE = 8;

    enum class AddressFamily : uint8_t {
        IPv4 = 4,
        IPv6 = 16,
    };

    constexpr std::array ADDRESS_FAMILIES{
       AddressFamily::IPv4,
       AddressFamily::IPv6,
    };

    constexpr std::string_view address_family_verbose(AddressFamily family) {
        switch (family) {
            case AddressFamily::IPv4:
                return "IPv4";
            case AddressFamily::IPv6:
                return "IPv6";
            default:
                break;
        }

        return "";
    }

    template <AddressFamily Family>
    struct IPEndpointBase {
    public:
        static constexpr AddressFamily family = Family;
        static constexpr std::size_t address_size = static_cast<std::size_t>(
           Family
        );

        std::array<uint8_t, address_size> address_bytes{};
        uint16_t port = 0;
        uint32_t scope_id = 0;

        static constexpr IPEndpointBase<Family> server_endpoint(
           std::uint16_t port
        ) {
            return IPEndpointBase<Family>{
               .address_bytes = std::array<uint8_t, address_size>{0},
               .port = port,
            };
        }

        static constexpr IPEndpointBase<Family> client_endpoint() {
            return IPEndpointBase<Family>{
               .address_bytes = std::array<uint8_t, address_size>{0},
               .port = 0,
            };
        }

        static constexpr IPEndpointBase<Family> from_octets(
           std::uint8_t one,
           std::uint8_t two,
           std::uint8_t three,
           std::uint8_t four,
           std::uint16_t port
        )
            requires(Family == AddressFamily::IPv4)
        {
            return IPEndpointBase<Family>{
               .address_bytes = {one, two, three, four},
               .port = port,
            };
        }

        bool operator==(const IPEndpointBase<Family>&) const = default;
    };

    struct SessionEndpoint {
    public:
        std::uint64_t id{0};

        bool operator==(const SessionEndpoint&) const = default;
    };

    using IPv4Endpoint = IPEndpointBase<AddressFamily::IPv4>;
    using IPv6Endpoint = IPEndpointBase<AddressFamily::IPv6>;

    class IPEndpoint {
    public:
        IPEndpoint(const IPv4Endpoint& endpoint)
            : real_value(endpoint) {}
        IPEndpoint(const IPv6Endpoint& endpoint)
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

        AddressFamily get_family() const {
            if (this->is_ipv4()) {
                return AddressFamily::IPv4;
            }
            if (this->is_ipv6()) {
                return AddressFamily::IPv6;
            }

            throw std::logic_error(
               "get_family(): IPEndpoint is neither IPv4 nor IPv6"
            );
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

        bool operator==(const IPEndpoint&) const = default;

    private:
        std::variant<IPv4Endpoint, IPv6Endpoint> real_value;
    };

    class IPEndpointBuilder {
    public:
        IPEndpointBuilder* set_port(int port) {
            this->port = port;
            return this;
        }

        IPEndpointBuilder* with_ipv4_loopback() {
            this->is_ipv4 = true;
            this->address_bytes = std::array<std::uint8_t, 16>{127, 0, 0, 1};

            return this;
        }

        IPEndpointBuilder* with_ipv4(std::array<uint8_t, 4> bytes) {
            this->is_ipv4 = true;
            for (std::size_t i = 0; i < bytes.size(); i++) {
                address_bytes.at(i) = bytes.at(i);
            }

            return this;
        }

        IPEndpointBuilder* with_ipv6_loopback() {
            this->is_ipv4 = false;
            this->address_bytes = std::array<std::uint8_t, 16>{0};
            this->address_bytes.at(15) = 1;

            return this;
        }

        IPEndpointBuilder* with_ipv6(std::array<uint8_t, 16> bytes) {
            this->is_ipv4 = false;
            for (std::size_t i = 0; i < bytes.size(); i++) {
                address_bytes.at(i) = bytes.at(i);
            }

            return this;
        }

        IPEndpoint build() {
            if (this->is_ipv4) {
                IPv4Endpoint endpoint{.port = this->port};
                std::copy_n(
                   this->address_bytes.begin(),
                   endpoint.address_bytes.size(),
                   endpoint.address_bytes.begin()
                );

                this->reset_values();
                return IPEndpoint{endpoint};
            }

            IPv6Endpoint endpoint{.port = this->port};
            std::copy_n(
               this->address_bytes.begin(),
               endpoint.address_bytes.size(),
               endpoint.address_bytes.begin()
            );

            this->reset_values();
            return IPEndpoint{endpoint};
        }

    private:
        bool is_ipv4{true};

        std::uint16_t port{0};
        std::array<std::uint8_t, 16> address_bytes{0};

        void reset_values() {
            this->port = 0;
            this->is_ipv4 = true;
            this->address_bytes = {0};
        }
    };

    class NetworkEndpoint {
    public:
        NetworkEndpoint(const IPEndpoint& endpoint)
            : real_value(endpoint) {}
        NetworkEndpoint(const SessionEndpoint& endpoint)
            : real_value(endpoint) {}
        NetworkEndpoint(const IPv4Endpoint& endpoint)
            : real_value(IPEndpoint{endpoint}) {}
        NetworkEndpoint(const IPv6Endpoint& endpoint)
            : real_value(IPEndpoint{endpoint}) {}

        bool is_ip() const {
            return std::holds_alternative<IPEndpoint>(this->real_value);
        }
        bool is_session() const {
            return std::holds_alternative<SessionEndpoint>(this->real_value);
        }

        const IPEndpoint* as_ip() const {
            return std::get_if<IPEndpoint>(&this->real_value);
        }
        const SessionEndpoint* as_session() const {
            return std::get_if<SessionEndpoint>(&this->real_value);
        }

        template <typename F>
        decltype(auto) visit(F&& function) const {
            return std::visit(std::forward<F>(function), this->real_value);
        }

        bool operator==(const NetworkEndpoint&) const = default;

    private:
        std::variant<IPEndpoint, SessionEndpoint> real_value;
    };

    std::string to_string(const IPEndpoint&);
    std::string to_string(const SessionEndpoint&);
    std::string to_string(const NetworkEndpoint&);
}  // namespace rudp::common

template <rudp::common::AddressFamily Family>
struct std::hash<rudp::common::IPEndpointBase<Family>> {
    size_t operator()(
       const rudp::common::IPEndpointBase<Family>& endpoint
    ) const noexcept {
        auto family_hash = static_cast<std::size_t>(endpoint.family);
        std::size_t port_hash = std::hash<uint16_t>{}(endpoint.port);

        std::size_t hash = port_hash ^ (family_hash
                                        << (sizeof(endpoint.port) *
                                            rudp::common::BITS_IN_BYTE));
        // We mix each byte's value into each bit we already have in hash by
        // multiplying it by value. Why 31: Its odd, its close to the power
        // of 2 (31 = 32 - 1, or (hash << 5) - hash), and it's prime.
        for (uint8_t addr_byte : endpoint.address_bytes) {
            hash = (hash * 31) + addr_byte;
        }
        hash = (hash * 31) + endpoint.scope_id;

        return hash;
    }
};

template <>
struct std::hash<rudp::common::IPEndpoint> {
    std::size_t operator()(
       const rudp::common::IPEndpoint& endpoint
    ) const noexcept {
        if (const auto* ipv4 = endpoint.as_ipv4()) {
            return std::hash<rudp::common::IPv4Endpoint>{}(*ipv4);
        }
        if (const auto* ipv6 = endpoint.as_ipv6()) {
            return std::hash<rudp::common::IPv6Endpoint>{}(*ipv6);
        }

        return 0;
    }
};

template <>
struct std::hash<rudp::common::SessionEndpoint> {
    std::size_t operator()(
       const rudp::common::SessionEndpoint& endpoint
    ) const noexcept {
        return std::hash<std::uint64_t>{}(endpoint.id);
    }
};

template <>
struct std::hash<rudp::common::NetworkEndpoint> {
    std::size_t operator()(
       const rudp::common::NetworkEndpoint& endpoint
    ) const noexcept {
        if (const auto* ip = endpoint.as_ip()) {
            return std::hash<rudp::common::IPEndpoint>{}(*ip) * 31;
        }
        if (const auto* session = endpoint.as_session()) {
            return (std::hash<rudp::common::SessionEndpoint>{}(*session) * 31) +
                   1;
        }

        return 0;
    }
};
