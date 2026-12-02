#pragma once

#include <rudp/platform/io/network_link.hpp>
#include <sys/socket_sys.hpp>

namespace rudp::platform::io {
    namespace detail {
        class SocketLink : public NetworkLink {
        public:
            explicit SocketLink(sys::Socket socket);

            NativeHandle native_handle() const override;

        protected:
            sys::Socket binded_socket;
        };
    }  // namespace detail

}  // namespace rudp::platform::io
