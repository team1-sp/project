#include "engine/rendering/sprite_assets.hpp"

#include <utility>

namespace engine::rendering {

AssetId MapSpriteAssets::add(std::string_view name, std::string imagePath) {
    const AssetId id = assetIdFromName(name);
    paths_[id] = std::move(imagePath);
    return id;
}

std::optional<std::string> MapSpriteAssets::imagePathOf(AssetId sprite) const {
    const auto it = paths_.find(sprite);
    if (it == paths_.end()) {
        return std::nullopt;
    }
    return it->second;
}

} // namespace engine::rendering
