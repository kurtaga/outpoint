#pragma once


#include "ecs/Scene.hpp"
#include "rrc/Registry.hpp"
#include "core/InputCodes.hpp"
#include "core/InputState.hpp"
#include "renderer/Allocator.hpp"

#include "app/scene/Components.hpp"
#include "app/render/Render.hpp"

namespace app
{
    inline void transformSystem(ecs::Scene& scene, rrc::Registry& rrc)
    {
        // Convert all Trs initialized transforms to their matrix representation
        scene.forEach<TransformComponent>(
            [&](ecs::Entity e, TransformComponent& transform)
            {
                rrc.convert<Transform::Trs, Transform::Matrix>(transform.local);

                rrc.get<Transform::Matrix>(transform.global) =
                    rrc.get<Transform::Matrix>(transform.local);
            }
        );

        // Compute world matrices
        scene.forEach<TransformComponent, Hierarchy>(
            [&](ecs::Entity e, TransformComponent& transform, Hierarchy& hierarchy)
            {
                glm::mat4 localMat = rrc.get<Transform::Matrix>(transform.local).matrix;
                glm::mat4 worldMat;

                if (hierarchy.parent)
                {
                    worldMat = localMat;
                }
                else
                {
                    auto& parentTransform = scene.getComponent<TransformComponent>(hierarchy.parent);
                    glm::mat4 parentWorld =
                        rrc.get<Transform::Matrix>(parentTransform.global).matrix;
                    worldMat = parentWorld * localMat;
                }

                // Write into global transform
                auto& globalMatrix = rrc.get<Transform::Matrix>(transform.global);
                globalMatrix.matrix = worldMat;
            }
        );
    }

    inline void flyCameraSystem(ecs::Scene& scene, rrc::Registry& rrc, const core::InputState& input, float dt)
    {
        scene.forEach<TransformComponent, CameraComponent, FlyCameraController>(
            [&](ecs::Entity entity, TransformComponent& transformComponent,
                CameraComponent& cameraComponent, FlyCameraController& flyControllerComponent)
            {
                auto& transform = rrc.get<Transform::Trs>(transformComponent.global);

                // Movement
                glm::vec3 forward = transform.rotation * glm::vec3(0.0f, 0.0f, -1.0f);
                glm::vec3 right = transform.rotation * glm::vec3(1.0f, 0.0f, 0.0f);
                glm::vec3 up = transform.rotation * glm::vec3(0.0f, 1.0f, 0.0f);

                if (input.isKeyPressed(core::Key::W))
                {
                    transform.translation += forward * flyControllerComponent.speed * dt;
                }
                if (input.isKeyPressed(core::Key::S))
                {
                    transform.translation -= forward * flyControllerComponent.speed * dt;
                }
                if (input.isKeyPressed(core::Key::A))
                {
                    transform.translation -= right * flyControllerComponent.speed * dt;
                }
                if (input.isKeyPressed(core::Key::D))
                {
                    transform.translation += right * flyControllerComponent.speed * dt;
                }
                if (input.isKeyPressed(core::Key::Space))
                {
                    transform.translation += up * flyControllerComponent.speed * dt;
                }
                if (input.isKeyPressed(core::Key::Shift))
                {
                    transform.translation -= up * flyControllerComponent.speed * dt;
                }

                // --- Pointer Look ---
                auto [px, py] = input.pointerPosition();
                if (input.isPointerButtonPressed(core::MouseButton::Left))
                {
                    if (!flyControllerComponent.rotating)
                    {
                        flyControllerComponent.lastPointerX = px;
                        flyControllerComponent.lastPointerY = py;
                        flyControllerComponent.rotating = true;
                    }

                    float dx = static_cast<float>(px - flyControllerComponent.lastPointerX);
                    float dy = static_cast<float>(py - flyControllerComponent.lastPointerY);

                    flyControllerComponent.lastPointerX = px;
                    flyControllerComponent.lastPointerY = py;

                    glm::quat qYaw = glm::angleAxis(-dx * flyControllerComponent.sensitivity, up);
                    glm::quat qPitch = glm::angleAxis(-dy * flyControllerComponent.sensitivity, right);

                    transform.rotation = glm::normalize(qYaw * qPitch * transform.rotation);
                }
                else
                {
                    flyControllerComponent.rotating = false;
                }

                // --- Update GPU/Uniforms ---
                rrc.convert<Transform::Trs, Transform::Matrix>(transformComponent.global);
                auto& transformTrs = rrc.get<Transform::Trs>(transformComponent.global);

                auto& cameraUniform = rrc.get<Camera::Uniform>(cameraComponent.resource);

                glm::mat4 world = glm::translate(glm::mat4(1.0f), transformTrs.translation) * glm::mat4_cast(transformTrs.rotation);
                glm::mat4 viewMat = glm::inverse(world);
                glm::mat4 projMat = glm::perspective(
                    glm::radians(cameraComponent.fov),
                    cameraComponent.aspectRatio,
                    cameraComponent.nearPlane,
                    cameraComponent.farPlane
                );

                cameraUniform.view = viewMat;
                cameraUniform.proj = projMat;
                cameraUniform.viewProjection = projMat * viewMat;
                cameraUniform.viewport = cameraComponent.viewport;
                cameraUniform.translation = transformTrs.translation;
            }
        );
    }

    inline void uploadToGpuSystem(ecs::Scene& scene, rrc::Registry& rrc, renderer::Allocator& allocator, renderer::Device& device)
    {
        // Transforms
        scene.forEach<app::TransformComponent>(
            [&](ecs::Entity e, app::TransformComponent& transform)
            {
                if (!rrc.has<app::Transform::Gpu>(transform.global))
                {
                    rrc.convert<app::Transform::Matrix, app::Transform::Gpu>(transform.global, allocator);
                }
            }
        );

        // Cameras
        scene.forEach<app::CameraComponent>(
            [&](ecs::Entity e, app::CameraComponent& camera)
            {
                rrc.convert<app::Camera::Uniform, app::Camera::Gpu>(camera.resource, allocator);
            }
        );

        // Point clouds
        scene.forEach<app::Renderable, app::PointCloudComp>(
            [&](ecs::Entity e, app::Renderable& r, app::PointCloudComp& pc)
            {
                if (!rrc.has<app::PointCloud::Gpu>(pc.resource))
                {
                    rrc.convert<app::PointCloud::Cpu, app::PointCloud::Gpu>(pc.resource, allocator);
                }
            }
        );
    }

    inline void buildRenderInputSytem(ecs::Scene& scene, rrc::Registry& rrc, renderer::FrameInput& frameInput)
    {
        // Gather all renderables
        scene.forEach<PointCloudComp, TransformComponent>(
            [&](ecs::Entity e, PointCloudComp& pointCloud, TransformComponent& transform)
            {
                frameInput.items.push_back(
                    FrameItem{ rrc.get<PointCloud::Gpu>(pointCloud.resource), rrc.get<Transform::Gpu>(transform.global) }
                );
            }
        );

        // Find the active camera
        scene.forEach<CameraComponent, ActiveCamera>(
            [&](ecs::Entity e, CameraComponent& camera, ActiveCamera&)
            {
                frameInput.camera = rrc.get<Camera::Gpu>(camera.resource);
                // TODO: break out after first active camera (we can’t break inside lambda)?
            }
        );
    }

}