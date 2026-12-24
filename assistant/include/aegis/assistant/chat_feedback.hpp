#pragma once

#include <cstddef>
#include <map>
#include <set>
#include <utility>

namespace aegis::assistant {

enum class AnswerVote { Up, Down };

// What the user marked in a chat (srs.fr.33.18, srs.fr.33.20). It is kept in the user's local area
// beside the chat and is never part of a request.
struct ChatFeedback {
    // By the answer's message index.
    std::map<std::size_t, AnswerVote> votes;
    // Dismissed suggestions: message index and the suggestion's number within the answer.
    std::set<std::pair<std::size_t, std::size_t>> dismissedSuggestions;

    bool operator==(const ChatFeedback&) const = default;
};

} // namespace aegis::assistant
