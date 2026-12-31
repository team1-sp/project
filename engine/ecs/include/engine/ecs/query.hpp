#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <utility>

#include "engine/core/run_error.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/tag_id.hpp"

namespace engine {

// Which entities a query visits, besides having its components (srs.fr.2.57).
struct EntityFilter {
    std::optional<TagId> tag;
    std::optional<std::uint8_t> layer;

    [[nodiscard]] bool isEmpty() const { return !tag && !layer; }
    [[nodiscard]] bool matches(const EntityInfoComponent& info) const {
        return (!tag || info.tag == *tag) && (!layer || info.layer == *layer);
    }
};

// A query with filters (design/ecs-api-design.md §7), made by World::query() and
// SystemContext::query(). `Owner` runs it: a SystemContext checks the system's declaration as
// its each() does. Nothing is cached: every each() and count() reads the World as it is.
template <typename Owner, typename... Ts>
class Query {
    static_assert(sizeof...(Ts) > 0, "a query names at least one component type");

public:
    explicit Query(Owner& owner)
        : owner_(owner) {}

    // Only entities with this tag of the project's tag list.
    Query& withTag(TagId tag) {
        filter_.tag = tag;
        return *this;
    }
    // Only entities on this layer, 0 to 31; another number is a run error.
    Query& withLayer(std::uint8_t layer) {
        if (layer > 31) {
            throw RunError("query: " + std::to_string(layer) + " is not a layer (0 to 31)");
        }
        filter_.layer = layer;
        return *this;
    }

    // As World::each().
    template <typename Fn>
    void each(Fn&& fn) {
        owner_.template eachFiltered<Ts...>(filter_, std::forward<Fn>(fn));
    }
    // How many entities each() would visit. It only reads.
    [[nodiscard]] std::size_t count() {
        std::size_t found = 0;
        owner_.template eachFiltered<const Ts...>(filter_, [&found](const Ts&...) { ++found; });
        return found;
    }

private:
    Owner& owner_;
    EntityFilter filter_;
};

} // namespace engine
