#pragma once

#include <cstdint>

#include <glm/glm.hpp>

namespace core
{
    struct Point
    {
        glm::vec3 position;
        uint32_t rgba;

        Point() = default;

        Point(float x, float y, float z, uint32_t color)
            : position(x, y, z), rgba(color)
        {
        }
    };
}