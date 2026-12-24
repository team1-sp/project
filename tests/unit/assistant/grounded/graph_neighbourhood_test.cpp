// srs.fr.33.36: which nodes and edges the Graph context carries.
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "aegis/assistant/grounded/graph_neighbourhood.hpp"

namespace {

using namespace aegis::assistant;

GraphSlice chain(int count) {
    GraphSlice graph;
    for (int index = count; index >= 1; --index) { // not in ID order
        graph.nodes.push_back(
            {"entity:" + std::to_string(index), GraphNodeKind::Entity, "", std::nullopt, {}});
    }
    for (int index = 1; index < count; ++index) {
        graph.edges.push_back({"entity:" + std::to_string(index),
                               "entity:" + std::to_string(index + 1), "is parent of"});
    }
    return graph;
}

std::vector<std::string> ids(const GraphSlice& graph) {
    std::vector<std::string> result;
    for (const GraphNode& node : graph.nodes) {
        result.push_back(node.id);
    }
    return result;
}

TEST(GraphNeighbourhood, FocusComesFirstThenNearerNodesInIdOrder) {
    const std::vector<std::string> focus{"entity:10"};

    const GraphSlice slice = boundedNeighbourhood(chain(20), focus, 2, 500);

    EXPECT_EQ(ids(slice), (std::vector<std::string>{"entity:10", "entity:9", "entity:11",
                                                    "entity:8", "entity:12"}));
    EXPECT_EQ(slice.edges.size(), 4U);
    EXPECT_EQ(slice.omittedNodes, 0U);
}

TEST(GraphNeighbourhood, Limit_CountsLeftOutNodesAndDropsTheirEdges) {
    const std::vector<std::string> focus{"entity:10"};

    const GraphSlice slice = boundedNeighbourhood(chain(20), focus, 2, 3);

    EXPECT_EQ(ids(slice), (std::vector<std::string>{"entity:10", "entity:9", "entity:11"}));
    EXPECT_EQ(slice.edges.size(), 2U);
    EXPECT_EQ(slice.omittedNodes, 2U);
}

TEST(GraphNeighbourhood, WithoutFocus_TakesTheWholeGraphInIdOrder) {
    const GraphSlice slice = boundedNeighbourhood(chain(600), {}, 2, 500);

    ASSERT_EQ(slice.nodes.size(), 500U);
    EXPECT_EQ(slice.nodes.front().id, "entity:1");
    EXPECT_EQ(slice.nodes.back().id, "entity:500");
    EXPECT_EQ(slice.edges.size(), 499U);
    EXPECT_EQ(slice.omittedNodes, 100U);
}

TEST(GraphNeighbourhood, UnknownFocus_HasNoNeighbourhood) {
    const std::vector<std::string> focus{"entity:99"};
    EXPECT_TRUE(boundedNeighbourhood(chain(3), focus, 2, 500).nodes.empty());
}

TEST(GraphNeighbourhood, NodeIdOrder_ComparesNumbersByValue) {
    EXPECT_TRUE(nodeIdLess("entity:9", "entity:10"));
    EXPECT_FALSE(nodeIdLess("entity:10", "entity:9"));
    EXPECT_TRUE(nodeIdLess("asset:2", "entity:1"));
    EXPECT_TRUE(nodeIdLess("entity:1", "entity:1a"));
    EXPECT_FALSE(nodeIdLess("entity:1", "entity:1"));
    EXPECT_NE(nodeIdLess("entity:01", "entity:1"), nodeIdLess("entity:1", "entity:01"));
}

} // namespace
