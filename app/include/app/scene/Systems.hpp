#pragma once

#include <glm/glm.hpp>

#include "ecs/World.hpp"
#include "rrc/Registry.hpp"
#include "core/InputCodes.hpp"
#include "core/InputState.hpp"
#include "core/TaskScheduler.hpp"
#include "core/Frustum.hpp"
#include "renderer/Allocator.hpp"
#include "renderer/BufferPage.hpp"

#include "app/scene/Scene.hpp"
#include "app/scene/Components.hpp"
#include "app/renderer/Render.hpp"
#include "app/rrc/Resources.hpp"
#include "app/rrc/Representations.hpp"
#include "app/rrc/Converters.hpp"

namespace app
{
    // TODO: should this even be a system?
    inline void sceneImportSystem(ecs::World& world, const Scene& scene, rrc::Registry& rrc)
    {
        ecs::Entity root = world.root();
        world.addComponent<LocalTransform>(root);
        world.addComponent<WorldTransform>(root, rrc.create<Transform, Trs>());

        for (const auto& obj : scene.objects())
        {
            std::visit([&](auto&& object) {
                using T = std::decay_t<decltype(object)>;

                ecs::Entity entity = world.create();

                if constexpr (std::is_same_v<T, CameraObject>)
                {
                    auto camera = rrc.create<Camera, CameraState>();
                    auto worldTransform = rrc.create<Transform, Trs>();

                    world.addComponent<ActiveCamera>(entity, camera);
                    // TODO: fov is not working in the shader, also viewport as vec2 - not great  
                    world.addComponent<CameraParams>(entity, object.fov, object.near, object.far,
                        glm::vec2{}, 1.0f);
                    world.addComponent<RtsCameraController>(entity);
                    world.addComponent<LocalTransform>(entity, object.trs);
                    world.addComponent<WorldTransform>(entity, worldTransform);
                }
                else if constexpr (std::is_same_v<T, RenderableObject>)
                {
                    auto geometry = rrc.create<PointCloud, File<Las>>(core::asset(object.path));
                    auto worldTransform = rrc.create<Transform, Trs>();

                    world.addComponent<Renderable<PointCloud>>(entity, geometry);
                    world.addComponent<LocalTransform>(entity, object.trs);
                    world.addComponent<WorldTransform>(entity, worldTransform);
                    world.addComponent<LocalBbox>(entity, object.bbox);
                    world.addComponent<WorldBbox>(entity);
                    world.addComponent<Streamable>(entity);
                }
            }, obj);
        }
    }

