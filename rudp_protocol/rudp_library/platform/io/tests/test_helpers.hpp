#pragma once

#include <gtest/gtest.h>

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <functional>
#include <rudp/common/endpoint.hpp>
#include <rudp/common/envelope.hpp>
#include <rudp/platform/io/exceptions.hpp>
#include <rudp/platform/io/link_poller.hpp>
#include <rudp/platform/io/network_link.hpp>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

namespace rudp::platform::io::tests {

    using namespace std::chrono_literals;

    class RecordingListener : public LinkListener {
    public:
        std::size_t readable_count{0};
        std::size_t error_count{0};
        std::size_t interrupt_count{0};

        std::vector<const NetworkLink*> readable_links;
        std::vector<std::error_code> errors;

        std::function<void(NetworkLink&)> on_readable_hook;

        void on_interrupted(NetworkLink& /*source_link*/) override {
            this->interrupt_count++;
        }

        void on_readable(NetworkLink& source_link) override {
            this->readable_count++;
            this->readable_links.push_back(&source_link);

            if (this->on_readable_hook) {
                this->on_readable_hook(source_link);
            }
        }

        void on_error(
           NetworkLink& /*source_link*/,
           std::error_code error_code
        ) override {
            this->error_count++;
            this->errors.push_back(error_code);
        }

        [[nodiscard]] std::size_t total() const {
            return this->readable_count + this->error_count +
                   this->interrupt_count;
        }
    };

    class HandleOnlyLink final : public NetworkLink {
    public:
        explicit HandleOnlyLink(NativeHandle handle)
            : handle(handle)
            , local(common::IPv4Endpoint{}) {}

        SendResult send_message(
           const common::NetworkEndpoint& /*destination*/,
           const common::AnonymousEnvelopeSet& /*message*/
        ) override {
            return SendResult{};
        }

        ReceiveResult try_receive() override {
            return ReceiveResult{};
        }

        std::size_t max_payload() const override {
            return 0;
        }

        const common::NetworkEndpoint& local_endpoint() const override {
            return this->local;
        }

        NativeHandle native_handle() const override {
            return this->handle;
        }

    private:
        NativeHandle handle;
        common::NetworkEndpoint local;
    };

    inline std::vector<std::byte> make_payload(
       std::size_t size,
       std::uint8_t seed = 0
    ) {
        std::vector<std::byte> payload(size);
        for (std::size_t i = 0; i < size; i++) {
            payload.at(i) = static_cast<std::byte>(((i * 31) + seed) & 0xFF);
        }

        return payload;
    }

    inline std::string to_text(common::AnonymousEnvelope envelope) {
        std::string text(envelope.size(), '\0');
        std::ranges::transform(envelope, text.begin(), [](std::byte byte) {
            return static_cast<char>(byte);
        });

        return text;
    }

    inline ReceiveResult receive_within(
       NetworkLink& link,
       std::chrono::milliseconds timeout = 500ms
    ) {
        const auto deadline = std::chrono::steady_clock::now() + timeout;
        while (true) {
            ReceiveResult result = link.try_receive();
            if (
               result.status != ReceiveStatus::Empty ||
               std::chrono::steady_clock::now() >= deadline
            ) {
                return result;
            }

            std::this_thread::sleep_for(1ms);
        }
    }

    inline std::size_t drain(NetworkLink& link) {
        std::size_t drained = 0;
        while (link.try_receive().status == ReceiveStatus::Received) {
            drained++;
        }

        return drained;
    }

    template <typename Action>
    std::chrono::milliseconds time_of(Action&& action) {
        const auto start = std::chrono::steady_clock::now();
        std::forward<Action>(action)();

        return std::chrono::duration_cast<std::chrono::milliseconds>(
           std::chrono::steady_clock::now() - start
        );
    }

    template <typename Action>
    ::testing::AssertionResult throws_io_error(
       Action&& action,
       IOErrorCode expected
    ) {
        try {
            std::forward<Action>(action)();
        } catch (const IOException& error) {
            if (error.code() == make_error_code(expected)) {
                return ::testing::AssertionSuccess();
            }

            return ::testing::AssertionFailure()
                   << "threw IOException with code " << error.code().value()
                   << " (" << error.what() << "), expected "
                   << static_cast<int>(expected);
        } catch (const std::exception& error) {
            return ::testing::AssertionFailure()
                   << "threw a non-IOException: " << error.what();
        }

        return ::testing::AssertionFailure() << "did not throw";
    }

    inline void send_text(
       NetworkLink& from,
       const common::NetworkEndpoint& to,
       std::string_view text
    ) {
        const auto envelopes = std::to_array({common::enclose_text(text)});
        const SendResult result = from.send_message(to, envelopes);

        ASSERT_TRUE(result.ok()) << "send failed: " << result.error.message();
    }
}  // namespace rudp::platform::io::tests
