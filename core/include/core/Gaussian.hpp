#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

namespace core
{
    struct Gaussian
    {
        glm::vec3 position;
        float pad0_;
        glm::vec3 scale;
        float pad1_;
        glm::quat rotation;
        uint32_t sh_dc;  // packed color
        float opacity;
        float pad2_;
        float pad3_;
    };
}