    inline void rtsCameraControllerSystem(ecs::World& world,
        const core::InputState& input, float dt)
    {
        world.forEach<RtsCameraController, LocalTransform>(
            [&](ecs::Entity entity,
                RtsCameraController& controller,
                LocalTransform& localTransform)
            {
                auto [px, py] = input.pointerPosition();

                // --- Handle Mouse Input ---
                if (input.isPointerButtonPressed(core::MouseButton::Left) ||
                    input.isPointerButtonPressed(core::MouseButton::Right))
                {
                    if (!controller.dragging)
                    {
                        controller.dragging = true;
                        controller.lastPointerX = px;
                        controller.lastPointerY = py;
                    }

                    float dx = static_cast<float>(px - controller.lastPointerX);
                    float dy = static_cast<float>(py - controller.lastPointerY);

                    controller.lastPointerX = px;
                    controller.lastPointerY = py;

                    if (input.isPointerButtonPressed(core::MouseButton::Left))
                    {
                        // Mouse pan -> velocity in local x/z
                        controller.panVelocity.x += -dx * controller.panSensitivity;
                        controller.panVelocity.z += dy * controller.panSensitivity;
                    }
                    else if (input.isPointerButtonPressed(core::MouseButton::Right))
                    {
                        // Mouse orbit -> angular velocity
                        controller.orbitVelocity.x += -dx * controller.rotateSensitivity;
                        controller.orbitVelocity.y += -dy * controller.rotateSensitivity;
                    }
                }
                else
                {
                    controller.dragging = false;
                }

                // --- Handle Scroll Zoom ---
                auto [scrollX, scrollY] = input.pointerScrollDelta();
                if (scrollY != 0.0)
                {
                    controller.zoomVelocity += -static_cast<float>(scrollY) * controller.zoomSensitivity;
                }

                // --- Handle Keyboard Input ---
                glm::vec3 kbMove(0.0f);

                if (input.isKeyPressed(core::Key::W)) kbMove.z += 1.0f;
                if (input.isKeyPressed(core::Key::S)) kbMove.z -= 1.0f;
                if (input.isKeyPressed(core::Key::A)) kbMove.x -= 1.0f;
                if (input.isKeyPressed(core::Key::D)) kbMove.x += 1.0f;

                if (glm::length(kbMove) > 0.0f)
                {
                    // Scale by distance so far zoomed out moves faster
                    controller.panVelocity += glm::normalize(kbMove) * controller.panSpeed * controller.distance * dt;
                }

                if (input.isKeyPressed(core::Key::Q))
                    controller.orbitVelocity.x += controller.orbitSpeed * dt;
                if (input.isKeyPressed(core::Key::E))
                    controller.orbitVelocity.x -= controller.orbitSpeed * dt;

                if (input.isKeyPressed(core::Key::R))
                    controller.zoomVelocity -= controller.zoomSpeed * dt;
                if (input.isKeyPressed(core::Key::F))
                    controller.zoomVelocity += controller.zoomSpeed * dt;

                // --- Apply Velocities with Damping ---
                // Orbit
                controller.yaw += controller.orbitVelocity.x;
                controller.pitch += controller.orbitVelocity.y;
                controller.pitch = glm::clamp(controller.pitch, controller.minPitch, controller.maxPitch);

                controller.orbitVelocity *= std::exp(-controller.orbitDamping * dt);

                // Zoom
                controller.distance *= (1.0f + controller.zoomVelocity * dt);
                controller.distance = glm::clamp(controller.distance, controller.minDistance, controller.maxDistance);

                controller.zoomVelocity *= std::exp(-controller.zoomDamping * dt);

                // Pan
                if (glm::length(controller.panVelocity) > 0.0001f)
                {
                    // only yaw for ground plane panning
                    glm::quat yawRot = glm::angleAxis(controller.yaw, glm::vec3(0, 1, 0));
                    glm::vec3 forward = yawRot * glm::vec3(0, 0, -1);
                    glm::vec3 right = yawRot * glm::vec3(1, 0, 0);

                    forward.y = 0.0f; right.y = 0.0f;
                    forward = glm::normalize(forward);
                    right = glm::normalize(right);

                    controller.target += right * controller.panVelocity.x;
                    controller.target += forward * controller.panVelocity.z;

                    controller.panVelocity *= std::exp(-controller.panDamping * dt);
                }

                // --- Compute Camera Transform ---
                glm::quat yawRot = glm::angleAxis(controller.yaw, glm::vec3(0, 1, 0));
                glm::quat pitchRot = glm::angleAxis(controller.pitch, glm::vec3(1, 0, 0));
                glm::quat rot = yawRot * pitchRot;

                glm::vec3 offset = rot * glm::vec3(0, 0, controller.distance);
                glm::vec3 camPos = controller.target + offset;

                localTransform.trs.translation = camPos;
                localTransform.trs.rotation = glm::quatLookAt(
                    glm::normalize(controller.target - camPos),
                    glm::vec3(0, 1, 0)
                );

                localTransform.isDirty = true;
            }
        );
    }




