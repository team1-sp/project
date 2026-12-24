// The Systems panel's list and changes (US-25.1; srs.fr.25.1 to 25.6).
#include <filesystem>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include "editor/editor_types.hpp"
#include "editor/project_paths.hpp"
#include "editor/systems_panel.hpp"
#include "engine/core/logging.hpp"
#include "engine/ecs/system_context.hpp"
#include "engine/ecs/system_scheduler.hpp"
#include "engine/ecs/world.hpp"

namespace {

using engine::PhasePlace;
using engine::TickPhase;

class NamedSystem final : public engine::ISystem {
public:
    NamedSystem(std::string name, TickPhase phase, PhasePlace place, std::string after)
        : name_(std::move(name))
        , phase_(phase)
        , place_(place)
        , after_(std::move(after)) {}

    void describe(engine::SystemDescription& d) const override {
        d.name(name_).purpose("Test system.").phase(phase_).place(place_);
        if (!after_.empty()) {
            d.runsAfter(after_);
        }
    }
    void update(engine::SystemContext& /*ctx*/) override {}

private:
    std::string name_;
    TickPhase phase_;
    PhasePlace place_;
    std::string after_;
};

class RecordingLog final : public engine::ILogSink {
public:
    void write(engine::LogEntry entry) override { messages.push_back(std::move(entry.message)); }
    std::vector<std::string> messages;
};

class SystemsPanelTest : public testing::Test {
protected:
    SystemsPanelTest() {
        std::filesystem::remove_all(folder_);
        std::filesystem::create_directories(folder_);
        metadata_.id = "0123456789abcdef0123456789abcdef";
        metadata_.name = "Test";
        addSystems();
        controller_.apply();
    }
    ~SystemsPanelTest() override { std::filesystem::remove_all(folder_); }

    void addSystems() {
        add("Unlock", TickPhase::GameplayRules);
        add("Collect", TickPhase::GameplayRules);
        add("Score", TickPhase::GameplayRules, PhasePlace::Ordered, "Collect");
        add("Input", TickPhase::InputApplication);
        add("SyncOut", TickPhase::PhysicsSyncOut, PhasePlace::First);
    }

    void add(const char* name, TickPhase phase, PhasePlace place = PhasePlace::Ordered,
             const char* after = "") {
        world_.systems().add(
            [=] { return std::make_unique<NamedSystem>(name, phase, place, after); });
    }

    engine::SystemId id(std::string_view name) const { return *world_.systems().find(name); }

    std::vector<std::string> rows() const {
        std::vector<std::string> rows;
        for (const editor::SystemPhase& phase : editor::systemPhases(world_)) {
            rows.push_back("[" + phase.label + "]");
            for (const editor::SystemRow& row : phase.rows) {
                rows.push_back(std::to_string(row.number) + " " + row.name);
            }
        }
        return rows;
    }

    std::vector<std::string> rules() const {
        std::vector<std::string> names;
        for (const engine::SystemId system : world_.systems().runOrder(TickPhase::GameplayRules)) {
            names.push_back(world_.systems().declaration(system).name);
        }
        return names;
    }

    std::vector<std::string> savedOrder() const {
        return editor::readProjectMetadata(folder_ / "aegis.project").metadata.systemOrder;
    }

