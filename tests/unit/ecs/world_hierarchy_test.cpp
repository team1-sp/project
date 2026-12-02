// Parents, children and destroying a subtree (US-2.1; srs.fr.2.4, 2.5).
#include <cstdint>
#include <vector>

#include <gtest/gtest.h>

#include "ecs_test_helpers.hpp"
#include "engine/core/entity_id.hpp"
#include "engine/core/run_error.hpp"
#include "engine/ecs/built_in_components.hpp"
#include "engine/ecs/entity.hpp"
#include "engine/ecs/world.hpp"

namespace {

using ecs_test::editorId;
using ecs_test::RecordingObserver;
using engine::Entity;
using engine::EntityId;
using engine::HierarchyComponent;
using engine::RunError;
using engine::World;

const HierarchyComponent& links(const World& world, Entity e) {
    return world.get<HierarchyComponent>(e);
}

// The parent's children, walked through the sibling links.
std::vector<EntityId> childrenOf(const World& world, Entity parent) {
    std::vector<EntityId> children;
    for (EntityId child = links(world, parent).firstChild; child != engine::noEntity;
         child = links(world, *world.find(child)).nextSibling) {
        children.push_back(child);
    }
    return children;
}

} // namespace

// srs.fr.2.5: an entity's optional parent; children keep the order they were added in.
TEST(WorldHierarchy, SetParent_AppendsTheChildAndLinksBothSides) {
    World world{ecs_test::types()};
    const Entity parent = world.createEntity(editorId(1));
    const Entity a = world.createEntity(editorId(2));
    const Entity b = world.createEntity(editorId(3));

    world.setParent(b, parent);
    world.setParent(a, parent);

    EXPECT_EQ(childrenOf(world, parent), (std::vector<EntityId>{editorId(3), editorId(2)}));
    EXPECT_EQ(links(world, parent).childCount, 2u);
    EXPECT_EQ(links(world, a).parent, editorId(1));
    EXPECT_EQ(links(world, a).prevSibling, editorId(3));
    EXPECT_EQ(links(world, b).nextSibling, editorId(2));
}

TEST(WorldHierarchy, SetParentToNull_MakesTheEntityARootAndRelinksItsSiblings) {
    World world{ecs_test::types()};
    const Entity parent = world.createEntity(editorId(1));
    const Entity a = world.createEntity(editorId(2));
    const Entity b = world.createEntity(editorId(3));
    const Entity c = world.createEntity(editorId(4));
    for (const Entity child : {a, b, c}) {
        world.setParent(child, parent);
    }

    world.setParent(b, engine::nullEntity);

    EXPECT_EQ(childrenOf(world, parent), (std::vector<EntityId>{editorId(2), editorId(4)}));
    EXPECT_EQ(links(world, parent).childCount, 2u);
    EXPECT_EQ(links(world, b).parent, engine::noEntity);
    EXPECT_EQ(links(world, b).prevSibling, engine::noEntity);
    EXPECT_EQ(links(world, b).nextSibling, engine::noEntity);
    EXPECT_EQ(links(world, c).prevSibling, editorId(2));
}

TEST(WorldHierarchy, SetParentToAnotherParent_MovesTheChild) {
    World world{ecs_test::types()};
    const Entity first = world.createEntity(editorId(1));
    const Entity second = world.createEntity(editorId(2));
    const Entity child = world.createEntity(editorId(3));
    world.setParent(child, first);

    world.setParent(child, second);

    EXPECT_TRUE(childrenOf(world, first).empty());
    EXPECT_EQ(childrenOf(world, second), (std::vector<EntityId>{editorId(3)}));
}

TEST(WorldHierarchy, SetParentToItselfOrADescendant_IsRefused) {
    World world{ecs_test::types()};
    const Entity root = world.createEntity(editorId(1));
    const Entity child = world.createEntity(editorId(2));
    const Entity grandchild = world.createEntity(editorId(3));
    world.setParent(child, root);
    world.setParent(grandchild, child);

    EXPECT_THROW(world.setParent(root, root), RunError);
    EXPECT_THROW(world.setParent(root, grandchild), RunError);
    EXPECT_EQ(links(world, root).parent, engine::noEntity);
}

// srs.fr.2.4: destroying an entity destroys all of its descendants, and nothing else.
TEST(WorldHierarchy, DestroyEntity_DestroysAllDescendants) {
    World world{ecs_test::types()};
    const Entity root = world.createEntity(editorId(1));
    const Entity child = world.createEntity(editorId(2));
    const Entity grandchild = world.createEntity(editorId(3));
    const Entity other = world.createEntity(editorId(4));
    world.setParent(child, root);
    world.setParent(grandchild, child);

    world.destroyEntity(root);

    EXPECT_FALSE(world.isAlive(root));
    EXPECT_FALSE(world.isAlive(child));
    EXPECT_FALSE(world.isAlive(grandchild));
    EXPECT_TRUE(world.isAlive(other));
    EXPECT_EQ(world.entityCount(), 1u);
}

// Observers hear about every destroyed entity, parents before children, children in order.
TEST(WorldHierarchy, DestroyEntity_TellsObserversDepthFirst) {
    World world{ecs_test::types()};
    RecordingObserver observer;
    world.addObserver(observer);
    const Entity root = world.createEntity(editorId(1));
    const Entity a = world.createEntity(editorId(2));
    const Entity a1 = world.createEntity(editorId(3));
    const Entity b = world.createEntity(editorId(4));
    world.setParent(a, root);
    world.setParent(b, root);
    world.setParent(a1, a);

    world.destroyEntity(root);

    EXPECT_EQ(observer.destroyed,
              (std::vector<EntityId>{editorId(1), editorId(2), editorId(3), editorId(4)}));
}

