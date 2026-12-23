// The keys of dialogs (US-35.1; srs.fr.35.1 to 35.3, 35.13).
#include <gtest/gtest.h>

#include "editor/dialog_keys.hpp"

namespace {

using editor::DialogAnswer;
using editor::dialogAnswer;
using editor::DialogInput;
using editor::DialogRule;

constexpr DialogInput enter{true, false, false};
constexpr DialogInput escape{false, true, false};
constexpr DialogInput closeClicked{false, false, true};

TEST(DialogKeysTest, General_EnterIsThePrimaryButton_EscAndCloseCancel) {
    EXPECT_EQ(dialogAnswer(DialogRule::General, enter), DialogAnswer::Primary);
    EXPECT_EQ(dialogAnswer(DialogRule::General, escape), DialogAnswer::Cancel);
    EXPECT_EQ(dialogAnswer(DialogRule::General, closeClicked), DialogAnswer::Cancel);
    EXPECT_EQ(dialogAnswer(DialogRule::General, {}), DialogAnswer::None);
}

TEST(DialogKeysTest, InvalidField_EnterDoesNothing) {
    EXPECT_EQ(dialogAnswer(DialogRule::General, enter, false), DialogAnswer::None);
    EXPECT_EQ(dialogAnswer(DialogRule::General, escape, false), DialogAnswer::Cancel);
}

TEST(DialogKeysTest, Destructive_EnterCancels) {
    EXPECT_EQ(dialogAnswer(DialogRule::Destructive, enter), DialogAnswer::Cancel);
    EXPECT_EQ(dialogAnswer(DialogRule::Destructive, escape), DialogAnswer::Cancel);
}

} // namespace