    std::filesystem::path folder_ = std::filesystem::temp_directory_path() /
                                    "aegis-systems-panel-tests" /
                                    testing::UnitTest::GetInstance()->current_test_info()->name();
    engine::TypeRegistry types_ = editor::makeEditorTypes();
    engine::World world_{types_};
    editor::ProjectMetadata metadata_;
    RecordingLog log_;
    editor::SystemsController controller_{world_, metadata_, folder_ / "aegis.project", log_};
};

// srs.fr.25.1.
TEST_F(SystemsPanelTest, List_HasEverySystemInRunOrder) {
    EXPECT_EQ(rows(), (std::vector<std::string>{
                          "[Input application]", "1 Input", "[Physics sync-out]", "2 SyncOut",
                          "[Gameplay rules]", "3 Collect", "4 Score", "5 Unlock"}));
    // No tick has run, so no system has a time.
    EXPECT_FALSE(editor::systemPhases(world_).front().rows.front().milliseconds.has_value());
}

// srs.fr.25.4: 25 % of 16.7 ms is 4.175 ms.
TEST_F(SystemsPanelTest, Row_IsSlowAboveAQuarterOfATick) {
    editor::SystemRow row;
    EXPECT_FALSE(row.slow());
    row.milliseconds = 4.17;
    EXPECT_FALSE(row.slow());
    row.milliseconds = 4.18;
    EXPECT_TRUE(row.slow());
}

// srs.fr.25.2, and a scripts reload, which makes the systems anew.
TEST_F(SystemsPanelTest, DisabledSystem_IsLogged_AndStaysDisabledAfterAReload) {
    controller_.setEnabled(id("Score"), false);
    EXPECT_FALSE(world_.systems().runs(id("Score")));
    ASSERT_EQ(log_.messages.size(), 1U);
    EXPECT_NE(log_.messages.front().find("Score"), std::string::npos);

    world_.reset(types_);
    addSystems();
    controller_.apply();
    EXPECT_FALSE(world_.systems().isEnabled(id("Score")));
    controller_.setEnabled(id("Score"), true);
    EXPECT_TRUE(world_.systems().runs(id("Score")));
    EXPECT_EQ(log_.messages.size(), 1U);
}

// srs.fr.25.3.
TEST_F(SystemsPanelTest, Move_ChangesTheRunOrder_AndSavesItInTheProject) {
    EXPECT_TRUE(controller_.move(id("Unlock"), id("Collect"))); // up
    EXPECT_EQ(rules(), (std::vector<std::string>{"Unlock", "Collect", "Score"}));
    EXPECT_EQ(savedOrder(),
              (std::vector<std::string>{"Input", "SyncOut", "Unlock", "Collect", "Score"}));

    world_.reset(types_);
    addSystems();
    controller_.apply();
    EXPECT_EQ(rules(), (std::vector<std::string>{"Unlock", "Collect", "Score"}));

    EXPECT_TRUE(controller_.move(id("Unlock"), id("Score"))); // down
    EXPECT_EQ(rules(), (std::vector<std::string>{"Collect", "Score", "Unlock"}));
}

TEST_F(SystemsPanelTest, Move_ThatAPhaseOrARuleForbids_ChangesNothing) {
    EXPECT_FALSE(controller_.move(id("Unlock"), id("Input")));
    EXPECT_FALSE(controller_.move(id("SyncOut"), id("Unlock")));
    EXPECT_FALSE(controller_.move(id("Score"), id("Collect"))); // Score runs after Collect
    EXPECT_EQ(rules(), (std::vector<std::string>{"Collect", "Score", "Unlock"}));
    EXPECT_FALSE(std::filesystem::exists(folder_ / "aegis.project"));
}

// srs.fr.2.128: the physics synchronization cannot be disabled.
TEST_F(SystemsPanelTest, AlwaysRunningSystem_CannotBeDisabled) {
    controller_.setEnabled(id("SyncOut"), false);
    EXPECT_TRUE(world_.systems().isEnabled(id("SyncOut")));
    EXPECT_TRUE(log_.messages.empty());
}

// srs.fr.25.8: Reset Order keeps an engine system in its tick phase, still marked as one.
TEST_F(SystemsPanelTest, ResetOrder_KeepsEngineSystemsInTheirPhase) {
    const std::vector<std::string> before = rows();
    ASSERT_TRUE(controller_.move(id("Unlock"), id("Collect")));
    controller_.resetOrder();
    EXPECT_EQ(rows(), before);
    for (const editor::SystemPhase& phase : editor::systemPhases(world_)) {
        for (const editor::SystemRow& row : phase.rows) {
            EXPECT_EQ(row.alwaysRuns, phase.phase == TickPhase::PhysicsSyncOut) << row.name;
        }
    }
}

// srs.fr.25.6.
TEST_F(SystemsPanelTest, ResetOrder_RestoresTheDefault_AndForgetsTheSavedOrder) {
    ASSERT_TRUE(controller_.move(id("Unlock"), id("Collect")));
    controller_.resetOrder();
    EXPECT_EQ(rules(), (std::vector<std::string>{"Collect", "Score", "Unlock"}));
    EXPECT_TRUE(savedOrder().empty());
}

} // namespace
