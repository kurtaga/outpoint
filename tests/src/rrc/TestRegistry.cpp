#include <gtest/gtest.h>

#include "rrc/Registry.hpp"

using namespace rrc;

// ----------------- Representations -----------------
struct Position { float x, y; };
struct Velocity { float vx, vy; };

// ----------------- Normal resource ------------------
struct MyRes : Resource<Position, Velocity>
{
    const char* name() const override { return "MyRes"; }
};

// ----------------- Cached resource ------------------
struct CacheRes : Resource<Position>
{
    const char* name() const override { return "CacheRes"; }

    int v = 0;               // cache key source
    size_t hash() const { return static_cast<size_t>(v); }
};

template<>
struct ResourcePolicy<CacheRes>
{
    using cache = Yes;
};

// ------------------ Converters ----------------------
inline Velocity convert_create(const Position& p)
{
    return Velocity{ p.x * 2.f, p.y * 2.f };
}

inline void convert_update(const Position& p, Velocity& out)
{
    out.vx = p.x * 2.f;
    out.vy = p.y * 2.f;
}

namespace tests
{
    TEST(RegistryTest, CreateAndGet)
    {
        Registry r;
        auto h = r.create<MyRes, Velocity>(0.f, 0.f);

        EXPECT_TRUE(h.valid());
    }

    TEST(RegistryTest, FirstTimeConvertCreatesRepresentation)
    {
        Registry r;

        // Create resource with ONLY Position
        auto h = r.create<MyRes, Position>(3.f, 4.f);

        EXPECT_TRUE(r.has<Position>(h));
        EXPECT_FALSE(r.has<Velocity>(h));

        // Perform first-time conversion (should call: Velocity convert(const Position&))
        r.convert<Position, Velocity>(h);

        // Now Velocity should exist
        EXPECT_TRUE(r.has<Velocity>(h));

        auto& vel = r.get<Velocity>(h);
        EXPECT_FLOAT_EQ(vel.vx, 6.f);  // 3 * 2
        EXPECT_FLOAT_EQ(vel.vy, 8.f);  // 4 * 2
    }
}