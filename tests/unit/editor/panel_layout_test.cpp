// Which panels are open, active and maximized (US-14.3; srs.fr.14.17 to 14.19, 14.21), without a
// window.
#include <optional>

#include <gtest/gtest.h>

#include "editor/main_menu.hpp"
#include "editor/panel_layout.hpp"

namespace {

using editor::Panel;
using editor::PanelLayout;

} // namespace

TEST(PanelLayoutTest, Start_EveryPanelButTheAssistantIsOpen) {
    const PanelLayout layout;
    for (int i = 0; i < editor::panelCount; ++i) {
        const auto panel = static_cast<Panel>(i);
        EXPECT_EQ(layout.isOpen(panel), panel != Panel::Assistant) << editor::panelName(panel);
    }
    EXPECT_EQ(layout.active(), std::nullopt);
    EXPECT_EQ(layout.maximized(), std::nullopt);
}

// srs.fr.14.18.
TEST(PanelLayoutTest, Close_PanelIsClosedAndNoLongerActive) {
    PanelLayout layout;
    layout.setActive(Panel::Console);

    layout.close(Panel::Console);

    EXPECT_FALSE(layout.isOpen(Panel::Console));
    EXPECT_EQ(layout.active(), std::nullopt);
}

TEST(PanelLayoutTest, Close_OtherPanel_KeepsTheActiveOne) {
    PanelLayout layout;
    layout.setActive(Panel::Scene);
    layout.close(Panel::Console);
    EXPECT_EQ(layout.active(), Panel::Scene);
}

// srs.fr.14.22.
TEST(PanelLayoutTest, Show_ClosedPanel_OpensItInFront) {
    PanelLayout layout;
    layout.close(Panel::Console);

    layout.show(Panel::Console);

    EXPECT_TRUE(layout.isOpen(Panel::Console));
    EXPECT_EQ(layout.takeChanges().front, Panel::Console);
    EXPECT_EQ(layout.takeChanges().front, std::nullopt); // once
}

// srs.fr.14.17.
TEST(PanelLayoutTest, ToggleMaximized_Twice_RestoresTheLayout) {
    PanelLayout layout;
    layout.toggleMaximized(Panel::Inspector);
    EXPECT_EQ(layout.maximized(), Panel::Inspector);
    layout.toggleMaximized(Panel::Inspector);
    EXPECT_EQ(layout.maximized(), std::nullopt);
}

TEST(PanelLayoutTest, ToggleMaximized_ClosedPanel_DoesNothing) {
    PanelLayout layout;
    layout.close(Panel::Game);
    layout.toggleMaximized(Panel::Game);
    EXPECT_EQ(layout.maximized(), std::nullopt);
}

// A panel that is asked for must be seen, so another panel stops covering it.
TEST(PanelLayoutTest, Show_OtherPanelWhileMaximized_RestoresTheLayout) {
    PanelLayout layout;
    layout.toggleMaximized(Panel::Scene);
    layout.show(Panel::Scene);
    EXPECT_EQ(layout.maximized(), Panel::Scene);
    layout.show(Panel::Console);
    EXPECT_EQ(layout.maximized(), std::nullopt);
}

TEST(PanelLayoutTest, Close_MaximizedPanel_RestoresTheLayout) {
    PanelLayout layout;
    layout.toggleMaximized(Panel::Scene);
    layout.close(Panel::Scene);
    EXPECT_EQ(layout.maximized(), std::nullopt);
}

// srs.fr.14.19.
TEST(PanelLayoutTest, AddTab_OpensThePanelBesideTheOther) {
    PanelLayout layout;
    layout.close(Panel::Systems);

    layout.addTab(Panel::Systems, Panel::Inspector);

    EXPECT_TRUE(layout.isOpen(Panel::Systems));
    const PanelLayout::Changes changes = layout.takeChanges();
    ASSERT_TRUE(changes.addedTab.has_value());
    EXPECT_EQ(changes.addedTab->panel, Panel::Systems);
    EXPECT_EQ(changes.addedTab->beside, Panel::Inspector);
    EXPECT_EQ(changes.front, Panel::Systems);
}

TEST(PanelLayoutTest, AddTab_ThePanelItself_ChangesNothing) {
    PanelLayout layout;
    layout.addTab(Panel::Scene, Panel::Scene);
    EXPECT_FALSE(layout.takeChanges().addedTab.has_value());
}

// srs.fr.14.21: the AI Assistant is no part of the Default layout's start, so it stays as it is.
TEST(PanelLayoutTest, Reset_OpensTheDefaultPanelsAndEndsMaximize) {
    PanelLayout layout;
    layout.close(Panel::Hierarchy);
    layout.close(Panel::Console);
    layout.show(Panel::Assistant);
    layout.toggleMaximized(Panel::Scene);

    layout.reset();

    for (int i = 0; i < editor::panelCount; ++i) {
        EXPECT_TRUE(layout.isOpen(static_cast<Panel>(i)));
    }
    EXPECT_EQ(layout.maximized(), std::nullopt);
    const PanelLayout::Changes changes = layout.takeChanges();
    EXPECT_TRUE(changes.reset);
    EXPECT_EQ(changes.front, std::nullopt);
    EXPECT_FALSE(layout.takeChanges().reset);
}
