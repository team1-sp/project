// Tick numbers and counts (US-1.5, srs.fr.1.19, 1.20).
#include <optional>

#include <gtest/gtest.h>

#include "engine/core/tick.hpp"

using engine::Tick;

// srs.fr.1.19: N executed ticks are ticks 0 to N - 1.
TEST(Tick, LastTickNumber_IsOneLessThanTheTicksExecuted) {
    EXPECT_EQ(engine::lastTickNumber(1), std::optional<Tick>(0));
    EXPECT_EQ(engine::lastTickNumber(1'240), std::optional<Tick>(1'239));
}

// srs.fr.1.20: 0 ticks executed have no last tick number, not tick 0.
TEST(Tick, LastTickNumber_NoTickExecuted_IsNothing) {
    EXPECT_EQ(engine::lastTickNumber(0), std::nullopt);
}

TEST(Tick, TickNumberText_WritesTheNumberOrADash) {
    EXPECT_EQ(engine::tickNumberText(Tick{0}), "0");
    EXPECT_EQ(engine::tickNumberText(Tick{1'239}), "1239");
    EXPECT_EQ(engine::tickNumberText(std::nullopt), "\xE2\x80\x94");
}
