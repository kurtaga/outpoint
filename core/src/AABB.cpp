#include "core/AABB.hpp"

#include <limits>
#include <iostream>

#include <glm/glm.hpp>

namespace core
{
    AABB::AABB()
        : min(glm::vec3(std::numeric_limits<float>::max())),
        max(glm::vec3(std::numeric_limits<float>::lowest()))
    {
    }

    AABB::AABB(const glm::vec3& min, const glm::vec3& max)
        : min(min), max(max)
    {
    }

    void AABB::expand(const glm::vec3& point)
    {
        min = glm::min(min, point);
        max = glm::max(max, point);
    }

    bool AABB::contains(const glm::vec3& point) const
    {
        return
            (point.x >= min.x && point.x <= max.x) &&
            (point.y >= min.y && point.y <= max.y) &&
            (point.z >= min.z && point.z <= max.z);
    }

    glm::vec3 AABB::center() const
    {
        return (min + max) * 0.5f;
    }

    // Returns diagonal vector
    glm::vec3 AABB::extent() const
    {
        return max - min;
    }

    void AABB::print() const
    {
        std::cout << "AABB Min: (" << min.x << ", " << min.y << ", " << min.z << ")\n";
        std::cout << "AABB Max: (" << max.x << ", " << max.y << ", " << max.z << ")\n";
    }
}