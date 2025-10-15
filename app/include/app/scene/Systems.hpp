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

    inline void transformSystem(ecs::World& world, rrc::Registry& rrc,
        ecs::Entity entity, const Matrix& parentWorld = Matrix::identity())
    {
        // Ensure entity has the required components
        if (!world.hasComponent<LocalTransform>(entity) ||
            !world.hasComponent<WorldTransform>(entity))
        {
            return; // skip entities missing transform data
        }

        // Get local transform
        auto& localTransform = world.getComponent<LocalTransform>(entity);

        if (localTransform.isDirty)
        {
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

    inline void setStreamTarget(ecs::World& world, rrc::Registry& rrc)
    {
        CameraState* cameraState = nullptr;

        // Extract frustum from active camera
        world.forEach<ActiveCamera>(
            [&](ecs::Entity, ActiveCamera& activeCamera)
            {
                cameraState = &rrc.get<app::CameraState>(activeCamera.resource);
            }
        );

       /* if (!cameraState)
        {
            return;
        }*/

        // Extract frustum from camera's view-projection matrix
        core::Frustum frustum = core::Frustum::fromViewProjection(cameraState->viewProjection);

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

    inline void stream(ecs::World& world, rrc::Registry& rrc, renderer::Vram& vram)
    {
        world.forEach<Renderable<PointCloud>, WorldTransform, Streamable>(
            [&](ecs::Entity entity, Renderable<PointCloud>& renderable, WorldTransform& worldTransform,
                Streamable& streamable)
            {
                if (has(streamable.target, StreamTarget::Cpu))
                {
                    if (!rrc.has<Vector<Point>>(renderable.geometry))
                    {
                        rrc.convert<File<Las>, Vector<Point>>(renderable.geometry);

                    }
                }

                if (has(streamable.target, StreamTarget::Gpu))
                {
                    //Vector<Point>& pointVector = rrc.get<Vector<Point>>(renderable.geometry);

                    //rrc.convert<Vector<Point>, VramArray<Vertex>>(renderable.geometry, vram);

                    if (!rrc.has<VramArray<Vertex>>(renderable.geometry)
                        || (rrc.has<VramArray<Vertex>>(renderable.geometry) && !vram.isResident(rrc.get<VramArray<Vertex>>(renderable.geometry).handle)))
                    {
                        rrc.convert<Vector<Point>, VramArray<Vertex>>(renderable.geometry, vram);
                    }

                    ///*VramArray<Vertex>& vramArray = rrc.get<VramArray<Vertex>>(renderable.geometry);
                    //vram.resolve(vramArray.handle);*/
                    ////std::cout << vramArray.handle.id << std::endl;

                    //else if (!vram.isResident(rrc.get<VramArray<Vertex>>(renderable.geometry).handle))
                    //{
                    //    VramArray<Vertex>& vramArray = rrc.get<VramArray<Vertex>>(renderable.geometry);
                    //    Vector<Point>& vectorPoint = rrc.get<Vector<Point>>(renderable.geometry);
                    //    const size_t count = vectorPoint.data.size();
                    //    const size_t bytes = count * sizeof(Point);
                    //    vram.write(vramArray.handle, vectorPoint.data.data(), bytes);;
                    //}
                }
                else
                {
                    if (rrc.has<VramArray<Vertex>>(renderable.geometry))
                    {
                        //VramArray<Vertex>& vramArray = rrc.get<VramArray<Vertex>>(renderable.geometry);

                        //vram.remove(vramArray.handle);
                        //rrc.remove<VramArray<Vertex>>(renderable.geometry);
                    }
                }
            }
        );
    }

    inline void buildFrameInput(ecs::World& world,  rrc::Registry& rrc,
        renderer::Allocator& allocator, renderer::Vram& vram, renderer::FrameInput& frameInput)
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
                frameInput.camera = rrc.get<Buffer<Uniform>>(activeCamera.resource);
            }
        );


     world.forEach<Renderable<PointCloud>, WorldTransform>(
            [&](ecs::Entity entity, Renderable<PointCloud>& renderable, WorldTransform& worldTransform)
            {
                if (rrc.has<VramArray<Vertex>>(renderable.geometry))
                {
                    VramArray<Vertex>& vramArray = rrc.get<VramArray<Vertex>>(renderable.geometry);

                    renderer::VramSegment* residentSegment = vram.resolve(vramArray.handle);
                    if (residentSegment)
                    {
                        frameInput.items.push_back(FrameItem{ residentSegment, vramArray.count, rrc.get<Buffer<Storage>>(worldTransform.resource) });
                    }
                }

            }
        );
    }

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
}