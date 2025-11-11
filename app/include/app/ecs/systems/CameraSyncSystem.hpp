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
                [&](ecs::Entity entity, LocalTransform& localTransform,
                    WorldTransform& worldTransform, ActiveCamera& activeCamera,
                    CameraParams& params)
                {
                    glm::mat4 worldMat = worldTransform.matrix.data;
                    glm::mat4 viewMat = glm::inverse(worldMat);

                    glm::mat4 projMat = glm::perspective(
                        glm::radians(params.fov),
                        params.aspectRatio,
                        params.nearPlane,
                        params.farPlane
                    );

                    auto& cameraState = rrc.get<CameraState>(activeCamera.resource);
                    cameraState.view = viewMat;
                    cameraState.proj = projMat;
                    cameraState.viewProjection = projMat * viewMat;
                    cameraState.inverseViewProjection = glm::inverse(cameraState.viewProjection);
                    cameraState.viewport = params.viewport;
                    cameraState.translation = localTransform.trs.translation;

                    // Precompute focal length
                    float fovy = glm::radians(params.fov);
                    float fovx = 2.0f * atan(tanf(fovy * 0.5f) * params.aspectRatio);

                    float fx = 0.5f * params.viewport[0] / tanf(fovx * 0.5f);
                    float fy = 0.5f * params.viewport[1] / tanf(fovy * 0.5f);

                    cameraState.focal = glm::vec2(fx, fy);
                }
            );
		}
        
        std::string name() override { return "Camera sync system"; }
	};
}