    inline void cameraUpdateSystem(ecs::World& world, rrc::Registry& rrc)
    {
        world.forEach<LocalTransform, WorldTransform, ActiveCamera, CameraParams>(
            [&](ecs::Entity entity,
                LocalTransform& localTransform,
                WorldTransform& worldTransform,
                ActiveCamera& activeCamera,
                CameraParams& params)
            {
                glm::mat4 worldMat = rrc.get<Matrix>(worldTransform.resource).data;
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


    inline void flyCameraControllerSystem(ecs::World& world, rrc::Registry& rrc,
        const core::InputState& input, float dt)
    {
        world.forEach<LocalTransform, WorldTransform, ActiveCamera, CameraParams, FlyCameraController>(
            [&](ecs::Entity entity, LocalTransform& localTransform, WorldTransform& worldTransform,
                ActiveCamera& activeCamera, CameraParams& cameraParams, FlyCameraController& controller)
            {
                auto& trs = localTransform.trs;
                localTransform.isDirty = true;

                // Movement
                glm::vec3 forward = glm::normalize(trs.rotation * glm::vec3(0, 0, -1));
                glm::vec3 right = glm::normalize(glm::cross(forward, glm::vec3(0, 1, 0)));
                glm::vec3 up = glm::vec3(0, 1, 0); // global up

                if (input.isKeyPressed(core::Key::W)) trs.translation += forward * controller.speed * dt;
                if (input.isKeyPressed(core::Key::S)) trs.translation -= forward * controller.speed * dt;
                if (input.isKeyPressed(core::Key::A)) trs.translation -= right * controller.speed * dt;
                if (input.isKeyPressed(core::Key::D)) trs.translation += right * controller.speed * dt;
                if (input.isKeyPressed(core::Key::Space)) trs.translation += up * controller.speed * dt;
                if (input.isKeyPressed(core::Key::Shift)) trs.translation -= up * controller.speed * dt;

                // Orientation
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

                // Update Camera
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

    inline void configureSystem(ecs::World& world, const Settings& settings)
    {
        float aspectRatio =
            static_cast<float>(settings.width) / static_cast<float>(settings.height);

        world.forEach<CameraParams>(
            [&](ecs::Entity entity, CameraParams& cameraParams)
            {
                cameraParams.viewport = glm::vec2(settings.width, settings.height);
                cameraParams.aspectRatio = aspectRatio;
            });
    }

    inline void transformSystem(ecs::World& world, rrc::Registry& rrc,
        ecs::Entity entity, const Matrix& parentWorld = Matrix::identity())
    {
        // Get local transform
        auto& localTransform = world.getComponent<LocalTransform>(entity);

        if (localTransform.isDirty) {
            convert(localTransform.trs, localTransform.matrix);
            localTransform.isDirty = false;
        }

        Matrix worldMatrix = parentWorld * localTransform.matrix;
        rrc.get<Matrix>(world.getComponent<WorldTransform>(entity).resource) = worldMatrix;

        // Recurse into children
        if (world.hasComponent<ecs::Children>(entity))
        {
            auto& children = world.getComponent<ecs::Children>(entity);
            for (ecs::Entity child : children.entities)
            {
                transformSystem(world, rrc, child, worldMatrix);
            }
        }
    }


    inline void bboxSystem(ecs::World& world, rrc::Registry& rrc)
    {
        world.forEach<LocalBbox, WorldBbox, WorldTransform>(
            [&](ecs::Entity entity, LocalBbox& localBbox, WorldBbox& worldBbox,
                WorldTransform& worldTransform)
            {
                const Matrix& worldMatrix = rrc.get<Matrix>(worldTransform.resource);

                worldBbox.bbox = localBbox.bbox;
                worldBbox.bbox.transform(worldMatrix.data);
            }
        );
    }

    inline void streamTargetSystem(ecs::World& world, rrc::Registry& rrc)
    {
        CameraState* cameraState;

        // Extract frustum from active camera
        world.forEach<ActiveCamera>(
            [&](ecs::Entity, ActiveCamera& activeCamera)
            {
                cameraState = &rrc.get<app::CameraState>(activeCamera.resource);
            }
        );
        // Extract frustum from camera's view-projection matrix
        core::Frustum frustum = core::Frustum::fromViewProjection(cameraState->viewProjection);

        //glm::vec3 cameraTranslation = cameraState->translation;


        // Set stream target
        world.forEach<WorldBbox, Streamable>(
            [&](ecs::Entity entity, WorldBbox& worldBbox, Streamable& streamable)
            {
                auto intersection = frustum.classify(worldBbox.bbox);

                if (intersection == core::FrustumIntersection::Outside)
                {
                    streamable.target = StreamTarget::Disk;
                }
                else if (intersection == core::FrustumIntersection::Intersecting)
                {
                    streamable.target = StreamTarget::Cpu;
                }
                else
                {
                    streamable.target = StreamTarget::Cpu | StreamTarget::Gpu;
                }
            }
        );
    }

    inline 

    inline void cullingSystem(ecs::World& world, rrc::Registry& rrc)
    {
        glm::mat4 viewProjection;

        // Extract frustum from active camera
        world.forEach<ActiveCamera>(
            [&](ecs::Entity, ActiveCamera& cam)
            {
                viewProjection =
                    rrc.get<app::CameraState>(cam.resource).viewProjection;
            }
        );
        // Extract frustum from camera's view-projection matrix
        core::Frustum frustum = core::Frustum::fromViewProjection(viewProjection);

        // Cull
        world.forEach<WorldBbox>(
            [&](ecs::Entity entity, WorldBbox& worldBbox)
            {
                auto intersection = frustum.classify(worldBbox.bbox);

                if (intersection == core::FrustumIntersection::Outside)
                {
                    if (!world.hasComponent<Culled>(entity))
                    {
                        world.addComponent<Culled>(entity);
                    }
                }
                else
                {
                    if (world.hasComponent<Culled>(entity))
                    {
                        world.removeComponent<Culled>(entity);
                    }
                }
            }
        );
    }

    inline void frameUploadSystem(ecs::World& world, rrc::Registry& rrc, renderer::Allocator& allocator, renderer::Device& device)
    {
        // Transforms
        world.forEach<app::WorldTransform>(
            [&](ecs::Entity entity, app::WorldTransform& worldTransform)
            {
                if (!rrc.has<app::Buffer<Storage>>(worldTransform.resource))
                {
                    rrc.convert<app::Matrix, app::Buffer<Storage>>(worldTransform.resource, allocator);
                }
            }
        );

        // Cameras
        world.forEach<ActiveCamera>(
            [&](ecs::Entity entity, ActiveCamera& activeCamera)
            {
                rrc.convert<CameraState, Buffer<Uniform>>(activeCamera.resource, allocator);
            }
        );
    }

    inline void frameInputSystem(ecs::World& world, rrc::Registry& rrc, renderer::FrameInput& frameInput)
    {
        // Gather all point clouds
        world.forEach<Renderable<PointCloud>, WorldTransform>(
            [&](ecs::Entity e, Renderable<PointCloud>& renderable, WorldTransform& worldTransform)
            {
                if (!world.hasComponent<Culled>(e))
                {
                    //std::cout << "visible" << std::endl;
                    auto& segWrapper = rrc.get<Segment>(renderable.geometry);
                    if (rrc.has<Segment>(renderable.geometry) && segWrapper.segment && segWrapper.segment->valid())
                    {
                        frameInput.items.push_back(FrameItem{
                            rrc.get<Segment>(renderable.geometry),
                            rrc.get<Buffer<Storage>>(worldTransform.resource)
                            });
                    }
                }
            }
        );

        // Gather all gaussian splats
        /*world.forEach<Renderable<GaussianSplat>, WorldTransform, Visible>(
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
        );*/

        // Find the active camera
        world.forEach<ActiveCamera>(
            [&](ecs::Entity e, ActiveCamera& activeCamera)
            {
                frameInput.camera = rrc.get<Buffer<Uniform>>(activeCamera.resource);
                // TODO: break out after first active camera (we can’t break inside lambda)?
            }
        );
    }

    inline void streamingSystem(ecs::World& world, rrc::Registry& rrc,
        renderer::Allocator& allocator, core::TaskScheduler& taskScheduler, renderer::BufferCache& bufferCache)
    {
        // Disk -> CPU
        world.forEach<Renderable<PointCloud>, Streamable>(
            [&](ecs::Entity e, Renderable<PointCloud>& r, Streamable& s) {
                if (has(s.target, StreamTarget::Cpu) && !rrc.has<Vector<Point>>(r.geometry) &&
                    s.status == StreamStatus::Idle)
                {
                    s.status = StreamStatus::Streaming;

                    auto* registry = &rrc;
                    auto geom = r.geometry;
                    auto* sc = &world;

                    //std::cout << "Disk to Cpu" << std::endl;

                    taskScheduler.run(
                        [=]()
                        {
                            // background thread
                            //std::cout << "uploading las" << std::endl;
                            registry->convert<File<Las>, Vector<Point>>(geom, core::LasReaderOptions{ true });
                            //std::cout << "converted las" << std::endl;

                            return e; // pass entity along to next step
                        }
                    )
                    .onComplete(
                        [=](ecs::Entity entity)
                        {
                            // back on main thread
                            //std::cout << "finishing las" << std::endl;

                            auto& streamable = sc->getComponent<Streamable>(entity);
                            streamable.status = StreamStatus::Idle;
                        }
                    );
                }

                if (!has(s.target, StreamTarget::Cpu) && rrc.has<Vector<Point>>(r.geometry) &&
                    s.status == StreamStatus::Idle)
                {
                    s.status = StreamStatus::Streaming;

                    auto* registry = &rrc;
                    auto geom = r.geometry;
                    auto* sc = &world;

                    //std::cout << "Deleting from cpu" << std::endl;

                    rrc.remove<Vector<Point>>(r.geometry);

                    s.status = StreamStatus::Idle;
                }
            }
        );

        world.forEach<Renderable<GaussianSplat>, Streamable>(
            [&](ecs::Entity entity, Renderable<GaussianSplat>& renderable, Streamable& s)
            {
                if (has(s.target, StreamTarget::Cpu) && 
                    !rrc.has<Vector<Gaussian>>(renderable.geometry) &&
                    s.status == StreamStatus::Idle)
                {
                    s.status = StreamStatus::Streaming;

                    auto* registry = &rrc;
                    auto* geometry = &renderable.geometry;
                    auto* sc = &world;

                    if (rrc.has<File<Ply>>(renderable.geometry))
                    {
                        taskScheduler.run(
                            [=]()
                            {
                            std::cout << "uploading ply" << std::endl;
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

                    if (rrc.has<File<Splat>>(renderable.geometry))
                    {
                        taskScheduler.run(
                            [=]()
                            {
                                std::cout << "uploading splat" << std::endl;
                                registry->convert<File<Splat>, Vector<Gaussian>>(
                                    *geometry, core::SplatReaderOptions{ true });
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
        world.forEach<Renderable<PointCloud>, Streamable>(
            [&](ecs::Entity e, Renderable<PointCloud>& r, Streamable& s) {
                //std::cout << rrc.has<Segment>(r.geometry) << std::endl;

                // Case 1: no GPU segment yet -> create it
                if (has(s.target, StreamTarget::Gpu) &&
                    rrc.has<Vector<Point>>(r.geometry) &&
                    !rrc.has<Segment>(r.geometry) &&
                    s.status == StreamStatus::Idle)
                {
                    std::cout  << "Cpu to gpu2" << std::endl;

                    s.status = StreamStatus::Streaming;
                    rrc.convert<Vector<Point>, Segment>(r.geometry, allocator, bufferCache);
                    s.status = StreamStatus::Idle;
                }

                // Case 2: GPU segment already exists -> keep it hot in cache
                if (rrc.has<Segment>(r.geometry))
                {
                    auto& segWrapper = rrc.get<Segment>(r.geometry);
                    if (segWrapper.segment && segWrapper.segment->valid())
                        bufferCache.touch(*segWrapper.segment);
                }

                if (!has(s.target, StreamTarget::Gpu) && rrc.has<Segment>(r.geometry) &&
                    s.status == StreamStatus::Idle)
                {
                    s.status = StreamStatus::Streaming;

                    auto* registry = &rrc;
                    auto geom = r.geometry;
                    auto* sc = &world;

                    //std::cout << "Deleting from gpu" << std::endl;

                    //bufferHeap.free(rrc.get<Segment>(r.geometry).segment);
                    rrc.remove<Segment>(r.geometry);

                    s.status = StreamStatus::Idle;
                }
            }
        );

        world.forEach<Renderable<GaussianSplat>, Streamable>(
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

    //inline void boundsBuildSystem(ecs::World& world, rrc::Registry& rrc) {
    //    world.forEach<Renderable<PointCloud>, WorldTransform>(
    //        [&](ecs::Entity e, Renderable<PointCloud>& r, WorldTransform& wt) {
    //            if (rrc.has<Vector<Point>>(r.geometry) && !world.hasComponent<Bounds>(e)) {
    //                auto& points = rrc.get<Vector<Point>>(r.geometry);
    //                auto& worldMat = rrc.get<app::Matrix>(wt.resource).data;

    //                glm::vec3 min(FLT_MAX);
    //                glm::vec3 max(-FLT_MAX);

    //                for (auto& p : points.data) {
    //                    glm::vec4 wp = worldMat * glm::vec4(p.position, 1.0f); // world-space position
    //                    glm::vec3 pos = glm::vec3(wp);

    //                    min = glm::min(min, pos);
    //                    max = glm::max(max, pos);
    //                }

    //                world.addComponent<LocalBbox>(e, core::AABB(min, max));
    //            }
    //        }
    //    );
    //}
}