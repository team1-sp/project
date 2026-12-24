// The assistant's selection reader (DEC-484.1): a Selection chip carries the selected entity's
// components and field values, read from the live World, until the Semantic Graph exists.
#include <algorithm>
#include <string>

#include <gtest/gtest.h>

#include "../../../editor/src/no_project_assistant.hpp"
#include "aegis/assistant/chat.hpp"
#include "aegis/assistant/grounded/answer_format.hpp"
#include "aegis/assistant/grounded/context_assembly.hpp"
#include "aegis/assistant/grounded/diagnosis.hpp"
#include "aegis/assistant/grounded/grounded_question.hpp"
#include "editor/selection_graph.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/gameplay_components.hpp"
#include "engine/ecs/physics_components.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"

namespace {

namespace aa = aegis::assistant;

const engine::TypeRegistry& types() {
    static const engine::TypeRegistry registry = [] {
        engine::TypeRegistry r;
        engine::registerCoreComponents(r);
        engine::registerPhysicsComponents(r);
        engine::registerGameplayComponents(r);
        r.finalize();
        return r;
    }();
    return registry;
}

class AllowAll final : public aa::DataTransmissionPolicy {
public:
    [[nodiscard]] bool allows(std::string_view) const override { return true; }
};

struct SelectionGraphTest : ::testing::Test {
    SelectionGraphTest() {
        player = world.createEntity();
        (void)world.get<engine::NameComponent>(player).name.assign("Player");
        world.add(player, engine::PositionComponent{-2.0f, 0.5f, 0.0f, 1.0f, 1.0f});
        world.add(player, engine::RigidBodyComponent{engine::RigidBodyType::Static, 1.0f, 1.0f,
                                                     0.0f, true});
        world.add(player, engine::BoxColliderComponent{});
        graph.attach(world);
    }
    engine::World world{types()};
    engine::Entity player;
    editor::SelectionGraph graph;
};

TEST_F(SelectionGraphTest, Entity_HasNameAndEachComponentWithItsValues) {
    const auto facts = graph.entity(world.idOf(player));
    ASSERT_TRUE(facts);
    EXPECT_EQ(facts->name, "Player");
    EXPECT_TRUE(facts->createdAtRuntime); // World::createEntity() gives a runtime ID
    ASSERT_EQ(facts->components.size(), 3U);
    EXPECT_EQ(facts->components[0], "Position x=-2 y=0.5 rotation=0 scaleX=1 scaleY=1");
    EXPECT_EQ(facts->components[1],
              "RigidBody bodyType=Static mass=1 gravityScale=1 linearDamping=0 fixedRotation=true");
    EXPECT_NE(facts->components[2].find("BoxCollider width=1 height=1"), std::string::npos);
}

TEST_F(SelectionGraphTest, Entity_ListsTheItemsOfItsInventory) {
    engine::InventoryComponent inventory;
    world.add(player, inventory);
    EXPECT_EQ(graph.entity(world.idOf(player))->components.at(3), "Inventory items=[]");
    ASSERT_TRUE(inventory.items.add(engine::AssetId{5}));
    ASSERT_TRUE(inventory.items.add(engine::AssetId{6}));
    world.get<engine::InventoryComponent>(player) = inventory;
    EXPECT_EQ(graph.entity(world.idOf(player))->components.at(3),
              "Inventory items=[0x0000000000000005, 0x0000000000000006]");
}

TEST_F(SelectionGraphTest, Entity_MarksADisabledComponent) {
    const engine::TypeId box = types().find("BoxCollider")->id;
    world.setComponentEnabled(player, box, false);
    const auto facts = graph.entity(world.idOf(player));
    ASSERT_TRUE(facts);
    EXPECT_NE(facts->components[2].find("(disabled)"), std::string::npos);
}

TEST_F(SelectionGraphTest, Entity_UnknownWithoutAWorldOrForAMissingEntity) {
    EXPECT_FALSE(graph.entity(engine::EntityId{999}));
    graph.detach();
    EXPECT_FALSE(graph.entity(world.idOf(player)));
}

TEST_F(SelectionGraphTest, SelectionChip_PutsTheComponentsIntoTheContextDocument) {
    editor::no_project::AssistantSources sources;
    sources.graph.attach(world);
    const aa::GroundedQuestion question{"Why doesn't my player move?",
                                        {aa::SelectionContext{{world.idOf(player)}}}};
    const AllowAll policy;
    const aa::Chat noHistory;
    const aa::AssemblyResult assembled =
        aa::assembleContext(question, noHistory, sources.view(), policy);
    ASSERT_TRUE(assembled.succeeded());
    const std::string document = aa::renderContextDocument(*assembled.context, aa::Diagnosis{});
    EXPECT_NE(document.find("name=\"Player\""), std::string::npos) << document;
    EXPECT_NE(document.find("  component RigidBody bodyType=Static"), std::string::npos)
        << document;

    // The answer opens with what is selected, not with "no information".
    const std::string opening = aa::formatDiagnosis(aa::diagnose(*assembled.context));
    EXPECT_EQ(opening.find("does not contain"), std::string::npos) << opening;
    EXPECT_NE(opening.find("\"Player\" has Position, RigidBody (Static), BoxCollider"),
              std::string::npos)
        << opening;
}

} // namespace
