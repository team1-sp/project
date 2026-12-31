// srs.fr.33.37: the script files that define the types of the selected entities.
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "aegis/assistant/grounded/script_definitions.hpp"
#include "grounded_fakes.hpp"

namespace {

using namespace aegis::assistant;

using Paths = std::vector<std::string>;

struct ScriptDefinitionsTest : ::testing::Test {
    ScriptDefinitionsTest() {
        scripts.files = {
            {"Scripts/Patrol.h", "struct PatrolComponent {\n"
                                 "    static constexpr std::string_view typeName = \"Patrol\";\n"
                                 "};\n"},
            {"Scripts/PatrolSystem.h", "class Mover final : public engine::ISystem {\n"
                                       "    void describe(engine::SystemDescription& d) const;\n"
                                       "};\n"},
            {"Scripts/PatrolSystem.cpp", "void Mover::describe(engine::SystemDescription& d) const "
                                         "{\n    d.name(\"PatrolMove\").purpose(\"Moves\");\n}\n"},
            {"Scripts/Update.cpp", "void Mover::update(engine::SystemContext& ctx) {}\n"},
            {"Scripts/User.cpp", "class Mover;\n// typeName = \"Patrol\"\n"
                                 "/* d.name(\"PatrolMove\") */ const char* s = \"typeName\";\n"},
            {"Scripts/notes.txt", "typeName = \"Patrol\""}};
    }
    grounded_test::FakeScripts scripts;

    [[nodiscard]] Paths defining(const Paths& components, const Paths& systems) const {
        return scriptsDefining(scripts, components, systems);
    }
};

TEST_F(ScriptDefinitionsTest, Component_IsFoundByItsTypeName) {
    EXPECT_EQ(defining({"Patrol"}, {}), Paths{"Scripts/Patrol.h"});
}

TEST_F(ScriptDefinitionsTest, System_IsFoundWithItsDeclarationAndMemberFunctions) {
    EXPECT_EQ(defining({}, {"PatrolMove"}),
              (Paths{"Scripts/PatrolSystem.cpp", "Scripts/PatrolSystem.h", "Scripts/Update.cpp"}));
}

TEST_F(ScriptDefinitionsTest, SystemDefinedInsideItsClass_IsFound) {
    scripts.files = {{"Scripts/One.h", "struct One : engine::ISystem { void describe(D& d) const "
                                       "override { d.name(\"One\"); } };"},
                     {"Scripts/Two.h", "struct Two : engine::ISystem { void describe(D& d) const "
                                       "override { d.name(\"Two\"); } };"}};
    EXPECT_EQ(defining({}, {"One"}), Paths{"Scripts/One.h"});
}

TEST_F(ScriptDefinitionsTest, EngineTypesAndNoTypes_AddNoFile) {
    EXPECT_TRUE(defining({"RigidBody"}, {"PhysicsStep"}).empty());
    EXPECT_TRUE(defining({}, {}).empty());
    EXPECT_TRUE(scripts.readPaths.size() <= 5U);
}

} // namespace
