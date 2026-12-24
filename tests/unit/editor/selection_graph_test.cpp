// The assistant's selection reader (DEC-484.1): a Selection chip carries the selected entity's
// components and field values, read from the live World, until the Semantic Graph exists.
#include <algorithm>
#include <string>

#include <gtest/gtest.h>

#include "../../../editor/src/no_project_assistant.hpp"
#include "../ecs/ecs_test_helpers.hpp"
#include "aegis/assistant/chat.hpp"
#include "aegis/assistant/grounded/answer_format.hpp"
#include "aegis/assistant/grounded/citations.hpp"
#include "aegis/assistant/grounded/context_assembly.hpp"
#include "aegis/assistant/grounded/diagnosis.hpp"
#include "aegis/assistant/grounded/evidence.hpp"
#include "aegis/assistant/grounded/grounded_question.hpp"
#include "editor/selection_graph.hpp"
#include "engine/core/tick_phase.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/core_components.hpp"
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
    EXPECT_EQ(facts->components[0].values, "Position x=-2 y=0.5 rotation=0 scaleX=1 scaleY=1");
    EXPECT_EQ(facts->components[1].values,
              "RigidBody bodyType=Static mass=1 gravityScale=1 linearDamping=0 fixedRotation=true");
    EXPECT_NE(facts->components[2].values.find("BoxCollider width=1 height=1"), std::string::npos);
}

TEST_F(SelectionGraphTest, Entity_MarksADisabledComponent) {
    const engine::TypeId box = types().find("BoxCollider")->id;
    world.setComponentEnabled(player, box, false);
    const auto facts = graph.entity(world.idOf(player));
    ASSERT_TRUE(facts);
    EXPECT_NE(facts->components[2].values.find("(disabled)"), std::string::npos);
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

TEST_F(SelectionGraphTest, Entity_HasTagLayerParentChildrenAndDescriptions) {
    const engine::Entity parent = world.createEntity();
    const engine::Entity child = world.createEntity();
    world.setParent(player, parent);
    world.setParent(child, player);
    world.get<engine::EntityInfoComponent>(player).tag = engine::TagId{2};
    world.get<engine::EntityInfoComponent>(player).layer = 1;
    editor::TagsAndLayers labels;
    labels.layers[1] = "Actors";
    graph.setLabels(labels);

    const auto facts = graph.entity(world.idOf(player));

    ASSERT_TRUE(facts && facts->details);
    EXPECT_EQ(facts->details->tag, "Player");
    EXPECT_EQ(facts->details->layer, "Actors");
    EXPECT_EQ(facts->details->parent, world.idOf(parent));
    EXPECT_EQ(facts->details->children, std::vector<engine::EntityId>{world.idOf(child)});
    EXPECT_EQ(facts->components[1].description, types().find("RigidBody")->description);
    EXPECT_FALSE(facts->components[1].description.empty());

    aa::EvidenceSet evidence;
    evidence.entities = {*facts};
    const std::string text = aa::renderEvidence(evidence);
    EXPECT_NE(text.find("tag \"Player\" layer \"Actors\""), std::string::npos) << text;
    EXPECT_NE(text.find("description \"" + facts->components[1].description), std::string::npos);
}

// Citations repeat an entity's identity facts only, so its components must not make them differ.
TEST_F(SelectionGraphTest, EntityCitation_OfALiveEntityIsSupported) {
    const auto facts = graph.entity(world.idOf(player));
    ASSERT_TRUE(facts);
    aa::EvidenceSet evidence;
    evidence.entities = {*facts};
    const aa::DecodedCitation decoded =
        aa::decodeCitation(aa::encodeCitation(aa::EntityCitation{*facts, std::nullopt}));
    ASSERT_TRUE(decoded.succeeded());

    EXPECT_TRUE(aa::checkCitation(evidence, *decoded.citation).supported);
}

TEST_F(SelectionGraphTest, TypesOf_NamesTheComponentsAndTheSystemsThatUseThem) {
    world.systems().add(ecs_test::testSystem([](engine::SystemDescription& d) {
        d.name("Mover")
            .purpose("Moves entities.")
            .phase(engine::TickPhase::GameplayInput)
            .writes<engine::PositionComponent>();
    }));
    world.systems().add(ecs_test::testSystem([](engine::SystemDescription& d) {
        d.name("Steer")
            .purpose("Moves driven entities.")
            .phase(engine::TickPhase::GameplayInput)
            .writes<engine::PositionComponent, engine::VelocityComponent>();
    }));
    world.systems().add(ecs_test::testSystem([](engine::SystemDescription& d) {
        d.name("Watch")
            .purpose("Reads positions.")
            .phase(engine::TickPhase::GameplayInput)
            .reads<engine::PositionComponent>();
    }));

    const editor::EntityTypes found = graph.typesOf({world.idOf(player)});

    EXPECT_EQ(found.components, (std::vector<std::string>{"BoxCollider", "Position", "RigidBody"}));
    // The player has no Velocity, which Steer writes, and Watch writes nothing.
    EXPECT_EQ(found.systems, (std::vector<editor::SystemUse>{{"Mover", {"Position"}, true},
                                                             {"Steer", {"Position"}, false},
                                                             {"Watch", {"Position"}, false}}));
    EXPECT_TRUE(graph.typesOf({}).components.empty());
    EXPECT_TRUE(graph.typesOf({engine::EntityId{999}}).systems.empty());
}

// srs.fr.33.52
TEST_F(SelectionGraphTest, ComponentType_HasItsFieldsAndTheSystemsThatDeclareIt) {
    world.systems().add(ecs_test::testSystem([](engine::SystemDescription& d) {
        d.name("Mover")
            .purpose("Moves entities.")
            .phase(engine::TickPhase::GameplayInput)
            .reads<engine::RigidBodyComponent>()
            .writes<engine::PositionComponent>();
    }));

    const auto body = graph.componentType("RigidBody");
    ASSERT_TRUE(body);
    EXPECT_EQ(body->semanticDescription, types().find("RigidBody")->description);
    EXPECT_EQ(body->fields.size(), types().find("RigidBody")->fields.size());
    EXPECT_EQ(body->readingSystems, std::vector<std::string>{"Mover"});
    EXPECT_TRUE(body->writingSystems.empty());
    EXPECT_EQ(graph.componentType("Position")->writingSystems, std::vector<std::string>{"Mover"});
    EXPECT_FALSE(graph.componentType("Unknown"));

    aa::EvidenceSet evidence;
    evidence.componentTypes = {*body};
    const std::string text = aa::renderEvidence(evidence);
    EXPECT_NE(text.find("  field mass "), std::string::npos) << text;
    EXPECT_NE(text.find("  declares-read Mover"), std::string::npos) << text;

    graph.detach();
    EXPECT_FALSE(graph.componentType("RigidBody"));
}

} // namespace
