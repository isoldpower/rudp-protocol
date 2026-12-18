#include <rudp/platform/io/exceptions.hpp>

#include "../socket_sys.hpp"

namespace rudp::platform::io::internal::sys {

    namespace {
        [[noreturn]] void throw_not_implemented() {
            throw IOException(
               make_error_code(IOErrorCode::NotImplemented),
               "Sockets are not implemented on Windows yet"
            );
        }
    }  // namespace

    Socket Socket::open_udp_socket(common::AddressFamily /*family*/) {
        throw_not_implemented();
    }

    Socket Socket::open_raw_socket(common::AddressFamily /*family*/) {
        throw_not_implemented();
    }

    void Socket::bind_socket(const common::IPEndpoint& /*local_endpoint*/) {
        throw_not_implemented();
    }

    SocketSendResult Socket::send_over_socket(
       const common::IPEndpoint& /*endpoint*/,
       const common::AnonymousEnvelopeSet& /*message_pieces*/
    ) const {
        throw_not_implemented();
    }

    SocketReceiveResult Socket::receive_on_socket() {
        throw_not_implemented();
    }

    void Socket::close_if_open() noexcept {
        this->socket_handle = invalid_handle;
    }
}  // namespace rudp::platform::io::internal::sys
