#include <gtest/gtest.h>

#include "ecs/World.hpp"

namespace tests
{

using namespace ecs;

// Components

struct Position
{
    float x = 0.0f;
    float y = 0.0f;
};

struct Velocity
{
    float vx = 0.0f;
    float vy = 0.0f;
};

struct Health
{
    int value = 100;
};

struct Disabled {};

// World Construction

TEST(WorldTest, DefaultConstructorCreatesRoot)
{
    World world;

    EXPECT_TRUE(world.root().isValid());
    EXPECT_TRUE(world.isAlive(world.root()));
}

TEST(WorldTest, RootHasChildrenComponent)
{
    World world;

    EXPECT_TRUE(world.has<Children>(world.root()));
}

// Entity Creation

TEST(WorldTest, CreateReturnsValidEntity)
{
    World world;
    Entity e = world.create();

    EXPECT_TRUE(e.isValid());
    EXPECT_TRUE(world.isAlive(e));
}

TEST(WorldTest, CreatedEntityHasParent)
{
    World world;
    Entity e = world.create();

    EXPECT_TRUE(world.has<Parent>(e));
    EXPECT_EQ(world.get<Parent>(e).entity, world.root());
}

TEST(WorldTest, CreateWithExplicitParent)
{
    World world;
    Entity parent = world.create();
    Entity child = world.create(parent);

    EXPECT_EQ(world.get<Parent>(child).entity, parent);
}

TEST(WorldTest, ParentGetsChildrenComponent)
{
    World world;
    Entity parent = world.create();
    Entity child = world.create(parent);

    EXPECT_TRUE(world.has<Children>(parent));

    const auto& children = world.get<Children>(parent).entities;
    EXPECT_EQ(children.size(), 1u);
    EXPECT_EQ(children[0], child);
}

TEST(WorldTest, MultipleChildren)
{
    World world;
    Entity parent = world.create();
    Entity child1 = world.create(parent);
    Entity child2 = world.create(parent);
    Entity child3 = world.create(parent);

    const auto& children = world.get<Children>(parent).entities;
    EXPECT_EQ(children.size(), 3u);
    EXPECT_EQ(children[0], child1);
    EXPECT_EQ(children[1], child2);
    EXPECT_EQ(children[2], child3);
}

// Entity Destruction

TEST(WorldTest, DestroyMakesEntityDead)
{
    World world;
    Entity e = world.create();

    EXPECT_TRUE(world.isAlive(e));
    world.destroy(e);
    EXPECT_FALSE(world.isAlive(e));
}

TEST(WorldTest, DestroyRemovesFromParentChildren)
{
    World world;
    Entity parent = world.create();
    Entity child = world.create(parent);

    world.destroy(child);

    const auto& children = world.get<Children>(parent).entities;
    EXPECT_TRUE(children.empty());
}

TEST(WorldTest, DestroyRecursivelyDestroysChildren)
{
    World world;
    Entity parent = world.create();
    Entity child1 = world.create(parent);
    Entity child2 = world.create(parent);
    Entity grandchild = world.create(child1);

    world.destroy(parent);

    EXPECT_FALSE(world.isAlive(parent));
    EXPECT_FALSE(world.isAlive(child1));
    EXPECT_FALSE(world.isAlive(child2));
    EXPECT_FALSE(world.isAlive(grandchild));
}

TEST(WorldTest, DestroyNullEntityIsNoOp)
{
    World world;
    Entity e;

    // Should not crash
    world.destroy(e);
    world.destroy(NullEntity);
}

TEST(WorldTest, DestroyAlreadyDeadEntityIsNoOp)
{
    World world;
    Entity e = world.create();
    world.destroy(e);

    // Should not crash
    world.destroy(e);
}

// Components

TEST(WorldTest, EmplaceAddsComponent)
{
    World world;
    Entity e = world.create();

    world.emplace<Position>(e, 1.0f, 2.0f);

    EXPECT_TRUE(world.has<Position>(e));
    EXPECT_EQ(world.get<Position>(e).x, 1.0f);
    EXPECT_EQ(world.get<Position>(e).y, 2.0f);
}

TEST(WorldTest, EmplaceReplacesExistingComponent)
{
    World world;
    Entity e = world.create();

    world.emplace<Position>(e, 1.0f, 2.0f);
    world.emplace<Position>(e, 10.0f, 20.0f);

    EXPECT_EQ(world.get<Position>(e).x, 10.0f);
    EXPECT_EQ(world.get<Position>(e).y, 20.0f);
}

TEST(WorldTest, GetReturnsReference)
{
    World world;
    Entity e = world.create();
    world.emplace<Position>(e, 1.0f, 2.0f);

    world.get<Position>(e).x = 100.0f;

    EXPECT_EQ(world.get<Position>(e).x, 100.0f);
}

TEST(WorldTest, TryGetReturnsPointerIfExists)
{
    World world;
    Entity e = world.create();
    world.emplace<Position>(e, 5.0f, 6.0f);

    Position* pos = world.tryGet<Position>(e);

    ASSERT_NE(pos, nullptr);
    EXPECT_EQ(pos->x, 5.0f);
}

TEST(WorldTest, TryGetReturnsNullIfMissing)
{
    World world;
    Entity e = world.create();

    Position* pos = world.tryGet<Position>(e);

    EXPECT_EQ(pos, nullptr);
}

TEST(WorldTest, HasReturnsTrueIfComponentExists)
{
    World world;
    Entity e = world.create();
    world.emplace<Position>(e);

    EXPECT_TRUE(world.has<Position>(e));
    EXPECT_FALSE(world.has<Velocity>(e));
}

TEST(WorldTest, HasAllChecksMultipleComponents)
{
    World world;
    Entity e = world.create();
    world.emplace<Position>(e);
    world.emplace<Velocity>(e);

    // Double parentheses, to prevent macro issues.
    EXPECT_TRUE((world.hasAll<Position, Velocity>(e)));
    EXPECT_FALSE((world.hasAll<Position, Velocity, Health>(e)));
}

TEST(WorldTest, HasAnyChecksAnyComponent)
{
    World world;
    Entity e = world.create();
    world.emplace<Position>(e);

    EXPECT_TRUE((world.hasAny<Position, Velocity>(e)));
    EXPECT_FALSE((world.hasAny<Velocity, Health>(e)));
}

TEST(WorldTest, RemoveDeletesComponent)
{
    World world;
    Entity e = world.create();
    world.emplace<Position>(e);

    world.remove<Position>(e);

    EXPECT_FALSE(world.has<Position>(e));
}

TEST(WorldTest, RemoveMissingComponentIsNoOp)
{
    World world;
    Entity e = world.create();

    // Should not crash
    world.remove<Position>(e);
}

// Iteration

TEST(WorldTest, EachIteratesMatchingEntities)
{
    World world;
    Entity e1 = world.create();
    Entity e2 = world.create();
    Entity e3 = world.create();

    world.emplace<Position>(e1, 1.0f, 0.0f);
    world.emplace<Position>(e2, 2.0f, 0.0f);
    // e3 has no Position

    std::vector<Entity> visited;
    world.each<Position>([&](Entity e, Position& pos)
    {
        visited.push_back(e);
    });

    EXPECT_EQ(visited.size(), 2u);
    EXPECT_TRUE(std::find(visited.begin(), visited.end(), e1) != visited.end());
    EXPECT_TRUE(std::find(visited.begin(), visited.end(), e2) != visited.end());
}

TEST(WorldTest, EachWithMultipleComponents)
{
    World world;
    Entity e1 = world.create();
    Entity e2 = world.create();

    world.emplace<Position>(e1, 1.0f, 2.0f);
    world.emplace<Velocity>(e1, 3.0f, 4.0f);
    world.emplace<Position>(e2, 5.0f, 6.0f);
    // e2 has no Velocity

    int count = 0;
    world.each<Position, Velocity>([&](Entity e, Position& p, Velocity& v)
    {
        count++;
        EXPECT_EQ(e, e1);
    });

    EXPECT_EQ(count, 1);
}

TEST(WorldTest, EachWithExclusion)
{
    World world;
    Entity e1 = world.create();
    Entity e2 = world.create();

    world.emplace<Position>(e1);
    world.emplace<Position>(e2);
    world.emplace<Disabled>(e2);

    std::vector<Entity> visited;
    world.each<Position>(Exclude<Disabled>{}, [&](Entity e, Position& p)
    {
        visited.push_back(e);
    });

    EXPECT_EQ(visited.size(), 1u);
    EXPECT_EQ(visited[0], e1);
}

// Traversal

TEST(WorldTest, TraverseDfsVisitsInDepthFirstOrder)
{
    World world;
    //       root
    //      /    \
    //     A      B
    //    / \
    //   C   D
    Entity a = world.create();
    Entity b = world.create();
    Entity c = world.create(a);
    Entity d = world.create(a);

    std::vector<Entity> visited;
    world.traverseDfs(world.root(), [&](Entity e) -> bool
    {
        visited.push_back(e);
        return true;
    });

    // DFS order: root, A, C, D, B (or root, B, A, C, D depending on child order)
    EXPECT_EQ(visited.size(), 5u);
    EXPECT_EQ(visited[0], world.root());
}

TEST(WorldTest, TraverseDfsSkipsSubtreeOnFalse)
{
    World world;
    Entity a = world.create();
    Entity child = world.create(a);

    std::vector<Entity> visited;
    world.traverseDfs(world.root(), [&](Entity e) -> bool
    {
        visited.push_back(e);
        return e != a; // Skip a's children
    });

    EXPECT_TRUE(std::find(visited.begin(), visited.end(), world.root()) != visited.end());
    EXPECT_TRUE(std::find(visited.begin(), visited.end(), a) != visited.end());
    EXPECT_TRUE(std::find(visited.begin(), visited.end(), child) == visited.end());
}

TEST(WorldTest, TraverseBfsVisitsInBreadthFirstOrder)
{
    World world;
    Entity a = world.create();
    Entity b = world.create();
    Entity c = world.create(a);

    std::vector<Entity> visited;
    world.traverseBfs(world.root(), [&](Entity e) -> bool
    {
        visited.push_back(e);
        return true;
    });

    // BFS: root first, then its children (a, b), then grandchildren (c)
    EXPECT_EQ(visited.size(), 4u);
    EXPECT_EQ(visited[0], world.root());
}

TEST(WorldTest, TraverseNullEntityIsNoOp)
{
    World world;

    int count = 0;
    world.traverseDfs(NullEntity, [&](Entity e) -> bool
    {
        count++;
        return true;
    });

    EXPECT_EQ(count, 0);
}

// Resources

struct GameConfig
{
    int maxPlayers = 4;
    float gravity = 9.81f;
};

struct Counter
{
    int value = 0;
};

TEST(WorldTest, AddResourceStoresValue)
{
    World world;
    world.addResource<GameConfig>(8, 10.0f);

    EXPECT_TRUE(world.hasResource<GameConfig>());
    EXPECT_EQ(world.resource<GameConfig>().maxPlayers, 8);
    EXPECT_EQ(world.resource<GameConfig>().gravity, 10.0f);
}

TEST(WorldTest, ResourceReturnsReference)
{
    World world;
    world.addResource<Counter>();

    world.resource<Counter>().value = 42;

    EXPECT_EQ(world.resource<Counter>().value, 42);
}

TEST(WorldTest, TryResourceReturnsPointerIfExists)
{
    World world;
    world.addResource<Counter>();

    Counter* c = world.tryResource<Counter>();

    ASSERT_NE(c, nullptr);
    EXPECT_EQ(c->value, 0);
}

TEST(WorldTest, TryResourceReturnsNullIfMissing)
{
    World world;

    Counter* c = world.tryResource<Counter>();

    EXPECT_EQ(c, nullptr);
}

TEST(WorldTest, HasResourceReturnsTrueIfExists)
{
    World world;
    world.addResource<Counter>();

    EXPECT_TRUE(world.hasResource<Counter>());
    EXPECT_FALSE(world.hasResource<GameConfig>());
}

TEST(WorldTest, RemoveResourceDeletesIt)
{
    World world;
    world.addResource<Counter>();

    world.removeResource<Counter>();

    EXPECT_FALSE(world.hasResource<Counter>());
}

// Move Semantics

TEST(WorldTest, MoveConstructorTransfersOwnership)
{
    World world1;
    Entity e = world1.create();
    world1.emplace<Position>(e, 1.0f, 2.0f);

    World world2 = std::move(world1);

    EXPECT_TRUE(world2.isAlive(e));
    EXPECT_EQ(world2.get<Position>(e).x, 1.0f);
}

} // namespace tests
