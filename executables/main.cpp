#include <cstddef>
#include <iostream>
#include <rudp/common/endpoint.hpp>
#include <rudp/platform/io/link.hpp>
#include <rudp/platform/io/udp_link.hpp>
#include <string>

using namespace rudp::platform::io;
using namespace rudp::common;

constexpr uint16_t SERVER_PORT = 3000;

void initialize_and_send();
void start_listening();

auto main(int argc, char* argv[]) -> int {
    if (argc >= 2 && std::string{argv[1]} == "server") {
        std::cout << "Starting program in SERVER mode\n";
        start_listening();
    } else {
        std::cout << "Starting program in CLIENT mode\n";
        initialize_and_send();
    }

    return 0;
}

void initialize_and_send() {
    auto send_link = std::make_unique<UdpLink>(IPv4Endpoint::client_endpoint());
    NetworkEndpoint destination = IPv4Endpoint{
        .address_bytes = {127, 0, 0, 1},
        .port = SERVER_PORT,
    };

    std::string_view message_text = "Hello, world\n";
    AnonymousEnvelope message = std::as_bytes(
        std::span{message_text.data(), message_text.size()}
    );

    std::array<AnonymousEnvelope, 1> envelopes{message};
    AnonymousEnvelopeSet messages = envelopes;

    send_link->send_message(destination, messages);
}

void start_listening() {
    auto receive_link = std::make_unique<UdpLink>(
        IPv4Endpoint::server_endpoint(SERVER_PORT)
    );
    receive_link->try_receive();
}
