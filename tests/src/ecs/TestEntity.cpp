#include <gtest/gtest.h>

#include "ecs/Entity.hpp"

namespace tests
{

using namespace ecs;

// Construction

TEST(EntityTest, DefaultConstructedIsNull)
{
    Entity e;
    EXPECT_FALSE(e.isValid());
    EXPECT_FALSE(e);
}

TEST(EntityTest, NullEntitySentinelIsInvalid)
{
    EXPECT_FALSE(NullEntity.isValid());
    EXPECT_FALSE(NullEntity);
}

TEST(EntityTest, ExplicitConstructionFromEnttEntity)
{
    // Simulate a valid entt::entity (non-null value)
    entt::entity raw = static_cast<entt::entity>(42);
    Entity e{ raw };

    EXPECT_TRUE(e.isValid());
    EXPECT_TRUE(e);
    EXPECT_EQ(e.handle(), raw);
}

// Accessors

TEST(EntityTest, HandleReturnsUnderlyingEntity)
{
    entt::entity raw = static_cast<entt::entity>(123);
    Entity e{ raw };

    EXPECT_EQ(e.handle(), raw);
}

TEST(EntityTest, IdReturnsIntegralValue)
{
    entt::entity raw = static_cast<entt::entity>(999);
    Entity e{ raw };

    EXPECT_EQ(e.id(), 999u);
}

// Comparisons

TEST(EntityTest, EqualityComparison)
{
    Entity a{ static_cast<entt::entity>(10) };
    Entity b{ static_cast<entt::entity>(10) };
    Entity c{ static_cast<entt::entity>(20) };

    EXPECT_EQ(a, b);
    EXPECT_NE(a, c);
}

TEST(EntityTest, NullEntitiesAreEqual)
{
    Entity a;
    Entity b;

    EXPECT_EQ(a, b);
    EXPECT_EQ(a, NullEntity);
}

TEST(EntityTest, OrderingComparison)
{
    Entity a{ static_cast<entt::entity>(5) };
    Entity b{ static_cast<entt::entity>(10) };

    EXPECT_LT(a, b);
    EXPECT_LE(a, b);
    EXPECT_GT(b, a);
    EXPECT_GE(b, a);
}

// Constexpr

TEST(EntityTest, ConstexprConstruction)
{
    constexpr Entity e;
    static_assert(!e.isValid());
    EXPECT_FALSE(e);
}

TEST(EntityTest, ConstexprNullEntity)
{
    static_assert(!NullEntity.isValid());
    EXPECT_FALSE(NullEntity);
}

} // namespace tests
