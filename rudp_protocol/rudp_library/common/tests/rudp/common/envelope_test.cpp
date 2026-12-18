#include <gtest/gtest.h>

#include <cstddef>
#include <format>
#include <rudp/common/envelope.hpp>

using namespace rudp::common;

namespace {
    bool envelope_equals_text(
       AnonymousEnvelope envelope,
       std::string_view text
    ) {
        return std::ranges::equal(
           envelope,
           std::as_bytes(std::span{text.data(), text.size()})
        );
    }
}  // namespace

TEST(EncloseText, EncloseEmptyText) {
    auto enclosed_text = enclose_text("");

    EXPECT_EQ(enclosed_text.size(), 0);
    EXPECT_NE(enclosed_text.data(), nullptr);
}

TEST(EncloseText, EncloseTextCorrectSize) {
    std::string_view text = "Hello, world!\n";
    auto enclosed_text = enclose_text(text);

    EXPECT_EQ(enclosed_text.size(), text.size());
}

TEST(EncloseText, EncloseTextDataCorrect) {
    std::string_view text = "Hello, world!\n";
    auto enclosed_text = enclose_text(text);

    EXPECT_TRUE(envelope_equals_text(enclosed_text, text));
}

TEST(EncloseText, EncloseEmptyTextData) {
    std::string_view text;
    auto enclosed_text = enclose_text(text);

    EXPECT_TRUE(envelope_equals_text(enclosed_text, text));
}

TEST(EncloseTextsInSet, EncloseEmptySet) {
    auto enclosed_set = enclose_texts_in_set();

    EXPECT_EQ(enclosed_set.size(), 0);
}

TEST(EncloseTextsInSet, EncloseEmptyString) {
    EnvelopeArray enclosed_set = enclose_texts_in_set("");

    EXPECT_EQ(enclosed_set.size(), 1);
    for (const auto& enclosed_text : enclosed_set) {
        EXPECT_TRUE(envelope_equals_text(enclosed_text, ""));
    }
}

TEST(EncloseTextsInSet, EncloseMultipleTexts) {
    EnvelopeArray enclosed_set = enclose_texts_in_set(
       "Hello, world1!",
       "Hello, world2!",
       "Hello, world3!"
    );

    EXPECT_EQ(enclosed_set.size(), 3);

    int i = 1;
    for (const auto& enclosed_text : enclosed_set) {
        EXPECT_TRUE(envelope_equals_text(
           enclosed_text,
           std::format("Hello, world{}!", i++)
        ));
    }
}

TEST(EncloseTextsInSet, EncloseWithReference) {
    std::string_view first_string{"Hello, world1!"};
    std::string_view second_string{"Hello, world2!"};
    std::string_view third_string{"Hello, world3!"};
    EnvelopeArray enclosed_set = enclose_texts_in_set(
       first_string,
       second_string,
       third_string
    );

    EXPECT_EQ(enclosed_set.size(), 3);

    int i = 1;
    for (const auto& enclosed_text : enclosed_set) {
        EXPECT_TRUE(envelope_equals_text(
           enclosed_text,
           std::format("Hello, world{}!", i++)
        ));
    }
}

TEST(EncloseTextsInSet, MixCopiesWithReferences) {
    std::string_view first_string{"Hello, world1!"};
    std::string_view third_string{"Hello, world3!"};
    EnvelopeArray enclosed_set = enclose_texts_in_set(
       first_string,
       "Hello, world2!",
       third_string
    );

    EXPECT_EQ(enclosed_set.size(), 3);

    int i = 1;
    for (const auto& enclosed_text : enclosed_set) {
        EXPECT_TRUE(envelope_equals_text(
           enclosed_text,
           std::format("Hello, world{}!", i++)
        ));
    }
}

TEST(EnvelopeSet, PinMaxSetSize) {
    EXPECT_EQ(MAX_ENVELOPE_SET_SIZE, 8);
}

TEST(EnvelopeSet, EmptySetWithinBoundary) {
    EXPECT_TRUE(is_set_within_boundary({}));
}

TEST(EnvelopeSet, EightElementsSetWithinBoundary) {
    auto eight_elements_set = enclose_texts_in_set(
       "One",
       "Two",
       "Three",
       "Four",
       "Five",
       "Six",
       "Seven",
       "Eight"
    );

    EXPECT_TRUE(is_set_within_boundary(eight_elements_set));
}

TEST(EnvelopeSet, NineElementsSetOutsideBoundary) {
    auto nine_elements_set = enclose_texts_in_set(
       "One",
       "Two",
       "Three",
       "Four",
       "Five",
       "Six",
       "Seven",
       "Eight",
       "Nine"
    );

    EXPECT_FALSE(is_set_within_boundary(nine_elements_set));
}
