#include <gtest/gtest.h>
#include <unistd.h>

#include <array>
#include <cerrno>
#include <memory>
#include <rudp/platform/io/exceptions.hpp>
#include <rudp/platform/io/factories.hpp>
#include <rudp/platform/io/link_poller.hpp>
#include <system_error>

#include "../../test_helpers.hpp"

namespace rudp::platform::io::tests {

    namespace {
        constexpr auto PROMPT = 1000ms;

        class Pipe {
        public:
            Pipe() {
                if (::pipe(this->ends.data()) != 0) {
                    throw std::system_error(errno, std::system_category());
                }
            }

            ~Pipe() {
                this->close_read();
                this->close_write();
            }

            Pipe(const Pipe&) = delete;
            Pipe& operator=(const Pipe&) = delete;
            Pipe(Pipe&&) = delete;
            Pipe& operator=(Pipe&&) = delete;

            [[nodiscard]] int read_end() const {
                return this->ends.at(0);
            }

            void write_byte() const {
                const char byte = 'x';
                ASSERT_EQ(::write(this->ends.at(1), &byte, 1), 1);
            }

            void close_read() {
                close_end(this->ends.at(0));
            }

            void close_write() {
                close_end(this->ends.at(1));
            }

        private:
            std::array<int, 2> ends{-1, -1};

            static void close_end(int& end) {
                if (end >= 0) {
                    ::close(end);
                    end = -1;
                }
            }
        };

        int make_closed_descriptor() {
            const Pipe pipe;
            return pipe.read_end();
        }

        class PosixPollerTest : public ::testing::Test {
        protected:
            RecordingListener listener;
            std::unique_ptr<LinkPoller> poller = make_link_poller();
        };
    }  // namespace

    TEST_F(PosixPollerTest, RejectsClosedDescriptor) {
        HandleOnlyLink link(make_closed_descriptor());

        try {
            (void)poller->add_to_bus(link, listener);
            FAIL() << "registering a closed descriptor must throw";
        } catch (const SocketIOException& error) {
            EXPECT_EQ(
               error.code(),
               make_error_code(IOErrorCode::QueueRegistration)
            );
            EXPECT_EQ(error.source_errno(), EBADF);
        }
    }

    TEST_F(PosixPollerTest, FailedRegistrationLeavesPollerUsable) {
        HandleOnlyLink closed_link(make_closed_descriptor());
        EXPECT_ANY_THROW((void)poller->add_to_bus(closed_link, listener));

        Pipe pipe;
        HandleOnlyLink link(pipe.read_end());
        const auto registration = poller->add_to_bus(link, listener);
        pipe.write_byte();

        poller->wait(PROMPT);

        ASSERT_EQ(listener.readable_count, 1U);
        EXPECT_EQ(listener.readable_links.front(), &link);
    }

    TEST_F(PosixPollerTest, PipeDataIsReadable) {
        Pipe pipe;
        HandleOnlyLink link(pipe.read_end());
        const auto registration = poller->add_to_bus(link, listener);

        pipe.write_byte();
        poller->wait(PROMPT);

        EXPECT_EQ(listener.readable_count, 1U);
        EXPECT_EQ(listener.interrupt_count, 0U);
        EXPECT_EQ(listener.error_count, 0U);
    }

    TEST_F(PosixPollerTest, PeerHangupIsReportedAsInterrupted) {
        Pipe pipe;
        HandleOnlyLink link(pipe.read_end());
        const auto registration = poller->add_to_bus(link, listener);

        pipe.close_write();
        poller->wait(PROMPT);

        EXPECT_EQ(listener.interrupt_count, 1U);
        EXPECT_EQ(listener.readable_count, 0U);
        EXPECT_EQ(listener.error_count, 0U);
    }
}  // namespace rudp::platform::io::tests
