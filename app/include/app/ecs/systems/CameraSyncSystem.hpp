#pragma once

#include "app/ecs/System.hpp"
#include "app/ecs/Components.hpp"

namespace app
{
    class CameraSyncSystem : public System
    {
    public:
        void run(ecs::Services& services, Context& context) override
        {
            auto& world = services.get<ecs::World>();
            auto& rrc = services.get<rrc::Registry>();

            world.forEach<LocalTransform, WorldTransform, ActiveCamera, CameraParams>(
                [&](ecs::Entity, LocalTransform& localTransform, WorldTransform& worldTransform,
                    ActiveCamera& activeCamera, CameraParams& params)
                {
                    syncCamera(rrc, localTransform, worldTransform, activeCamera, params);
                }
            );
        }

        void syncCamera(rrc::Registry& rrc, LocalTransform& localTransform,
            WorldTransform& worldTransform, ActiveCamera& activeCamera,
            CameraParams& params)
        {
            auto& uniform = rrc.get<CameraUniform>(activeCamera.resource);
            
            const float aspectRatio =
                static_cast<float>(params.width) / static_cast<float>(params.height);

            const glm::mat4 view = glm::inverse(worldTransform.matrix.data);
            // WebGPU requires NDC Z value to be in range [0, 1]
            const glm::mat4 projection = glm::perspectiveRH_ZO(
                glm::radians(params.fovY),
                aspectRatio,
                params.nearPlane,
                params.farPlane
            );
            glm::vec4 p_view(0.0f, 0.0f, -params.nearPlane, 1.0f);
            glm::vec4 p_clip = projection * p_view;

			//std::cout << "Camera near plane in clip space: " << p_clip.z / p_clip.w << std::endl;
            uniform.near = params.nearPlane;
            uniform.far = params.farPlane;

            uniform.width = params.width;
            uniform.height = params.height;

            const float fovY = glm::radians(params.fovY);
            const float fovX = 2.f * atan(tanf(fovY * 0.5f) * aspectRatio);
            uniform.fovY = fovY;
            uniform.focalLength = glm::vec2(
                0.5f * params.width / tanf(fovX * 0.5f),
                0.5f * params.height / tanf(fovY * 0.5f));

            uniform.position = localTransform.trs.translation;

            uniform.view = view;
            uniform.inverse_view = glm::inverse(view);
            uniform.projection = projection;
            uniform.inverse_projection = glm::inverse(projection);
            uniform.viewProjection = projection * view;
            uniform.inverseViewProjection = glm::inverse(uniform.viewProjection);

            // TODO: understand better
            // Extract basis from world matrix (column-major)
            const glm::vec3 right =
                glm::normalize(glm::vec3(worldTransform.matrix.data[0]));
            const glm::vec3 up =
                glm::normalize(glm::vec3(worldTransform.matrix.data[1]));
            // Camera looks along -Z in its local space
            const glm::vec3 forward =
                -glm::normalize(glm::vec3(worldTransform.matrix.data[2]));

            uniform.forward = forward;
            uniform.up = up;
        }

        std::string name() override { return "Camera sync system"; }
    };

}