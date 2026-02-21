#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

namespace math
{

struct Trs
{
	glm::vec3 translation{ 0.0f };
	glm::quat rotation{ 1.0f, 0.0f, 0.0f, 0.0f };
	glm::vec3 scale{ 1.0f };

    [[nodiscard]] glm::mat4 toMatrix() const
    {
        glm::mat4 t = glm::translate(glm::mat4(1.0f), translation);
        glm::mat4 r = glm::mat4_cast(rotation);
        glm::mat4 s = glm::scale(glm::mat4(1.0f), scale);

        return t * r * s; // TRS order
    }

    [[nodiscard]] glm::vec3 forward() const
    {
        return rotation * glm::vec3(0.0f, 0.0f, -1.0f);
    }

    [[nodiscard]] glm::vec3 right() const
    {
        return rotation * glm::vec3(1.0f, 0.0f, 0.0f);
    }

    [[nodiscard]] glm::vec3 up() const
    {
        return rotation * glm::vec3(0.0f, 1.0f, 0.0f);
    }
};

} // namespace math