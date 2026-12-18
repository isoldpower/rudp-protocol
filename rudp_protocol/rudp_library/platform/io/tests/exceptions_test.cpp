#include <gmock/gmock.h>
#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cerrno>
#include <rudp/platform/io/exceptions.hpp>
#include <string>
#include <system_error>
#include <type_traits>
#include <utility>

namespace rudp::platform::io::tests {

    MATCHER_P(HasSubstrIgnoreCase, expected_substr, "") {
        auto to_lower = [](std::string s) {
            std::ranges::transform(s, s.begin(), [](unsigned char c) {
                return std::tolower(c);
            });

            return s;
        };

        return to_lower(std::string(arg))
                  .find(to_lower(std::string(expected_substr))) !=
               std::string::npos;
    }

    TEST(IOErrorCategory, IdenticBetweenCalls) {
        const auto& category_one = io_category();
        const auto& category_two = io_category();

        EXPECT_EQ(&category_one, &category_two);
        EXPECT_EQ(category_one, category_two);
    }

    TEST(IOErrorCategory, CopyForbidden) {
        EXPECT_FALSE(std::is_copy_constructible_v<IOErrorCategory>);
        EXPECT_FALSE(std::is_copy_assignable_v<IOErrorCategory>);
    }

    TEST(IOErrorCategory, IOName) {
        const auto& category = io_category();

        EXPECT_STREQ(category.name(), "platform-io");
    }

    TEST(IOErrorCategory, ErrorCodeMessages) {
        const auto& category = io_category();
        const auto message_checks = std::to_array<
           std::pair<IOErrorCode, std::string>
        >({
           std::make_pair(
              IOErrorCode::NotImplemented,
              "Operation is not implemented on this platform"
           ),
           std::make_pair(
              IOErrorCode::ContractViolation,
              "Caller violated the API contract"
           ),
           std::make_pair(
              IOErrorCode::SocketInitialization,
              "Socket initialization failed"
           ),
           std::make_pair(
              IOErrorCode::SocketModification,
              "Failed to change socket options"
           ),
           std::make_pair(IOErrorCode::SocketBind, "Failed to bind socket"),
           std::make_pair(
              IOErrorCode::SocketSend,
              "Failed to send over socket"
           ),
           std::make_pair(
              IOErrorCode::SocketReceive,
              "Failed to receive on socket"
           ),
           std::make_pair(IOErrorCode::SocketCreate, "Failed to create socket"),
           std::make_pair(IOErrorCode::NotDefined, "Object is not initialized"),
           std::make_pair(
              IOErrorCode::NotReady,
              "Object is not ready for this operation"
           ),
           std::make_pair(
              IOErrorCode::OpenQueueFailure,
              "Failed to open event queue"
           ),
           std::make_pair(
              IOErrorCode::QueueRegistration,
              "Failed to register link in event queue"
           ),
           std::make_pair(
              IOErrorCode::QueueWait,
              "Failed to wait on event queue"
           ),
           std::make_pair(
              IOErrorCode::QueueMessageMalformed,
              "Event queue reported a malformed event"
           ),
           std::make_pair(IOErrorCode::QueueWake, "Failed to wake event queue"),
           std::make_pair(
              IOErrorCode::PacketMalformed,
              "Received packet is malformed"
           ),
        });

        for (const auto& [code, expected] : message_checks) {
            EXPECT_EQ(category.message(static_cast<int>(code)), expected);
        }

        EXPECT_EQ(category.message(999), "Unknown Platform IO error");
    }

    TEST(IOErrorCode, ErrorCodeIntegrity) {
        const IOErrorCode test_code = IOErrorCode::UnknownException;
        std::error_code error_code{test_code};

        EXPECT_EQ(error_code.category(), io_category());
        EXPECT_NE(error_code.category(), std::generic_category());
        EXPECT_EQ(error_code.value(), static_cast<int>(test_code));
        EXPECT_EQ(error_code.message(), "Unknown Platform IO error");
    }

    TEST(IOErrorCode, ErrorCodeSemantics) {
        EXPECT_EQ(
           std::error_code{IOErrorCode::NotImplemented},
           std::errc::function_not_supported
        );
        EXPECT_EQ(
           std::error_code{IOErrorCode::ContractViolation},
           std::errc::invalid_argument
        );
        EXPECT_EQ(
           std::error_code{IOErrorCode::NotReady},
           std::errc::invalid_argument
        );
        EXPECT_EQ(
           std::error_code{IOErrorCode::NotDefined},
           std::errc::bad_file_descriptor
        );
        EXPECT_EQ(
           std::error_code{IOErrorCode::QueueMessageMalformed},
           std::errc::bad_message
        );
        EXPECT_EQ(
           std::error_code{IOErrorCode::PacketMalformed},
           std::errc::bad_message
        );
    }

    TEST(IOExceptionTest, CatchableIOException) {
        try {
            throw IOException(IOErrorCode::UnknownException, "Test Exception");
        } catch (const IOException& error) {
            const auto& error_code = error.code();

            EXPECT_EQ(
               error_code.value(),
               static_cast<int>(IOErrorCode::UnknownException)
            );
            EXPECT_EQ(error_code.category().name(), io_category().name());
            EXPECT_EQ(error_code.message(), "Unknown Platform IO error");
        } catch (...) {
            FAIL();
        }
    }

