#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>

#include "engine/ecs/asset_id.hpp"
#include "engine/rendering/rendering_settings.hpp"

namespace engine::rendering {

// Where a sprite asset's image file is (DEC-58.1). The host fills it; the asset database of EP-23
// replaces the map below later. A renderer draws a placeholder for an asset it cannot find.
class ISpriteAssets {
public:
    virtual ~ISpriteAssets() = default;
    // The image file of `sprite`, or nothing when the asset is unknown.
    [[nodiscard]] virtual std::optional<std::string> imagePathOf(AssetId sprite) const = 0;
    // The image's own filter (srs.fr.23.37); Project default unless the asset says otherwise.
    [[nodiscard]] virtual AssetTextureFilter filterOf(AssetId /*sprite*/) const {
        return AssetTextureFilter::ProjectDefault;
    }
};

// Sprite assets registered by name: the asset ID is the hash of the name (DEC-042 item 7).
class MapSpriteAssets final : public ISpriteAssets {
public:
    // Registers (or replaces) the image file of the sprite called `name`, with its own filter,
    // and returns its asset ID.
    AssetId add(std::string_view name, std::string imagePath,
                AssetTextureFilter filter = AssetTextureFilter::ProjectDefault);

    [[nodiscard]] std::optional<std::string> imagePathOf(AssetId sprite) const override;
    [[nodiscard]] AssetTextureFilter filterOf(AssetId sprite) const override;

private:
    struct Image {
        std::string path;
        AssetTextureFilter filter = AssetTextureFilter::ProjectDefault;
    };
    std::unordered_map<AssetId, Image> images_;
};

} // namespace engine::rendering
