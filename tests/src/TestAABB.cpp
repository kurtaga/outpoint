#include <gtest/gtest.h>

#include "core/AABB.hpp"

#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/transform.hpp>

namespace tests
{
    using namespace core;

    TEST(AABBTests, DefaultConstructor)
    {
        AABB box;
        EXPECT_EQ(box.min, glm::vec3(std::numeric_limits<float>::max()));
        EXPECT_EQ(box.max, glm::vec3(-std::numeric_limits<float>::max()));
    }

    TEST(AABBTests, IncludePoint)
    {
        AABB box;
        box.include(glm::vec3(1.0f, 2.0f, 3.0f));

        EXPECT_TRUE(box.contains(glm::vec3(1.0f, 2.0f, 3.0f)));
        EXPECT_EQ(box.min, glm::vec3(1.0f, 2.0f, 3.0f));
        EXPECT_EQ(box.max, glm::vec3(1.0f, 2.0f, 3.0f));
    }

    TEST(AABBTests, IncludeMultiplePoints)
    {
        AABB box;
        box.include(glm::vec3(1.0f, 2.0f, 3.0f));
        box.include(glm::vec3(-2.0f, 5.0f, 0.0f));

        EXPECT_EQ(box.min, glm::vec3(-2.0f, 2.0f, 0.0f));
        EXPECT_EQ(box.max, glm::vec3(1.0f, 5.0f, 3.0f));
    }

    TEST(AABBTests, CenterCalculation)
    {
        AABB box(glm::vec3(-1.0f, -1.0f, -1.0f), glm::vec3(1.0f, 1.0f, 1.0f));
        EXPECT_EQ(box.center(), glm::vec3(0.0f));
    }

    TEST(AABBTests, Transform)
    {
        AABB box(glm::vec3(0.0f), glm::vec3(1.0f));
        glm::mat4 transform = glm::translate(glm::vec3(5.0f, 0.0f, 0.0f));
        box.transform(transform);

        EXPECT_TRUE(box.contains(glm::vec3(5.5f, 0.5f, 0.5f)));
    }
}