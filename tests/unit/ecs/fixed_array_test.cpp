// Inline lists for unmanaged components (srs.fr.22.42; DEC-47.2, DEC-308.1).
#include <type_traits>
#include <vector>

#include <gtest/gtest.h>

#include "engine/ecs/asset_id.hpp"
#include "engine/ecs/field.hpp"
#include "engine/ecs/fixed_array.hpp"
#include "engine/ecs/gameplay_components.hpp"
#include "engine/ecs/type_registry.hpp"

namespace {

using engine::AssetId;
using engine::FieldInfo;
using engine::FieldValue;
using engine::InventoryComponent;
using Items = std::vector<AssetId>;

const engine::TypeRegistry& types() {
    static const engine::TypeRegistry registry = [] {
        engine::TypeRegistry r;
        engine::registerGameplayComponents(r);
        r.finalize();
        return r;
    }();
    return registry;
}

Items itemsOf(const InventoryComponent& inventory) {
    const auto held = inventory.items.view();
    return {held.begin(), held.end()};
}

} // namespace

TEST(FixedArray, Add_KeepsTheOrder_AndRefusesMoreThanTheCapacity) {
    engine::FixedArray<AssetId, 2> items;
    EXPECT_TRUE(items.empty());

    EXPECT_TRUE(items.add(AssetId{7}));
    EXPECT_TRUE(items.add(AssetId{3}));
    EXPECT_FALSE(items.add(AssetId{5}));

    ASSERT_EQ(items.size(), 2U);
    EXPECT_EQ(items.view()[0], AssetId{7});
    EXPECT_EQ(items.view()[1], AssetId{3});
}

// D-14: a component with a list is still unmanaged.
TEST(Inventory, IsUnmanaged_AndStartsEmpty) {
    EXPECT_TRUE(std::is_trivially_copyable_v<InventoryComponent>);
    EXPECT_TRUE(InventoryComponent{}.items.empty());
}

TEST(Inventory, ItemsField_IsAListOfItemAssets) {
    const FieldInfo& items = types().find<InventoryComponent>()->fields.at(0);

    EXPECT_EQ(items.name, "items");
    EXPECT_EQ(items.type, engine::FieldType::FixedArray);
    EXPECT_STREQ(engine::fieldTypeName(items.type), "fixedArray");
    EXPECT_EQ(items.count, 8U);
    EXPECT_EQ(items.assetKind, engine::AssetKind::Item);
    EXPECT_EQ(items.defaultValue, FieldValue{Items{}});
}

TEST(Inventory, ItemsField_RoundTrips_AndLeavesNoOldItemsBehind) {
    const FieldInfo& field = types().find<InventoryComponent>()->fields.at(0);
    InventoryComponent inventory;

    EXPECT_FALSE(engine::writeField(field, &inventory,
                                    FieldValue{Items{AssetId{1}, AssetId{2}, AssetId{3}}}));
    EXPECT_FALSE(engine::writeField(field, &inventory, FieldValue{Items{AssetId{9}}}));

    EXPECT_EQ(itemsOf(inventory), Items{AssetId{9}});
    EXPECT_EQ(engine::readField(field, &inventory), FieldValue{Items{AssetId{9}}});
    InventoryComponent fresh;
    ASSERT_TRUE(fresh.items.add(AssetId{9}));
    EXPECT_EQ(inventory.items, fresh.items);
}

TEST(Inventory, ItemsField_RefusesTooManyItemsAndOtherValues) {
    const FieldInfo& field = types().find<InventoryComponent>()->fields.at(0);
    InventoryComponent inventory;
    ASSERT_TRUE(inventory.items.add(AssetId{4}));

    EXPECT_TRUE(engine::writeField(field, &inventory, FieldValue{Items(9, AssetId{1})}));
    EXPECT_TRUE(engine::writeField(field, &inventory, FieldValue{AssetId{1}}));

    EXPECT_EQ(itemsOf(inventory), Items{AssetId{4}});
}
