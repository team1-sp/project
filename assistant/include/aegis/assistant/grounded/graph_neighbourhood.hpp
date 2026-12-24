#pragma once

#include <cstddef>
#include <span>
#include <string>
#include <string_view>

#include "aegis/assistant/grounded/evidence_records.hpp"

namespace aegis::assistant {

// Ascending node ID order (srs.fr.33.36). Runs of digits compare as numbers, so "entity:9" comes
// before "entity:10".
[[nodiscard]] bool nodeIdLess(std::string_view left, std::string_view right);

// The part of `graph` the Graph context carries (srs.fr.33.36): the `focus` nodes and their
// neighbours up to `maxRelations` away, in either direction, or the whole graph without a focus.
// At most `maxNodes` nodes: the focus first, then by distance, then by node ID. Only edges between
// kept nodes stay, and omittedNodes counts the nodes the limit cut off. A SemanticGraphQuery
// uses it to answer neighbourhood().
[[nodiscard]] GraphSlice boundedNeighbourhood(const GraphSlice& graph,
                                              std::span<const std::string> focus,
                                              unsigned int maxRelations, std::size_t maxNodes);

} // namespace aegis::assistant
