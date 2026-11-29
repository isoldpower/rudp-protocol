#include "./socket_sys.hpp"

namespace rudp::platform::io::sys {
    PacketInterpreter::PacketInterpreter(common::AddressFamily family)
        : address_family(family)
        , receive_buffer({}) {}

    EnvelopeReceiveBuffer& PacketInterpreter::get_receiver() {
        return this->receive_buffer;
    }

    SocketReceiveResult::SocketReceiveResult(const SocketPacket& packet)
        : packet(packet) {}

    SocketReceiveResult::SocketReceiveResult(SocketPacketNoData)
        : packet(SocketPacketNoData{}) {}

    SocketReceiveResult::SocketReceiveResult(SocketErrorCode error)
        : packet(error) {}

    SocketReceiveResult SocketReceiveResult::no_data() {
        return SocketReceiveResult{SocketPacketNoData{}};
    }

    SocketReceiveResult SocketReceiveResult::with_data(
       const SocketPacket& packet
    ) {
        return SocketReceiveResult{packet};
    }

    SocketReceiveResult SocketReceiveResult::with_error(SocketErrorCode error) {
        return SocketReceiveResult{error};
    }

    std::optional<SocketErrorCode> SocketReceiveResult::error() const {
        if (auto* e = std::get_if<SocketErrorCode>(&this->packet)) {
            return *e;
        }

        return std::nullopt;
    }

    bool SocketReceiveResult::is_empty() const {
        return std::holds_alternative<SocketPacketNoData>(this->packet);
    }

    const SocketPacket* SocketReceiveResult::as_data() const {
        return std::get_if<SocketPacket>(&this->packet);
    }
}  // namespace rudp::platform::io::sys
