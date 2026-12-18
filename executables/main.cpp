#include <array>
#include <charconv>
#include <cstddef>
#include <cstring>
#include <exception>
#include <format>
#include <iostream>
#include <memory>
#include <rudp/common/endpoint.hpp>
#include <rudp/platform/io/factories.hpp>
#include <span>
#include <string>
#include <string_view>
#include <vector>

using namespace rudp::platform::io;
using namespace rudp::common;

namespace {
    constexpr std::array<uint16_t, 3> SERVER_PORTS = {3000, 3001, 3002};

    void initialize_and_send(uint16_t port_number) {
        auto send_link = make_udp_link(IPv4Endpoint::client_endpoint());
        const NetworkEndpoint destination = IPv4Endpoint{
           .address_bytes = {127, 0, 0, 1},
           .port = port_number,
        };

        const std::string_view message_text = "Hello, world\n";
        const AnonymousEnvelope message = std::as_bytes(
           std::span{message_text.data(), message_text.size()}
        );

        std::array<AnonymousEnvelope, 1> envelopes{message};
        const AnonymousEnvelopeSet messages = envelopes;

        SendResult result = send_link->send_message(destination, messages);
        if (!result.ok()) {
            std::cerr << std::format(
               "Send failed with status {}: {}\n",
               static_cast<int>(result.status),
               result.error.message()
            );
        }
    }

    class ConsoleLinkListener : public LinkListener {
    public:
        void on_interrupted(NetworkLink& source_link) override {
            const NetworkEndpoint& endpoint = source_link.local_endpoint();
            const IPEndpoint* ip_endpoint = endpoint.as_ip();

            std::cout << std::format(
               "Connection (PORT {}) interrupted by the peer\n",
               ip_endpoint->port()
            );
        }

        void on_readable(NetworkLink& source_link) override {
            const NetworkEndpoint& endpoint = source_link.local_endpoint();
            const IPEndpoint* ip_endpoint = endpoint.as_ip();
            auto received_data = source_link.try_receive();

            std::cout << std::format(
               "Received (PORT {}) with status {}:\n",
               std::to_string(ip_endpoint->port()),
               std::to_string(static_cast<int>(received_data.status))
            );

            if (received_data.ok() && received_data.message.has_value()) {
                auto message = received_data.message->data;
                std::cout << std::format(
                   "{}\n",
                   std::string{
                      reinterpret_cast<const char*>(message.data()),
                      message.size()
                   }
                );
            }
        }

        void on_error(
           NetworkLink& source_link,
           std::error_code error
        ) override {
            const NetworkEndpoint& endpoint = source_link.local_endpoint();
            const IPEndpoint* ip_endpoint = endpoint.as_ip();

            std::cerr << std::format(
               "Error (PORT {}) couldn't receive the message: {}\n",
               ip_endpoint->port(),
               error.message()
            );
        }
    };

    void start_listening() {
        std::array<std::unique_ptr<NetworkLink>, 3> receive_links{
           make_udp_link(IPv4Endpoint::server_endpoint(SERVER_PORTS.at(0))),
           make_udp_link(IPv4Endpoint::server_endpoint(SERVER_PORTS.at(1))),
           make_udp_link(IPv4Endpoint::server_endpoint(SERVER_PORTS.at(2))),
        };
        ConsoleLinkListener link_listener;

        std::unique_ptr<LinkPoller> poller = make_link_poller();
        std::vector<PollerRegistration> registrations;
        registrations.reserve(3);
        for (std::size_t i = 0; i < 3; i++) {
            registrations.emplace_back(
               poller->add_to_bus(*receive_links.at(i), link_listener)
            );
        }

        while (true) {
            poller->wait(Duration{1000});
        }
    }
}  // namespace

auto main(int argc, char* argv[]) -> int {
    try {
        if (argc >= 2 && std::string{argv[1]} == "server") {
            std::cout << "Starting program in SERVER mode\n";
            start_listening();
        } else {
            uint16_t port_number = SERVER_PORTS.at(0);
            if (argc >= 2) {
                std::from_chars(
                   argv[1],
                   argv[1] + std::strlen(argv[1]),
                   port_number
                );
            }

            std::cout << std::format(
               "Starting program in CLIENT mode with target PORT {}\n",
               port_number
            );

            initialize_and_send(port_number);
        }
    } catch (const std::exception& error) {
        std::cerr << "Fatal error: " << error.what() << '\n';
        return 1;
    } catch (...) {
        std::cerr << "Fatal error: unknown exception\n";
        return 1;
    }

    return 0;
}
