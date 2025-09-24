#pragma once

#include <entt/entt.hpp>

#include "scene/Scene.hpp"
#include "core/Components.hpp"
#include "rc/Transform.hpp"

namespace scene
{
    inline void transformSystem(Scene& scene)
    {
        // Convert all Trs initialized transforms to their matrix representation
        auto view1 = scene.ecs().view<core::Transform>();
        for (auto entity : view1)
        {
            auto& transform = view1.get<core::Transform>(entity);
            scene.rrc().convert<rrc::Transform::Trs, rrc::Transform::Matrix>(transform.local);

            scene.rrc().get<rrc::Transform::Matrix>(transform.global) = scene.rrc().get<rrc::Transform::Matrix>(transform.local);
        }

        // Compute world matrices
        auto children = scene.ecs().view<core::Transform, core::Hierarchy>();
        for (auto entity : children)
        {
            auto& transform = children.get<core::Transform>(entity);
            auto& hierarchy = children.get<core::Hierarchy>(entity);

            glm::mat4 localMat = scene.rrc().get<rrc::Transform::Matrix>(transform.local).matrix;
            glm::mat4 worldMat;

            if (hierarchy.parent == entt::null)
            {
                worldMat = localMat;
            }
            else
            {
                auto& parentTransform = scene.ecs().get<core::Transform>(hierarchy.parent);
                glm::mat4 parentWorld = scene.rrc().get<rrc::Transform::Matrix>(parentTransform.global).matrix;
                worldMat = parentWorld * localMat;
            }

            // Write into global transform
            auto& globalMatrix = scene.rrc().get<rrc::Transform::Matrix>(transform.global);
            globalMatrix.matrix = worldMat;
        }
    }
}