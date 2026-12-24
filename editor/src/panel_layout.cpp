#include "editor/panel_layout.hpp"

#include <utility>

namespace editor {

PanelLayout::PanelLayout() {
    open_.fill(true);
    open_.at(index(Panel::Assistant)) = false;
}

void PanelLayout::show(Panel panel) {
    open_.at(index(panel)) = true;
    if (maximized_ != panel) {
        maximized_.reset();
    }
    changes_.front = panel;
}

void PanelLayout::close(Panel panel) {
    open_.at(index(panel)) = false;
    if (active_ == panel) {
        active_.reset();
    }
    if (maximized_ == panel) {
        maximized_.reset();
    }
    if (changes_.front == panel) {
        changes_.front.reset();
    }
}

void PanelLayout::addTab(Panel panel, Panel beside) {
    if (panel == beside) {
        return;
    }
    show(panel);
    changes_.addedTab = Changes::AddedTab{panel, beside};
}

void PanelLayout::toggleMaximized(Panel panel) {
    if (maximized_ == panel) {
        maximized_.reset();
    } else if (isOpen(panel)) {
        maximized_ = panel;
    }
}

void PanelLayout::reset() {
    const bool assistantOpen = isOpen(Panel::Assistant);
    open_.fill(true);
    open_.at(index(Panel::Assistant)) = assistantOpen;
    maximized_.reset();
    changes_ = Changes{};
    changes_.reset = true;
}

PanelLayout::Changes PanelLayout::takeChanges() {
    return std::exchange(changes_, Changes{});
}

} // namespace editor
