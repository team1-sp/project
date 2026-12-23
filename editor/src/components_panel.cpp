#include "editor/components_panel.hpp"

#include <algorithm>
#include <fstream>
#include <iterator>
#include <map>
#include <system_error>
#include <utility>

#include "editor/component_picker.hpp"
#include "editor/hierarchy_panel.hpp"
#include "engine/ecs/component_pool.hpp"
#include "engine/ecs/schema.hpp"
#include "engine/ecs/type_registry.hpp"
#include "engine/ecs/world.hpp"

namespace editor {

namespace {

bool contains(const std::string& text, const std::string& search) {
    return !findMatches(text, search).empty();
}

// Every file of the scripts folder with its text, in path order.
std::vector<std::pair<std::string, std::string>> scriptTexts(const std::filesystem::path& scripts) {
    std::vector<std::pair<std::string, std::string>> texts;
    std::error_code error;
    for (std::filesystem::recursive_directory_iterator at(scripts, error), end; !error && at != end;
         at.increment(error)) {
        if (!at->is_regular_file(error)) {
            continue;
        }
        std::ifstream in(at->path(), std::ios::binary);
        texts.emplace_back(
            at->path().lexically_relative(scripts.parent_path()).generic_string(),
            std::string((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>()));
    }
    std::sort(texts.begin(), texts.end());
    return texts;
}

// The script that gives a component its registered name: `typeName = "EdgePatrol"`. The registry
// does not know the file, so a name made in another way shows the folder only.
std::string definingScript(const std::vector<std::pair<std::string, std::string>>& scripts,
                           const std::string& name) {
    const std::string quoted = "\"" + name + "\"";
    for (const auto& [file, text] : scripts) {
        for (std::size_t at = text.find("typeName"); at != std::string::npos;
             at = text.find("typeName", at + 1)) {
            const std::size_t end = text.find(';', at);
            if (end != std::string::npos &&
                text.substr(at, end - at).find(quoted) != std::string::npos) {
                return file;
            }
        }
    }
    return "Scripts";
}

std::string categoryOf(const std::vector<ComponentCategory>& catalog, const std::string& name) {
    for (const ComponentCategory& category : catalog) {
        for (const ComponentChoice& choice : category.components) {
            if (choice.typeName == name) {
                return category.name;
            }
        }
    }
    // Types that no user adds: Name, EntityInfo, Hierarchy and the run's InputState.
    return name == "InputState" ? "Input" : "Core";
}

std::vector<std::string> namesOf(const std::map<std::string, std::vector<std::string>>& systems,
                                 const std::string& component) {
    const auto found = systems.find(component);
    return found != systems.end() ? found->second : std::vector<std::string>{};
}

std::string textIn(const ComponentRow& row, ComponentColumn column) {
    switch (column) {
    case ComponentColumn::Name:
        return row.name;
    case ComponentColumn::Category:
        return row.category;
    case ComponentColumn::Fields:
        return joinedNames(row.fields);
    case ComponentColumn::ReadBy:
        return joinedNames(row.readBy);
    case ComponentColumn::WrittenBy:
        return joinedNames(row.writtenBy);
    case ComponentColumn::DefinedIn:
        return row.definedIn;
    case ComponentColumn::Entities:
        break;
    }
    return {};
}

} // namespace

const char* componentColumnLabel(ComponentColumn column) {
    switch (column) {
    case ComponentColumn::Name:
        return "Component";
    case ComponentColumn::Category:
        return "Category";
    case ComponentColumn::Fields:
        return "Fields";
    case ComponentColumn::Entities:
        return "Entities";
    case ComponentColumn::ReadBy:
        return "Read by";
    case ComponentColumn::WrittenBy:
        return "Written by";
    case ComponentColumn::DefinedIn:
        return "Defined in";
    }
    return "";
}

std::string joinedNames(const std::vector<std::string>& names) {
    std::string text;
    for (const std::string& name : names) {
        text += (text.empty() ? "" : ", ") + name;
    }
    return text.empty() ? "—" : text;
}

void ComponentsPanelModel::refresh(const engine::World& world, const ProjectComponents& project) {
    const std::vector<ComponentCategory> catalog = componentCatalog(world.types());
    const engine::Schema schema = engine::buildSchema(world);
    const std::vector<std::pair<std::string, std::string>> scripts =
        project.names.empty() ? std::vector<std::pair<std::string, std::string>>{}
                              : scriptTexts(project.scripts);
    all_.clear();
    for (const engine::ComponentTypeInfo& info : world.types().components()) {
        ComponentRow row;
        row.name = info.name;
        row.category = categoryOf(catalog, info.name);
        row.description = info.description;
        for (const engine::FieldInfo& field : info.fields) {
            row.fields.push_back(field.name);
        }
        if (const engine::IComponentPool* pool = world.pool(info.id)) {
            row.entities = pool->size();
        }
        row.readBy = namesOf(schema.readBy, info.name);
        row.writtenBy = namesOf(schema.writtenBy, info.name);
        row.builtIn =
            std::find(project.names.begin(), project.names.end(), info.name) == project.names.end();
        row.definedIn = row.builtIn ? "built in" : definingScript(scripts, info.name);
        all_.push_back(std::move(row));
    }
    sort();
}

void ComponentsPanelModel::clickColumn(ComponentColumn column) {
    descending_ = sortedBy_ == column && !descending_;
    sortedBy_ = column;
    sort();
}

void ComponentsPanelModel::sort() {
    if (!sortedBy_) {
        return;
    }
    // Rows that are equal in the column go by name, so the order never depends on the last one.
    std::sort(all_.begin(), all_.end(), [this](const ComponentRow& a, const ComponentRow& b) {
        const ComponentRow& first = descending_ ? b : a;
        const ComponentRow& second = descending_ ? a : b;
        if (*sortedBy_ == ComponentColumn::Entities) {
            if (first.entities != second.entities) {
                return first.entities < second.entities;
            }
        } else {
            const std::string left = textIn(first, *sortedBy_);
            const std::string right = textIn(second, *sortedBy_);
            if (left != right) {
                return left < right;
            }
        }
        return a.name < b.name;
    });
}

std::vector<const ComponentRow*> ComponentsPanelModel::rows() const {
    std::vector<const ComponentRow*> shown;
    for (const ComponentRow& row : all_) {
        if ((filter_ == ComponentFilter::BuiltIn && !row.builtIn) ||
            (filter_ == ComponentFilter::Project && row.builtIn)) {
            continue;
        }
        if (search_.empty() || contains(row.name, search_) || contains(row.description, search_) ||
            std::any_of(row.fields.begin(), row.fields.end(),
                        [this](const std::string& field) { return contains(field, search_); })) {
            shown.push_back(&row);
        }
    }
    return shown;
}

} // namespace editor
