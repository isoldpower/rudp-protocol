#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <rudp/common/endpoint.hpp>
#include <rudp/common/envelope.hpp>
#include <rudp/platform/io/exceptions.hpp>
#include <rudp/platform/io/network_link.hpp>
#include <string>
#include <vector>

#include "./contract_fixtures.hpp"

namespace rudp::platform::io::tests {

    TEST_P(LinkContractTest, DeliversSingleEnvelope) {
        const auto envelopes = common::enclose_texts_in_set("Hello, world!\n");
        ASSERT_TRUE(sender->send_message(*receiver_addr, envelopes).ok());

        const ReceiveResult packet = receive_within(*receiver);
        ASSERT_TRUE(packet.ok())
           << "status " << static_cast<int>(packet.status);
        ASSERT_TRUE(packet.message.has_value());
        EXPECT_FALSE(packet.error);
        EXPECT_TRUE(std::ranges::equal(packet.message->data, envelopes.at(0)));
    }

    TEST_P(LinkContractTest, ConcatenatesEnvelopeSetIntoOneDatagram) {
        const auto envelopes = common::enclose_texts_in_set(
           "(1) Hello, world!\n",
           "(2) Hello, world!\n",
           "(3) Hello, world!\n"
        );
        ASSERT_TRUE(sender->send_message(*receiver_addr, envelopes).ok());

        const ReceiveResult packet = receive_within(*receiver);
        ASSERT_TRUE(packet.ok());

        EXPECT_EQ(
           to_text(packet.message->data),
           "(1) Hello, world!\n(2) Hello, world!\n(3) Hello, world!\n"
        );
        EXPECT_EQ(receiver->try_receive().status, ReceiveStatus::Empty)
           << "an envelope set must travel as a single datagram";
    }

    TEST_P(LinkContractTest, DeliversEmptyEnvelope) {
        const auto envelopes = common::enclose_texts_in_set("");
        ASSERT_TRUE(sender->send_message(*receiver_addr, envelopes).ok());

        const ReceiveResult packet = receive_within(*receiver);
        ASSERT_TRUE(packet.ok());
        EXPECT_TRUE(packet.message->data.empty());
    }

    TEST_P(LinkContractTest, DeliversEmptyEnvelopeSet) {
        const common::AnonymousEnvelopeSet no_envelopes{};
        ASSERT_TRUE(sender->send_message(*receiver_addr, no_envelopes).ok());

        const ReceiveResult packet = receive_within(*receiver);
        ASSERT_TRUE(packet.ok());
        EXPECT_TRUE(packet.message->data.empty());
    }

    TEST_P(LinkContractTest, DeliversLargestAllowedEnvelopeSet) {
        std::vector<std::vector<std::byte>> pieces;
        std::vector<common::AnonymousEnvelope> envelopes;
        pieces.reserve(common::MAX_ENVELOPE_SET_SIZE);
        for (std::size_t i = 0; i < common::MAX_ENVELOPE_SET_SIZE; i++) {
            pieces.push_back(
               make_payload(10 + i, static_cast<std::uint8_t>(i))
            );
            envelopes.emplace_back(pieces.back());
        }

        ASSERT_TRUE(sender->send_message(*receiver_addr, envelopes).ok());

        const ReceiveResult packet = receive_within(*receiver);
        ASSERT_TRUE(packet.ok());

        std::vector<std::byte> expected;
        for (const auto& piece : pieces) {
            expected.insert(expected.end(), piece.begin(), piece.end());
        }
        EXPECT_TRUE(std::ranges::equal(packet.message->data, expected));
    }

    TEST_P(LinkContractTest, RejectsEnvelopeSetAboveLimit) {
        const auto payload = make_payload(4);
        const std::vector<common::AnonymousEnvelope> envelopes(
           common::MAX_ENVELOPE_SET_SIZE + 1,
           common::AnonymousEnvelope{payload}
        );

        EXPECT_TRUE(throws_io_error(
           [&] { (void)sender->send_message(*receiver_addr, envelopes); },
           IOErrorCode::ContractViolation
        ));
        EXPECT_EQ(receive_within(*receiver, 50ms).status, ReceiveStatus::Empty)
           << "a rejected envelope set must not be partially sent";
    }

