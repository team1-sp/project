// srs.fr.33.17 and 33.18: the parts of an answer that the panel shows as cards.
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "aegis/assistant/grounded/answer_blocks.hpp"
#include "aegis/assistant/grounded/answer_format.hpp"
#include "aegis/assistant/grounded/diagnosis.hpp"

namespace {

using namespace aegis::assistant;

TEST(AnswerBlocks, PlainAnswer_IsOneText) {
    EXPECT_EQ(splitAnswer("The door\nneeds a key.\n"),
              (std::vector<AnswerBlock>{{AnswerBlockKind::Text, "The door\nneeds a key."}}));
    EXPECT_TRUE(splitAnswer("  \n").empty());
}

TEST(AnswerBlocks, UnavailableListAndSuggestions_AreTakenOutInOrder) {
    const std::vector<AnswerBlock> blocks =
        splitAnswer("Before.\nInformation not available:\n- events of run 7\n- samples\nBetween.\n"
                    "Suggestion: Add a Key\nto the room.\nSuggestion: Open the door.\n\nAfter.");

    EXPECT_EQ(blocks, (std::vector<AnswerBlock>{
                          {AnswerBlockKind::Text, "Before."},
                          {AnswerBlockKind::Unavailable, "", {"events of run 7", "samples"}},
                          {AnswerBlockKind::Text, "Between."},
                          {AnswerBlockKind::Suggestion, "Add a Key\nto the room."},
                          {AnswerBlockKind::Suggestion, "Open the door."},
                          {AnswerBlockKind::Text, "After."}}));
}

TEST(AnswerBlocks, MarksWithoutContent_StayText) {
    EXPECT_EQ(splitAnswer("Information not available:\nNothing.\n\nSuggestion:"),
              (std::vector<AnswerBlock>{
                  {AnswerBlockKind::Text, "Information not available:\nNothing.\n\nSuggestion:"}}));
}

TEST(AnswerBlocks, TheEditorsOwnFindings_GiveACardWithAdvice) {
    AssembledContext context;
    context.unavailable = {"no recorded run exists"};

    const std::vector<AnswerBlock> blocks = splitAnswer(formatDiagnosis(diagnose(context)));

    ASSERT_EQ(blocks.size(), 2U);
    ASSERT_EQ(blocks[1].kind, AnswerBlockKind::Unavailable);
    EXPECT_EQ(blocks[1].items.front(), "no recorded run exists");
    EXPECT_EQ(recordingAdvice(blocks[1].items.front()),
              "Run the scene with telemetry recording on, then attach Last run.");
    EXPECT_EQ(recordingAdvice(blocks[1].items.back()),
              "Attach Selection or Last run with + and ask again.");
    EXPECT_FALSE(recordingAdvice("something else").empty());
}

} // namespace
