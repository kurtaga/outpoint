#pragma once

#include <glm/glm.hpp>

#include "ecs/Scene.hpp"
#include "rrc/Registry.hpp"
#include "core/InputCodes.hpp"
#include "core/InputState.hpp"
#include "renderer/Allocator.hpp"

#include "app/scene/Components.hpp"
#include "app/render/Render.hpp"
#include "app/resources/Resources.hpp"
#include "app/resources/Representations.hpp"
#include "app/resources/Converters.hpp"

namespace app
{
    inline void transformSystemRecursive(ecs::Scene& scene, rrc::Registry& rrc,
        ecs::Entity entity, const Matrix& parentWorld)
    {
        // Get local transform
        auto& local = scene.getComponent<LocalTransform>(entity);
        if (local.isDirty)
        {
            convert(local.trs, local.matrix);
            local.isDirty = false;
        }

        // Compute world transform
        Matrix worldMatrix = parentWorld * local.matrix;

        auto& world = scene.getComponent<WorldTransform>(entity);

        rrc.get<Matrix>(world.resource) = worldMatrix;

        // Recurse into children
        if (scene.hasComponent<ecs::Children>(entity))
        {
            auto& children = scene.getComponent<ecs::Children>(entity);
            for (ecs::Entity child : children.entities)
            {
                transformSystemRecursive(scene, rrc, child, worldMatrix);
            }
        }
    }

    inline void transformSystem(ecs::Scene& scene, rrc::Registry& rrc, ecs::Entity root)
    {
        transformSystemRecursive(scene, rrc, root, Matrix::identity());
    }

    inline void flyCameraSystem(ecs::Scene& scene, rrc::Registry& rrc, const core::InputState& input, float dt)
    {
        scene.forEach<WorldTransform, CameraComponent, FlyCameraController>(
            [&](ecs::Entity entity, WorldTransform& worldTransform,
                CameraComponent& cameraComponent, FlyCameraController& flyControllerComponent)
            {
                auto& transform = rrc.get<Trs>(worldTransform.resource);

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
                rrc.convert<Trs, Matrix>(worldTransform.resource);
                auto& transformTrs = rrc.get<Trs>(worldTransform.resource);

                auto& cameraUniform = rrc.get<CameraUniform>(cameraComponent.resource);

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
        scene.forEach<app::WorldTransform>(
            [&](ecs::Entity e, app::WorldTransform& worldTransform)
            {
                if (!rrc.has<app::Buffer<Storage>>(worldTransform.resource))
                {
                    rrc.convert<app::Matrix, app::Buffer<Storage>>(worldTransform.resource, allocator);
                }
            }
        );

        // Cameras
        scene.forEach<app::CameraComponent>(
            [&](ecs::Entity e, app::CameraComponent& camera)
            {
                rrc.convert<app::CameraUniform, app::Buffer<Uniform>>(camera.resource, allocator);
            }
        );

        // Renderables
        scene.forEach<Renderable<PointCloud>>(
            [&](ecs::Entity entity, Renderable<PointCloud>& renderable)
            {
                if (!rrc.has<ArrayBuffer<Vertex>>(renderable.geometry))
                {
                    rrc.convert<Vector<Point>, ArrayBuffer<Vertex>>(renderable.geometry, allocator);
                }
            }
        );
        scene.forEach<Renderable<GaussianSplat>>(
            [&](ecs::Entity entity, Renderable<GaussianSplat>& renderable)
            {
                if (!rrc.has<GaussianSplatGpu>(renderable.geometry))
                {
                    rrc.convert<Vector<Gaussian>, GaussianSplatGpu>(renderable.geometry, allocator);
                }
            }
        );
    }

    inline void buildRenderInputSytem(ecs::Scene& scene, rrc::Registry& rrc, renderer::FrameInput& frameInput)
    {
        // Gather all point clouds
        scene.forEach<Renderable<PointCloud>, WorldTransform>(
            [&](ecs::Entity e, Renderable<PointCloud>& renderable, WorldTransform& worldTransform)
            {
                frameInput.items.push_back(FrameItem{ 
                    rrc.get<ArrayBuffer<Vertex>>(renderable.geometry),
                    rrc.get<Buffer<Storage>>(worldTransform.resource)
                    });
            }
        );

        // Gather all point clouds
        scene.forEach<Renderable<GaussianSplat>, WorldTransform>(
            [&](ecs::Entity e, Renderable<GaussianSplat>& renderable, WorldTransform& worldTransform)
            {
                frameInput.items.push_back(FrameItem{
                    rrc.get<GaussianSplatGpu>(renderable.geometry),
                    rrc.get<Buffer<Storage>>(worldTransform.resource)
                    });
            }
        );

        // Find the active camera
        scene.forEach<CameraComponent, ActiveCamera>(
            [&](ecs::Entity e, CameraComponent& camera)
            {
                frameInput.camera = rrc.get<Buffer<Uniform>>(camera.resource);
                // TODO: break out after first active camera (we can’t break inside lambda)?
            }
        );
    }

}