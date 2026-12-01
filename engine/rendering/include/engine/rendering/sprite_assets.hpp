#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>

#include "engine/ecs/asset_id.hpp"

namespace engine::rendering {

// Where a sprite asset's image file is (DEC-58.1). The host fills it; the asset database of EP-23
// replaces the map below later. A renderer draws a placeholder for an asset it cannot find.
class ISpriteAssets {
public:
    virtual ~ISpriteAssets() = default;
    // The image file of `sprite`, or nothing when the asset is unknown.
    [[nodiscard]] virtual std::optional<std::string> imagePathOf(AssetId sprite) const = 0;
};

// Sprite assets registered by name: the asset ID is the hash of the name (DEC-042 item 7).
class MapSpriteAssets final : public ISpriteAssets {
public:
    // Registers (or replaces) the image file of the sprite called `name` and returns its asset ID.
    AssetId add(std::string_view name, std::string imagePath);

    [[nodiscard]] std::optional<std::string> imagePathOf(AssetId sprite) const override;

private:
    std::unordered_map<AssetId, std::string> paths_;
};

} // namespace engine::rendering
