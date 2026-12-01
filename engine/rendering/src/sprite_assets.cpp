#include "engine/rendering/sprite_assets.hpp"

#include <utility>

namespace engine::rendering {

AssetId MapSpriteAssets::add(std::string_view name, std::string imagePath,
                             AssetTextureFilter filter) {
    const AssetId id = assetIdFromName(name);
    images_[id] = Image{std::move(imagePath), filter};
    return id;
}

std::optional<std::string> MapSpriteAssets::imagePathOf(AssetId sprite) const {
    const auto it = images_.find(sprite);
    if (it == images_.end()) {
        return std::nullopt;
    }
    return it->second.path;
}

AssetTextureFilter MapSpriteAssets::filterOf(AssetId sprite) const {
    const auto it = images_.find(sprite);
    return it == images_.end() ? AssetTextureFilter::ProjectDefault : it->second.filter;
}

} // namespace engine::rendering
