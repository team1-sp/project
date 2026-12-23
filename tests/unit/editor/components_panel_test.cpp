// The Components panel's list, filters, search and sorting (US-26.1; srs.fr.26.1 to 26.9).
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "editor/components_panel.hpp"
#include "editor/editor_types.hpp"
#include "engine/ecs/core_components.hpp"
#include "engine/ecs/input_systems.hpp"
#include "engine/ecs/physics_components.hpp"
#include "engine/ecs/system_scheduler.hpp"
#include "engine/ecs/world.hpp"

namespace {

using editor::ComponentColumn;
using editor::ComponentFilter;
using editor::ComponentRow;

// The standard types with the input systems; Objective stands for a project script's component.
class ComponentsPanelTest : public testing::Test {
protected:
    ComponentsPanelTest() {
        engine::addInputSystems(world_.systems());
        std::filesystem::remove_all(folder_);
        std::filesystem::create_directories(folder_ / "Scripts" / "Rules");
        std::ofstream(folder_ / "Scripts" / "Other.cpp") << "// uses \"Objective\"\n";
        std::ofstream(folder_ / "Scripts" / "Rules" / "Objective.h")
            << "struct O {\n  static constexpr std::string_view typeName =\n    \"Objective\";\n};";
        project_ = {{"Objective"}, folder_ / "Scripts"};
        panel_.refresh(world_, project_);
    }
    ~ComponentsPanelTest() override { std::filesystem::remove_all(folder_); }

    const ComponentRow* row(const std::string& name) const {
        for (const ComponentRow* row : panel_.rows()) {
            if (row->name == name) {
                return row;
            }
        }
        return nullptr;
    }

    std::vector<std::string> names() const {
        std::vector<std::string> names;
        for (const ComponentRow* row : panel_.rows()) {
            names.push_back(row->name);
        }
        return names;
    }

    std::filesystem::path folder_ = std::filesystem::temp_directory_path() /
                                    "aegis-components-panel-tests" /
                                    testing::UnitTest::GetInstance()->current_test_info()->name();
    engine::TypeRegistry types_ = editor::makeEditorTypes();
    engine::World world_{types_};
    editor::ProjectComponents project_;
    editor::ComponentsPanelModel panel_;
};

// srs.fr.26.1.
TEST_F(ComponentsPanelTest, List_HasEveryTypeWithItsFacts) {
    EXPECT_EQ(panel_.rows().size(), types_.components().size());

    const ComponentRow* velocity = row("Velocity");
    ASSERT_NE(velocity, nullptr);
    EXPECT_EQ(velocity->category, "Core");
    EXPECT_FALSE(velocity->fields.empty());
    EXPECT_EQ(editor::joinedNames(velocity->writtenBy), "PlayerMovement");
    EXPECT_EQ(velocity->definedIn, "built in");

    const ComponentRow* objective = row("Objective");
    ASSERT_NE(objective, nullptr);
    EXPECT_FALSE(objective->builtIn);
    EXPECT_EQ(objective->definedIn, "Scripts/Rules/Objective.h");
    EXPECT_EQ(editor::joinedNames(objective->readBy), "—");
}

// srs.fr.26.9: the counts change with a refresh.
TEST_F(ComponentsPanelTest, Refresh_UpdatesTheCounts) {
    const std::size_t before = row("BoxCollider")->entities;
    world_.add(world_.createEntity(engine::EntityId{1}), engine::BoxColliderComponent{});
    EXPECT_EQ(row("BoxCollider")->entities, before);
    panel_.refresh(world_, project_);
    EXPECT_EQ(row("BoxCollider")->entities, before + 1);
}

// srs.fr.26.2 to 26.4.
TEST_F(ComponentsPanelTest, Filters_SplitBuiltInAndProjectTypes) {
    panel_.setFilter(ComponentFilter::Project);
    EXPECT_EQ(names(), (std::vector<std::string>{"Objective"}));
    panel_.setFilter(ComponentFilter::BuiltIn);
    EXPECT_EQ(panel_.rows().size(), types_.components().size() - 1);
    EXPECT_EQ(row("Objective"), nullptr);
    panel_.setFilter(ComponentFilter::All);
    EXPECT_EQ(panel_.rows().size(), types_.components().size());
}

// srs.fr.26.5: name, field names and semantic description.
TEST_F(ComponentsPanelTest, Search_ReadsNamesFieldsAndDescriptions) {
    panel_.setSearch("boxcoll");
    EXPECT_EQ(names(), (std::vector<std::string>{"BoxCollider"}));
    panel_.setSearch("FOLLOWTARGET");
    EXPECT_EQ(names(), (std::vector<std::string>{"Camera"}));
    panel_.setSearch(row("Camera")->description);
    EXPECT_EQ(names(), (std::vector<std::string>{"Camera"}));
    panel_.setSearch("no such component");
    EXPECT_TRUE(panel_.rows().empty());
    panel_.setSearch("");
    EXPECT_EQ(panel_.rows().size(), types_.components().size());
}

// srs.fr.26.8.
TEST_F(ComponentsPanelTest, ColumnClick_Sorts_AndTheSecondClickReverses) {
    EXPECT_FALSE(panel_.sortedBy().has_value());
    panel_.clickColumn(ComponentColumn::Name);
    const std::vector<std::string> ascending = names();
    EXPECT_TRUE(std::is_sorted(ascending.begin(), ascending.end()));
    panel_.clickColumn(ComponentColumn::Name);
    EXPECT_EQ(names(), (std::vector<std::string>{ascending.rbegin(), ascending.rend()}));

    world_.add(world_.createEntity(engine::EntityId{1}), engine::BoxColliderComponent{});
    panel_.refresh(world_, project_);
    EXPECT_EQ(names().front(), ascending.back()); // a refresh keeps the order
    panel_.clickColumn(ComponentColumn::Entities);
    EXPECT_EQ(panel_.rows().front()->entities, 0U);
    panel_.clickColumn(ComponentColumn::Entities);
    EXPECT_EQ(panel_.rows().front()->entities, 1U);
    EXPECT_EQ(panel_.sortedBy(), ComponentColumn::Entities);
}

} // namespace
