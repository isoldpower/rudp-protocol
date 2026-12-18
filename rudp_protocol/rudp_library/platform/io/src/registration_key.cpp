#include <rudp/platform/io/detail/registration_key.hpp>

namespace rudp::platform::io::detail {
    RegistrationKey RegistrationKey::empty() {
        return RegistrationKey{.link_id = invalid_handle, .generation = 0};
    }
}  // namespace rudp::platform::io::detail
