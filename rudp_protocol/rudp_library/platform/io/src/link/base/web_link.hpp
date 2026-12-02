#pragma once

#include <rudp/platform/io/network_link.hpp>

namespace rudp::platform::io {
    namespace detail {
        class WebLink : public NetworkLink {};
    }  // namespace detail
}  // namespace rudp::platform::io
