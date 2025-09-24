#pragma once

#include <entt/entt.hpp>

#include "ecs/Scene.hpp"

#include "app/scene/Components.hpp"
#include "app/resources/Transform.hpp"

namespace app
{
    inline void transformSystem(ecs::Scene& scene, rrc::Registry& rrc)
    {
        // Convert all Trs initialized transforms to their matrix representation
        auto view1 = scene.ecs().view<TransformComponent>();
        for (auto entity : view1)
        {
            auto& transform = view1.get<TransformComponent>(entity);
            rrc.convert<Transform::Trs, Transform::Matrix>(transform.local);

            rrc.get<Transform::Matrix>(transform.global) = rrc.get<Transform::Matrix>(transform.local);
        }

        // Compute world matrices
        auto children = scene.ecs().view<TransformComponent, Hierarchy>();
        for (auto entity : children)
        {
            auto& transform = children.get<TransformComponent>(entity);
            auto& hierarchy = children.get<Hierarchy>(entity);

            glm::mat4 localMat = rrc.get<Transform::Matrix>(transform.local).matrix;
            glm::mat4 worldMat;

            if (hierarchy.parent == entt::null)
            {
                worldMat = localMat;
            }
            else
            {
                auto& parentTransform = scene.ecs().get<TransformComponent>(hierarchy.parent);
                glm::mat4 parentWorld = rrc.get<Transform::Matrix>(parentTransform.global).matrix;
                worldMat = parentWorld * localMat;
            }

            // Write into global transform
            auto& globalMatrix = rrc.get<Transform::Matrix>(transform.global);
            globalMatrix.matrix = worldMat;
        }
    }
}