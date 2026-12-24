#include "aegis/assistant/grounded/graph_neighbourhood.hpp"

#include <algorithm>
#include <iterator>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

namespace aegis::assistant {
namespace {

[[nodiscard]] bool isDigit(char character) {
    return character >= '0' && character <= '9';
}

// The run of digits at `at` without its leading zeros; `at` moves past the run.
[[nodiscard]] std::string_view takeNumber(std::string_view text, std::size_t& at) {
    while (at < text.size() && text[at] == '0') {
        ++at;
    }
    const std::size_t begin = at;
    while (at < text.size() && isDigit(text[at])) {
        ++at;
    }
    return text.substr(begin, at - begin);
}

using Distances = std::unordered_map<std::string_view, unsigned int>;

// Breadth first from the focus nodes that exist in the graph.
[[nodiscard]] Distances distancesFrom(const GraphSlice& graph, std::span<const std::string> focus,
                                      unsigned int maxRelations) {
    std::unordered_map<std::string_view, std::vector<std::string_view>> neighbours;
    for (const GraphNode& node : graph.nodes) {
        neighbours[node.id];
    }
    for (const GraphEdge& edge : graph.edges) {
        const auto from = neighbours.find(edge.from);
        const auto to = neighbours.find(edge.to);
        if (from != neighbours.end() && to != neighbours.end()) {
            from->second.push_back(to->first);
            to->second.push_back(from->first);
        }
    }
    Distances distances;
    std::vector<std::string_view> frontier;
    for (const std::string& id : focus) {
        const auto node = neighbours.find(id);
        if (node != neighbours.end() && distances.emplace(node->first, 0U).second) {
            frontier.push_back(node->first);
        }
    }
    for (unsigned int distance = 1; distance <= maxRelations && !frontier.empty(); ++distance) {
        std::vector<std::string_view> next;
        for (const std::string_view id : frontier) {
            for (const std::string_view neighbour : neighbours.at(id)) {
                if (distances.emplace(neighbour, distance).second) {
                    next.push_back(neighbour);
                }
            }
        }
        frontier = std::move(next);
    }
    return distances;
}

} // namespace

bool nodeIdLess(std::string_view left, std::string_view right) {
    std::size_t l = 0;
    std::size_t r = 0;
    while (l < left.size() && r < right.size()) {
        if (isDigit(left[l]) && isDigit(right[r])) {
            const std::string_view leftNumber = takeNumber(left, l);
            const std::string_view rightNumber = takeNumber(right, r);
            if (leftNumber.size() != rightNumber.size()) {
                return leftNumber.size() < rightNumber.size();
            }
            if (leftNumber != rightNumber) {
                return leftNumber < rightNumber;
            }
        } else if (left[l] != right[r]) {
            return left[l] < right[r];
        } else {
            ++l;
            ++r;
        }
    }
    if ((l == left.size()) != (r == right.size())) {
        return l == left.size();
    }
    return left < right; // equal but for leading zeros
}

GraphSlice boundedNeighbourhood(const GraphSlice& graph, std::span<const std::string> focus,
                                unsigned int maxRelations, std::size_t maxNodes) {
    const Distances distances = distancesFrom(graph, focus, maxRelations);
    const auto distanceOf = [&](const GraphNode* node) {
        const auto found = distances.find(node->id);
        return found == distances.end() ? 0U : found->second;
    };
    std::vector<const GraphNode*> candidates;
    for (const GraphNode& node : graph.nodes) {
        if (focus.empty() || distances.contains(node.id)) {
            candidates.push_back(&node);
        }
    }
    std::sort(candidates.begin(), candidates.end(),
              [&](const GraphNode* left, const GraphNode* right) {
                  const unsigned int leftDistance = distanceOf(left);
                  const unsigned int rightDistance = distanceOf(right);
                  return leftDistance != rightDistance ? leftDistance < rightDistance
                                                       : nodeIdLess(left->id, right->id);
              });

    GraphSlice slice;
    const std::size_t kept = std::min(candidates.size(), maxNodes);
    slice.omittedNodes = graph.omittedNodes + candidates.size() - kept;
    std::unordered_set<std::string_view> keptIds;
    for (const GraphNode* node : std::span(candidates).first(kept)) {
        slice.nodes.push_back(*node);
        keptIds.insert(node->id);
    }
    std::copy_if(graph.edges.begin(), graph.edges.end(), std::back_inserter(slice.edges),
                 [&](const GraphEdge& edge) {
                     return keptIds.contains(edge.from) && keptIds.contains(edge.to);
                 });
    return slice;
}

} // namespace aegis::assistant
