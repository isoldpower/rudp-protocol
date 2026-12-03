#include <rudp/platform/io/detail/registration_key.hpp>

namespace rudp::platform::io {

    namespace detail {
        RegistrationKey RegistrationKey::empty() {
            return RegistrationKey{invalid_handle, 0};
        }
    }  // namespace detail
}  // namespace rudp::platform::io