    TEST_P(LinkContractTest, DeliversMaxPayloadIntact) {
        const auto payload = make_payload(sender->max_payload(), 7);
        const auto envelopes = std::to_array(
           {common::AnonymousEnvelope{payload}}
        );
        ASSERT_TRUE(sender->send_message(*receiver_addr, envelopes).ok());

        const ReceiveResult packet = receive_within(*receiver);
        ASSERT_TRUE(packet.ok());
        EXPECT_TRUE(std::ranges::equal(packet.message->data, payload));
    }

    TEST_P(LinkContractTest, PreservesDatagramBoundariesAndOrder) {
        send_text(*sender, *receiver_addr, "first");
        send_text(*sender, *receiver_addr, "second");
        send_text(*sender, *receiver_addr, "third");

        for (const char* expected : {"first", "second", "third"}) {
            const ReceiveResult packet = receive_within(*receiver);
            ASSERT_TRUE(packet.ok()) << "missing datagram " << expected;
            EXPECT_EQ(to_text(packet.message->data), expected);
        }
        EXPECT_EQ(receiver->try_receive().status, ReceiveStatus::Empty);
    }

    TEST_P(LinkContractTest, ReceivedPacketSurvivesNextReceive) {
        send_text(*sender, *receiver_addr, "first");
        send_text(*sender, *receiver_addr, "second");

        const ReceiveResult first = receive_within(*receiver);
        ASSERT_TRUE(first.ok());
        const ReceiveResult second = receive_within(*receiver);
        ASSERT_TRUE(second.ok());

        EXPECT_EQ(to_text(second.message->data), "second");
        EXPECT_EQ(to_text(first.message->data), "first");
    }

    TEST_P(LinkContractTest, IdleLinkReportsEmpty) {
        const ReceiveResult result = receiver->try_receive();

        EXPECT_EQ(result.status, ReceiveStatus::Empty);
        EXPECT_FALSE(result.ok());
        EXPECT_FALSE(result.message.has_value());
        EXPECT_FALSE(result.error);
    }

    TEST_P(LinkContractTest, DrainedLinkReportsEmpty) {
        send_text(*sender, *receiver_addr, "only");
        ASSERT_TRUE(receive_within(*receiver).ok());

        EXPECT_EQ(receiver->try_receive().status, ReceiveStatus::Empty);
    }

    TEST_P(LinkContractTest, ReportsSenderAndReceiverAddresses) {
        send_text(*sender, *receiver_addr, "who");

        const ReceiveResult packet = receive_within(*receiver);
        ASSERT_TRUE(packet.ok());
        EXPECT_EQ(packet.message->sender, address_of(*sender));
        EXPECT_EQ(packet.message->receiver, *receiver_addr);
    }

    TEST_P(LinkContractTest, CanReplyToReportedSender) {
        send_text(*sender, *receiver_addr, "ping");
        const ReceiveResult request = receive_within(*receiver);
        ASSERT_TRUE(request.ok());

        const common::NetworkEndpoint reply_to = request.message->sender;
        send_text(*receiver, reply_to, "pong");

        const ReceiveResult reply = receive_within(*sender);
        ASSERT_TRUE(reply.ok());
        EXPECT_EQ(to_text(reply.message->data), "pong");
    }

    TEST_P(LinkContractTest, SessionDestinationIsUnreachable) {
        const common::NetworkEndpoint session{
           common::SessionEndpoint{.id = 42}
        };
        const auto envelopes = common::enclose_texts_in_set("nope");

        const SendResult result = sender->send_message(session, envelopes);

        EXPECT_FALSE(result.ok());
        EXPECT_EQ(result.status, SendStatus::PeerUnreachable);
        EXPECT_EQ(result.error, std::errc::address_family_not_supported);
    }

    TEST_P(LinkContractTest, SuccessfulSendCarriesNoError) {
        const auto envelopes = common::enclose_texts_in_set("ok");
        const SendResult result = sender->send_message(
           *receiver_addr,
           envelopes
        );

        EXPECT_EQ(result.status, SendStatus::Sent);
        EXPECT_FALSE(result.error);
    }

    TEST_P(LinkContractTest, ExposesUsableLocalIdentity) {
        EXPECT_GT(receiver->max_payload(), 0U);
        EXPECT_NE(&receiver->local_endpoint(), &sender->local_endpoint());
        EXPECT_NE(receiver->local_endpoint(), sender->local_endpoint());
    }
}  // namespace rudp::platform::io::tests
