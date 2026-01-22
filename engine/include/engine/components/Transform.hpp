#pragma once

#include "core/Matrix4.hpp"
#include "core/Trs.hpp"

namespace engine
{

struct Transform
{
    core::Matrix4 matrix;

    Transform() = default;

    explicit Transform(const core::Matrix4& matrix_)
        : matrix(matrix_)
    {
    }

    explicit Transform(const core::Trs& trs)
        : matrix(trs.toMatrix())
    {
    }

    [[nodiscard]] glm::vec3 position() const
    {
        return glm::vec3(matrix.data[3]);
    }

    [[nodiscard]] glm::quat rotation() const
    {
        return glm::quat_cast(glm::mat3(matrix.data));
    }

    [[nodiscard]] glm::vec3 forward() const
    {
        return -glm::normalize(glm::vec3(matrix.data[2]));
    }

    [[nodiscard]] glm::vec3 right() const
    {
        return glm::normalize(glm::vec3(matrix.data[0]));
    }

    [[nodiscard]] glm::vec3 up() const
    {
        return glm::normalize(glm::vec3(matrix.data[1]));
    }
};

using LocalTransform = Transform;

using WorldTransform = Transform;

} // namespace engine