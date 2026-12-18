#include <rudp/platform/io/exceptions.hpp>
#include <rudp/platform/io/factories.hpp>

namespace rudp::platform::io {

    std::unique_ptr<LinkPoller> make_link_poller() {
        throw IOException(
           make_error_code(IOErrorCode::NotImplemented),
           "Link polling is not implemented on Windows yet (WSAPoll backend)"
        );
    }
}  // namespace rudp::platform::io
