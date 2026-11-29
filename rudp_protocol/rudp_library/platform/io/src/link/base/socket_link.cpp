#include "./socket_link.hpp"

namespace rudp::platform::io::detail {

    SocketLink::SocketLink(sys::Socket socket)
        : binded_socket(std::move(socket)) {}

    NativeHandle SocketLink::native_handle() const {
        return this->binded_socket.get_handle();
    }
}  // namespace rudp::platform::io::detail
