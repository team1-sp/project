#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

#include "engine/physics/physics_types.hpp"

namespace engine::physics {

inline constexpr std::size_t layerCount = 32; // srs.fr.2.55

// The layer collision matrix (srs.fr.2.56): bit b of entry a says whether entities on layers a
// and b collide. setLayersCollide() keeps it symmetric.
using LayerCollisions = std::array<LayerMask, layerCount>;

// The matrix of a new project: every pair collides (srs.fr.27.43).
[[nodiscard]] constexpr LayerCollisions everyLayerCollides() {
    LayerCollisions all{};
    all.fill(allLayers);
    return all;
}

[[nodiscard]] constexpr bool layersCollide(const LayerCollisions& matrix, std::size_t a,
                                           std::size_t b) {
    return (matrix.at(a) >> b & 1u) != 0 && (matrix.at(b) >> a & 1u) != 0;
}

constexpr void setLayersCollide(LayerCollisions& matrix, std::size_t a, std::size_t b,
                                bool collide) {
    const auto set = [&matrix, collide](std::size_t row, std::size_t column) {
        const LayerMask bit = LayerMask{1} << column;
        matrix.at(row) = collide ? matrix.at(row) | bit : matrix.at(row) & ~bit;
    };
    set(a, b);
    set(b, a);
}

} // namespace engine::physics
