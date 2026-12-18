#pragma once

#include <gtest/gtest.h>

#include <cerrno>
#include <functional>
#include <memory>
#include <optional>
#include <ostream>
#include <rudp/common/endpoint.hpp>
#include <rudp/platform/io/exceptions.hpp>
#include <rudp/platform/io/factories.hpp>
#include <rudp/platform/io/link_poller.hpp>
#include <rudp/platform/io/network_link.hpp>
#include <string>

#include "./test_helpers.hpp"

namespace rudp::platform::io::tests {

    struct LinkFactory {
    public:
        std::string name;
        std::function<std::unique_ptr<NetworkLink>()> make_link;
        std::function<common::NetworkEndpoint(const NetworkLink& link)>
           address_of;
    };

    inline void PrintTo(const LinkFactory& factory, std::ostream* stream) {
        *stream << factory.name;
    }

    inline std::string factory_name(
       const ::testing::TestParamInfo<LinkFactory>& info
    ) {
        return info.param.name;
    }

    class LinkFixture : public ::testing::TestWithParam<LinkFactory> {
    protected:
        std::unique_ptr<NetworkLink> sender;
        std::unique_ptr<NetworkLink> receiver;
        std::optional<common::NetworkEndpoint> receiver_addr;

        void SetUp() override {
            try {
                this->sender = GetParam().make_link();
                this->receiver = GetParam().make_link();
            } catch (const SocketIOException& error) {
                if (
                   error.source_errno() == EPERM ||
                   error.source_errno() == EACCES
                ) {
                    GTEST_SKIP()
                       << GetParam().name
                       << " links need extra privileges: " << error.what();
                }

                throw;
            }

            this->receiver_addr = this->address_of(*this->receiver);
        }

        [[nodiscard]] std::unique_ptr<NetworkLink> make_link() const {
            return GetParam().make_link();
        }

        [[nodiscard]] common::NetworkEndpoint address_of(
           const NetworkLink& link
        ) const {
            return GetParam().address_of(link);
        }
    };

    class LinkContractTest : public LinkFixture {};

    class PollerContractTest : public LinkFixture {
    protected:
        RecordingListener listener;
        std::unique_ptr<LinkPoller> poller;

        void SetUp() override {
            LinkFixture::SetUp();

            if (!IsSkipped()) {
                this->poller = make_link_poller();
            }
        }

        void send_to_receiver(std::string_view text = "ping") {
            send_text(*this->sender, *this->receiver_addr, text);
        }
    };
}  // namespace rudp::platform::io::tests
