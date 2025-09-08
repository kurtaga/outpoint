#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

namespace core
{
    struct Gaussian
    {
        glm::vec3 position;
        glm::vec3 scale;
        glm::quat rotation;
        uint32_t sh_dc;  // packed color
        float opacity;
    };
}