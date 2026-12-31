#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace aegis::assistant {

struct AssembledContext;

// One piece of data of a request, as the consent dialog and Show what was sent list it.
struct DisclosedItem {
    // For example "Scripts/door.cpp" or "Run 7, Start and ticks 0-120: events, field writes".
    std::string description;
    // The bytes it adds to the request, as the context chips count them.
    std::size_t bytes = 0;

    bool operator==(const DisclosedItem&) const = default;
};

// What one question sent, kept beside its chat for Show what was sent (srs.fr.33.43).
struct SentRequest {
    // The question, context items, files, tick ranges and earlier messages with their sizes. The
    // sizes add up to the size of `document`.
    std::vector<DisclosedItem> items;
    // The exact document the AI service received.
    std::string document;

    bool operator==(const SentRequest&) const = default;
};

// Lists what `document`, the rendered `context`, contains.
[[nodiscard]] SentRequest describeRequest(const AssembledContext& context, std::string document);

} // namespace aegis::assistant
