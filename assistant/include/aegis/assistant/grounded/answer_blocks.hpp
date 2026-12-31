#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace aegis::assistant {

enum class AnswerBlockKind : std::uint8_t {
    Text,
    // What the answer needs but does not have (srs.fr.33.17); `items` names each piece.
    Unavailable,
    // A design suggestion for the user to apply by hand (srs.fr.33.18).
    Suggestion,
};

struct AnswerBlock {
    AnswerBlockKind kind = AnswerBlockKind::Text;
    std::string text;
    std::vector<std::string> items{};

    bool operator==(const AnswerBlock&) const = default;
};

// Splits an answer into the parts the panel shows differently: the list under the line
// "Information not available:", and each paragraph that starts with "Suggestion:". The Editor's
// own findings use these marks, and the request document asks the AI service to use them.
[[nodiscard]] std::vector<AnswerBlock> splitAnswer(std::string_view answer);

// What the user can record or attach so that `missingItem` is available next time.
[[nodiscard]] std::string_view recordingAdvice(std::string_view missingItem);

} // namespace aegis::assistant
