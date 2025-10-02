#pragma once

#include <glm/glm.hpp>

#include "ecs/Scene.hpp"
#include "rrc/Registry.hpp"
#include "core/InputCodes.hpp"
#include "core/InputState.hpp"
#include "core/TaskScheduler.hpp"
#include "core/Frustum.hpp"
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

    inline void transformSystem(ecs::Scene& scene, rrc::Registry& rrc)
    {
        transformSystemRecursive(scene, rrc, scene.root(), Matrix::identity());
    }

    inline void flyCameraControllerSystem(
        ecs::Scene& scene,
        rrc::Registry& rrc,
        const core::InputState& input,
        float dt)
    {
        scene.forEach<LocalTransform, WorldTransform, ActiveCamera, CameraParams, FlyCameraController>(
            [&](ecs::Entity entity,
                LocalTransform& localTransform,
                WorldTransform& worldTransform,
                ActiveCamera& activeCamera,
                CameraParams& cameraParams,
                FlyCameraController& controller)
            {
                auto& trs = localTransform.trs;
                localTransform.isDirty = true;

                // -------- Movement --------
                glm::vec3 forward = glm::normalize(trs.rotation * glm::vec3(0, 0, -1));
                glm::vec3 right = glm::normalize(glm::cross(forward, glm::vec3(0, 1, 0)));
                glm::vec3 up = glm::vec3(0, 1, 0); // global up

                if (input.isKeyPressed(core::Key::W)) trs.translation += forward * controller.speed * dt;
                if (input.isKeyPressed(core::Key::S)) trs.translation -= forward * controller.speed * dt;
                if (input.isKeyPressed(core::Key::A)) trs.translation -= right * controller.speed * dt;
                if (input.isKeyPressed(core::Key::D)) trs.translation += right * controller.speed * dt;
                if (input.isKeyPressed(core::Key::Space)) trs.translation += up * controller.speed * dt;
                if (input.isKeyPressed(core::Key::Shift)) trs.translation -= up * controller.speed * dt;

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

                    trs.rotation = glm::normalize(qYaw * qPitch);
                }
                else
                {
                    controller.rotating = false;
                }

                // -------- Update Camera --------
                //rrc.convert<Trs, Matrix>(trs.resource);

                glm::mat4 world = rrc.get<Matrix>(worldTransform.resource).data;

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
                cameraState.translation = trs.translation;

                float fovy = glm::radians(cameraParams.fov);   // vertical FOV in radians
                float aspect = cameraParams.aspectRatio;       // width / height
                float fovx = 2.0f * atan(tanf(fovy * 0.5f) * aspect);
                float fx = 0.5f * cameraParams.viewport[0] / tanf(fovx * 0.5f);
                float fy = 0.5f * cameraParams.viewport[1] / tanf(fovy * 0.5f);
                cameraState.focal = glm::vec2(fx, fy);
                cameraState.focal = glm::vec2(1, 1);
            });
    }

    inline void cullingSystem(ecs::Scene& scene, rrc::Registry& rrc)
    {
        // Extract frustum from active camera
        glm::mat4 vp;
        scene.forEach<ActiveCamera>(
            [&](ecs::Entity, ActiveCamera& cam) {
                vp = rrc.get<app::CameraState>(cam.resource).viewProjection;
            }
        );
        core::Frustum frustum = core::Frustum::fromViewProjection(vp);

        // Cull
        scene.forEach<Bounds>(
            [&](ecs::Entity e, Bounds& bbox)
            {
                auto result = frustum.classify(bbox.world);

                Visible& visible = scene.getComponent<Visible>(e);
                visible.value = result != core::FrustumIntersection::Outside;
            }
        );
    }

    inline void frameUploadSystem(ecs::Scene& scene, rrc::Registry& rrc, renderer::Allocator& allocator, renderer::Device& device)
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
       /* scene.forEach<Renderable<PointCloud>>(
            [&](ecs::Entity entity, Renderable<PointCloud>& renderable)
            {
                if (rrc.has<Vector<Point>>(renderable.geometry) &&
                    !rrc.has<ArrayBuffer<Vertex>>(renderable.geometry))
                {
                    rrc.convert<Vector<Point>, ArrayBuffer<Vertex>>(renderable.geometry, allocator);
                }
            }
        );*/

        scene.forEach<Renderable<GaussianSplat>>(
            [&](ecs::Entity entity, Renderable<GaussianSplat>& renderable)
            {
                if (rrc.has<Vector<Gaussian>>(renderable.geometry) && 
                    !rrc.has<GaussianSplatGpu>(renderable.geometry))
                {
                    rrc.convert<Vector<Gaussian>, GaussianSplatGpu>(renderable.geometry, allocator);
                }
            }
        );
    }

    inline void frameInputSystem(ecs::Scene& scene, rrc::Registry& rrc, renderer::FrameInput& frameInput)
    {
        // Gather all point clouds
        scene.forEach<Renderable<PointCloud>, WorldTransform, Visible>(
            [&](ecs::Entity e, Renderable<PointCloud>& renderable, WorldTransform& worldTransform, Visible& visible)
            {
                if (visible.value)
                {
                    //std::cout << "visible" << std::endl;
                    if (rrc.has<ArrayBuffer<Vertex>>(renderable.geometry))
                    {
                        frameInput.items.push_back(FrameItem{
                            rrc.get<ArrayBuffer<Vertex>>(renderable.geometry),
                            rrc.get<Buffer<Storage>>(worldTransform.resource)
                            });
                    }
                }
            }
        );

        // Gather all gaussian splats
        scene.forEach<Renderable<GaussianSplat>, WorldTransform, Visible>(
            [&](ecs::Entity e, Renderable<GaussianSplat>& renderable, WorldTransform& worldTransform, Visible& visible)
            {
                if (visible.value)
                {
                    if (rrc.has<GaussianSplatGpu>(renderable.geometry))
                    {
                        frameInput.items.push_back(FrameItem{
                            rrc.get<GaussianSplatGpu>(renderable.geometry),
                            rrc.get<Buffer<Storage>>(worldTransform.resource)
                            });
                    }
                }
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

    inline void streamingSystem(ecs::Scene& scene, rrc::Registry& rrc,
        renderer::Allocator& allocator, core::TaskScheduler& taskScheduler)
    {
        // Disk -> CPU
        scene.forEach<Renderable<PointCloud>, Streamable>(
            [&](ecs::Entity e, Renderable<PointCloud>& r, Streamable& s) {
                if (has(s.target, StreamTarget::Cpu) &&
                    !rrc.has<Vector<Point>>(r.geometry) &&
                    s.status == StreamStatus::Idle)
                {
                    s.status = StreamStatus::Streaming;

                    auto* registry = &rrc;
                    auto geom = r.geometry;
                    auto* sc = &scene;

                    taskScheduler.run(
                        [=]()
                        {
                            // background thread
                            std::cout << "uploading las" << std::endl;
                            registry->convert<File<Las>, Vector<Point>>(geom, core::LasReaderOptions{ true });
                            std::cout << "converted las" << std::endl;

                            return e; // pass entity along to next step
                        }
                    )
                    .onComplete(
                        [=](ecs::Entity entity)
                        {
                            // back on main thread
                            std::cout << "finishing las" << std::endl;

                            auto& streamable = sc->getComponent<Streamable>(entity);
                            streamable.status = StreamStatus::Idle;
                        }
                    );
                }
            }
        );

        scene.forEach<Renderable<GaussianSplat>, Streamable>(
            [&](ecs::Entity entity, Renderable<GaussianSplat>& renderable, Streamable& s)
            {
                if (has(s.target, StreamTarget::Cpu) && 
                    !rrc.has<Vector<Gaussian>>(renderable.geometry) &&
                    s.status == StreamStatus::Idle)
                {
                    s.status = StreamStatus::Streaming;

                    auto* registry = &rrc;
                    auto* geometry = &renderable.geometry;
                    auto* sc = &scene;

                    if (rrc.has<File<Ply>>(renderable.geometry))
                    {
                        taskScheduler.run(
                            [=]()
                            {
                            std::cout << "uploading splat" << std::endl;
                            registry->convert<File<Ply>, Vector<Gaussian>>(
                                *geometry, core::PlyReaderOptions{ true });
                            //  can't touch streamable here, it's not thread safe
                            return entity;
                            }
                        )
                        .onComplete(
                            [=](ecs::Entity entity) mutable
                            {
                            //  back on main thread: safe to mutate ECS component
                                auto& streamable = sc->getComponent<Streamable>(entity);
                                streamable.status = StreamStatus::Idle;
                            }
                        );
                    }
                }
            }
        );

        // CPU -> GPU
        scene.forEach<Renderable<PointCloud>, Streamable>(
            [&](ecs::Entity e, Renderable<PointCloud>& r, Streamable& s) {
                if (has(s.target, StreamTarget::Gpu) &&
                    rrc.has<Vector<Point>>(r.geometry) &&
                    !rrc.has<ArrayBuffer<Vertex>>(r.geometry) &&
                    s.status == StreamStatus::Idle)
                {
                    s.status = StreamStatus::Streaming;
                    rrc.convert<Vector<Point>, ArrayBuffer<Vertex>>(r.geometry, allocator);
                    s.status = StreamStatus::Idle;
                }
            }
        );

        scene.forEach<Renderable<GaussianSplat>, Streamable>(
            [&](ecs::Entity entity, Renderable<GaussianSplat>& renderable, Streamable& s)
            {
                if (has(s.target, StreamTarget::Gpu) && 
                    rrc.has<Vector<Gaussian>>(renderable.geometry) &&
                    !rrc.has<GaussianSplatGpu>(renderable.geometry) &&
                    s.status == StreamStatus::Idle)
                {
                    s.status = StreamStatus::Streaming;
                    rrc.convert<Vector<Gaussian>, GaussianSplatGpu>(renderable.geometry, allocator);
                    s.status = StreamStatus::Idle;
                }
            }
        );
        // Repeat for GaussianSplat (choose File<Splat> or File<Ply>)
    }

    inline void boundsBuildSystem(ecs::Scene& scene, rrc::Registry& rrc) {
        scene.forEach<Renderable<PointCloud>, WorldTransform>(
            [&](ecs::Entity e, Renderable<PointCloud>& r, WorldTransform& wt) {
                if (rrc.has<Vector<Point>>(r.geometry) && !scene.hasComponent<Bounds>(e)) {
                    auto& points = rrc.get<Vector<Point>>(r.geometry);
                    auto& worldMat = rrc.get<app::Matrix>(wt.resource).data;

                    glm::vec3 min(FLT_MAX);
                    glm::vec3 max(-FLT_MAX);

                    for (auto& p : points.data) {
                        glm::vec4 wp = worldMat * glm::vec4(p.position, 1.0f); // world-space position
                        glm::vec3 pos = glm::vec3(wp);

                        min = glm::min(min, pos);
                        max = glm::max(max, pos);
                    }

                    scene.addComponent<Bounds>(e, core::AABB(min, max));
                }
            }
        );
    }


}