    TEST(SocketIOExceptionTest, CatchableSocketIOException) {
        try {
            throw SocketIOException(
               0,
               IOErrorCode::UnknownException,
               "Test Exception"
            );
        } catch (const SocketIOException& error) {
            const auto& error_code = error.code();

            EXPECT_EQ(
               error_code.value(),
               static_cast<int>(IOErrorCode::UnknownException)
            );
            EXPECT_EQ(error_code.category().name(), io_category().name());
        } catch (...) {
            FAIL();
        }
    }

    TEST(SocketIOExceptionTest, CatchableIOException) {
        try {
            throw SocketIOException(
               0,
               IOErrorCode::UnknownException,
               "Test Exception"
            );
        } catch (const IOException& error) {
            const auto& error_code = error.code();

            EXPECT_EQ(
               error_code.value(),
               static_cast<int>(IOErrorCode::UnknownException)
            );
            EXPECT_EQ(error_code.category().name(), io_category().name());
        } catch (...) {
            FAIL();
        }
    }

    TEST(SocketIOExceptionTest, IncludesErrnoPreamble) {
        try {
            throw SocketIOException(
               0,
               IOErrorCode::UnknownException,
               "Test Exception"
            );
        } catch (const IOException& error) {
            EXPECT_THAT(error.what(), HasSubstrIgnoreCase("errno"));
        } catch (...) {
            FAIL();
        }
    }

    TEST(IOErrorCategory, ZeroIsNotAKnownCode) {
        EXPECT_EQ(io_category().message(0), "Unknown Platform IO error");
    }

    TEST(IOErrorCategory, OutOfRangeValuesDoNotAliasKnownCodes) {
        const auto& category = io_category();
        const int aliases_not_implemented = 256 + static_cast<int>(
                                                     IOErrorCode::NotImplemented
                                                  );
        const int aliases_packet_malformed = 256 +
                                             static_cast<int>(
                                                IOErrorCode::PacketMalformed
                                             );

        EXPECT_EQ(
           category.message(aliases_not_implemented),
           "Unknown Platform IO error"
        );
        EXPECT_EQ(
           category.message(aliases_packet_malformed),
           "Unknown Platform IO error"
        );
        EXPECT_EQ(category.message(-255), "Unknown Platform IO error");

        const std::error_code foreign{aliases_not_implemented, category};
        EXPECT_NE(foreign, std::errc::function_not_supported);
    }

    TEST(IOErrorCode, OperationalFailuresHaveNoGenericEquivalent) {
        for (
           const IOErrorCode code : {
              IOErrorCode::SocketInitialization,
              IOErrorCode::SocketBind,
              IOErrorCode::SocketSend,
              IOErrorCode::QueueWait,
              IOErrorCode::UnknownException,
           }
        ) {
            const auto condition = io_category().default_error_condition(
               static_cast<int>(code)
            );
            EXPECT_EQ(condition.category(), io_category());
            EXPECT_EQ(condition.value(), static_cast<int>(code));
        }
    }

    TEST(IOErrorCode, ImplicitlyConvertsToErrorCode) {
        const std::error_code error_code = IOErrorCode::QueueWake;

        EXPECT_EQ(error_code, make_error_code(IOErrorCode::QueueWake));
        EXPECT_EQ(error_code.category(), io_category());
    }

    TEST(IOExceptionTest, IsASystemError) {
        EXPECT_TRUE((std::is_base_of_v<std::system_error, IOException>));
        EXPECT_TRUE((std::is_base_of_v<IOException, SocketIOException>));
    }

    TEST(IOExceptionTest, WhatContainsMessageAndCategoryText) {
        const IOException error(IOErrorCode::SocketBind, "custom detail");

        EXPECT_THAT(error.what(), ::testing::HasSubstr("custom detail"));
        EXPECT_THAT(
           error.what(),
           ::testing::HasSubstr("Failed to bind socket")
        );
    }

    TEST(SocketIOExceptionTest, ExposesSourceErrno) {
        const SocketIOException error(
           EADDRINUSE,
           IOErrorCode::SocketBind,
           "bind failed"
        );

        EXPECT_EQ(error.source_errno(), EADDRINUSE);
        EXPECT_EQ(error.code(), make_error_code(IOErrorCode::SocketBind));
    }

    TEST(SocketIOExceptionTest, SystemCodeUsesSystemCategory) {
        const SocketIOException error(EADDRINUSE, IOErrorCode::SocketBind);

        EXPECT_EQ(error.system_code().category(), std::system_category());
        EXPECT_EQ(error.system_code().value(), EADDRINUSE);
        EXPECT_EQ(error.system_code(), std::errc::address_in_use);
    }

    TEST(SocketIOExceptionTest, WhatContainsErrnoMessageAndCategoryText) {
        const SocketIOException error(
           EADDRINUSE,
           IOErrorCode::SocketBind,
           "custom detail"
        );
        const std::string what = error.what();

        EXPECT_THAT(what, ::testing::HasSubstr(std::to_string(EADDRINUSE)));
        EXPECT_THAT(what, ::testing::HasSubstr("custom detail"));
        EXPECT_THAT(what, ::testing::HasSubstr("Failed to bind socket"));
    }

    TEST(SocketIOExceptionTest, TwoArgumentFormStillNamesErrno) {
        const SocketIOException error(ECONNREFUSED, IOErrorCode::SocketSend);
        const std::string what = error.what();

        EXPECT_THAT(what, HasSubstrIgnoreCase("errno"));
        EXPECT_THAT(what, ::testing::HasSubstr(std::to_string(ECONNREFUSED)));
        EXPECT_THAT(what, ::testing::HasSubstr("Failed to send over socket"));
    }
}  // namespace rudp::platform::io::tests
