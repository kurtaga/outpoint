#pragma once

#include <stdexcept>

#include <glm/glm.hpp>

namespace core
{
    class Plane
    {
    public:

        Plane() = default;

        // Construct from equation ax + by + cz + d = 0
        Plane(const glm::vec3& normal, float d)
        {
            float len = glm::length(normal);
            if (len > 0.0f)
            {
                normal_ = normal / len;
                d_ = d / len;
            }
            else
            {
                throw std::runtime_error("Plane constructed with zero-length normal");
            }
        }

        // Construct from a normal and a point on the plane
        Plane(const glm::vec3& normal, const glm::vec3& point)
        {
            normal_ = glm::normalize(normal);
            d_ = -glm::dot(normal_, point);
        }

        float signedDistanceToPoint(const glm::vec3& point) const
        {
            return glm::dot(normal_, point) + d_;
        }

        // Getters
        const glm::vec3& normal() const { return normal_; }
        float d() const { return d_; }

    private:
        glm::vec3 normal_;
        float d_;
    };
}