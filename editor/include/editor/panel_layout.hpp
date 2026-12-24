#pragma once

#include <array>
#include <cstddef>
#include <optional>

#include "editor/main_menu.hpp"

namespace editor {

// Which panels of the main window are open, which one has the focus and which one is maximized
// (US-14.3), without a window. Where the panels are docked is Dear ImGui's state; PanelDock
// (panel_dock.hpp) draws them and carries out the changes this class collects.
class PanelLayout {
public:
    // What the next frame must do to the docks.
    struct Changes {
        struct AddedTab {
            Panel panel = Panel::Scene;
            Panel beside = Panel::Scene;
        };
        bool reset = false;               // rebuild the Default layout
        std::optional<AddedTab> addedTab; // move `panel` into the dock of `beside`
        std::optional<Panel> front;       // bring to the front, with the keyboard focus
    };

    // Every panel is open but the AI Assistant.
    PanelLayout();

    [[nodiscard]] bool isOpen(Panel panel) const { return open_.at(index(panel)); }
    // Opens the panel where it was last, or brings it to the front (srs.fr.14.22). Another
    // maximized panel stops covering it.
    void show(Panel panel);
    // srs.fr.14.18.
    void close(Panel panel);
    // srs.fr.14.19: shows `panel` as a tab in the dock of `beside`.
    void addTab(Panel panel, Panel beside);

    // The panel that had the focus last. It stays the active one while a menu is open.
    [[nodiscard]] std::optional<Panel> active() const { return active_; }
    void setActive(Panel panel) { active_ = panel; }

    // srs.fr.14.17: the panel that fills the main window, and the switch for an open panel.
    [[nodiscard]] std::optional<Panel> maximized() const { return maximized_; }
    void toggleMaximized(Panel panel);

    // srs.fr.14.21: opens the panels of the Default layout, each in its place. The AI Assistant,
    // which the Editor starts without, goes to its place but stays open or closed.
    void reset();

    // The changes since the last call.
    [[nodiscard]] Changes takeChanges();

private:
    static std::size_t index(Panel panel) { return static_cast<std::size_t>(panel); }

    std::array<bool, panelCount> open_{};
    std::optional<Panel> active_;
    std::optional<Panel> maximized_;
    Changes changes_;
};

} // namespace editor
