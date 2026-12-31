// The keys of dialogs (US-35.1, US-35.4; srs.fr.35.1 to 35.3, 35.13 to 35.16).
#include <gtest/gtest.h>

#include "editor/dialog_keys.hpp"

namespace {

using editor::DialogAnswer;
using editor::dialogAnswer;
using editor::DialogInput;
using editor::DialogRule;
using editor::OperationState;
using editor::ProgressDialogAnswer;
using editor::progressDialogAnswer;

constexpr DialogInput enter{true, false, false};
constexpr DialogInput escape{false, true, false};
constexpr DialogInput closeClicked{false, false, true};
constexpr DialogInput enterInMultiLineField{true, false, false, false, true};
constexpr DialogInput controlEnterInMultiLineField{true, false, false, true, true};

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

// srs.fr.35.15: no key sends data; Esc and ✕ close the question (srs.fr.33.42).
TEST(DialogKeysTest, Consent_EnterDoesNothing) {
    EXPECT_EQ(dialogAnswer(DialogRule::Consent, enter), DialogAnswer::None);
    EXPECT_EQ(dialogAnswer(DialogRule::Consent, controlEnterInMultiLineField), DialogAnswer::None);
    EXPECT_EQ(dialogAnswer(DialogRule::Consent, escape), DialogAnswer::Cancel);
    EXPECT_EQ(dialogAnswer(DialogRule::Consent, closeClicked), DialogAnswer::Cancel);
}

// srs.fr.35.16.
TEST(DialogKeysTest, MultiLineField_OnlyControlEnterIsThePrimaryButton) {
    EXPECT_EQ(dialogAnswer(DialogRule::General, enterInMultiLineField), DialogAnswer::None);
    EXPECT_EQ(dialogAnswer(DialogRule::General, controlEnterInMultiLineField),
              DialogAnswer::Primary);
    EXPECT_EQ(dialogAnswer(DialogRule::General, controlEnterInMultiLineField, false),
              DialogAnswer::None);
}

TEST(DialogKeysTest, MultiLineFieldOfADestructiveDialog_NoKeyIsThePrimaryButton) {
    EXPECT_EQ(dialogAnswer(DialogRule::Destructive, controlEnterInMultiLineField),
              DialogAnswer::Cancel);
}

// srs.fr.35.14.
TEST(DialogKeysTest, Progress_EscAndCloseRequestCancellationWhileItRuns) {
    constexpr OperationState running = OperationState::Cancellable;
    EXPECT_EQ(progressDialogAnswer(running, escape), ProgressDialogAnswer::RequestCancel);
    EXPECT_EQ(progressDialogAnswer(running, closeClicked), ProgressDialogAnswer::RequestCancel);
    EXPECT_EQ(progressDialogAnswer(running, enter), ProgressDialogAnswer::None);
    EXPECT_EQ(progressDialogAnswer(running, {}), ProgressDialogAnswer::None);
}

TEST(DialogKeysTest, Progress_NotCancellable_NoKeyDoesAnything) {
    for (const DialogInput& input : {enter, escape, closeClicked}) {
        EXPECT_EQ(progressDialogAnswer(OperationState::NotCancellable, input),
                  ProgressDialogAnswer::None);
    }
}

TEST(DialogKeysTest, Progress_Stopped_EnterEscAndCloseCloseTheDialog) {
    for (const DialogInput& input : {enter, escape, closeClicked}) {
        EXPECT_EQ(progressDialogAnswer(OperationState::Stopped, input),
                  ProgressDialogAnswer::Close);
    }
    EXPECT_EQ(progressDialogAnswer(OperationState::Stopped, {}), ProgressDialogAnswer::None);
}

} // namespace