TEST(WorldHierarchy, DestroyAChild_KeepsTheParentAndTheOtherChildrenLinked) {
    World world{ecs_test::types()};
    const Entity parent = world.createEntity(editorId(1));
    const Entity a = world.createEntity(editorId(2));
    const Entity b = world.createEntity(editorId(3));
    const Entity c = world.createEntity(editorId(4));
    for (const Entity child : {a, b, c}) {
        world.setParent(child, parent);
    }

    world.destroyEntity(b);

    EXPECT_EQ(childrenOf(world, parent), (std::vector<EntityId>{editorId(2), editorId(4)}));
    EXPECT_EQ(links(world, parent).childCount, 2u);
    EXPECT_EQ(links(world, c).prevSibling, editorId(2));
}

namespace {

// The children's links both ways agree: each child's prevSibling is the one walked before it.
void expectConsistentLinks(const World& world, Entity parent) {
    EntityId prev = engine::noEntity;
    std::uint32_t count = 0;
    for (EntityId child = links(world, parent).firstChild; child != engine::noEntity;
         child = links(world, *world.find(child)).nextSibling) {
        EXPECT_EQ(links(world, *world.find(child)).prevSibling, prev);
        EXPECT_EQ(links(world, *world.find(child)).parent, world.idOf(parent));
        prev = child;
        ++count;
    }
    EXPECT_EQ(links(world, parent).childCount, count);
}

} // namespace

// srs.fr.18.18: a child can be placed before a given sibling, also among its own siblings.
TEST(WorldHierarchy, SetParentBefore_PlacesTheChildAmongItsSiblings) {
    World world{ecs_test::types()};
    const Entity parent = world.createEntity(editorId(1));
    const Entity a = world.createEntity(editorId(2));
    const Entity b = world.createEntity(editorId(3));
    const Entity c = world.createEntity(editorId(4));
    const Entity d = world.createEntity(editorId(5));
    for (const Entity child : {a, b, c}) {
        world.setParent(child, parent);
    }

    world.setParent(c, parent, a); // the last child moves to the front
    EXPECT_EQ(childrenOf(world, parent),
              (std::vector<EntityId>{editorId(4), editorId(2), editorId(3)}));
    world.setParent(c, parent, b); // and forward again, before b
    EXPECT_EQ(childrenOf(world, parent),
              (std::vector<EntityId>{editorId(2), editorId(4), editorId(3)}));
    world.setParent(a, parent, engine::nullEntity); // to the end
    EXPECT_EQ(childrenOf(world, parent),
              (std::vector<EntityId>{editorId(4), editorId(3), editorId(2)}));
    world.setParent(d, parent, b); // a root joins in the middle
    EXPECT_EQ(childrenOf(world, parent),
              (std::vector<EntityId>{editorId(4), editorId(5), editorId(3), editorId(2)}));
    expectConsistentLinks(world, parent);
}

TEST(WorldHierarchy, SetParentBefore_InvalidSibling_IsRefusedAndChangesNothing) {
    World world{ecs_test::types()};
    const Entity parent = world.createEntity(editorId(1));
    const Entity a = world.createEntity(editorId(2));
    const Entity b = world.createEntity(editorId(3));
    const Entity other = world.createEntity(editorId(4));
    world.setParent(a, parent);
    world.setParent(b, parent);

    EXPECT_THROW(world.setParent(a, parent, a), RunError);                  // before itself
    EXPECT_THROW(world.setParent(a, parent, other), RunError);              // not a child of parent
    EXPECT_THROW(world.setParent(other, engine::nullEntity, a), RunError);  // a is not a root
    EXPECT_THROW(world.setParent(parent, a, engine::nullEntity), RunError); // a cycle

    EXPECT_EQ(childrenOf(world, parent), (std::vector<EntityId>{editorId(2), editorId(3)}));
    expectConsistentLinks(world, parent);
}

// DEC-89.1: roots keep an order of their own: creation order, a new root last, and moves.
TEST(WorldHierarchy, Roots_KeepTheirOwnOrder) {
    World world{ecs_test::types()};
    const Entity c = world.createEntity(editorId(30));
    const Entity a = world.createEntity(editorId(10));
    const Entity b = world.createEntity(editorId(20));
    const auto ids = [&world] {
        std::vector<EntityId> result;
        for (const Entity root : world.roots()) {
            result.push_back(world.idOf(root));
        }
        return result;
    };
    EXPECT_EQ(ids(), (std::vector<EntityId>{editorId(30), editorId(10), editorId(20)}));

    world.setParent(b, engine::nullEntity, c); // b to the front
    EXPECT_EQ(ids(), (std::vector<EntityId>{editorId(20), editorId(30), editorId(10)}));
    world.setParent(b, engine::nullEntity, engine::nullEntity); // and to the end
    EXPECT_EQ(ids(), (std::vector<EntityId>{editorId(30), editorId(10), editorId(20)}));

    world.setParent(a, c); // a child leaves the roots
    EXPECT_EQ(ids(), (std::vector<EntityId>{editorId(30), editorId(20)}));
    world.setParent(a, engine::nullEntity); // and comes back last
    EXPECT_EQ(ids(), (std::vector<EntityId>{editorId(30), editorId(20), editorId(10)}));
    world.setParent(c, b);                     // a root becomes a child...
    world.setParent(c, engine::nullEntity, b); // ...and a root again, before b
    EXPECT_EQ(ids(), (std::vector<EntityId>{editorId(30), editorId(20), editorId(10)}));
    EXPECT_LT(world.rootOrder(c), world.rootOrder(b));

    world.setParent(a, engine::nullEntity); // already a root: it keeps its place
    EXPECT_EQ(ids().back(), editorId(10));
    EXPECT_THROW(world.setParent(a, engine::nullEntity, a), RunError);
}
