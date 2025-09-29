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

    inline void flyCameraControllerSystem(
        ecs::Scene& scene,
        rrc::Registry& rrc,
        const core::InputState& input,
        float dt)
    {
        scene.forEach<WorldTransform, ActiveCamera, CameraParams, FlyCameraController>(
            [&](ecs::Entity entity,
                WorldTransform& worldTransform,
                ActiveCamera& activeCamera,
                CameraParams& cameraParams,
                FlyCameraController& controller)
            {
                auto& worldTrs = rrc.get<Trs>(worldTransform.resource);

                // -------- Movement --------
                glm::vec3 forward = glm::normalize(worldTrs.rotation * glm::vec3(0, 0, -1));
                glm::vec3 right = glm::normalize(glm::cross(forward, glm::vec3(0, 1, 0)));
                glm::vec3 up = glm::vec3(0, 1, 0); // global up

                if (input.isKeyPressed(core::Key::W)) worldTrs.translation += forward * controller.speed * dt;
                if (input.isKeyPressed(core::Key::S)) worldTrs.translation -= forward * controller.speed * dt;
                if (input.isKeyPressed(core::Key::A)) worldTrs.translation -= right * controller.speed * dt;
                if (input.isKeyPressed(core::Key::D)) worldTrs.translation += right * controller.speed * dt;
                if (input.isKeyPressed(core::Key::Space)) worldTrs.translation += up * controller.speed * dt;
                if (input.isKeyPressed(core::Key::Shift)) worldTrs.translation -= up * controller.speed * dt;

                // -------- Orientation --------
                auto [px, py] = input.pointerPosition();
                if (input.isPointerButtonPressed(core::MouseButton::Left))
                {
                    if (!controller.rotating)
                    {
                        controller.lastPointerX = px;
                        controller.lastPointerY = py;
                        controller.rotating = true;
                    }

                    float dx = static_cast<float>(px - controller.lastPointerX);
                    float dy = static_cast<float>(py - controller.lastPointerY);

                    controller.lastPointerX = px;
                    controller.lastPointerY = py;

                    // Update yaw & pitch
                    controller.yaw += -dx * controller.sensitivity;
                    controller.pitch += -dy * controller.sensitivity;

                    // Clamp pitch (avoid flipping)
                    controller.pitch = glm::clamp(controller.pitch,
                        glm::radians(-89.0f),
                        glm::radians(89.0f));

                    // Build rotation from yaw/pitch
                    glm::quat qYaw = glm::angleAxis(controller.yaw, glm::vec3(0, 1, 0));
                    glm::quat qPitch = glm::angleAxis(controller.pitch, glm::vec3(1, 0, 0));

                    worldTrs.rotation = glm::normalize(qYaw * qPitch);
                }
                else
                {
                    controller.rotating = false;
                }

                // -------- Update Camera --------
                rrc.convert<Trs, Matrix>(worldTransform.resource);

                glm::mat4 world =
                    glm::translate(glm::mat4(1.0f), worldTrs.translation) *
                    glm::mat4_cast(worldTrs.rotation);

                glm::mat4 viewMat = glm::inverse(world);
                glm::mat4 projMat = glm::perspective(
                    glm::radians(cameraParams.fov),
                    cameraParams.aspectRatio,
                    cameraParams.nearPlane,
                    cameraParams.farPlane
                );

                auto& cameraState = rrc.get<CameraState>(activeCamera.resource);
                cameraState.view = viewMat;
                cameraState.proj = projMat;
                cameraState.viewProjection = projMat * viewMat;
                cameraState.inverseViewProjection = glm::inverse(cameraState.viewProjection);
                cameraState.viewport = cameraParams.viewport;
                cameraState.translation = worldTrs.translation;

                float fovy = glm::radians(cameraParams.fov);   // vertical FOV in radians
                float aspect = cameraParams.aspectRatio;       // width / height
                float fovx = 2.0f * atan(tanf(fovy * 0.5f) * aspect);
                float fx = 0.5f * cameraParams.viewport[0] / tanf(fovx * 0.5f);
                float fy = 0.5f * cameraParams.viewport[1] / tanf(fovy * 0.5f);
                cameraState.focal = glm::vec2(fx, fy);
                cameraState.focal = glm::vec2(1, 1);
            });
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
        scene.forEach<ActiveCamera>(
            [&](ecs::Entity e, ActiveCamera& activeCamera)
            {
                rrc.convert<CameraState, Buffer<Uniform>>(activeCamera.resource, allocator);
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

    inline void buildFrameInputSystem(ecs::Scene& scene, rrc::Registry& rrc, renderer::FrameInput& frameInput)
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

        // Gather all gaussian splats
        scene.forEach<Renderable<GaussianSplat>, WorldTransform>(
            [&](ecs::Entity e, Renderable<GaussianSplat>& renderable, WorldTransform& worldTransform)
            {
                frameInput.items.push_back(FrameItem{
                    rrc.get<GaussianSplatGpu>(renderable.geometry),
                    rrc.get<Buffer<Storage>>(worldTransform.resource)
                    });

                Gaussian g = rrc.get<Vector<Gaussian>>(renderable.geometry).data[0];
               /* if (rrc.has<File<Ply>>(renderable.geometry))
                {
                    std::cout << "ply: ";
                }
                else
                {
                    std::cout << "splat: ";
                }*/
          /*      std::cout 
                    << " pos: " << g.position[0] << " " << g.position[1] << " " << g.position[2]
                    << " rot: " << g.rotation[0] << " " << g.rotation[1] << " " << g.rotation[2] << " " << g.rotation[3]
                    << std::endl;*/
            }
        );

        // Find the active camera
        scene.forEach<ActiveCamera>(
            [&](ecs::Entity e, ActiveCamera& activeCamera)
            {
                frameInput.camera = rrc.get<Buffer<Uniform>>(activeCamera.resource);
                // TODO: break out after first active camera (we can’t break inside lambda)?
            }
        );
    }

}