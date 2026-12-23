#pragma once

// The Components panel (C-15, C-15b) without a window (US-26.1, srs.fr.26.1 to 26.9).

#include <cstddef>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace engine {
class World;
}

namespace editor {

// One component type's row.
struct ComponentRow {
    std::string name; // the registered type name, "BoxCollider"
    std::string category;
    std::string description; // the semantic description, which the search also reads
    std::vector<std::string> fields;
    std::size_t entities = 0; // how many entities have it
    std::vector<std::string> readBy;
    std::vector<std::string> writtenBy;
    bool builtIn = true;   // the engine's, not the project scripts'
    std::string definedIn; // "built in", or the script file, "Scripts/EdgePatrol.h"
};

enum class ComponentFilter { All, BuiltIn, Project };

enum class ComponentColumn { Name, Category, Fields, Entities, ReadBy, WrittenBy, DefinedIn };
inline constexpr int componentColumnCount = 7;
// The column's header: "Component", "Category", ...
[[nodiscard]] const char* componentColumnLabel(ComponentColumn column);

// The project's own component types and the folder their scripts are in.
struct ProjectComponents {
    std::vector<std::string> names;
    std::filesystem::path scripts;
};

// The panel's list. It is a copy made by refresh(), so it holds nothing of a World whose types
// change with a scripts reload, and its counts stay until the next refresh (srs.fr.26.9).
class ComponentsPanelModel {
public:
    // srs.fr.26.9: reads the component registry, the counts and the systems' declarations again.
    void refresh(const engine::World& world, const ProjectComponents& project);

    // srs.fr.26.2 to 26.4.
    void setFilter(ComponentFilter filter) { filter_ = filter; }
    [[nodiscard]] ComponentFilter filter() const { return filter_; }
    // srs.fr.26.5: name, field names and semantic description, ignoring letter case.
    void setSearch(std::string text) { search_ = std::move(text); }

    // srs.fr.26.8: sorts by the column; the column it is sorted by already turns the order around.
    void clickColumn(ComponentColumn column);
    // The sorted column; none while the rows are in the registry's order.
    [[nodiscard]] std::optional<ComponentColumn> sortedBy() const { return sortedBy_; }

    // What the panel lists now. The pointers hold until the next refresh or sort.
    [[nodiscard]] std::vector<const ComponentRow*> rows() const;

private:
    void sort();

    std::vector<ComponentRow> all_;
    ComponentFilter filter_ = ComponentFilter::All;
    std::string search_;
    std::optional<ComponentColumn> sortedBy_;
    bool descending_ = false;
};

// "x, y, rotation"; "—" for nothing.
[[nodiscard]] std::string joinedNames(const std::vector<std::string>& names);

} // namespace editor
