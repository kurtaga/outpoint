#include "core/AABB.hpp"

#include <array>

#include <glm/glm.hpp>

namespace core
{
    AABB::AABB()
    {
        invalidate();
    }

    AABB::AABB(const glm::vec3& min, const glm::vec3& max)
        : min(min), max(max)
    {
    }

    void AABB::invalidate()
    {
        min = glm::vec3(std::numeric_limits<float>::max());
        // lowest() is most negative, while min() is smallest positive
        max = glm::vec3(std::numeric_limits<float>::lowest());
    }

    void AABB::transform(const glm::mat4& matrix)
    {
        // Start with extreme bounds
        glm::vec3 newMin(std::numeric_limits<float>::max());
        glm::vec3 newMax(std::numeric_limits<float>::lowest());

        // Transform and expand bounds
        for (const auto& corner : corners())
        {
            glm::vec4 world = matrix * glm::vec4(corner, 1.0f);

            newMin = glm::min(newMin, glm::vec3(world));
            newMax = glm::max(newMax, glm::vec3(world));
        }

        min = newMin;
        max = newMax;
    }

    void AABB::include(const glm::vec3& point)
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
    
    std::array<glm::vec3, 8> AABB::corners() const
    {
        return 
        {
            glm::vec3(min.x, min.y, min.z),
            glm::vec3(min.x, min.y, max.z),
            glm::vec3(min.x, max.y, min.z),
            glm::vec3(min.x, max.y, max.z),
            glm::vec3(max.x, min.y, min.z),
            glm::vec3(max.x, min.y, max.z),
            glm::vec3(max.x, max.y, min.z),
            glm::vec3(max.x, max.y, max.z)
        };
    }

    glm::vec3 AABB::size() const
    {
        return max - min;
    }

    void AABB::print() const
    {
        std::cout << "AABB Min: (" << min.x << ", " << min.y << ", " << min.z << ")\n";
        std::cout << "AABB Max: (" << max.x << ", " << max.y << ", " << max.z << ")\n";
    }
}