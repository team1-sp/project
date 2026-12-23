// Toasts: how long they stay, ✕ and the action link (US-35.3; srs.fr.35.10 to 35.12).
#include <chrono>

#include <gtest/gtest.h>

#include "editor/toast.hpp"

namespace {

using editor::Toast;
using editor::ToastBoard;
using editor::ToastKind;
using std::chrono::seconds;

constexpr ToastBoard::Clock::time_point start{};

TEST(ToastBoardTest, InformationHidesAfterFiveSeconds_ErrorsStay) {
    ToastBoard board;
    board.show({ToastKind::Error, "Could not save", {}}, start);
    board.show({ToastKind::Info, "Saved", {}}, start);
    board.hideExpired(start + std::chrono::milliseconds(4999));
    EXPECT_EQ(board.toasts().size(), 2U);
    board.hideExpired(start + seconds(5));
    ASSERT_EQ(board.toasts().size(), 1U);
    EXPECT_EQ(board.toasts()[0].text, "Could not save");
    board.hideExpired(start + std::chrono::hours(1));
    EXPECT_EQ(board.toasts().size(), 1U);
}

TEST(ToastBoardTest, Close_TakesTheToastAway) {
    ToastBoard board;
    board.show({ToastKind::Error, "A", {}}, start);
    board.show({ToastKind::Error, "B", {}}, start);
    board.close(0);
    ASSERT_EQ(board.toasts().size(), 1U);
    EXPECT_EQ(board.toasts()[0].text, "B");
    board.close(7);
    EXPECT_EQ(board.toasts().size(), 1U);
}

TEST(ToastBoardTest, ActionLink_ClosesTheToastAndRunsTheAction) {
    ToastBoard board;
    int opened = 0;
    board.show({ToastKind::Info,
                "Build done",
                {},
                editor::ToastAction{"Open Folder",
                                    [&] {
                                        ++opened;
                                        board.show({ToastKind::Error, "X", {}}, start);
                                    }}},
               start);
    board.runAction(0);
    EXPECT_EQ(opened, 1);
    ASSERT_EQ(board.toasts().size(), 1U);
    EXPECT_EQ(board.toasts()[0].text, "X");
    board.runAction(0); // no action: nothing happens
    EXPECT_EQ(board.toasts().size(), 1U);
}

TEST(ToastBoardTest, TheSameToastAgain_TakesThePlaceOfTheOldOne) {
    ToastBoard board;
    board.show({ToastKind::Info, "Saved", {}}, start);
    board.show({ToastKind::Info, "Saved", {}}, start + seconds(4));
    EXPECT_EQ(board.toasts().size(), 1U);
    board.hideExpired(start + seconds(8));
    EXPECT_EQ(board.toasts().size(), 1U);
    board.hideExpired(start + seconds(9));
    EXPECT_TRUE(board.toasts().empty());
}

} // namespace
