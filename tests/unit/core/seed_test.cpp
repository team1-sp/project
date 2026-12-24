// What a seed is (US-7.12; srs.fr.7.32).
#include <optional>
#include <string_view>

#include <gtest/gtest.h>

#include "engine/core/seed.hpp"

TEST(Seed, WholeNumberFrom0To4294967295_IsASeed) {
    EXPECT_EQ(engine::parseSeed("0"), std::optional{0U});
    EXPECT_EQ(engine::parseSeed("42"), std::optional{42U});
    EXPECT_EQ(engine::parseSeed("4294967295"), std::optional{4'294'967'295U});
}

TEST(Seed, AnythingElse_IsRefused) {
    for (const std::string_view text : {"", " ", "4294967296", "99999999999999999999999", "-1",
                                        "+1", "1.5", "1e3", "0x10", " 7", "7 ", "4 294", "seed"}) {
        EXPECT_EQ(engine::parseSeed(text), std::nullopt) << '"' << text << '"';
    }
}
