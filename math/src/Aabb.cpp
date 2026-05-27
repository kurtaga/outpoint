#include "math/Aabb.hpp"

#include <array>

#include <glm/glm.hpp>

namespace math
{

Aabb::Aabb()
{
    invalidate();
}

Aabb::Aabb(const glm::vec3& min, const glm::vec3& max)
    : min(min), max(max)
{
}

void Aabb::invalidate()
{
    min = glm::vec3(std::numeric_limits<float>::max());
    // lowest() is most negative, while min() is smallest positive
    max = glm::vec3(std::numeric_limits<float>::lowest());
}

void Aabb::transform(const glm::mat4& matrix)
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

void Aabb::includePoint(const glm::vec3& point)
{
    min = glm::min(min, point);
    max = glm::max(max, point);
}

bool Aabb::containsPoint(const glm::vec3& point) const
{
    return
        (point.x >= min.x && point.x <= max.x) &&
        (point.y >= min.y && point.y <= max.y) &&
        (point.z >= min.z && point.z <= max.z);
}

glm::vec3 Aabb::center() const
{
    return (min + max) * 0.5f;
}
    
std::array<glm::vec3, 8> Aabb::corners() const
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

glm::vec3 Aabb::size() const
{
    return max - min;
}

void Aabb::print() const
{
    std::cout << "Aabb min: (" << min.x << ", " << min.y << ", " << min.z << ")\n";
    std::cout << "Aabb max: (" << max.x << ", " << max.y << ", " << max.z << ")\n";
}

} // namespace math