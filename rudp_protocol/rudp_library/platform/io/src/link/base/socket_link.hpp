#pragma once

#include <rudp/platform/io/network_link.hpp>
#include <sys/socket_sys.hpp>

namespace rudp::platform::io::detail {

    class SocketLink : public NetworkLink {
    public:
        explicit SocketLink(sys::Socket socket);

        NativeHandle native_handle() const override;

    protected:
        sys::Socket binded_socket;
    };
}  // namespace rudp::platform::io::detail
