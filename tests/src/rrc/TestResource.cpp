#include <gtest/gtest.h>
#include "rrc/Resource.hpp"

namespace tests
{
    using namespace rrc;

    struct Position
    {
        float x = 0;
        float y = 0;
    };

    struct Rotation
    {
        float angle = 0;
    };

    struct MyRes : Resource<Position, Rotation>
    {
        const char* name() const override { return "MyRes"; }
    };

    TEST(ResourceTest, DefaultConstructor)
    {
        MyRes r;

        EXPECT_FALSE(r.has<Position>());
        EXPECT_FALSE(r.has<Rotation>());
    }

    TEST(ResourceTest, AddRepresentation)
    {
        MyRes r;

        auto& pos = r.add<Position>(1.0f, 2.0f);

        EXPECT_TRUE(r.has<Position>());
        EXPECT_EQ(pos.x, 1.0f);
        EXPECT_EQ(pos.y, 2.0f);
    }

    TEST(ResourceTest, AddExistingThrows)
    {
        MyRes r;
        r.add<Position>(1.0f, 2.0f);

        EXPECT_THROW(r.add<Position>(3.0f, 4.0f), std::runtime_error);
    }

    TEST(ResourceTest, GetRepresentation)
    {
        MyRes r;
        r.add<Position>(5.0f, 9.0f);

        auto& pos = r.get<Position>();
        EXPECT_EQ(pos.x, 5.0f);
        EXPECT_EQ(pos.y, 9.0f);
    }

    TEST(ResourceTest, GetMissingThrows)
    {
        MyRes r;
        EXPECT_THROW(r.get<Position>(), std::runtime_error);
    }

    TEST(ResourceTest, RemoveRepresentation)
    {
        MyRes r;
        r.add<Position>(1, 1);
        EXPECT_TRUE(r.has<Position>());

        r.remove<Position>();
        EXPECT_FALSE(r.has<Position>());
    }

    TEST(ResourceTest, RemoveMissingThrows)
    {
        MyRes r;
        EXPECT_THROW(r.remove<Position>(), std::runtime_error);
    }

}
