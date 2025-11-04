#pragma once

#include <glm/glm.hpp>
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/norm.hpp>

#include "ecs/World.hpp"
#include "rrc/Registry.hpp"
#include "core/InputCodes.hpp"
#include "core/InputState.hpp"
#include "core/TaskScheduler.hpp"
#include "core/Copc.hpp"
#include "core/Frustum.hpp"
#include "renderer/Allocator.hpp"

#include "app/scene/Scene.hpp"
#include "app/scene/Components.hpp"
#include "app/renderer/Render.hpp"
#include "app/rrc/Resources.hpp"
#include "app/rrc/Representations.hpp"
#include "app/rrc/Converters.hpp"

namespace app
{

    inline std::optional<CameraState> cameraStateSystem(ecs::World& world, rrc::Registry& rrc)
    {
        std::optional<CameraState> cameraState;

        // Extract frustum from active camera
        world.forEach<ActiveCamera>(
            [&](ecs::Entity, ActiveCamera& activeCamera)
            {
                cameraState = rrc.get<app::CameraState>(activeCamera.resource);
            }
        );

        return cameraState;
    }

    inline void transformSystem(ecs::World& world, rrc::Registry& rrc, core::TaskScheduler& scheduler)
    {
        // Depth-first traversal to propagate transforms through the hierarchy
        world.traverseDfs(world.root(),
            [&](ecs::Entity entity)
            {
                if (!world.hasComponent<LocalTransform>(entity) ||
                    !world.hasComponent<WorldTransform>(entity))
                {
                    return true; // keep traversing, children might have transform
                }

                auto& local = world.getComponent<LocalTransform>(entity);
                auto& worldTransform = world.getComponent<WorldTransform>(entity);

                // Compute parent's world matrix (or identity for root)
                Matrix parentWorld = Matrix::identity();
                if (world.hasComponent<ecs::Parent>(entity))
                {
                    auto parent = world.getComponent<ecs::Parent>(entity).entity;
                    if (world.hasComponent<WorldTransform>(parent))
                    {
                        parentWorld = rrc.get<Matrix>(
                            world.getComponent<WorldTransform>(parent).resource);
                    }
                }

                // Update local matrix if dirty
                if (local.isDirty)
                {
                    convert(local.trs, local.matrix);
                    local.isDirty = false;
                }

                // Compute and store world transform
                Matrix worldMatrix = parentWorld * local.matrix;
                rrc.get<Matrix>(worldTransform.resource) = worldMatrix;

                return true;
            }
        );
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

    bool lodCheck(double spacing, glm::vec3 tileCenter, const app::CameraState& cam)
    {
        float dist = glm::distance(tileCenter, cam.translation);
        float pixelSize = spacing / dist; // approximate projected size
        float projectedSize = pixelSize * cam.focal.y;
        //std::cout << dist << ", " << cam.focal.y << ", " << projectedSize << std::endl;
        return projectedSize > 2.0f;          // or threshold per LOD level
    }

    inline void setStreamTarget(ecs::World& world, rrc::Registry& rrc, core::Copc& copc)
    {
        CameraState* cameraState = nullptr;

        world.forEach<ActiveCamera>([&](ecs::Entity, ActiveCamera& activeCamera)
            {
                cameraState = &rrc.get<CameraState>(activeCamera.resource);
            });

        if (!cameraState)
            return;

        core::Frustum frustum = core::Frustum::fromViewProjection(cameraState->viewProjection);

        // BFS traversal through the hierarchy
        world.traverseBfs(world.root(),
            [&](ecs::Entity entity)
            {
                if (!world.hasComponent<WorldBbox>(entity) ||
                    !world.hasComponent<Streamable>(entity) ||
                    !world.hasComponent<Renderable<PointCloud>>(entity))
                {
                    return true;
                }

                auto& worldBbox = world.getComponent<WorldBbox>(entity);
                auto& streamable = world.getComponent<Streamable>(entity);
                auto& renderable = world.getComponent<Renderable<PointCloud>>(entity);

                const auto& chunk = rrc.get<CopcChunk>(renderable.geometry);

                core::FrustumIntersection intersection = frustum.classify(worldBbox.bbox);
                bool visible = (intersection != core::FrustumIntersection::Outside);
                bool meetsLod = lodCheck(chunk.spacing, worldBbox.bbox.center(), *cameraState);

                if (!visible || !meetsLod)
                {
                    streamable.target = StreamTarget::Disk;
                    if (!world.hasComponent<Culled>(entity))
                    {
                        world.addComponent<Culled>(entity);
                    }

                    return false; // stop traversal into children
                }
                else
                {
                    streamable.target = StreamTarget::Cpu | StreamTarget::Gpu;
                    if (world.hasComponent<Culled>(entity))
                    {
                        world.removeComponent<Culled>(entity);
                    }
                }

                return true;
            }
        );
    }

    inline void stream(ecs::World& world, rrc::Registry& rrc,
        core::TaskScheduler& scheduler, renderer::VramCache& vramCache, core::Copc& copc)
    {
        world.traverseBfs(world.root(), [&](ecs::Entity entity)
            {
                // Process only entities that can be streamed
                if (!world.hasComponent<Renderable<PointCloud>>(entity) ||
                    !world.hasComponent<WorldTransform>(entity) ||
                    !world.hasComponent<Streamable>(entity))
                {
                    return true; // skip but still visit children
                }

                auto& renderable = world.getComponent<Renderable<PointCloud>>(entity);
                auto& worldTransform = world.getComponent<WorldTransform>(entity);
                auto& streamable = world.getComponent<Streamable>(entity);

                // ---- CPU Streaming ----
                if (streamable.shouldStreamIn(StreamTarget::Cpu) && streamable.isIdle())
                {
                    if (!rrc.has<Vector<Point>>(renderable.geometry))
                    {
                        streamable.status = StreamStatus::Streaming;

                        if (rrc.has<File<Las>>(renderable.geometry))
                        {
                            scheduler.run([&rrc, &renderable]()
                                {
                                    rrc.convert<File<Las>, Vector<Point>>(renderable.geometry,
                                        core::LasReaderOptions{ .centerOnZero = true });
                                })
                                .onComplete([&streamable]
                                    {
                                        streamable.current |= StreamTarget::Cpu;
                                        streamable.status = StreamStatus::Idle;
                                    })
                                .onError([](std::exception_ptr)
                                    {
                                        std::cerr << "Error while streaming LAS\n";
                                    });
                        }
                        else if (rrc.has<CopcChunk>(renderable.geometry))
                        {
                            scheduler.run([&rrc, &renderable, &copc]()
                                {
                                    rrc.convert<CopcChunk, Vector<Point>>(renderable.geometry, copc);
                                })
                                .onComplete([&streamable]
                                    {
                                        streamable.current |= StreamTarget::Cpu;
                                        streamable.status = StreamStatus::Idle;
                                    })
                                .onError([](std::exception_ptr)
                                    {
                                        std::cerr << "Error while streaming COPC\n";
                                    });
                        }
                    }
                }
                else if (streamable.shouldStreamOut(StreamTarget::Cpu) && streamable.isIdle())
                {
                    streamable.status = StreamStatus::Streaming;
                    rrc.remove<Vector<Point>>(renderable.geometry);
                    streamable.current &= ~StreamTarget::Cpu;
                    streamable.status = StreamStatus::Idle;
                }

                // ---- GPU Streaming ----
                if (streamable.shouldStreamIn(StreamTarget::Gpu) && streamable.isIdle())
                {
                    if (rrc.has<Vector<Point>>(renderable.geometry))
                    {
                        streamable.status = StreamStatus::Streaming;

                        if (!rrc.has<VramArray<Vertex>>(renderable.geometry))
                            rrc.convert<Vector<Point>, VramArray<Vertex>>(renderable.geometry, vramCache);

                        auto& gpuArray = rrc.get<VramArray<Vertex>>(renderable.geometry);
                        vramCache.load(gpuArray.vramId);

                        streamable.current |= StreamTarget::Gpu;
                        streamable.status = StreamStatus::Idle;
                    }
                }
                else if (streamable.shouldStreamOut(StreamTarget::Gpu) && streamable.isIdle())
                {
                    streamable.status = StreamStatus::Streaming;

                    if (rrc.has<VramArray<Vertex>>(renderable.geometry))
                    {
                        auto& gpuArray = rrc.get<VramArray<Vertex>>(renderable.geometry);
                        vramCache.unload(gpuArray.vramId);
                    }

                    streamable.current &= ~StreamTarget::Gpu;
                    streamable.status = StreamStatus::Idle;
                }

                return true; // continue traversal
            });
    }

    inline void buildFrameInput(ecs::World& world,  rrc::Registry& rrc,
        renderer::Allocator& allocator, renderer::VramCache& vramCache, renderer::FrameInput& frameInput)
    {
        // Transforms
        world.forEach<app::WorldTransform>(
            [&](ecs::Entity entity, app::WorldTransform& worldTransform)
            {
                // TODO: need to check if transform changed
                /*if (!rrc.has<app::Buffer<Storage>>(worldTransform.resource))
                {*/
                    rrc.convert<app::Matrix, app::Buffer<Storage>>(worldTransform.resource, allocator);
                //}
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
                if (world.hasComponent<Culled>(entity))
                {
                    return; // skip completely
                }

                if (rrc.has<VramArray<Vertex>>(renderable.geometry))
                {
                    VramArray<Vertex>& vramArray = rrc.get<VramArray<Vertex>>(renderable.geometry);

                    auto segmentOpt = vramCache.resolve(vramArray.vramId);

                    if (!segmentOpt)
                    {
                        return;
                    }

                    renderer::VramSegment* segment = *segmentOpt;
                    frameInput.items.push_back(FrameItem{
                        segment,
                        vramArray.count,
                        rrc.get<Buffer<Storage>>(worldTransform.resource)
                        });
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

                ecs::Entity entity = world.create(root);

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
                    std::cout << object.trs.translation.y << std::endl;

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

                // Handle Mouse Input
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