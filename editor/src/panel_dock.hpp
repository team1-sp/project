#pragma once

#include <functional>
#include <optional>
#include <string>

#include "editor/main_menu.hpp"
#include "editor/panel_layout.hpp"

namespace editor {

// The docks of the main window (US-14.3): draws the open panels of a PanelLayout with Dear ImGui,
// each as a tab that the user can move to another dock, split off at a dock's edge or float inside
// the main window (srs.fr.14.12 to 14.15). A dock's ⋮ button and a right-click on a tab open the
// panel tab menu (srs.fr.14.16). It needs Dear ImGui but no window.
class PanelDock {
public:
    struct Parts {
        // The panel's window name: its tab's text and, after "###", an ID that stays the same.
        std::function<std::string(Panel)> title;
        // Draws the panel's contents into the current window.
        std::function<void(Panel)> contents;
        // Draws the items of the panel tab menu for the layout's active panel.
        std::function<void()> menu;
    };

    // `layout` must outlive the dock.
    explicit PanelDock(PanelLayout& layout)
        : layout_(layout) {}

    // Draws the docks into what the menu bar, toolbar and status bar leave of the main viewport.
    void draw(const Parts& parts);

private:
    void drawPanel(Panel panel, const Parts& parts);
    void drawMaximized(Panel panel, const Parts& parts);
    void drawMenu(const Parts& parts);
    void openMenu(Panel panel);
    void drawMenuButtons(const Parts& parts);

    PanelLayout& layout_;
    // Frames since the Default layout was built, counted up to 2.
    int layoutAge_ = 0;
    // The panel to bring to the front in the next frame: a panel that was just docked can't be
    // the front tab before that.
    std::optional<Panel> nextFront_;
    std::optional<Panel> maximizedBefore_; // in the last frame
    bool menuOpenPending_ = false;
};

} // namespace editor
